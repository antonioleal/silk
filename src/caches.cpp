// Silk - the package managers' caches (see caches.h): where they are, how
// big, and the checked commands the root helper uses to clean them.
#include "caches.h"

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>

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

// VAR=value, VAR="value" or VAR=${VAR:-default} (sbopkg.conf), last one wins.
std::string configValue(const std::string& file, const std::string& var, const std::string& def) {
    std::string value = def;
    for (const auto& raw : readLines(file)) {
        std::string l = trim(raw);
        if (l.rfind("export ", 0) == 0) l = trim(l.substr(7));
        if (l.rfind(var + "=", 0) != 0) continue;
        std::string v = trim(l.substr(var.size() + 1));
        size_t dflt = v.find(":-");
        if (v.rfind("${", 0) == 0 && dflt != std::string::npos) v = v.substr(dflt + 2, v.find('}') - dflt - 2);
        if (v.size() >= 2 && (v.front() == '"' || v.front() == '\'')) v = v.substr(1, v.size() - 2);
        value = v;
    }
    while (value.size() > 1 && value.back() == '/') value.pop_back();
    return value;
}

// The directory of a cache, from the tool's configuration file (or the
// tool's default when the file does not set it).
std::string dirOf(CacheKind kind) {
    switch (kind) {
    case CacheKind::SlaptGetPackages:
        return configValue("/etc/slapt-get/slapt-getrc", "WORKINGDIR", "/var/cache/slapt-get");
    case CacheKind::SlaptSrcBuild: return configValue("/etc/slapt-get/slapt-srcrc", "BUILDDIR", "/usr/src/slapt-src");
    case CacheKind::SbopkgSources: return configValue("/etc/sbopkg/sbopkg.conf", "SRCDIR", "/var/cache/sbopkg");
    case CacheKind::SbopkgBuild: return configValue("/etc/sbopkg/sbopkg.conf", "TMP", "/tmp/SBo");
    case CacheKind::SbopkgPackages: return configValue("/etc/sbopkg/sbopkg.conf", "OUTPUT", "/tmp");
    case CacheKind::SlackpkgPackages: return configValue("/etc/slackpkg/slackpkg.conf", "TEMP", "/var/cache/packages");
    }
    return "";
}

// True for a package file name: ends in .txz, .tgz, .tbz or .tlz.
bool isPackageFile(const std::string& name) {
    for (const char* e : {".txz", ".tgz", ".tbz", ".tlz"})
        if (name.size() > 4 && name.compare(name.size() - 4, 4, e) == 0) return true;
    return false;
}

// True for a package built from a SlackBuild: "..._SBo.txz" and the like.
bool isSboPackage(const std::string& name) {
    return isPackageFile(name) && name.find("_SBo.") != std::string::npos;
}

