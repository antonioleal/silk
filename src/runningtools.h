// Silk - other package tools at work. Before Silk starts a batch, it looks
// for package tools already running outside Silk (slackpkg, sbopkg,
// slapt-get, slapt-src, installpkg, upgradepkg, removepkg, pkgtool) and for
// slackpkg lock files left behind: two tools changing packages at once can
// leave the package database inconsistent. Reads /proc and /var/lock only,
// so it works without root. Also the lock that allows one Silk window per
// user.
#pragma once

#include <ctime>
#include <string>
#include <vector>

#include <sys/types.h>

namespace silk {

// A package tool running outside Silk.
struct RunningTool {
    pid_t pid = 0;
    std::string tool;      // "slackpkg", "installpkg", ...
    std::string command;   // the tool and its arguments, e.g. "slackpkg upgrade-all"
    time_t started = 0;    // 0 when unknown
};

// What else is at work on the packages.
struct OtherTools {
    std::vector<RunningTool> running;
    std::vector<std::string> staleLocks;   // slackpkg lock files whose slackpkg is gone
    bool empty() const { return running.empty() && staleLocks.empty(); }
};

// The package tool a command line (argv, as in /proc/PID/cmdline) runs, when
// it can change packages or holds the tool's lock: "slackpkg" for
// "/bin/bash /usr/sbin/slackpkg upgrade-all". Empty for anything else,
// including read-only uses (slackpkg search, file-search and help, which
// take no lock; slapt-get and slapt-src without an option that changes
// something). sbopkg always counts: every run of it takes its lock.
// command is set to the tool and its arguments.
std::string packageToolOf(const std::vector<std::string>& argv, std::string* command = nullptr);

// Looks for package tools running outside the process self (its children
// and their descendants are its own) and for stale slackpkg locks in
// lockDir.
OtherTools findOtherTools(pid_t self, const std::string& procDir = "/proc",
                          const std::string& lockDir = "/var/lock");

// One line for a running tool: "slackpkg upgrade-all (pid 1234, running
// since 14:02)".
std::string describe(const RunningTool& t);

// Only one Silk window per user: takes an exclusive lock on the file at path
// (created if needed) and keeps it until the process ends; children do not
// inherit it. Returns false when another process holds it, with its pid in
// *other (0 when unknown); also true when the file cannot be opened at all,
// so that Silk still starts.
bool lockSingleInstance(const std::string& path, pid_t* other = nullptr);

} // namespace silk
