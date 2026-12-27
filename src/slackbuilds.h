// Silk - SlackBuild dependencies: what each SlackBuild requires (REQUIRES
// in its .info file), read from slapt-src's cache or sbopkg's copy of the
// repository, and the whole dependency tree of a package, bottom-up.
// Plain C++, readable without root.
#pragma once

#include "parsers.h"

#include <map>
#include <string>
#include <vector>

namespace silk {

// One SlackBuild of a repository.
struct SlackBuild {
    std::string name;
    std::string version;
    std::vector<std::string> deps;       // REQUIRES: SlackBuild names, without %README%
    bool readme = false;                 // REQUIRES had %README%: see its README for optional ones
};

// name -> SlackBuild
using SlackBuildRepo = std::map<std::string, SlackBuild>;

// slapt-src's cache: blocks of "SLACKBUILD NAME:", "SLACKBUILD VERSION:",
// "SLACKBUILD REQUIRES:" lines.
SlackBuildRepo parseSlaptSrcData(const std::vector<std::string>& lines);

// One SBo .info file (VERSION="...", REQUIRES="...") for the SlackBuild name.
SlackBuild parseInfoFile(const std::string& name, const std::vector<std::string>& lines);

// The repository each tool builds from (empty when its data is not there):
// slapt-src: BUILDDIR from /etc/slapt-get/slapt-srcrc + /slackbuilds_data;
// sbopkg: REPO_ROOT/REPO_NAME/REPO_BRANCH from /etc/sbopkg/sbopkg.conf.
SlackBuildRepo readSlaptSrcRepo();
SlackBuildRepo readSbopkgRepo();

// sbopkg's copy of the repository: REPO_ROOT/REPO_NAME/REPO_BRANCH from
// /etc/sbopkg/sbopkg.conf (default /var/lib/sbopkg/SBo/15.0); conf: another
// sbopkg.conf (tests).
std::string sbopkgRepoDir(const std::string& conf = "/etc/sbopkg/sbopkg.conf");

// What the repository's index says about one SlackBuild.
struct SlackBuildEntry {
    std::string category;      // "games", "system", ...
    std::string description;   // the short description: "vlc (VLC media player)"
};

// SlackBuild name -> entry, from a SLACKBUILDS.TXT or slapt-src's
// slackbuilds_data: the "SLACKBUILD LOCATION:" lines ("./games/0ad" or
// "games/0ad/") and "SLACKBUILD SHORT DESCRIPTION:" lines.
std::map<std::string, SlackBuildEntry> parseSlackBuildsTxt(const std::vector<std::string>& lines);

// Every SlackBuild in sbopkg's copy of the repository (its SLACKBUILDS.TXT)
// or slapt-src's (slackbuilds_data), sbopkg's first. Kept, and read again
// when either file changes.
const std::map<std::string, SlackBuildEntry>& slackBuildIndex();

// The package a SlackBuild script makes, as "version-arch-build"
// ("2.3.1-x86_64-1_SBo"): the version given; the arch the script sets
// (noarch, or a fixed one), otherwise this machine's as SlackBuilds name it
// (machine is what uname -m says: i?86 -> i586, arm* -> arm); the build from
// the defaults of BUILD and TAG ("1" and "_SBo").
std::string slackBuildPackageVersion(const std::vector<std::string>& script, const std::string& version,
                                     const std::string& machine);

// The same for SlackBuild name at version, from its script in sbopkg's copy
// of the repository. The search tools only give the version; this gives
// what will be installed. Empty when the script is not there or the copy
// has another version.
std::string sbopkgPackageVersion(const std::string& name, const std::string& version);

// One dependency in the tree.
struct DepNode {
    std::string name;
    std::string neededBy;     // the package that first required it
    int depth = 1;            // 1 = required directly by a requested package
    std::string installed;    // installed version-arch-build, empty when missing
    std::string version;      // version in the repository
};

// Walks the dependencies of the requested SlackBuilds recursively and returns
// them bottom-up: every package comes after all of its own dependencies, so
// building them in this order works. The requested packages are not included.
// Requirements that are not SlackBuilds but are installed (e.g. Slackware
// packages) are skipped. problems receives what cannot be built: circular
// dependencies, requirements that are neither SlackBuilds nor installed, and
// packages whose README lists optional dependencies (%README%).
std::vector<DepNode> walkDependencies(const SlackBuildRepo& repo, const std::vector<std::string>& requested,
                                      const InstalledMap& installed, std::vector<std::string>& problems);

// The order in which to build SlackBuilds: names sorted so that each comes
// after every other one of names it depends on, directly or through a chain
// of SlackBuilds in repo (also through packages that are not in names).
// Packages with no dependency between them keep the order of names; names
// given twice appear once. In a circular dependency the packages of the
// circle that cannot be ordered keep the order of names.
// Example: A requires B, B requires C and D: {A, B, C, D} -> {C, D, B, A}.
std::vector<std::string> buildOrder(const SlackBuildRepo& repo, const std::vector<std::string>& names);

} // namespace silk