// Adds up what cleaning removes. which: 0 everything inside dir, 1 package
// files anywhere below (slapt-get keeps its metadata), 2 subdirectories only
// (slapt-src keeps slackbuilds_data), 3 top-level *_SBo packages only.
void measure(CacheInfo& c, int which) {
    std::error_code ec;
    if (which == 3) {
        for (fs::directory_iterator it(c.dir, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code e2;
            if (!it->is_regular_file(e2) || !isSboPackage(it->path().filename().string())) continue;
            c.bytes += it->file_size(e2);
            ++c.files;
        }
        if (ec) c.complete = false;
        return;
    }
    for (fs::recursive_directory_iterator it(c.dir, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (it->is_symlink(e2) || !it->is_regular_file(e2)) continue;
        if (which == 1 && !isPackageFile(it->path().filename().string())) continue;
        if (which == 2 && it.depth() == 0) continue;   // files directly in BUILDDIR are kept
        c.bytes += it->file_size(e2);
        ++c.files;
    }
    if (ec) c.complete = false;
    // directories we could not enter: the size is a minimum
    if (access(c.dir.c_str(), R_OK | X_OK) != 0) c.complete = false;
}

// Checks that a cache directory may be emptied as root: an absolute path
// without ".." or "//", which exists, is a real directory (no symbolic link
// anywhere in it) and lies inside /var/cache, /usr/src, /var/tmp or /tmp.
// allowTmpItself also accepts /tmp and /var/tmp themselves (for sbopkg's
// *_SBo packages, which are matched by name). Returns false, with the reason
// in err, when it is not safe.
bool safeDir(const std::string& dir, bool allowTmpItself, std::string& err) {
    if (dir.empty() || dir[0] != '/' || dir.find("/..") != std::string::npos || dir.find("//") != std::string::npos) {
        err = "not a clean absolute path: '" + dir + "'";
        return false;
    }
    char real[PATH_MAX];
    if (!realpath(dir.c_str(), real) || dir != real) {
        err = "'" + dir + "' does not exist or contains a symbolic link";
        return false;
    }
    struct stat st;
    if (lstat(dir.c_str(), &st) != 0 || !S_ISDIR(st.st_mode)) {
        err = "'" + dir + "' is not a directory";
        return false;
    }
    if (allowTmpItself && (dir == "/tmp" || dir == "/var/tmp")) return true;
    for (const char* p : {"/var/cache/", "/usr/src/", "/var/tmp/", "/tmp/"})
        if (dir.rfind(p, 0) == 0 && dir.size() > std::string(p).size()) return true;
    err = "'" + dir + "' is not under /var/cache, /usr/src, /var/tmp or /tmp";
    return false;
}

} // namespace

const char* cacheKindName(CacheKind kind) {
    switch (kind) {
    case CacheKind::SlaptGetPackages: return "slapt-get-packages";
    case CacheKind::SlaptSrcBuild: return "slapt-src-build";
    case CacheKind::SbopkgSources: return "sbopkg-sources";
    case CacheKind::SbopkgBuild: return "sbopkg-build";
    case CacheKind::SbopkgPackages: return "sbopkg-packages";
    case CacheKind::SlackpkgPackages: return "slackpkg-packages";
    }
    return "";
}

bool cacheKindFromName(const std::string& name, CacheKind& out) {
    for (CacheKind k : {CacheKind::SlaptGetPackages, CacheKind::SlaptSrcBuild, CacheKind::SbopkgSources,
                        CacheKind::SbopkgBuild, CacheKind::SbopkgPackages, CacheKind::SlackpkgPackages})
        if (name == cacheKindName(k)) {
            out = k;
            return true;
        }
    return false;
}

std::vector<CacheInfo> findCaches() {
    struct Def {
        CacheKind kind;
        ToolId tool;
        const char* what;
        int which;
    };
    const Def defs[] = {
        {CacheKind::SlaptGetPackages, ToolId::SlaptGet, "Downloaded packages", 1},
        {CacheKind::SlaptSrcBuild, ToolId::SlaptSrc, "Build directories", 2},
        {CacheKind::SbopkgSources, ToolId::Sbopkg, "Downloaded sources", 0},
        {CacheKind::SbopkgBuild, ToolId::Sbopkg, "Build directories", 0},
        {CacheKind::SbopkgPackages, ToolId::Sbopkg, "Built packages (*_SBo)", 3},
        {CacheKind::SlackpkgPackages, ToolId::Slackpkg, "Downloaded packages", 0},
    };
    std::vector<CacheInfo> out;
    for (const auto& d : defs) {
        if (!toolAvailable(d.tool)) continue;
        CacheInfo c{d.kind, d.tool, d.what, dirOf(d.kind)};
        // sbopkg's build directory only when it is a directory of its own
        if (d.kind == CacheKind::SbopkgBuild && (c.dir == "/tmp" || c.dir == "/var/tmp")) continue;
        std::error_code ec;
        if (fs::is_directory(c.dir, ec)) measure(c, d.which);
        out.push_back(c);
    }
    return out;
}

bool cleanCommand(CacheKind kind, std::vector<std::string>& argv, std::string& err) {
    const std::string dir = dirOf(kind);
    switch (kind) {
    case CacheKind::SlaptGetPackages:   // the tools' own clean keeps their metadata
        argv = {toolBinary(ToolId::SlaptGet), "--clean"};
        return true;
    case CacheKind::SlaptSrcBuild:
        argv = {toolBinary(ToolId::SlaptSrc), "--clean"};
        return true;
    case CacheKind::SbopkgPackages:     // only top-level *_SBo packages, never the rest of /tmp
        if (!safeDir(dir, true, err)) return false;
        argv = {"/usr/bin/find", dir, "-maxdepth", "1", "-type", "f", "(", "-name", "*_SBo.txz", "-o", "-name",
                "*_SBo.tgz", "-o", "-name", "*_SBo.tbz", "-o", "-name", "*_SBo.tlz", ")", "-delete"};
        return true;
    case CacheKind::SbopkgSources:
    case CacheKind::SbopkgBuild:
    case CacheKind::SlackpkgPackages:   // everything inside, the directory itself stays
        if (!safeDir(dir, false, err)) return false;
        argv = {"/usr/bin/find", dir, "-xdev", "-mindepth", "1", "-delete"};
        return true;
    }
    err = "unknown cache";
    return false;
}

std::string humanSize(std::uint64_t bytes) {
    const char* units[] = {"bytes", "KB", "MB", "GB", "TB"};
    double v = static_cast<double>(bytes);
    int u = 0;
    while (v >= 1024 && u < 4) {
        v /= 1024;
        ++u;
    }
    char buf[32];
    if (u == 0) std::snprintf(buf, sizeof buf, "%llu bytes", static_cast<unsigned long long>(bytes));
    else std::snprintf(buf, sizeof buf, "%.1f %s", v, units[u]);
    return buf;
}

} // namespace silk
