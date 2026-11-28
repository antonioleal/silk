// Silk - activity log: a detailed, timestamped record of what Silk does
// (user actions, commands, their output, exit codes, results), written to
// $XDG_STATE_HOME/silk/silk.log (default ~/.local/state/silk/silk.log) so
// problems can be traced afterwards. Rotated by size: silk.log.1 ... .5.
// Plain C++; used by the GUI and the terminal mode, not by the root helper.
#pragma once

#include <cstddef>
#include <string>

namespace silk {
namespace activity {

constexpr std::size_t kMaxSize = 4 * 1024 * 1024;   // rotate beyond this (a big build prints a lot)
constexpr int kKeep = 5;                         // rotated files kept: silk.log.1 ... silk.log.5

// Opens (creating the directory) and rotates the log if needed, then writes
// a session header. mode is "gui" or "terminal". Safe to call once per run;
// if the log cannot be written, logging silently does nothing.
void open(const std::string& mode);

// Writes one entry: "YYYY-MM-DD HH:MM:SS.mmm [kind] text". Text with several
// lines is written as several entries. kind is a short tag such as SESSION,
// ACTION, CMD, OUT, EXIT, RESULT, INFO, WARN, ERROR.
void write(const std::string& kind, const std::string& text);

// Where the log is (whether or not it could be opened).
std::string path();

// For tests: rotate the files at base (base -> base.1 -> ... -> base.keep).
void rotate(const std::string& base, int keep);

} // namespace activity
} // namespace silk
