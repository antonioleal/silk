// Silk - reverse dependencies (see revdeps.h): which packages need a
// given one, from the SlackBuild and slapt-get dependency data.
#include "revdeps.h"
#include "common.h"

#include <algorithm>
#include <deque>
#include <fstream>
#include <sstream>

namespace silk {

namespace {

// All lines of a text file; empty when it cannot be read.
std::vector<std::string> readLines(const std::string& path) {
    std::vector<std::string> v;
    std::ifstream f(path);
    std::string l;
    while (std::getline(f, l)) v.push_back(l);
    return v;
}

} // namespace

void ReverseIndex::add(const std::string& dep, const std::string& requirer, const std::string& source) {
    if (dep.empty() || requirer.empty() || dep == requirer) return;
    requiredBy[dep].emplace(requirer, source);
}

std::vector<std::string> parseRequiredField(const std::string& field) {
    std::vector<std::string> out;
    std::stringstream entries(field);
    std::string entry;
    while (std::getline(entries, entry, ',')) {
        std::stringstream alts(entry);
        std::string alt;
        while (std::getline(alts, alt, '|')) {
            std::stringstream words(alt);
            std::string name;   // "name >= 1.2" -> name
            if (words >> name && std::find(out.begin(), out.end(), name) == out.end()) out.push_back(name);
        }
    }
    return out;
}

void indexSlaptGetData(ReverseIndex& index, const std::vector<std::string>& lines) {
    std::string name;
    for (const auto& raw : lines) {
        std::string l = trim(raw);
        if (l.rfind("PACKAGE NAME:", 0) == 0) {
            PkgId p;
            name = splitPackage(stripPkgExt(trim(l.substr(13))), p) ? p.name : "";
        } else if (l.rfind("PACKAGE REQUIRED:", 0) == 0 && !name.empty()) {
            for (const auto& dep : parseRequiredField(l.substr(17))) index.add(dep, name, "slapt-get");
        }
    }
}

void indexSlackBuilds(ReverseIndex& index, const SlackBuildRepo& repo) {
    for (const auto& kv : repo)
        for (const auto& dep : kv.second.deps) index.add(dep, kv.first, "SlackBuild");
}

ReverseIndex readReverseIndex() {
    ReverseIndex index;
    SlackBuildRepo repo = readSlaptSrcRepo();
    if (repo.empty()) repo = readSbopkgRepo();
    indexSlackBuilds(index, repo);
    std::string workdir = "/var/cache/slapt-get";
    for (const auto& l : readLines("/etc/slapt-get/slapt-getrc"))
        if (trim(l).rfind("WORKINGDIR=", 0) == 0) workdir = trim(trim(l).substr(11));
    indexSlaptGetData(index, readLines(workdir + "/package_data"));
    return index;
}

std::vector<Dependency> dependencies(const ReverseIndex& index, const std::string& target,
                                     const InstalledMap& installed) {
    // the index goes from a dependency to its requirers: turn it around
    std::map<std::string, std::map<std::string, std::string>> requires;   // requirer -> (dep -> source)
    for (const auto& [dep, requirers] : index.requiredBy)
        for (const auto& [requirer, source] : requirers) requires[requirer][dep] = source;
    std::vector<Dependency> out;
    std::set<std::string> seen = {target};
    std::deque<std::pair<std::string, int>> queue = {{target, 0}};   // breadth first: nearest first
    while (!queue.empty()) {
        auto [current, depth] = queue.front();
        queue.pop_front();
        auto it = requires.find(current);
        if (it == requires.end()) continue;
        for (const auto& [dep, source] : it->second) {
            if (!seen.insert(dep).second) continue;
            Dependency d;
            d.name = dep;
            d.via = current;
            d.depth = depth + 1;
            d.source = source;
            auto inst = installed.find(dep);
            if (inst != installed.end()) d.installed = versionOf(inst->second);
            out.push_back(d);
            queue.push_back({dep, depth + 1});
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const Dependency& a, const Dependency& b) {
        return a.depth != b.depth ? a.depth < b.depth : a.name < b.name;
    });
    return out;
}

std::vector<RevDep> reverseDependencies(const ReverseIndex& index, const std::string& target,
                                        const InstalledMap& installed, bool onlyInstalled) {
    std::vector<RevDep> out;
    std::set<std::string> seen = {target};
    std::deque<std::pair<std::string, int>> queue = {{target, 0}};   // breadth first: nearest first
    while (!queue.empty()) {
        auto [current, depth] = queue.front();
        queue.pop_front();
        auto it = index.requiredBy.find(current);
        if (it == index.requiredBy.end()) continue;
        std::vector<RevDep> level;
        for (const auto& [requirer, source] : it->second) {
            if (seen.count(requirer)) continue;
            auto inst = installed.find(requirer);
            if (onlyInstalled && inst == installed.end()) continue;
            seen.insert(requirer);
            RevDep r;
            r.name = requirer;
            r.via = current;
            r.depth = depth + 1;
            r.source = source;
            if (inst != installed.end()) r.installed = versionOf(inst->second);
            level.push_back(r);
            queue.push_back({requirer, depth + 1});
        }
        out.insert(out.end(), level.begin(), level.end());
    }
    std::stable_sort(out.begin(), out.end(), [](const RevDep& a, const RevDep& b) {
        return a.depth != b.depth ? a.depth < b.depth : a.name < b.name;
    });
    return out;
}

} // namespace silk
