// Silk - reverse dependencies: which packages need a given package, directly
// or through others. Built from the dependency data the tools keep
// (SlackBuild REQUIRES, slapt-get's PACKAGE REQUIRED). Plain C++, no root.
#pragma once

#include "parsers.h"
#include "slackbuilds.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace silk {

// package -> the packages that require it, with where that is declared
struct ReverseIndex {
    std::map<std::string, std::map<std::string, std::string>> requiredBy;   // dep -> (requirer -> source)
    // Records that requirer needs dep, declared in source ("SlackBuild", "slapt-get").
    void add(const std::string& dep, const std::string& requirer, const std::string& source);
};

// One package that needs the target.
struct RevDep {
    std::string name;
    std::string via;          // the package it requires on the way to the target (the target when direct)
    int depth = 1;            // 1 = requires the target directly
    std::string installed;    // installed version-arch-build, empty when not installed
    std::string source;       // "SlackBuild" or "slapt-get"
};

// "a,b | c,d >= 1.2" (slapt-get's PACKAGE REQUIRED) -> {"a","b","c","d"}:
// every alternative counts as a dependency.
std::vector<std::string> parseRequiredField(const std::string& field);

// Adds the requirements of slapt-get's package_data (PACKAGE NAME / PACKAGE
// REQUIRED blocks) and of a SlackBuild repository to the index.
void indexSlaptGetData(ReverseIndex& index, const std::vector<std::string>& lines);
void indexSlackBuilds(ReverseIndex& index, const SlackBuildRepo& repo);

// The index from the data on this system: slapt-src's SlackBuild cache (or
// sbopkg's repository when slapt-src's is not there) and slapt-get's
// package_data.
ReverseIndex readReverseIndex();

// One package the target needs, directly or through others.
struct Dependency {
    std::string name;
    std::string via;          // the package that requires it on the way (the target when direct)
    int depth = 1;            // 1 = the target requires it directly
    std::string installed;    // installed version-arch-build, empty when not installed
    std::string source;       // "SlackBuild" or "slapt-get"
};

// Everything target declares it needs, directly or through its
// dependencies, nearest first. slapt-get's alternatives ("a|b") all count,
// so one of them may be listed as not installed.
std::vector<Dependency> dependencies(const ReverseIndex& index, const std::string& target,
                                     const InstalledMap& installed);

// Everything that needs target, nearest first. With onlyInstalled, only
// installed packages are listed and followed: an installed package can only
// depend on the target through other installed packages.
std::vector<RevDep> reverseDependencies(const ReverseIndex& index, const std::string& target,
                                        const InstalledMap& installed, bool onlyInstalled);

} // namespace silk
