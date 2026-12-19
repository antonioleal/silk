// Silk - details of an installed package, read from the pkgtools database
// (what /usr/bin/0pkginfo shows, parsed). Plain C++; readable without root.
#pragma once

#include <ctime>
#include <string>
#include <vector>

namespace silk {

// An earlier version of a package, from /var/lib/pkgtools/removed_packages.
struct PkgHistoryEntry {
    std::string id;           // name-version-arch-build of the earlier version
    std::string version;      // version-arch-build
    time_t installed = 0;     // when that version was installed (file time kept by pkgtools)
    std::string replaced;     // "2026-11-24 21:45:14" when upgraded; empty when removed
};

// Everything Silk shows about an installed package (the package information
// dialog and the terminal "info" command).
struct PkgInfo {
    std::string id;                      // name-version-arch-build
    std::string name, version, arch, build;
    std::string compressedSize, uncompressedSize;   // as recorded, e.g. "1.9M"
    std::string location;                // where it was installed from
    std::string summary;                 // first description line, e.g. "Classic BSD text games collection"
    std::string description;             // the rest: paragraphs separated by blank lines,
                                         // list items on their own lines
    bool preformatted = false;           // column layout or ASCII art (aalib, alsa-utils):
                                         // description is verbatim, show it in a monospace font
    std::vector<std::string> files;      // file list, without "./" and install/
    std::string installScript;           // doinst.sh, if any
    time_t installed = 0;
    std::vector<PkgHistoryEntry> history;   // earlier versions, oldest first
};

// Reads the text of a package record, /var/lib/pkgtools/packages/<id>:
// the header fields, the description and the file list. Leaves the times,
// the install script and the history empty (readPackageInfo fills them).
PkgInfo parsePackageRecord(const std::vector<std::string>& lines);

// The name of a record of an earlier version:
// "eisl-5.57-x86_64-1_SBo-upgraded-2025-11-22,09:54:14" -> id and
// replaced "2025-11-22 09:54:14". A name without "-upgraded-" is a removed
// package: id is the whole name and replaced is empty. Returns false only
// when the id would be empty.
bool parseRemovedName(const std::string& file, std::string& id, std::string& replaced);

// The short description of an installed package (full id), as the package
// information shows it: "Classic BSD text games collection". Reads the record
// only up to the file list. When the first line is only the name, the first
// line with real text. Empty when there is none.
std::string readPackageSummary(const std::string& id, const std::string& root = "/var/lib/pkgtools");

// Everything about an installed package (full id). Returns false when the
// package record does not exist.
bool readPackageInfo(const std::string& id, PkgInfo& info, const std::string& root = "/var/lib/pkgtools");

} // namespace silk
