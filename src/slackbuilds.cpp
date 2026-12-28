// Silk - SlackBuild requirements and dependency trees (see slackbuilds.h):
// reading slapt-src's cache and sbopkg's .info files, and walking the tree.
#include "slackbuilds.h"
#include "i18n.h"
#include "common.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <sys/stat.h>
#include <sys/utsname.h>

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
        else sb.deps.push_back(w);
    }
}

// Value of a shell variable in a config file or script: VAR=value or
// VAR=${VAR:-default} (sbopkg.conf and SlackBuilds use the latter), quoted
// or not. The last assignment counts.
std::string shellValue(const std::vector<std::string>& lines, const std::string& var, const std::string& def) {
    std::string value = def;
    for (const auto& raw : lines) {
        std::string l = trim(raw);
        if (l.rfind("export ", 0) == 0) l = trim(l.substr(7));
        if (l.rfind(var + "=", 0) != 0) continue;
        std::string v = l.substr(var.size() + 1);
        auto unquote = [](std::string& s) {
            if (s.size() >= 2 && (s[0] == '"' || s[0] == '\'') && s.back() == s[0]) s = s.substr(1, s.size() - 2);
        };
        unquote(v);   // "${VAR:-default}"
        size_t dflt = v.find(":-");
        if (v.rfind("${", 0) == 0 && dflt != std::string::npos) v = v.substr(dflt + 2, v.find('}') - dflt - 2);
        unquote(v);   // ${VAR:-"default"}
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

std::string sbopkgRepoDir(const std::string& confPath) {
    auto conf = readLines(confPath);
    return shellValue(conf, "REPO_ROOT", "/var/lib/sbopkg") + "/" + shellValue(conf, "REPO_NAME", "SBo") + "/" +
           shellValue(conf, "REPO_BRANCH", "15.0");
}

std::map<std::string, SlackBuildEntry> parseSlackBuildsTxt(const std::vector<std::string>& lines) {
    std::map<std::string, SlackBuildEntry> out;
    SlackBuildEntry* cur = nullptr;
    for (const auto& raw : lines) {
        std::string l = trim(raw);
        if (l.rfind("SLACKBUILD NAME:", 0) == 0) {
            std::string name = trim(l.substr(16));
            cur = name.empty() ? nullptr : &out[name];
        } else if (!cur) {
            continue;
        } else if (l.rfind("SLACKBUILD LOCATION:", 0) == 0) {
            std::string loc = trim(l.substr(20));
            if (loc.rfind("./", 0) == 0) loc.erase(0, 2);
            std::string cat = loc.substr(0, loc.find('/'));
            if (cat != loc) cur->category = cat;   // a category, then the name
        } else if (l.rfind("SLACKBUILD SHORT DESCRIPTION:", 0) == 0) {
            cur->description = trim(l.substr(29));
        }
    }
    return out;
}

const std::map<std::string, SlackBuildEntry>& slackBuildIndex() {
    static std::map<std::string, SlackBuildEntry> cache;
    static std::string stamp;   // the files and their times when read
    std::string builddir = "/usr/src/slapt-src";
    for (const auto& l : readLines("/etc/slapt-get/slapt-srcrc"))
        if (trim(l).rfind("BUILDDIR=", 0) == 0) builddir = trim(trim(l).substr(9));
    const std::string files[] = {sbopkgRepoDir() + "/SLACKBUILDS.TXT", builddir + "/slackbuilds_data"};
    std::string now;
    for (const auto& f : files) {
        struct stat st {};
        now += f + ":" + (stat(f.c_str(), &st) == 0 ? std::to_string(st.st_mtime) : std::string("-")) + ";";
    }
    if (now != stamp) {
        cache.clear();
        for (const auto& f : files)   // sbopkg's first: insert keeps the first one found
            for (auto& kv : parseSlackBuildsTxt(readLines(f))) cache.insert(std::move(kv));
        stamp = now;
    }
    return cache;
}

SlackBuildRepo readSbopkgRepo() {
    std::string dir = sbopkgRepoDir();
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

namespace {
// The value a SlackBuild script gives var at its top level: the last
// unindented "VAR=..." line (indented ones are in an if or case, or are
// arguments of a command), its default when it is ${VAR:-default}, without
// quotes or a comment after it. Empty when there is none or it is not a
// plain word (a command, another variable).
std::string scriptValue(const std::vector<std::string>& script, const std::string& var) {
    std::string value;
    for (const auto& l : script) {
        if (l.rfind(var + "=", 0) != 0) continue;
        std::string v = l.substr(var.size() + 1);
        v = v.substr(0, v.find_first_of(" \t"));   // the word ends at a space: a comment may follow
        auto unquote = [](std::string& s) {
            if (s.size() >= 2 && (s[0] == '"' || s[0] == '\'') && s.back() == s[0]) s = s.substr(1, s.size() - 2);
        };
        unquote(v);
        size_t dflt = v.find(":-");
        if (v.rfind("${", 0) == 0 && dflt != std::string::npos && v.back() == '}')
            v = v.substr(dflt + 2, v.size() - dflt - 3);
        unquote(v);
        value = v;
    }
    bool plain = !value.empty() && value.find_first_not_of("abcdefghijklmnopqrstuvwxyz"
                                                           "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.+") == std::string::npos;
    return plain ? value : "";
}
} // namespace

std::string slackBuildPackageVersion(const std::vector<std::string>& script, const std::string& version,
                                     const std::string& machine) {
    std::string arch = scriptValue(script, "ARCH");
    if (arch.empty()) {   // not fixed by the script: this machine's
        if (machine.size() == 4 && machine[0] == 'i' && machine.substr(2) == "86") arch = "i586";
        else if (machine.rfind("arm", 0) == 0) arch = "arm";
        else arch = machine;
    }
    std::string build = scriptValue(script, "BUILD"), tag = scriptValue(script, "TAG");
    return version + "-" + arch + "-" + (build.empty() ? "1" : build) + (tag.empty() ? "_SBo" : tag);
}

std::string sbopkgPackageVersion(const std::string& name, const std::string& version) {
    static const std::string machine = [] {
        struct utsname u;
        return uname(&u) == 0 ? std::string(u.machine) : std::string("x86_64");
    }();
    std::string dir = sbopkgRepoDir();
    std::error_code ec;
    // <repo>/<category>/<name>/<name>.SlackBuild
    for (fs::directory_iterator cat(dir, ec), end; !ec && cat != end; cat.increment(ec)) {
        fs::path pkg = cat->path() / name;
        auto info = readLines((pkg / (name + ".info")).string());
        if (info.empty()) continue;
        if (parseInfoFile(name, info).version != version) return "";
        auto script = readLines((pkg / (name + ".SlackBuild")).string());
        return script.empty() ? "" : slackBuildPackageVersion(script, version, machine);
    }
    return "";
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
                problems.push_back(fmt(tr("circular dependency: %s requires %s"), parent, name));
                return;
            }
            auto it = repo.find(name);
            if (it == repo.end()) {
                if (!installed.count(name))
                    problems.push_back(
                        fmt(tr("%s requires %s, which is neither installed nor available as a SlackBuild"), parent, name));
                return;   // installed non-SlackBuild (e.g. a Slackware package): nothing to build
            }
            const SlackBuild& sb = it->second;
            if (sb.readme && readmeNoted.insert(name).second)
                problems.push_back(fmt(tr("%s: its README lists optional dependencies (%%README%%)"), name));
            path.push_back(name);
            for (const auto& dep : sb.deps) visit(dep, name, depth + 1);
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

std::vector<std::string> buildOrder(const SlackBuildRepo& repo, const std::vector<std::string>& names) {
    std::vector<std::string> todo;
    std::set<std::string> wanted;
    for (const auto& n : names)
        if (wanted.insert(n).second) todo.push_back(n);
    // for each package: the other ones of names below it in the repository
    std::map<std::string, std::set<std::string>> below;
    for (const auto& n : todo) {
        std::set<std::string> seen{n};
        std::vector<std::string> stack{n};
        while (!stack.empty()) {
            std::string cur = stack.back();
            stack.pop_back();
            auto it = repo.find(cur);
            if (it == repo.end()) continue;
            for (const auto& d : it->second.deps)
                if (seen.insert(d).second) {
                    if (d != n && wanted.count(d)) below[n].insert(d);
                    stack.push_back(d);
                }
        }
    }
    // repeatedly take the first package whose dependencies are all placed,
    // except those in a circle with it (each below the other); when none is
    // ready, the first one remaining
    std::vector<std::string> out;
    std::set<std::string> placed;
    while (!todo.empty()) {
        size_t pick = 0;
        for (size_t i = 0; i < todo.size(); ++i) {
            bool ready = true;
            for (const auto& d : below[todo[i]])
                if (!placed.count(d) && !below[d].count(todo[i])) {
                    ready = false;
                    break;
                }
            if (ready) {
                pick = i;
                break;
            }
        }
        placed.insert(todo[pick]);
        out.push_back(todo[pick]);
        todo.erase(todo.begin() + static_cast<long>(pick));
    }
    return out;
}

} // namespace silk
