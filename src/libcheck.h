// Silk - missing shared libraries. Finds installed programs and libraries
// that need a shared library nothing on the system provides (for example
// after a library was upgraded to a new version, as gumbo-parser 0.14 did to
// newsraft), and says what would fix each one: which Slackware package
// contains the library (from slackpkg's file lists), or which package must
// be rebuilt. Only shared libraries are seen: programs called by scripts,
// Perl or Python modules and data files are not.
#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace silk {

// What an ELF file (program or library) asks of the dynamic loader.
struct ElfDeps {
    std::vector<std::string> needed;   // DT_NEEDED: library names, e.g. "libpng16.so.16"
    std::vector<std::string> paths;    // DT_RPATH and DT_RUNPATH directories, as written ($ORIGIN not expanded)
};

// Reads the dynamic section of an ELF file (32 or 64 bit, little endian).
// Returns false when path is not such a file; true otherwise, with out
// filled (empty for a static program).
bool readElfDeps(const std::string& path, ElfDeps& out);

// What would fix one missing library.
enum class LibFix {
    Install,    // a Slackware package that is not installed provides it: install fixName
    Upgrade,    // fixName is installed, but only another version of it provides it: upgrade or reinstall it
    Rebuild,    // another version of the library is installed (by fixName): rebuild the package that needs it
    Unknown,    // nothing known provides it; it may come from a SlackBuild
};

// One file that needs a library nothing provides.
struct MissingLib {
    std::string package;    // full id of the installed package the file belongs to
    std::string file;       // the file, e.g. "/usr/bin/newsraft"
    std::string library;    // e.g. "libgumbo.so.3"
    bool plugin = false;    // not a program nor a library in a library directory: a plugin or
                            // module, which only fails when it is used
    LibFix fix = LibFix::Unknown;
    std::string fixName;    // the package to install, upgrade, or that now has the library
    std::string detail;     // e.g. "gumbo-parser has libgumbo.so.4 now"
};

// The result of a check.
struct LibCheckResult {
    std::vector<MissingLib> missing;   // ordered by package, then file
    std::size_t filesChecked = 0;      // ELF files read
    bool haveFileLists = false;        // slackpkg's file lists were found (else Install/Upgrade cannot be known)
};

// Where the check looks. The defaults are the real system; the tests point
// them at a small fake one.
struct LibCheckPaths {
    std::string root;                                         // prefix for the files of the package records
    std::string packages = "/var/lib/pkgtools/packages";      // installed package records
    std::string fileLists = "/var/lib/slackpkg";              // <repo>-filelist.gz from slackpkg
    std::vector<std::string> libDirs;                         // empty: from /etc/ld.so.conf plus the defaults
};

// One installed file that uses a library of another installed package.
struct LibUser {
    std::string package;    // full id of the package the file belongs to
    std::string file;       // e.g. "/usr/bin/gimp"
    std::string library;    // e.g. "libpng16.so.16"
    std::string provider;   // full id of the package whose file provides the library
    bool plugin = false;    // as in MissingLib
};

// The result of one scan of the installed programs and libraries: the
// missing libraries, and which installed package provides each library
// that is found, so that "what uses this package" and "what would removing
// it break" can be answered without scanning again. Use the functions
// below rather than the members.
struct LibIndex {
    LibCheckResult check;
    std::vector<std::string> packages;   // installed package ids
    struct File {
        std::string path;                // without the root
        std::size_t package;             // index into packages
        bool plugin;
    };
    std::vector<File> files;             // the ELF files read
    struct Use {
        std::uint32_t file;              // index into files
        std::uint32_t provider;          // index into packages (never the file's own package)
        std::string library;
    };
    std::vector<Use> uses;
    // library name -> every package with a copy in a library directory (a
    // library survives a removal when another package still has it there)
    std::map<std::string, std::set<std::size_t>> libDirProviders;
};

// Scans the system: reads every program and library listed in the
// installed package records and looks for each library it needs in its
// RPATH/RUNPATH, the library directories, its own directory and its own
// package. Takes a few seconds; call it outside the GUI thread.
LibIndex buildLibIndex(const LibCheckPaths& paths = LibCheckPaths());

// Only the missing libraries (buildLibIndex(paths).check).
LibCheckResult checkLibraries(const LibCheckPaths& paths = LibCheckPaths());

// The files of other installed packages that use the libraries of package
// providerId (a full id), ordered by package and file.
std::vector<LibUser> libraryUsers(const LibIndex& index, const std::string& providerId);

// The libraries that the files of package userId (a full id) use from
// other installed packages, ordered by provider, library and file.
std::vector<LibUser> librariesUsed(const LibIndex& index, const std::string& userId);

// What removing the packages ids (full ids) would break: the files of the
// packages that stay installed that use a library of a removed package, and
// for which no remaining package has a copy in a library directory.
std::vector<LibUser> brokenByRemoval(const LibIndex& index, const std::vector<std::string>& ids);

// One line of advice for a missing library, e.g. "install aaa_glibc-solibs".
std::string fixText(const MissingLib& m);

} // namespace silk
