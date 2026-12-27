// Silk - the state of the package managers' mirrors: which mirror or source
// each tool uses, when its data was last refreshed, and how new its
// ChangeLog is. Warns when the data has not been refreshed for a while, when
// a Slackware mirror is behind another source of the same release, and when
// a refresh could not reach a mirror. Everything is read from the files the
// tools keep; Silk itself contacts no server. Plain C++, readable without
// root.
#pragma once

#include "common.h"

#include <ctime>
#include <map>
#include <string>
#include <vector>

namespace silk {

// One mirror or source of a tool and what its last refresh brought.
struct MirrorInfo {
    ToolId tool = ToolId::Pkgtools;
    std::string source;      // its URL; for sbopkg "SBo 15.0" (the repository)
    std::string release;     // "slackware64-15.0" when it is a Slackware tree, else empty
    time_t refreshed = 0;    // when its data was last downloaded; 0 when not known
    time_t changeLog = 0;    // the date of its newest ChangeLog entry; 0 when it has none
};

// Where the tools keep their settings and data (the real ones by default;
// tests point them elsewhere).
struct MirrorPaths {
    std::string slackpkgMirrors = "/etc/slackpkg/mirrors";
    std::string slackpkgData = "/var/lib/slackpkg";
    std::string slaptGetRc = "/etc/slapt-get/slapt-getrc";
    std::string slaptSrcRc = "/etc/slapt-get/slapt-srcrc";
    std::string sbopkgConf = "/etc/sbopkg/sbopkg.conf";
    std::string record;      // Silk's record of refreshes; empty: refreshRecordPath()
};

// The date of a ChangeLog entry line ("Fri Dec 25 23:50:39 UTC 2026"), as
// UTC; 0 when the line is no such date.
time_t changeLogDate(const std::string& line);

// The Slackware release a URL points at, from its last directory
// ("slackware64-15.0", "slackware-current", "slackwarearm-15.0"...); empty
// for anything else (slackpkg+ repositories, Salix, SlackBuilds.org...).
std::string slackwareRelease(const std::string& url);

// The mirrors of a tool with their dates: slackpkg's enabled mirror (the
// first uncommented line of its mirrors file), each SOURCE of slapt-getrc
// and slapt-srcrc, and sbopkg's repository. refreshed is the newer of what
// the data files say and Silk's own record (sbopkg keeps the server's file
// times, so for it only the record tells).
std::vector<MirrorInfo> readMirrors(ToolId tool, const MirrorPaths& paths = MirrorPaths());

// Silk's record of successful refreshes: $XDG_STATE_HOME/silk/refreshed, one
// "tool seconds" line per tool.
std::string refreshRecordPath();
void recordRefresh(ToolId tool, time_t when, const std::string& path = "");
std::map<ToolId, time_t> recordedRefreshes(const std::string& path = "");

// Warnings about mirrors, one sentence each: data not refreshed for
// staleDays days or more, and a Slackware mirror whose newest ChangeLog entry
// is older than another source of the same release has.
std::vector<std::string> mirrorWarnings(const std::vector<MirrorInfo>& mirrors, time_t now, int staleDays = 7);

// What went wrong in a refresh, from its output and exit code, one sentence
// each: a mirror that could not be reached, a mirror older than the one used
// before (slackpkg), or a refresh that failed for no reason it printed.
std::vector<std::string> refreshProblems(ToolId tool, const std::vector<std::string>& output, int code);

// "just now", "5 minutes ago", "3 hours ago", "2 days ago".
std::string timeAgo(time_t then, time_t now);

} // namespace silk
