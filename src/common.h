// Silk - basic definitions shared by every part of the program: the GUI,
// the terminal mode and the root helper. Which package managers exist and
// where their programs are, checking and splitting package names, cleaning
// up tool output, and running a program to collect its output.
#pragma once

#include <string>
#include <vector>

namespace silk {

// The package managers Silk drives. Pkgtools stands for Slackware's own
// pkgtools (removepkg); it is used for removals and for actions that are not
// tied to one package manager (configuration files, caches).
enum class ToolId { SlaptGet, SlaptSrc, Sbopkg, Slackpkg, Pkgtools };

// The four package managers (not Pkgtools), in their default order.
const std::vector<ToolId>& managerTools();

// The name of a tool as the user knows it, e.g. "slapt-get". Also used in
// the helper protocol and in the settings file.
const char* toolName(ToolId id);

// The absolute path of the tool's program, e.g. "/usr/sbin/slapt-get".
const char* toolBinary(ToolId id);

// Finds the tool with the given name ("slapt-get", ...).
// Input: name. Output: out is set and true returned when the name is known;
// false otherwise (out unchanged).
bool toolFromName(const std::string& name, ToolId& out);

// True when the tool's program exists and may be executed, i.e. the tool is
// installed.
bool toolAvailable(ToolId id);

// Checks a package name or search term before it is given to a tool: 1 to
// 200 characters, letters, digits and "_ + - ." only, and not starting with
// "-" (so it can never be taken for an option) or ".". Nothing a shell or a
// tool could interpret gets through. Returns true when it is acceptable.
bool isValidPackageName(const std::string& s);

// The four parts of a Slackware package id "name-version-arch-build", e.g.
// "bash-5.1.016-x86_64-1" -> name "bash", version "5.1.016", arch "x86_64",
// build "1". The name may itself contain "-"; the last three fields never do.
struct PkgId {
    std::string name, version, arch, build;
};

// Splits a package id into its parts.
// Input: full, e.g. "gtk+3-3.24.31-x86_64-1_slack15.0" (no file extension).
// Output: p filled; returns false when full does not have the four parts.
bool splitPackage(const std::string& full, PkgId& out);

// Removes a package file extension (.txz, .tgz, .tbz or .tlz) if there is
// one: "bash-5.1-x86_64-1.txz" -> "bash-5.1-x86_64-1".
std::string stripPkgExt(const std::string& s);

// Makes a line of tool output fit for display and parsing: removes terminal
// escape sequences (colours, cursor movement) and control characters, and
// applies backspaces (progress counters redraw themselves with them).
std::string stripAnsi(const std::string& s);

// The text without spaces and tabs at the beginning and the end.
std::string trim(const std::string& s);

// Runs a program directly (no shell), as the current user, with stdin from
// /dev/null.
// Input: argv, the program's absolute path followed by its arguments.
// Output: lines receives its standard output and error, one entry per line.
// Returns the exit code (127 when the program does not exist), or -1 when no
// process could be created.
int runAndCapture(const std::vector<std::string>& argv, std::vector<std::string>& lines);

// Where Silk puts its short-lived private files: $XDG_RUNTIME_DIR when it is
// an absolute path to a real directory (not a symbolic link) owned by this
// user and closed to others (no group/other access): the user's own
// directory in memory, emptied at logout. Otherwise /tmp.
// Input: runtimeDir, the value to check; by default $XDG_RUNTIME_DIR.
std::string privateTempDir();
std::string privateTempDir(const char* runtimeDir);

// A private temporary file holding the given text, removed when the object
// goes out of scope. Created with mkstemp (mode 0600, a name nobody can
// guess) in privateTempDir(). For copies of configuration files, which may
// come from files only root can read, given to diff or bash -n.
class TempFile {
public:
    // Input: prefix of the file name ("silk-merge"), and the text. ok()
    // tells whether the file could be created and written in full.
    TempFile(const std::string& prefix, const std::string& content, const std::string& dir = privateTempDir());
    ~TempFile();
    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
    bool ok() const { return !m_path.empty(); }
    const std::string& path() const { return m_path; }

private:
    std::string m_path;
};

} // namespace silk
