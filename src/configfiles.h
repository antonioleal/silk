// Silk - the package managers' configuration files in /etc that Silk can
// edit: a fixed list (the helper writes nothing else), sanity checks for
// their contents, and the hex encoding used to send them to the helper.
#pragma once

#include "common.h"

#include <string>
#include <vector>

namespace silk {

// One configuration file Silk lets the user edit.
struct ToolConfigFile {
    ToolId tool;
    std::string path;          // e.g. /etc/slackpkg/mirrors
    std::string description;   // what it is for
};

// The editable files of the installed tools that exist on this system.
std::vector<ToolConfigFile> toolConfigFiles();

// True for the exact paths in the list (installed or not). The helper writes
// only these.
bool isEditableConfig(const std::string& path);

// Problems found in new contents for the file, in plain language (empty when
// it looks fine): no mirror or more than one in slackpkg's mirrors, no SOURCE
// in slapt-getrc/slapt-srcrc, shell syntax errors in files read by bash
// (checked with "bash -n" on a temporary copy).
std::vector<std::string> checkConfig(const std::string& path, const std::string& content);

// The mirrors enabled (uncommented) in slackpkg's mirrors file.
std::vector<std::string> enabledMirrors(const std::string& content);

// File contents travel through the helper protocol as hexadecimal text, so
// that TABs and line breaks in them cannot break the one-line messages.
// toHex: "ab" -> "6162". fromHex: the reverse; false when hex is not valid.
std::string toHex(const std::string& data);
bool fromHex(const std::string& hex, std::string& data);

constexpr std::size_t kMaxConfigSize = 256 * 1024;   // larger files are not edited

} // namespace silk
