// Silk - the package managers' caches: downloaded packages and sources, and
// build directories. Finding them and their size works as a normal user; the
// commands that clean them are run as root by the helper, which works out the
// directories itself from the tools' configuration files.
#pragma once

#include "common.h"

#include <cstdint>
#include <string>
#include <vector>

namespace silk {

// The caches Silk can clean, one per tool directory.
enum class CacheKind {
    SlaptGetPackages,   // slapt-get WORKINGDIR: downloaded packages ("slapt-get --clean")
    SlaptSrcBuild,      // slapt-src BUILDDIR: build directories ("slapt-src --clean")
    SbopkgSources,      // sbopkg SRCDIR: downloaded sources
    SbopkgBuild,        // sbopkg TMP: build directories
    SbopkgPackages,     // sbopkg OUTPUT: built packages (*_SBo.t?z)
    SlackpkgPackages,   // slackpkg TEMP: downloaded packages
};

// One cache, with what cleaning it would free.
struct CacheInfo {
    CacheKind kind;
    ToolId tool;
    std::string what;           // e.g. "Downloaded sources"
    std::string dir;            // where it is
    std::uint64_t bytes = 0;    // size of what cleaning removes
    std::size_t files = 0;
    bool complete = true;       // false when part of it could not be read
};

// The name of a cache in the helper protocol: "sbopkg-sources", ...
const char* cacheKindName(CacheKind kind);
// The cache with that protocol name. Returns false when the name is unknown.
bool cacheKindFromName(const std::string& name, CacheKind& out);

// The caches of the installed tools, with their sizes (as the current user).
std::vector<CacheInfo> findCaches();

// The command (argv, no shell) that cleans one cache, for the root helper.
// The directory comes from the tool's configuration and is checked: an
// absolute, existing directory, no symlinks, under /var/cache, /usr/src,
// /var/tmp or /tmp, and never / or /tmp itself (except for the *_SBo
// packages, which are matched by name). Returns false (and sets err) when it
// is not safe to clean.
bool cleanCommand(CacheKind kind, std::vector<std::string>& argv, std::string& err);

// A size for people: "512 bytes", "3.4 MB", "1.8 GB".
std::string humanSize(std::uint64_t bytes);

} // namespace silk
