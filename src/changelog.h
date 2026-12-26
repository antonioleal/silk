// Silk - the changelogs of pending updates: what changed in a package since
// the installed version, and whether a change is a security fix. Read from
// the ChangeLog.txt files the tools download when they refresh (slackpkg,
// slackpkg+, slapt-get, sbopkg); slapt-src keeps none. Plain C++, readable
// without root.
#pragma once

#include "common.h"
#include "parsers.h"

#include <map>
#include <string>
#include <vector>

namespace silk {

// One package's part of a ChangeLog entry.
struct ChangeItem {
    std::string name;       // package name
    std::string id;         // "name-version-arch-build" (Slackware style); empty for SBo ("category/name:")
    std::string text;       // its line, and the indented text after its group
    bool security = false;  // the text has "(* Security fix *)"
};

// One dated entry of a ChangeLog (entries are separated by "+----" lines).
struct ChangeEntry {
    std::string date;
    std::vector<ChangeItem> items;
};

using ChangeLog = std::vector<ChangeEntry>;   // newest first, as in the file

// Splits a ChangeLog into entries and package items. Slackware style:
// "path/name-version-arch-build.txz:  Upgraded." with indented text after;
// the text after a group of such lines applies to every package in it (the
// kernel packages share one). SBo style: "category/name: Updated for ...".
ChangeLog parseChangeLog(const Lines& lines);

// A change shown for a package: its entry's date and its text.
struct PackageChange {
    std::string date;
    std::string text;
    bool security = false;
};

// The changes of name newer than installed ("version-arch-build"; empty when
// not installed), newest first: from the top of the log, stopping at the
// first item that is not newer (a Slackware id that does not supersede the
// installed version, an SBo "version X" not newer than it). At most max.
std::vector<PackageChange> changesFor(const ChangeLog& log, const std::string& name, const std::string& installed,
                                      size_t max = 20);

// The ChangeLog files a tool downloads (only those that exist):
// slackpkg: /var/lib/slackpkg/ChangeLog.txt and slackpkg+'s ChangeLogs/*.txt;
// slapt-get: WORKINGDIR/.<source URL with / as #>ChangeLog.txt for each SOURCE
// in slapt-getrc; sbopkg: ChangeLog.txt in its repository; slapt-src: none.
// For Pkgtools (a package not seen through a tool), chosen by its build tag:
// SBo's for "_SBo" builds, otherwise slackpkg's and slapt-get's.
std::vector<std::string> changelogFiles(ToolId tool, const std::string& build = "");

// The ChangeLogs read so far, by path, and each tool's files: each is read
// once.
class ChangeLogCache {
public:
    const ChangeLog& get(const std::string& path);
    const std::vector<std::string>& files(ToolId tool);

private:
    std::map<std::string, ChangeLog> m_logs;
    std::map<ToolId, std::vector<std::string>> m_files;
};

// The pending changes of a package, from the first of files that has an item
// for name-available (the version the tool offers), or else the first that
// has any item for name. available may be empty.
std::vector<PackageChange> pendingChanges(const std::vector<std::string>& files, const std::string& name,
                                          const std::string& available, const std::string& installed,
                                          ChangeLogCache& cache);

// True when the pending changes of an update row include a security fix
// (never for slapt-src: it keeps no ChangeLog). The installed version comes
// from inst.
bool hasSecurityFix(const PkgRow& row, const InstalledMap& inst, ChangeLogCache& cache);

} // namespace silk
