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
    std::map<std::string, std::map<std::string, std::string>> needs;   // requirer -> (dep -> source)
    for (const auto& [dep, requirers] : index.requiredBy)
        for (const auto& [requirer, source] : requirers) needs[requirer][dep] = source;
    std::vector<Dependency> out;
    std::set<std::string> seen = {target};
    std::deque<std::pair<std::string, int>> queue = {{target, 0}};   // breadth first: nearest first
    while (!queue.empty()) {
        auto [current, depth] = queue.front();
        queue.pop_front();
        auto it = needs.find(current);
        if (it == needs.end()) continue;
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

// ---------------------------------------------------------------- unused dependencies

std::vector<UnusedDep> unusedDependencies(const ReverseIndex& index, const InstalledMap& installed,
                                          const std::vector<std::string>& removed, LibUsersFn libUsers) {
    // the SlackBuild requirements, from requirer to dependency
    std::map<std::string, std::set<std::string>> needs;
    for (const auto& [dep, requirers] : index.requiredBy)
        for (const auto& [requirer, source] : requirers)
            if (source == "SlackBuild") needs[requirer].insert(dep);
    const std::set<std::string> gone(removed.begin(), removed.end());
    auto isSbo = [&](const std::string& name) {
        auto it = installed.find(name);
        if (it == installed.end()) return false;
        PkgId p;
        return splitPackage(it->second, p) && p.build.size() > 4 &&
               p.build.compare(p.build.size() - 4, 4, "_SBo") == 0;
    };
    // what the removed packages require, nearest first: installed _SBo ones
    std::vector<std::string> order;
    std::set<std::string> seen(gone);
    std::deque<std::string> queue(removed.begin(), removed.end());
    while (!queue.empty()) {
        std::string cur = queue.front();
        queue.pop_front();
        auto it = needs.find(cur);
        if (it == needs.end()) continue;
        for (const auto& dep : it->second) {
            if (!seen.insert(dep).second || !isSbo(dep)) continue;   // not installed or not a SlackBuild: stop there
            order.push_back(dep);
            queue.push_back(dep);
        }
    }
    // who needs each candidate: installed requirers and users of its libraries
    std::map<std::string, std::set<std::string>> neededBy;
    for (const auto& c : order) {
        auto it = index.requiredBy.find(c);
        if (it != index.requiredBy.end())
            for (const auto& [requirer, source] : it->second)
                if (installed.count(requirer) && requirer != c) neededBy[c].insert(requirer);
        if (libUsers)
            for (const auto& u : libUsers(c))
                if (u != c) neededBy[c].insert(u);
    }
    // drop the candidates something that stays needs, until none changes
    std::set<std::string> cand(order.begin(), order.end());
    for (bool changed = true; changed;) {
        changed = false;
        for (auto it = cand.begin(); it != cand.end();) {
            bool needed = false;
            for (const auto& n : neededBy[*it])
                if (!gone.count(n) && !cand.count(n)) needed = true;
            if (needed) {
                it = cand.erase(it);
                changed = true;
            } else {
                ++it;
            }
        }
    }
    std::vector<UnusedDep> out;
    for (const auto& c : order)
        if (cand.count(c)) out.push_back({c, std::vector<std::string>(neededBy[c].begin(), neededBy[c].end())});
    return out;
}

std::vector<std::string> unusedToRemove(const std::vector<UnusedDep>& candidates, const std::set<std::string>& ticked) {
    std::set<std::string> going;
    for (const auto& c : candidates)
        if (ticked.count(c.name)) going.insert(c.name);
    for (bool changed = true; changed;) {   // a candidate that stays keeps what it needs
        changed = false;
        for (const auto& c : candidates) {
            if (going.count(c.name)) continue;
            for (const auto& other : candidates)
                if (going.count(other.name) &&
                    std::find(other.neededBy.begin(), other.neededBy.end(), c.name) != other.neededBy.end()) {
                    going.erase(other.name);
                    changed = true;
                }
        }
    }
    std::vector<std::string> out;
    for (const auto& c : candidates)
        if (going.count(c.name)) out.push_back(c.name);
    return out;
}

} // namespace silk
