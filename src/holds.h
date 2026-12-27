// Silk - held packages: updates kept back by writing the package into the
// list its tool keeps of packages it must not upgrade. The tool itself then
// leaves it out, in Silk and in the terminal. Plain C++, no root: the GUI
// writes the new contents through the root helper (write-config).
//
// The lists and the line Silk writes for package "name":
//   slackpkg   /etc/slackpkg/blacklist       a line "name" (an extended regex
//              matched against whole package names, '+' and '.' escaped)
//   slapt-get  /etc/slapt-get/slapt-getrc    an item "^name$" in EXCLUDE=
//              (comma-separated extended regexes on package names)
//   sbopkg     /etc/sbopkg/blacklist         a line "^name-[^-]*-[^-]*-[^-]*$"
//              (sbopkg filters its installed package files with grep -v, so
//              a plain name would also hide every package containing it)
// slapt-src keeps no such list.
//
// Silk also keeps its own list, by package name and for every tool
// (slapt-src and installed packages included): ~/.config/silk-held, one name
// per line. Silk does not offer or upgrade these packages; the tools
// themselves do not know this list.
#pragma once

#include "common.h"

#include <string>
#include <vector>

namespace silk {

// The file holding tool's list, or "" when the tool has none (slapt-src,
// pkgtools).
std::string holdFile(ToolId tool);

// The contents with name held (its line or EXCLUDE item added), or unchanged
// when it is held already. name must be a valid package name.
std::string addHold(ToolId tool, const std::string& content, const std::string& name);

// The contents with name released: every entry holding exactly name is
// removed (Silk's form, and for slackpkg and sbopkg also a plain "name"
// line), the rest is kept as it was.
std::string removeHold(ToolId tool, const std::string& content, const std::string& name);

// The packages the contents hold one by one, in file order: Silk's entries,
// and for slackpkg and sbopkg plain lines that are a package name. Patterns
// (e.g. "kdenlive-21.12.*", "[0-9]+_SBo") are not listed: they are edited in
// File > Tool configuration.
std::vector<std::string> heldNames(ToolId tool, const std::string& content);

// ---- Silk's own list

// $XDG_CONFIG_HOME/silk-held (next to silk.conf).
std::string silkHeldPath();
// The names in the list's contents: one per line, "#" comments and blank
// lines skipped, invalid names left out; sorted, each once.
std::vector<std::string> parseSilkHeld(const std::string& content);
// The contents for names: a comment, then the names sorted, each once.
std::string formatSilkHeld(const std::vector<std::string>& names);
// The list read from silkHeldPath() (empty when it does not exist), and
// written back (false when it cannot be written).
std::vector<std::string> readSilkHeld();
bool writeSilkHeld(const std::vector<std::string>& names);

} // namespace silk
