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

} // namespace silk
