// Silk - terminal mode: "silk <command> [options] [programs]".
// Same commands and options as the original Python silk.
#pragma once

#include <string>
#include <vector>

namespace silk {

// A terminal command line, understood: which command, its options and the
// package names. error is set (and cmd may be anything) when the arguments
// are not valid.
struct CliArgs {
    enum class Cmd { None, Help, Version, Update, Search, Build, Install, Clean, Remove, List, Info, Libs, Changelog };
    Cmd cmd = Cmd::None;
    bool yes = false;                    // -y
    bool force = false;                  // --force: run even while another package tool is at work
    bool files = false;                  // -f, --files (info: also list the files)
    bool plugins = false;                // -p, --plugins (libs: also plugins and modules)
    std::string sequence;                // -[1-4]..., tool numbers in execution order
    std::vector<std::string> programs;   // package names (checked with isValidPackageName)
    std::string error;                   // set when the arguments are invalid
};

// Understands the command line. Input: the arguments without the program
// name (argv[1] ...). Returns the parsed command; error tells what is wrong
// (unknown command or option, unsafe name, missing package names).
CliArgs parseCli(const std::vector<std::string>& args);

// Runs the terminal mode: parses argv, writes the activity log, runs the
// command with each selected tool (through sudo when not root) and prints
// the results. Returns the process exit code: 0 success, 1 a tool failed or
// a package was not found (libs: a program or library needs a missing
// library; remove: refused because other packages need it), 2 invalid
// arguments, 130 interrupted (Ctrl-C).
int runCli(int argc, char** argv);

} // namespace silk
