// Silk - the package managers' caches (see caches.h): where they are, how
// big, and the checked commands the root helper uses to clean them.
#include "caches.h"

#include "i18n.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sys/stat.h>
#include <sys/statvfs.h>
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
        {CacheKind::SlaptGetPackages, ToolId::SlaptGet, N_("Downloaded packages"), 1},
        {CacheKind::SlaptSrcBuild, ToolId::SlaptSrc, N_("Build directories"), 2},
        {CacheKind::SbopkgSources, ToolId::Sbopkg, N_("Downloaded sources"), 0},
        {CacheKind::SbopkgBuild, ToolId::Sbopkg, N_("Build directories"), 0},
        {CacheKind::SbopkgPackages, ToolId::Sbopkg, N_("Built packages (*_SBo)"), 3},
        {CacheKind::SlackpkgPackages, ToolId::Slackpkg, N_("Downloaded packages"), 0},
    };
    std::vector<CacheInfo> out;
    for (const auto& d : defs) {
        if (!toolAvailable(d.tool)) continue;
        CacheInfo c{d.kind, d.tool, tr(d.what), dirOf(d.kind)};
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
    if (u == 0) return fmt(trn("%llu byte", "%llu bytes", static_cast<unsigned long>(bytes)), static_cast<unsigned long long>(bytes));
    else std::snprintf(buf, sizeof buf, "%.1f %s", v, units[u]);
    return buf;
}

// ---------------------------------------------------------------- free space

std::vector<BatchDir> batchDirs(const std::vector<ToolId>& tools) {
    std::vector<BatchDir> out;
    auto add = [&](const std::string& dir, const std::string& what, bool build) {
        if (dir.empty() || dir[0] != '/') return;
        for (auto& d : out)
            if (d.dir == dir) {   // one entry per directory: what it is for, joined
                if (d.what.find(what) == std::string::npos) d.what += ", " + what;
                d.build |= build;
                return;
            }
        out.push_back({dir, what, build});
    };
    for (ToolId t : tools) switch (t) {
        // TRANSLATORS: what a directory is used for, e.g. "slackpkg downloads"
        case ToolId::Slackpkg: add(dirOf(CacheKind::SlackpkgPackages), fmt(tr("%s downloads"), "slackpkg"), false); break;
        case ToolId::SlaptGet: add(dirOf(CacheKind::SlaptGetPackages), fmt(tr("%s downloads"), "slapt-get"), false); break;
        case ToolId::SlaptSrc:
            add(dirOf(CacheKind::SlaptSrcBuild), fmt(tr("%s builds"), "slapt-src"), true);
            add("/tmp", tr("built packages"), false);   // the SlackBuilds' OUTPUT
            break;
        case ToolId::Sbopkg:
            add(dirOf(CacheKind::SbopkgBuild), fmt(tr("%s builds"), "sbopkg"), true);
            add(dirOf(CacheKind::SbopkgSources), fmt(tr("%s sources"), "sbopkg"), false);
            add(dirOf(CacheKind::SbopkgPackages), tr("built packages"), false);
            break;
        case ToolId::Pkgtools: break;
        }
    if (!out.empty()) add("/", tr("installed packages"), false);
    return out;
}

bool freeSpace(const std::string& path, std::uint64_t& device, std::uint64_t& freeBytes) {
    std::string p = path;
    struct stat st;
    while (stat(p.c_str(), &st) != 0) {   // not made yet: its parent's file system
        if (p == "/" || p.empty()) return false;
        size_t slash = p.rfind('/');
        p = slash == 0 ? "/" : p.substr(0, slash);
    }
    struct statvfs vfs;
    if (statvfs(p.c_str(), &vfs) != 0) return false;
    device = static_cast<std::uint64_t>(st.st_dev);
    freeBytes = static_cast<std::uint64_t>(vfs.f_bfree) * vfs.f_frsize;   // root may use the reserved blocks
    return true;
}

std::vector<LowSpace> lowSpace(const std::vector<BatchDir>& dirs, FreeSpaceFn fn) {
    struct Fs {
        std::uint64_t device;
        LowSpace l;
    };
    std::vector<Fs> fss;
    for (const auto& d : dirs) {
        std::uint64_t dev = 0, free = 0;
        if (!fn(d.dir, dev, free)) continue;
        const std::uint64_t advised = d.build ? kBuildSpace : kOtherSpace;
        Fs* f = nullptr;
        for (auto& x : fss)
            if (x.device == dev) f = &x;
        if (!f) {
            fss.push_back({dev, {}});
            f = &fss.back();
            f->l.freeBytes = free;
        }
        f->l.dirs.push_back(d.dir);
        f->l.whats.push_back(d.what);
        f->l.advised = std::max(f->l.advised, advised);
    }
    std::vector<LowSpace> out;
    for (auto& f : fss)
        if (f.l.freeBytes < f.l.advised) out.push_back(f.l);
    return out;
}

std::string describe(const LowSpace& l) {
    std::string dirs, whats;
    for (size_t i = 0; i < l.dirs.size(); ++i) {
        dirs += (i ? ", " : "") + l.dirs[i];
        whats += (i ? ", " : "") + l.whats[i];
    }
    // TRANSLATORS: directories, what they are for, the free space and the space advised
    return fmt(tr("%s (%s): %s free, %s advised"), dirs, whats, humanSize(l.freeBytes), humanSize(l.advised));
}

} // namespace silk
