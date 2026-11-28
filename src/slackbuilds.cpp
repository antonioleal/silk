// Silk - SlackBuild requirements and dependency trees (see slackbuilds.h):
// reading slapt-src's cache and sbopkg's .info files, and walking the tree.
#include "slackbuilds.h"
#include "common.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>

namespace silk {

namespace fs = std::filesystem;

namespace {

// All lines of a text file; empty when it cannot be read.
std::vector<std::string> readLines(const std::string& path) {
    std::vector<std::string> v;
    std::ifstream f(path);
    std::string l;
    while (std::getline(f, l)) v.push_back(l);
    return v;
}

// "a b %README% c" -> names, and whether %README% was there
void splitRequires(const std::string& text, SlackBuild& sb) {
    std::stringstream ss(text);
    std::string w;
    while (ss >> w) {
        if (w == "%README%") sb.readme = true;
        else sb.requires.push_back(w);
    }
}

// Value of a shell variable in a config file: VAR=value or
// VAR=${VAR:-default} (sbopkg.conf uses the latter).
std::string shellValue(const std::vector<std::string>& lines, const std::string& var, const std::string& def) {
    std::string value = def;
    for (const auto& raw : lines) {
        std::string l = trim(raw);
        if (l.rfind("export ", 0) == 0) l = trim(l.substr(7));
        if (l.rfind(var + "=", 0) != 0) continue;
        std::string v = l.substr(var.size() + 1);
        size_t dflt = v.find(":-");
        if (v.rfind("${", 0) == 0 && dflt != std::string::npos) v = v.substr(dflt + 2, v.find('}') - dflt - 2);
        if (v.size() >= 2 && (v[0] == '"' || v[0] == '\'')) v = v.substr(1, v.size() - 2);
        value = v;
    }
    return value;
}

} // namespace

SlackBuildRepo parseSlaptSrcData(const std::vector<std::string>& lines) {
    SlackBuildRepo repo;
    SlackBuild* cur = nullptr;
    for (const auto& raw : lines) {
        std::string l = trim(raw);
        if (l.rfind("SLACKBUILD NAME:", 0) == 0) {
            std::string name = trim(l.substr(16));
            cur = &repo[name];
            *cur = SlackBuild();
            cur->name = name;
        } else if (!cur) {
            continue;
        } else if (l.rfind("SLACKBUILD VERSION:", 0) == 0) {
            cur->version = trim(l.substr(19));
        } else if (l.rfind("SLACKBUILD REQUIRES:", 0) == 0) {
            splitRequires(l.substr(20), *cur);
        }
    }
    return repo;
}

SlackBuild parseInfoFile(const std::string& name, const std::vector<std::string>& lines) {
    SlackBuild sb;
    sb.name = name;
    auto value = [](const std::string& l, const std::string& key) {
        std::string v = l.substr(key.size());
        if (!v.empty() && v.front() == '"') v.erase(0, 1);
        size_t q = v.find('"');
        if (q != std::string::npos) v.erase(q);
        return v;
    };
    for (const auto& raw : lines) {
        std::string l = trim(raw);
        if (l.rfind("VERSION=", 0) == 0) sb.version = value(l, "VERSION=");
        else if (l.rfind("REQUIRES=", 0) == 0) splitRequires(value(l, "REQUIRES="), sb);
    }
    return sb;
}

SlackBuildRepo readSlaptSrcRepo() {
    std::string builddir = "/usr/src/slapt-src";
    for (const auto& l : readLines("/etc/slapt-get/slapt-srcrc"))
        if (trim(l).rfind("BUILDDIR=", 0) == 0) builddir = trim(trim(l).substr(9));
    return parseSlaptSrcData(readLines(builddir + "/slackbuilds_data"));
}

SlackBuildRepo readSbopkgRepo() {
    auto conf = readLines("/etc/sbopkg/sbopkg.conf");
    std::string dir = shellValue(conf, "REPO_ROOT", "/var/lib/sbopkg") + "/" +
                      shellValue(conf, "REPO_NAME", "SBo") + "/" + shellValue(conf, "REPO_BRANCH", "15.0");
    SlackBuildRepo repo;
    std::error_code ec;
    // <repo>/<category>/<name>/<name>.info
    for (fs::directory_iterator cat(dir, ec), end; !ec && cat != end; cat.increment(ec)) {
        if (!cat->is_directory()) continue;
        std::error_code ec2;
        for (fs::directory_iterator pkg(cat->path(), ec2); !ec2 && pkg != end; pkg.increment(ec2)) {
            std::string name = pkg->path().filename().string();
            auto lines = readLines((pkg->path() / (name + ".info")).string());
            if (!lines.empty()) repo[name] = parseInfoFile(name, lines);
        }
    }
    return repo;
}

std::vector<DepNode> walkDependencies(const SlackBuildRepo& repo, const std::vector<std::string>& requested,
                                      const InstalledMap& installed, std::vector<std::string>& problems) {
    std::vector<DepNode> out;
    std::set<std::string> done;                 // already placed in out
    std::vector<std::string> path;              // current chain, to detect cycles
    std::set<std::string> roots(requested.begin(), requested.end());
    std::set<std::string> readmeNoted;

    std::function<void(const std::string&, const std::string&, int)> visit =
        [&](const std::string& name, const std::string& parent, int depth) {
            if (done.count(name)) return;
            if (std::find(path.begin(), path.end(), name) != path.end()) {
                problems.push_back("circular dependency: " + parent + " requires " + name);
                return;
            }
            auto it = repo.find(name);
            if (it == repo.end()) {
                if (!installed.count(name))
                    problems.push_back(parent + " requires " + name +
                                       ", which is neither installed nor available as a SlackBuild");
                return;   // installed non-SlackBuild (e.g. a Slackware package): nothing to build
            }
            const SlackBuild& sb = it->second;
            if (sb.readme && readmeNoted.insert(name).second)
                problems.push_back(name + ": its README lists optional dependencies (%README%)");
            path.push_back(name);
            for (const auto& dep : sb.requires) visit(dep, name, depth + 1);
            path.pop_back();
            done.insert(name);
            if (depth == 0) return;   // a requested package itself
            DepNode n;
            n.name = name;
            n.neededBy = parent;
            n.depth = depth;
            n.version = sb.version;
            auto inst = installed.find(name);
            if (inst != installed.end()) n.installed = versionOf(inst->second);
            out.push_back(n);
        };

    for (const auto& r : requested) {
        path.clear();
        if (!done.count(r)) visit(r, "", 0);
    }
    // A requested package that another requested package depends on is
    // built as a dependency; it must not appear twice.
    out.erase(std::remove_if(out.begin(), out.end(), [&](const DepNode& n) { return roots.count(n.name) > 0; }),
              out.end());
    return out;
}

} // namespace silk
