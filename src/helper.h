// Silk - the root helper: "silk --helper", started by the GUI through pkexec
// (once per session). It runs as root and does only what the GUI asks for
// with the requests below, and only actions from a fixed list (buildPlan):
// it never runs a shell, never takes a path it did not check, and stops as
// soon as the GUI goes away.
//
// "silk --helper-check" is the same helper for the automatic update checks
// of the tray icon: polkit starts it without a password, so it accepts only
// the requests that refresh the repository data and list updates
// (isCheckAction), never anything that installs, removes or writes files.
//
// Protocol (one message per line, fields separated by TAB):
//   GUI -> helper:  RUN <tool> <action> [args...]   run a whitelisted action
//                   ENV <name> <value>              set a proxy variable for children
//                   KILL                            interrupt the running action
//                   QUIT                            terminate the helper
//   helper -> GUI:  R ready                         privileges obtained
//                   C <command line>                a command is starting
//                   O <text>                        output line
//                   P <text>                        progress redraw (line ended by CR)
//                   D <name> <hex>                  data for the GUI only (config-read): never logged
//                   X <exit code>                   action finished
#pragma once

#include <string>
#include <vector>

namespace silk {

// What the helper will do for one request: commands to run one after the
// other, or a file to read or write itself.
struct Plan {
    std::vector<std::vector<std::string>> steps;   // argv of each command
    std::string feed;                              // data written to each command's stdin
    bool stopOnError = false;                      // skip remaining steps after a failure
    std::string writePath, writeContent;           // write-config / config-merge: done by the helper itself
    std::string backupSuffix = ".silk.bak";        // where the previous version is kept
    bool keepOwner = false;                        // keep owner and mode (merge) instead of root:root
    std::string removeAfter;                       // config-merge: the .new file, removed once merged
    std::string readPath;                          // config-read: the .new file to send back, with its current file
};

// A package manager that Silk installs from a fixed address ("install-tool"):
// the package file is downloaded, checked against sha256 and installed.
struct ToolPackage {
    const char* name;      // "sbopkg"
    const char* release;   // Slackware release it is for: "15.0", "current", or nullptr for any
    const char* arch;      // "x86_64", "x86" (32-bit), or nullptr for any
    const char* file;      // the package file name
    const char* url;       // https address of the file
    const char* sha256;    // its SHA-256, in hex
};

// The ToolPackage for a name on a given release and machine (as above), or
// nullptr when Silk has none for it.
const ToolPackage* toolPackage(const std::string& name, const std::string& release, const std::string& arch);
// The same for this system: the release from /etc/slackware-version
// ("Slackware 15.0" = "15.0", "Slackware 15.0+" = "current") and the machine.
const ToolPackage* toolPackage(const std::string& name);

// Turns a request into a plan; this is the list of everything the helper
// allows. Package names and .new paths are checked here.
// Input: tool and action names as sent by the GUI ("slapt-get", "install"),
// and the request's arguments.
// Output: plan. Returns false, with the reason in err, when the request is
// not allowed.
bool buildPlan(const std::string& tool, const std::string& action,
               const std::vector<std::string>& args, Plan& plan, std::string& err);

// True for the requests the check-only helper accepts: refresh, upgrades,
// list and newpkgs of a package manager (not pkgtools), without arguments.
bool isCheckAction(const std::string& tool, const std::string& action, const std::vector<std::string>& args);

// The helper's main loop: reads requests from stdin, runs them, sends
// output and results to stdout, until QUIT or until stdin closes. Must run
// as root. With checkOnly ("--helper-check"), any request that is not a
// check action is refused. Returns the process exit code.
int runHelper(bool checkOnly = false);

// Whether the GUI may set the environment variable name to value for the
// commands the helper runs (an ENV request): the proxy variables, any value;
// MAKEFLAGS, only "-jN" (N 1-256) or empty (unset).
bool allowedEnv(const std::string& name, const std::string& value);

// Replaces a file safely: the previous version is kept as
// <path><backupSuffix>, the new contents go to a temporary file in the same
// directory, which is then renamed over the old one, so the file is never
// half written. Symbolic links are refused.
// Input: path, the new contents, the backup suffix, and keepOwner: keep the
// file's owner and mode (merges) instead of making it root:root without
// group/other write (tool configuration files).
// Output: msg tells what was done or what failed. Returns 0 on success.
// Used by write-config and config-merge; declared here for the tests.
int writeConfigFile(const std::string& path, const std::string& content, std::string& msg,
                    const std::string& backupSuffix = ".silk.bak", bool keepOwner = false);

// The file checks for a .new path the helper acts on, after its name and
// place were allowed (isNewConfigPath): it exists and is a regular file,
// no symbolic link is anywhere in its path (realpath gives the same path),
// and its current file, if present, is a regular file too. Declared here
// for the tests.
bool isPlainNewFile(const std::string& path);

} // namespace silk
