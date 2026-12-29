// Silk - finding missing shared libraries (see libcheck.h).
#include "libcheck.h"
#include "i18n.h"
#include "common.h"
#include "parsers.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <dirent.h>
#include <elf.h>
#include <fcntl.h>
#include <fstream>
#include <glob.h>
#include <map>
#include <set>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

namespace silk {

namespace {

// ---------------------------------------------------------------- ELF

// Reads exactly n bytes at offset off. Returns false when the file is shorter.
bool readAt(int fd, std::uint64_t off, void* buf, std::size_t n) {
    char* p = static_cast<char*>(buf);
    while (n > 0) {
        ssize_t r = pread(fd, p, n, static_cast<off_t>(off));
        if (r <= 0) return false;
        p += r;
        off += static_cast<std::uint64_t>(r);
        n -= static_cast<std::size_t>(r);
    }
    return true;
}

// The dynamic section of an open ELF file of one class: Ehdr/Shdr/Dyn are
// the 32 or 64 bit types from <elf.h>. Finds the SHT_DYNAMIC section and the
// string table it points to, and collects DT_NEEDED, DT_RPATH and
// DT_RUNPATH. Returns false when the headers do not make sense.
template <typename Ehdr, typename Shdr, typename Dyn>
bool readDynamic(int fd, std::uint64_t fileSize, ElfDeps& out) {
    Ehdr eh;
    if (!readAt(fd, 0, &eh, sizeof eh)) return false;
    if (eh.e_shoff == 0 || eh.e_shnum == 0) return true;   // no section headers: nothing to say
    if (eh.e_shentsize != sizeof(Shdr) || eh.e_shoff + std::uint64_t(eh.e_shnum) * sizeof(Shdr) > fileSize)
        return false;
    std::vector<Shdr> sh(eh.e_shnum);
    if (!readAt(fd, eh.e_shoff, sh.data(), sh.size() * sizeof(Shdr))) return false;
    for (const Shdr& s : sh) {
        if (s.sh_type != SHT_DYNAMIC) continue;
        if (s.sh_link >= sh.size() || s.sh_offset + s.sh_size > fileSize) return false;
        const Shdr& strs = sh[s.sh_link];
        if (strs.sh_offset + strs.sh_size > fileSize || strs.sh_size > (16u << 20)) return false;
        std::string str(strs.sh_size, '\0');
        if (!readAt(fd, strs.sh_offset, &str[0], str.size())) return false;
        std::vector<Dyn> dyn(s.sh_size / sizeof(Dyn));
        if (!readAt(fd, s.sh_offset, dyn.data(), dyn.size() * sizeof(Dyn))) return false;
        auto text = [&str](std::uint64_t off) {
            return off < str.size() ? std::string(str.c_str() + off) : std::string();
        };
        for (const Dyn& d : dyn) {
            if (d.d_tag == DT_NULL) break;
            if (d.d_tag == DT_NEEDED) {
                std::string n = text(d.d_un.d_val);
                if (!n.empty()) out.needed.push_back(n);
            } else if (d.d_tag == DT_RPATH || d.d_tag == DT_RUNPATH) {
                std::string list = text(d.d_un.d_val);
                size_t start = 0;
                while (start <= list.size()) {
                    size_t colon = list.find(':', start);
                    std::string dir = list.substr(start, colon == std::string::npos ? std::string::npos : colon - start);
                    if (!dir.empty()) out.paths.push_back(dir);
                    if (colon == std::string::npos) break;
                    start = colon + 1;
                }
            }
        }
        return true;
    }
    return true;   // static program
}

// ---------------------------------------------------------------- helpers

std::string dirName(const std::string& p) {
    size_t s = p.rfind('/');
    return s == std::string::npos ? "." : (s == 0 ? "/" : p.substr(0, s));
}

std::string baseName(const std::string& p) {
    size_t s = p.rfind('/');
    return s == std::string::npos ? p : p.substr(s + 1);
}

bool exists(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0;
}

// "libgumbo.so.3" -> "libgumbo.so": the library name without its version.
std::string soStem(const std::string& lib) {
    size_t p = lib.find(".so");
    return p == std::string::npos ? lib : lib.substr(0, p + 3);
}

// True when the file name b is library lib itself or one of its versioned
// files: "libpng16.so.16" is satisfied by "libpng16.so.16.37.0".
bool isFileOf(const std::string& b, const std::string& lib) {
    return b == lib || (b.size() > lib.size() && b.compare(0, lib.size(), lib) == 0 && b[lib.size()] == '.');
}

// glibc names its files "libc-2.33.so" (the "libc.so.6" link is made when
// the package is installed): such a name -> "libc.so"; empty otherwise.
std::string glibcStyleStem(const std::string& b) {
    if (b.size() < 4 || b.compare(b.size() - 3, 3, ".so") != 0) return "";
    size_t dash = b.rfind('-');
    if (dash == std::string::npos || dash == 0) return "";
    for (size_t i = dash + 1; i < b.size() - 3; ++i)
        if (!(std::isdigit(static_cast<unsigned char>(b[i])) || b[i] == '.')) return "";
    return b.substr(0, dash) + ".so";
}

// The library directories of the system: /etc/ld.so.conf (with its
// "include" lines) and the loader's defaults.
std::vector<std::string> systemLibDirs() {
    std::vector<std::string> dirs;
    std::set<std::string> seen;
    std::function<void(const std::string&, int)> readConf = [&](const std::string& path, int depth) {
        if (depth > 4) return;
        std::ifstream f(path);
        std::string l;
        while (std::getline(f, l)) {
            l = trim(l.substr(0, l.find('#')));
            if (l.empty()) continue;
            if (l.rfind("include", 0) == 0) {
                std::string pat = trim(l.substr(7));
                if (!pat.empty() && pat[0] != '/') pat = dirName(path) + "/" + pat;
                glob_t g;
                if (glob(pat.c_str(), 0, nullptr, &g) == 0)
                    for (size_t i = 0; i < g.gl_pathc; ++i) readConf(g.gl_pathv[i], depth + 1);
                globfree(&g);
            } else if (l[0] == '/' && seen.insert(l).second) {
                dirs.push_back(l);
            }
        }
    };
    readConf("/etc/ld.so.conf", 0);
    for (const char* d : {"/lib64", "/usr/lib64", "/lib", "/usr/lib"})
        if (seen.insert(d).second) dirs.push_back(d);
    return dirs;
}

// One file listed in an installed package record.
struct InstalledFile {
    std::string path;      // full path (root + "/" + listed name)
    std::size_t package;   // index into the package list
};

// Reads slackpkg's <repo>-filelist.gz files. Each line is a package file
// ("./a/aaa_base-15.0-x86_64-3.txz") followed by its files. Collects, for the
// wanted libraries, the packages that contain them: providers[lib] = full ids
// of the package files, patches/ ones first. Returns false when there are no
// file lists at all.
bool readProviders(const std::string& dir, const std::set<std::string>& wanted,
                   std::map<std::string, std::vector<std::string>>& providers) {
    std::set<std::string> wantedStems;
    for (const auto& w : wanted) wantedStems.insert(soStem(w));
    glob_t g;
    if (glob((dir + "/*-filelist.gz").c_str(), 0, nullptr, &g) != 0) return false;
    std::vector<std::string> files(g.gl_pathv, g.gl_pathv + g.gl_pathc);
    globfree(&g);
    // patches/ first: its builds replace the original ones
    std::stable_partition(files.begin(), files.end(),
                          [](const std::string& f) { return baseName(f).rfind("patches", 0) == 0; });
    for (const auto& path : files) {
        gzFile gz = gzopen(path.c_str(), "rb");
        if (!gz) continue;
        char buf[65536];
        std::string token, pkg;
        bool first = true;   // the next token is the package file
        auto endToken = [&] {
            if (token.empty()) return;
            if (first) {
                pkg = stripPkgExt(baseName(token));
                first = false;
            } else {
                std::string b = baseName(token);
                if (b.find(".so") != std::string::npos) {
                    // the library itself, or a versioned file of it
                    std::string cut = b;
                    for (;;) {
                        if (wanted.count(cut)) {
                            auto& v = providers[cut];
                            if (std::find(v.begin(), v.end(), pkg) == v.end()) v.push_back(pkg);
                        }
                        size_t dot = cut.rfind('.');
                        if (dot == std::string::npos || dot < soStem(cut).size()) break;
                        cut.erase(dot);
                    }
                    std::string stem = glibcStyleStem(b);
                    if (!stem.empty() && wantedStems.count(stem))
                        for (const auto& w : wanted)
                            if (soStem(w) == stem) {
                                auto& v = providers[w];
                                if (std::find(v.begin(), v.end(), pkg) == v.end()) v.push_back(pkg);
                            }
                }
            }
            token.clear();
        };
        int n;
        while ((n = gzread(gz, buf, sizeof buf)) > 0) {
            for (int i = 0; i < n; ++i) {
                char c = buf[i];
                if (c == '\n') {
                    endToken();
                    first = true;
                } else if (c == ' ' || c == '\t' || c == '\r') {
                    endToken();
                } else {
                    token += c;
                }
            }
        }
        endToken();
        gzclose(gz);
    }
    return true;
}

// Directories whose files are never programs or libraries (or are not run
// from there), skipped to keep the check fast.
bool skipped(const std::string& listed) {
    static const char* prefixes[] = {"install/", "usr/share/", "usr/include/", "usr/doc/", "usr/man/",
                                     "usr/info/", "usr/src/",   "etc/",         "var/",     "dev/",
                                     "boot/",    "lib/modules/", "lib/firmware/"};
    for (const char* p : prefixes)
        if (listed.rfind(p, 0) == 0) return true;
    return listed.empty() || listed.back() == '/' || listed == "./";
}

} // namespace

bool readElfDeps(const std::string& path, ElfDeps& out) {
    out = ElfDeps();
    int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return false;
    struct stat st;
    unsigned char ident[EI_NIDENT];
    bool ok = fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && readAt(fd, 0, ident, sizeof ident) &&
              std::memcmp(ident, ELFMAG, SELFMAG) == 0 && ident[EI_DATA] == ELFDATA2LSB;
    if (ok) {
        auto size = static_cast<std::uint64_t>(st.st_size);
        if (ident[EI_CLASS] == ELFCLASS64) ok = readDynamic<Elf64_Ehdr, Elf64_Shdr, Elf64_Dyn>(fd, size, out);
        else if (ident[EI_CLASS] == ELFCLASS32) ok = readDynamic<Elf32_Ehdr, Elf32_Shdr, Elf32_Dyn>(fd, size, out);
        else ok = false;
    }
    close(fd);
    return ok;
}

LibIndex buildLibIndex(const LibCheckPaths& paths) {
    LibIndex index;
    LibCheckResult& result = index.check;
    std::vector<std::string> libDirs = paths.libDirs.empty() ? systemLibDirs() : paths.libDirs;

    // The library directories' contents: name -> directories that have it.
    std::map<std::string, std::vector<std::string>> inLibDirs;
    for (const auto& d : libDirs) {
        DIR* dir = opendir(d.c_str());
        if (!dir) continue;
        while (dirent* e = readdir(dir)) inLibDirs[e->d_name].push_back(d);
        closedir(dir);
    }
    auto inLibDir = [&](const std::string& lib) {
        auto it = inLibDirs.find(lib);
        if (it == inLibDirs.end()) return false;
        for (const auto& d : it->second)
            if (exists(d + "/" + lib)) return true;   // not a dangling link
        return false;
    };

    // Every installed package and its files.
    std::vector<std::string>& packages = index.packages;
    std::vector<InstalledFile> files;
    // full path of a library file -> the packages that list it (openssl and
    // openssl-solibs both have libcrypto.so.1.1)
    std::map<std::string, std::vector<std::size_t>> soFileOwner;
    std::map<std::string, std::vector<std::size_t>> soOwners;   // library file name -> packages
    std::map<std::size_t, std::vector<std::string>> soByPackage;   // package -> its library file names
    if (DIR* dir = opendir(paths.packages.c_str())) {
        while (dirent* e = readdir(dir)) {
            if (e->d_name[0] == '.') continue;
            packages.push_back(e->d_name);
        }
        closedir(dir);
    }
    std::sort(packages.begin(), packages.end());
    for (std::size_t i = 0; i < packages.size(); ++i) {
        std::ifstream f(paths.packages + "/" + packages[i]);
        std::string l;
        bool inList = false;
        while (std::getline(f, l)) {
            if (!inList) {
                inList = l.rfind("FILE LIST:", 0) == 0;
                continue;
            }
            std::string b = baseName(l);
            if (b.find(".so") != std::string::npos) {
                soOwners[b].push_back(i);
                soByPackage[i].push_back(b);
                soFileOwner[paths.root + "/" + l].push_back(i);
            }
            if (!skipped(l)) files.push_back({paths.root + "/" + l, i});
        }
    }

    static const char* programDirs[] = {"/bin", "/sbin", "/usr/bin", "/usr/sbin", "/usr/local/bin",
                                        "/usr/local/sbin", "/usr/games"};
    // The packages owning the file at path, following links as the loader
    // does. glibc's packages list their libraries as
    // lib64/incoming/libc-2.33.so; the install script moves them up.
    std::map<std::string, std::vector<std::size_t>> ownerCache;
    auto ownersOf = [&](const std::string& path) -> const std::vector<std::size_t>& {
        auto c = ownerCache.find(path);
        if (c != ownerCache.end()) return c->second;
        std::vector<std::size_t>& owners = ownerCache[path];
        auto look = [&](const std::string& p) {
            auto it = soFileOwner.find(p);
            if (it == soFileOwner.end()) return false;
            owners = it->second;
            return true;
        };
        if (!look(path))
            if (char* real = realpath(path.c_str(), nullptr)) {
                std::string r = real;
                free(real);
                if (!look(r)) look(dirName(r) + "/incoming/" + baseName(r));
            }
        return owners;
    };
    // Records in libDirProviders the packages with a copy of lib in a
    // library directory.
    auto noteLibDirOwners = [&](const std::string& lib) {
        if (index.libDirProviders.count(lib)) return;
        std::set<std::size_t>& owners = index.libDirProviders[lib];
        auto it = inLibDirs.find(lib);
        if (it != inLibDirs.end())
            for (const auto& d : it->second)
                for (std::size_t o : ownersOf(d + "/" + lib)) owners.insert(o);
    };
    std::set<std::string> wanted;
    for (const auto& f : files) {
        struct stat st;
        if (lstat(f.path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
        if (!(st.st_mode & 0111) && f.path.find(".so") == std::string::npos) continue;
        ElfDeps deps;
        if (!readElfDeps(f.path, deps)) continue;
        ++result.filesChecked;
        std::string here = dirName(f.path);
        bool plugin = true;
        for (const char* p : programDirs)
            if (here == paths.root + p) plugin = false;
        for (const auto& d : libDirs)
            if (here == d) plugin = false;
        auto fileIndex = static_cast<std::uint32_t>(index.files.size());
        index.files.push_back({f.path.substr(paths.root.size()), f.package, plugin});
        for (const auto& lib : deps.needed) {
            if (lib.find('/') != std::string::npos) continue;   // a path, not a name
            // where the loader finds it: RPATH/RUNPATH, the library
            // directories, or (for plugins loaded by their program) next to it
            std::string found;
            for (std::string d : deps.paths) {
                for (const char* o : {"$ORIGIN", "${ORIGIN}"}) {
                    size_t p = d.find(o);
                    if (p != std::string::npos) d.replace(p, std::strlen(o), here);
                }
                if (d.rfind(here, 0) != 0 && d[0] == '/') d = paths.root + d;
                if (found.empty() && exists(d + "/" + lib)) found = d + "/" + lib;
            }
            if (found.empty() && inLibDir(lib)) {
                for (const auto& d : inLibDirs[lib])
                    if (found.empty() && exists(d + "/" + lib)) found = d + "/" + lib;
                noteLibDirOwners(lib);
            }
            if (found.empty() && exists(here + "/" + lib)) found = here + "/" + lib;
            if (!found.empty()) {
                const auto& owners = ownersOf(found);
                bool own = std::find(owners.begin(), owners.end(), f.package) != owners.end();
                if (!own)
                    for (std::size_t o : owners) index.uses.push_back({fileIndex, static_cast<std::uint32_t>(o), lib});
                continue;
            }
            // a private library of its own package, or one another package
            // keeps outside the library directories (programs started by a
            // script that sets LD_LIBRARY_PATH)
            bool own = false;
            for (const auto& b : soByPackage[f.package])
                if (isFileOf(b, lib)) own = true;
            if (own || soOwners.count(lib)) continue;

            MissingLib m;
            m.package = packages[f.package];
            m.file = f.path.substr(paths.root.size());
            m.library = lib;
            m.plugin = plugin;
            result.missing.push_back(m);
            wanted.insert(lib);
        }
    }

    // What would fix each one.
    std::map<std::string, std::vector<std::string>> providers;
    result.haveFileLists = !wanted.empty() && readProviders(paths.fileLists, wanted, providers);
    if (wanted.empty()) {
        glob_t g;
        result.haveFileLists = glob((paths.fileLists + "/*-filelist.gz").c_str(), 0, nullptr, &g) == 0;
        globfree(&g);
    }
    std::set<std::string> installedNames;
    for (const auto& p : packages) {
        PkgId id;
        if (splitPackage(p, id)) installedNames.insert(id.name);
    }
    const std::set<std::string> installedIds(packages.begin(), packages.end());
    for (auto& m : result.missing) {
        PkgId needer;
        splitPackage(m.package, needer);
        // The file lists name the library files, not their sonames: a
        // provider's libfoo.so.6.9.0 matches libfoo.so.6, but its soname may
        // be libfoo.so.6.9 (KDE's). A provider installed in exactly that
        // build evidently does not provide it: upgrading or reinstalling it
        // cannot help, so it is passed over.
        auto pv = providers.find(m.library);
        const std::string* provider = nullptr;
        if (pv != providers.end())
            for (const auto& cand : pv->second)
                if (!provider && !installedIds.count(cand)) provider = &cand;
        if (provider) {
            PkgId p;
            splitPackage(*provider, p);
            m.fixName = p.name;
            m.fix = installedNames.count(p.name) ? LibFix::Upgrade : LibFix::Install;
            m.detail = fmt(tr("%s has it"), *provider);
            continue;
        }
        // a newer version of the same library is in a library directory: the
        // package was built against the old one and must be rebuilt. (An
        // older one only means the package wants more than the system has.)
        std::string stem = soStem(m.library);
        std::string want = m.library.size() > stem.size() + 1 ? m.library.substr(stem.size() + 1) : "";
        std::string best;
        for (auto it = inLibDirs.lower_bound(stem + "."); it != inLibDirs.end(); ++it) {
            const std::string& name = it->first;
            if (name.compare(0, stem.size() + 1, stem + ".") != 0) break;
            if (!inLibDir(name)) continue;
            std::string have = name.substr(stem.size() + 1);
            if (compareVersions(have, want) > 0 && (best.empty() || compareVersions(have, best.substr(stem.size() + 1)) > 0))
                best = name;
        }
        if (!best.empty()) {
            m.fix = LibFix::Rebuild;
            auto ow = soOwners.find(best);
            if (ow != soOwners.end() && !ow->second.empty()) {
                PkgId o;
                splitPackage(packages[ow->second.front()], o);
                m.fixName = o.name;
                m.detail = fmt(tr("%s has %s now"), o.name, best);
            } else {
                m.detail = fmt(tr("%s is installed now"), best);
            }
        } else {
            for (auto it = inLibDirs.lower_bound(stem + "."); it != inLibDirs.end(); ++it) {
                if (it->first.compare(0, stem.size() + 1, stem + ".") != 0) break;
                if (inLibDir(it->first)) {
                    m.detail = fmt(tr("only %s is installed"), it->first);
                    break;
                }
            }
        }
    }
    std::stable_sort(result.missing.begin(), result.missing.end(), [](const MissingLib& a, const MissingLib& b) {
        return a.package != b.package ? a.package < b.package : a.file < b.file;
    });
    return index;
}

LibCheckResult checkLibraries(const LibCheckPaths& paths) { return buildLibIndex(paths).check; }

namespace {
// The LibUser for one recorded use.
LibUser userOf(const LibIndex& index, const LibIndex::Use& u) {
    const auto& f = index.files[u.file];
    return {index.packages[f.package], f.path, u.library, index.packages[u.provider], f.plugin};
}

// Orders users by package, then file, then library.
void sortUsers(std::vector<LibUser>& v) {
    std::sort(v.begin(), v.end(), [](const LibUser& a, const LibUser& b) {
        if (a.package != b.package) return a.package < b.package;
        return a.file != b.file ? a.file < b.file : a.library < b.library;
    });
}
} // namespace

std::vector<LibUser> libraryUsers(const LibIndex& index, const std::string& providerId) {
    std::vector<LibUser> out;
    for (const auto& u : index.uses)
        if (index.packages[u.provider] == providerId) out.push_back(userOf(index, u));
    sortUsers(out);
    return out;
}

std::vector<LibUser> librariesUsed(const LibIndex& index, const std::string& userId) {
    std::vector<LibUser> out;
    for (const auto& u : index.uses)
        if (index.packages[index.files[u.file].package] == userId) out.push_back(userOf(index, u));
    std::sort(out.begin(), out.end(), [](const LibUser& a, const LibUser& b) {
        if (a.provider != b.provider) return a.provider < b.provider;
        return a.library != b.library ? a.library < b.library : a.file < b.file;
    });
    return out;
}

std::vector<LibUser> brokenByRemoval(const LibIndex& index, const std::vector<std::string>& ids) {
    std::set<std::size_t> removed;
    for (std::size_t i = 0; i < index.packages.size(); ++i)
        if (std::find(ids.begin(), ids.end(), index.packages[i]) != ids.end()) removed.insert(i);
    // A use is recorded once per package that has the library file; it
    // survives when one of them stays, or when another package that stays
    // has a copy in a library directory.
    std::set<std::pair<std::uint32_t, std::string>> survives, hit;
    for (const auto& u : index.uses) {
        if (removed.count(index.files[u.file].package)) continue;
        auto key = std::make_pair(u.file, u.library);
        if (!removed.count(u.provider)) {
            survives.insert(key);
            continue;
        }
        hit.insert(key);
        auto alt = index.libDirProviders.find(u.library);
        if (alt != index.libDirProviders.end())
            for (std::size_t p : alt->second)
                if (!removed.count(p)) survives.insert(key);
    }
    std::vector<LibUser> out;
    std::set<std::pair<std::uint32_t, std::string>> done;
    for (const auto& u : index.uses) {
        auto key = std::make_pair(u.file, u.library);
        if (!hit.count(key) || survives.count(key) || !removed.count(u.provider) || !done.insert(key).second) continue;
        out.push_back(userOf(index, u));
    }
    sortUsers(out);
    return out;
}

std::string fixText(const MissingLib& m) {
    PkgId needer;
    splitPackage(m.package, needer);
    switch (m.fix) {
    // TRANSLATORS: what to do about a missing library: a package, then why
    case LibFix::Install: return fmt(tr("install %s (%s)"), m.fixName, m.detail);
    case LibFix::Upgrade: return fmt(tr("upgrade or reinstall %s (%s)"), m.fixName, m.detail);
    case LibFix::Rebuild: return fmt(tr("rebuild %s (%s)"), needer.name, m.detail);
    case LibFix::Unknown: break;
    }
    std::string text = tr("not in Slackware; it may come from a SlackBuild");
    return m.detail.empty() ? text : text + " (" + m.detail + ")";
}

} // namespace silk
