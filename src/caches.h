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

// ---- free space before a batch

// The free space advised before a batch: where SlackBuilds are built (big
// programs need several GB there), and elsewhere (downloads, built packages,
// the installed files under /).
constexpr std::uint64_t kBuildSpace = 5ull << 30, kOtherSpace = 1ull << 30;

// A directory a batch writes to, and what it is for.
struct BatchDir {
    std::string dir;
    std::string what;   // e.g. "sbopkg builds"
    bool build;         // SlackBuilds are built there (kBuildSpace)
};

// Where a batch with these tools writes, from their configuration files:
// slackpkg's and slapt-get's downloads, slapt-src's and sbopkg's build
// directories, sbopkg's sources and built packages, the packages SlackBuilds
// make for slapt-src (/tmp), and / (where packages are installed).
std::vector<BatchDir> batchDirs(const std::vector<ToolId>& tools);

// One file system with less free space than advised.
struct LowSpace {
    std::vector<std::string> dirs;   // the batch directories on it
    std::vector<std::string> whats;
    std::uint64_t freeBytes = 0;
    std::uint64_t advised = 0;       // the largest advice of its directories
};

// For a path: its file system's id and free space (for root, as packages are
// built and installed as root). A directory that does not exist yet counts
// as its nearest existing parent. False when nothing can be found.
using FreeSpaceFn = bool (*)(const std::string& path, std::uint64_t& device, std::uint64_t& freeBytes);
bool freeSpace(const std::string& path, std::uint64_t& device, std::uint64_t& freeBytes);

// The file systems among dirs with less free space than advised, each once
// (directories on the same file system share its space), in dirs' order.
std::vector<LowSpace> lowSpace(const std::vector<BatchDir>& dirs, FreeSpaceFn fn = freeSpace);

// One line per file system: "/tmp/SBo, /tmp (sbopkg builds, ...): 1.2 GB free, 5.0 GB advised".
std::string describe(const LowSpace& l);

} // namespace silk
