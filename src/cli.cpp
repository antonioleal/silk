// Silk - the terminal mode (see cli.h): understanding the command line,
// running each tool in the terminal (through sudo when not root), the
// "info" and "changelog" commands and the help text.
#include "cli.h"
#include "i18n.h"
#include "runningtools.h"
#include "libcheck.h"
#include "common.h"
#include "config.h"
#include "newconfig.h"
#include "parsers.h"
#include "pkginfo.h"
#include "caches.h"
#include "revdeps.h"
#include "activitylog.h"
#include "changelog.h"
#include "holds.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>

namespace silk {

#ifndef SILK_VERSION
#define SILK_VERSION "2.0.0"
#endif

namespace {

using Cmd = CliArgs::Cmd;

// ------------------------------------------------------------ output

bool g_colour = false;
bool g_interrupted = false;

// The terminal escape sequence for bold text in a "#RRGGBB" colour; empty
// when the output is not a colour terminal.
std::string ansiFor(const std::string& hex) {
    if (!g_colour || hex.size() != 7) return "";
    int r = std::stoi(hex.substr(1, 2), nullptr, 16);
    int g = std::stoi(hex.substr(3, 2), nullptr, 16);
    int b = std::stoi(hex.substr(5, 2), nullptr, 16);
    return "\033[1;38;2;" + std::to_string(r) + ";" + std::to_string(g) + ";" + std::to_string(b) + "m";
}
const char* reset() { return g_colour ? "\033[0m" : ""; }

// The answer to a [y/N] question is yes: "y" or "yes", or the letter of the
// user's language.
bool saysYes(const std::string& answer) {
    // TRANSLATORS: the letter that answers yes to a [y/N] question in the terminal
    const std::string y = tr("y");
    std::string upper = y;
    for (auto& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return answer == "y" || answer == "Y" || answer == "yes" || (!y.empty() && (answer == y || answer == upper));
}

// The width of a text in a terminal: its characters, not its bytes (UTF-8).
size_t columns(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s) n += (c & 0xC0) != 0x80;
    return n;
}

// Prints a dim informational line, and records it in the activity log.
void note(const std::string& msg) {
    activity::write("INFO", msg);
    std::cout << (g_colour ? "\033[2m" : "") << msg << reset() << std::endl;
}

// ------------------------------------------------------------ running tools

struct Runner {
    std::string colour;
    bool root = geteuid() == 0;
    std::string makeflags;   // "-jN" from the settings, or empty (MAKEFLAGS left alone)

    // Runs argv attached to the terminal (through sudo when not root).
    // With capture, stdout is also collected into *out. Returns the exit code.
    int run(std::vector<std::string> argv, Lines* out = nullptr) {
        if (g_interrupted) return 130;
        // MAKEFLAGS from the settings, for the builds; a tool's own .conf
        // (sbopkg.conf) still sets its own. sudo passes it as VAR=value.
        if (!root && !makeflags.empty()) argv.insert(argv.begin(), "MAKEFLAGS=" + makeflags);
        if (!root) argv.insert(argv.begin(), "/usr/bin/sudo");
        std::string line;
        for (size_t i = 0; i < argv.size(); ++i) line += (i ? " " : "") + argv[i];
        std::cout << ansiFor(colour) << "Silk> " << line << reset() << std::endl;
        activity::write("CMD", line);

        int pipefd[2] = {-1, -1};
        if (out && pipe(pipefd) != 0) out = nullptr;

        std::vector<char*> cargv;
        for (auto& a : argv) cargv.push_back(const_cast<char*>(a.c_str()));
        cargv.push_back(nullptr);

        // The tool gets Ctrl-C from the terminal; silk only waits for it.
        struct sigaction ign {}, oldInt {}, oldQuit {};
        ign.sa_handler = SIG_IGN;
        sigaction(SIGINT, &ign, &oldInt);
        sigaction(SIGQUIT, &ign, &oldQuit);

        pid_t pid = fork();
        if (pid == 0) {
            sigaction(SIGINT, &oldInt, nullptr);
            sigaction(SIGQUIT, &oldQuit, nullptr);
            if (root && !makeflags.empty()) setenv("MAKEFLAGS", makeflags.c_str(), 1);
            if (out) {
                dup2(pipefd[1], STDOUT_FILENO);
                close(pipefd[0]);
                close(pipefd[1]);
            }
            execv(cargv[0], cargv.data());
            fprintf(stderr, "silk: cannot run %s: %s\n", cargv[0], strerror(errno));
            _exit(127);
        }
        if (out) {
            close(pipefd[1]);
            std::string buf;
            char tmp[4096];
            ssize_t n;
            while ((n = read(pipefd[0], tmp, sizeof tmp)) != 0) {
                if (n < 0) {
                    if (errno == EINTR) continue;
                    break;
                }
                fwrite(tmp, 1, static_cast<size_t>(n), stdout);
                fflush(stdout);
                buf.append(tmp, static_cast<size_t>(n));
                size_t p;
                while ((p = buf.find_first_of("\r\n")) != std::string::npos) {
                    out->push_back(stripAnsi(buf.substr(0, p)));
                    buf.erase(0, p + 1);
                }
            }
            if (!buf.empty()) out->push_back(stripAnsi(buf));
            close(pipefd[0]);
            for (const auto& l : *out) activity::write("OUT", l);
        }
        int status = 0;
        while (pid > 0 && waitpid(pid, &status, 0) < 0 && errno == EINTR) {
        }
        sigaction(SIGINT, &oldInt, nullptr);
        sigaction(SIGQUIT, &oldQuit, nullptr);
        if (pid < 0) return 127;
        if (WIFSIGNALED(status)) {
            if (WTERMSIG(status) == SIGINT) g_interrupted = true;
            activity::write("EXIT", argv.back() + " -> signal " + std::to_string(WTERMSIG(status)));
            return 128 + WTERMSIG(status);
        }
        int code = WEXITSTATUS(status);
        activity::write("EXIT", line + " -> exit code " + std::to_string(code));
        if (code == 130) g_interrupted = true;   // e.g. sudo/tool interrupted by Ctrl-C
        return code;
    }
};

// The strings separated by spaces (sbopkg takes its package list as one
// argument).
std::string joined(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& x : v) s += (s.empty() ? "" : " ") + x;
    return s;
}

// a followed by b: builds command lines from parts.
std::vector<std::string> cat(std::vector<std::string> a, const std::vector<std::string>& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

// First non-zero exit code. Call run() into locals first: the evaluation
// order of function arguments is unspecified, and commands must run in order.
int worst(int a, int b) { return a ? a : b; }

// silk c: shows each cache of the tool with its size and cleans it after a
// confirmation (or straight away with -y). slapt-get and slapt-src use their
// own --clean; the others are cleaned with the command from caches.cpp.
int cleanCaches(Runner& r, ToolId tool, bool yes) {
    int code = 0;
    for (const auto& c : findCaches()) {
        if (c.tool != tool) continue;
        std::string size;
        if (c.bytes) {
            size = fmt(trn("%s in %zu file", "%s in %zu files", c.files), humanSize(c.bytes), c.files);
            if (!c.complete) size = fmt(tr("at least %s"), size);
        } else {
            size = tr("empty");
        }
        // TRANSLATORS: what a cache holds, its directory and its size
        std::string line = fmt(tr("%s in %s: %s"), c.what, c.dir, size);
        std::cout << line << "\n";
        activity::write("INFO", line);
        if (!c.bytes) continue;
        if (!yes) {
            if (!isatty(STDIN_FILENO)) {
                note(tr("not cleaned: no terminal to ask; use -y to clean without asking."));
                continue;
            }
            std::cout << tr("Delete it? [y/N] ") << std::flush;
            std::string answer;
            std::getline(std::cin, answer);
            if (!saysYes(answer)) continue;
        }
        std::vector<std::string> argv;
        std::string err;
        if (!cleanCommand(c.kind, argv, err)) {
            std::cerr << "silk: " << fmt(tr("not cleaned: %s"), err) << "\n";
            code = 1;
            continue;
        }
        code = worst(code, r.run(argv));
    }
    return code;
}

// The command a.cmd done with slapt-get. Returns the first non-zero exit
// code of the commands it ran, or 0.
int runSlaptGet(Runner& r, const CliArgs& a) {
    const std::string bin = toolBinary(ToolId::SlaptGet);
    std::vector<std::string> y;
    if (a.yes) y.push_back("-y");
    switch (a.cmd) {
    case Cmd::Update: {
        int c = r.run({bin, "--update"});
        return worst(c, r.run(cat(cat({bin}, y), {"--upgrade"})));
    }
    case Cmd::Search: {
        int c = 0;
        for (const auto& p : a.programs) c = worst(c, r.run({bin, "--search", p}));
        return c;
    }
    case Cmd::Build: return r.run(cat(cat(cat({bin}, y), {"-d", "--install"}), a.programs));
    case Cmd::Install: return r.run(cat(cat(cat({bin}, y), {"--install"}), a.programs));
    case Cmd::Clean: return cleanCaches(r, ToolId::SlaptGet, a.yes);
    case Cmd::Remove: return r.run(cat(cat(cat({bin}, y), {"--remove"}), a.programs));
    case Cmd::List: return r.run({bin, "--available"});
    default: return 0;
    }
}

// The command a.cmd done with slapt-src (it cannot remove packages).
// Returns the first non-zero exit code, or 0.
int runSlaptSrc(Runner& r, const CliArgs& a) {
    const std::string bin = toolBinary(ToolId::SlaptSrc);
    std::vector<std::string> y;
    if (a.yes) y.push_back("-y");
    switch (a.cmd) {
    case Cmd::Update: {
        int c = r.run({bin, "--update"});
        return worst(c, r.run(cat(cat({bin}, y), {"--upgrade-all"})));
    }
    case Cmd::Search: {
        int c = 0;
        for (const auto& p : a.programs) c = worst(c, r.run({bin, "--search", p}));
        return c;
    }
    case Cmd::Build: return r.run(cat(cat(cat({bin}, y), {"--build"}), a.programs));
    case Cmd::Install: return r.run(cat(cat(cat({bin}, y), {"--install"}), a.programs));
    case Cmd::Clean: return cleanCaches(r, ToolId::SlaptSrc, a.yes);
    case Cmd::Remove: note(tr("slapt-src builds packages but does not remove them; skipped.")); return 0;
    case Cmd::List: return r.run({bin, "--list"});
    default: return 0;
    }
}

// The command a.cmd done with sbopkg; for updates, the packages that sbopkg
// -c reports as potential updates are then built. Returns the first non-zero
// exit code, or 0.
int runSbopkg(Runner& r, const CliArgs& a) {
    const std::string bin = toolBinary(ToolId::Sbopkg);
    std::vector<std::string> y;
    if (a.yes) y.push_back("-B");   // build/install the queue without asking
    switch (a.cmd) {
    case Cmd::Update: {
        int c = r.run({bin, "-r"});
        Lines out;
        c = worst(c, r.run({bin, "-c"}, &out));
        std::vector<std::string> names, held;
        const auto silkHeld = readSilkHeld();
        for (const auto& row : parseSbopkgUpdates(out))
            (std::binary_search(silkHeld.begin(), silkHeld.end(), row.name) ? held : names).push_back(row.name);
        if (!held.empty()) note(fmt(tr("%s: held in Silk, not upgraded: %s."), "sbopkg", joined(held)));
        if (names.empty()) {
            note(fmt(tr("%s: no SlackBuilds to upgrade."), "sbopkg"));
            return c;
        }
        return worst(c, r.run(cat(cat({bin}, y), {"-i", joined(names)})));
    }
    case Cmd::Search: {
        int c = 0;
        for (const auto& p : a.programs) c = worst(c, r.run({bin, "-g", p}));
        return c;
    }
    case Cmd::Build: return r.run(cat(cat({bin}, y), {"-b", joined(a.programs)}));
    case Cmd::Install: return r.run(cat(cat({bin}, y), {"-i", joined(a.programs)}));
    case Cmd::Clean: return cleanCaches(r, ToolId::Sbopkg, a.yes);
    case Cmd::Remove: return r.run(cat({"/sbin/removepkg"}, a.programs));
    case Cmd::List: {
        Lines out;   // captured so sbopkg prints plainly instead of paging
        return r.run({bin, "-p"}, &out);
    }
    default: return 0;
    }
}

// The command a.cmd done with slackpkg (its "nothing to do", exit code 20,
// counts as success). Returns the first non-zero exit code, or 0.
int runSlackpkg(Runner& r, const CliArgs& a) {
    const std::string bin = toolBinary(ToolId::Slackpkg);
    std::vector<std::string> base = {bin};
    if (a.yes) base = {bin, "-batch=on", "-default_answer=y"};
    // slackpkg exits with 20 when there is nothing to do
    auto ok = [](int c) { return c == 20 ? 0 : c; };
    switch (a.cmd) {
    case Cmd::Update: {
        int c = ok(r.run(cat(base, {"update"})));
        c = worst(c, ok(r.run(cat(base, {"install-new"}))));
        return worst(c, ok(r.run(cat(base, {"upgrade-all"}))));
    }
    case Cmd::Search: {
        int c = 0;
        for (const auto& p : a.programs) c = worst(c, ok(r.run(cat(base, {"search", p}))));
        return c;
    }
    case Cmd::Build: return ok(r.run(cat(cat(base, {"download"}), a.programs)));
    case Cmd::Install: return ok(r.run(cat(cat(base, {"install"}), a.programs)));
    case Cmd::Clean:
        // Never "slackpkg clean-system": that removes every package that is
        // not part of a standard Slackware installation (all SBo and
        // third-party packages). slackpkg has no cache-only command, so its
        // download directory is cleaned directly.
        return cleanCaches(r, ToolId::Slackpkg, a.yes);
    case Cmd::Remove: return r.run(cat({"/sbin/removepkg"}, a.programs));
    case Cmd::List: {
        const std::string tmpl = "/etc/slackpkg/templates/silk.template";
        int c = r.run({"/bin/rm", "-f", tmpl});
        c = worst(c, ok(r.run(cat(base, {"generate-template", "silk"}))));
        std::ifstream f(tmpl);
        if (f) std::cout << f.rdbuf();
        else c = worst(c, r.run({"/bin/cat", tmpl}));
        return c;
    }
    default: return 0;
    }
}

// ------------------------------------------------------------ info

std::string dateText(time_t t) {
    if (!t) return "-";
    char buf[32];
    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M", localtime(&t));
    return buf;
}

// Prints what the GUI's package information dialog shows. Returns false when
// the package is not installed.
bool printInfo(const std::string& name, bool withFiles, const InstalledMap& inst, const SeriesMap& series,
               const ReverseIndex& index) {
    auto it = inst.find(name);
    PkgInfo info;
    if (it == inst.end() || !readPackageInfo(it->second, info)) {
        std::cerr << "silk: " << fmt(tr("%s is not installed"), name) << "\n";
        return false;
    }
    std::string origin = originOf(info.build);
    if (origin == "Slackware" && !series.empty() && !series.count(info.name)) origin.clear();   // unknown
    std::string ser;
    if (origin == "Slackware" && series.count(info.name)) ser = series.at(info.name);

    const char* bold = g_colour ? "\033[1m" : "";
    std::cout << bold << info.name << " " << info.version << reset() << "  (" << info.arch << ", "
              << fmt(tr("build %s"), info.build) << (origin.empty() ? "" : ", " + origin) << ")\n";
    if (!info.summary.empty()) std::cout << info.summary << "\n";
    std::cout << "\n";
    // the values in one column, after the longest label (translations differ)
    size_t width = 14;
    for (const char* l : {N_("Installed"), N_("Size"), N_("Series"), N_("Installed from"), N_("Install script"),
                          N_("Files"), N_("Needed by")})
        width = std::max(width, columns(tr(l)));
    auto field = [width](const std::string& label, const std::string& value) {
        std::cout << "  " << label << std::string(width + 2 - columns(label), ' ') << value << "\n";
    };
    field(tr("Installed"), dateText(info.installed));
    field(tr("Size"), fmt(tr("%s (package %s)"), info.uncompressedSize, info.compressedSize));
    if (!ser.empty()) field(tr("Series"), ser);
    field(tr("Installed from"), info.location);
    field(tr("Install script"), info.installScript.empty() ? tr("no") : tr("yes"));
    field(tr("Files"), std::to_string(info.files.size()) + (withFiles ? "" : " " + tr("(use -f to list them)")));
    // installed packages that depend on it, directly or through others
    auto users = reverseDependencies(index, info.name, inst, true);
    std::string needed = users.empty() ? tr("no installed package") : std::to_string(users.size()) + ":";
    for (size_t k = 0; k < users.size() && k < 10; ++k) needed += " " + users[k].name;
    if (users.size() > 10) needed += " ...";
    field(tr("Needed by"), needed);

    if (!info.description.empty()) {
        std::cout << "\n" << bold << tr("Description") << reset() << "\n";
        std::stringstream ss(info.description);
        std::string l;
        while (std::getline(ss, l)) {
            if (info.preformatted || l.size() <= 76) {   // layouts are printed as written
                std::cout << (l.empty() ? "" : "  ") << l << "\n";
                continue;
            }
            // wrap long paragraphs at 78 columns, keeping a list item's indent
            size_t lead = l.find_first_not_of(' ');
            std::string indent(2 + lead, ' '), line;
            std::stringstream words(l.substr(lead));
            std::string w;
            while (words >> w) {
                if (!line.empty() && line.size() + 1 + w.size() > 76 - lead) {
                    std::cout << indent << line << "\n";
                    line.clear();
                }
                line += (line.empty() ? "" : " ") + w;
            }
            if (!line.empty()) std::cout << indent << line << "\n";
        }
    }
    if (!info.history.empty()) {
        std::cout << "\n" << bold << tr("Earlier versions") << reset() << "\n";
        for (auto h = info.history.rbegin(); h != info.history.rend(); ++h)
            std::cout << "  " << h->version << std::string(h->version.size() < 30 ? 30 - h->version.size() : 1, ' ')
                      << fmt(tr("installed %s"), dateText(h->installed)) << ", "
                      << (h->replaced.empty() ? tr("removed") : fmt(tr("upgraded %s"), h->replaced.substr(0, 16)))
                      << "\n";
    }
    if (withFiles) {
        std::cout << "\n" << bold << tr("Files") << reset() << "\n";
        for (const auto& f : info.files) std::cout << "  " << f << "\n";
    }
    return true;
}

// ------------------------------------------------------------ help

// silk changelog: for each program, the ChangeLog entries newer than the
// installed version (all of them, up to 20, when it is not installed), with
// security fixes marked. The ChangeLog is the one its build tag points to
// (SBo's for _SBo builds, else Slackware's and slackpkg+'s); a package not
// installed is looked for in the enabled tools' ChangeLogs. Returns 1 when a
// program is in none of them.
int runChangelog(const std::vector<std::string>& programs, const Settings& s) {
    InstalledMap inst = readInstalled();
    ChangeLogCache cache;
    bool all = true;
    for (size_t p = 0; p < programs.size(); ++p) {
        const std::string& name = programs[p];
        if (p) std::cout << "\n" << std::string(60, '-') << "\n\n";
        auto it = inst.find(name);
        std::string installed;
        std::vector<PackageChange> changes;
        bool known = false;
        auto look = [&](const std::vector<std::string>& files) {
            for (const auto& f : files)
                for (const auto& e : cache.get(f))
                    for (const auto& i : e.items)
                        if (i.name == name) known = true;
            changes = pendingChanges(files, name, "", installed, cache);
        };
        if (it != inst.end()) {
            installed = versionOf(it->second);
            PkgId id;
            look(changelogFiles(ToolId::Pkgtools, splitPackage(it->second, id) ? id.build : ""));
        } else {
            for (ToolId t : enabledTools(s)) {
                look(changelogFiles(t));
                if (known) break;
            }
        }
        size_t sec = 0;
        for (const auto& c : changes) sec += c.security;
        std::cout << ansiFor("#1565C0") << name << reset()
                  << " " << (installed.empty() ? tr("(not installed)") : fmt(tr("(installed %s)"), installed));
        if (!known) {
            std::cout << ": " << tr("not found in the ChangeLogs") << "\n";
            all = false;
            continue;
        }
        if (changes.empty()) {
            std::cout << ": " << tr("no ChangeLog entries newer than the installed version") << "\n";
            continue;
        }
        std::cout << ": "
                  << fmt(installed.empty() ? trn("%zu entry", "%zu entries", changes.size())
                                           : trn("%zu newer entry", "%zu newer entries", changes.size()),
                         changes.size());
        if (sec)
            std::cout << ", " << ansiFor("#C62828") << fmt(trn("%zu security fix", "%zu security fixes", sec), sec)
                      << reset();
        std::cout << "\n";
        for (const auto& c : changes) {
            std::cout << "\n" << c.date;
            if (c.security) std::cout << "  " << ansiFor("#C62828") << tr("(security)") << reset();
            std::cout << "\n" << c.text << "\n";
        }
    }
    return all ? 0 : 1;
}

void printHelp(const Settings& s) {
    std::cout << fmt(tr("Silk %s - a front end to the Slackware package managers\n"
                        "slackpkg, sbopkg, slapt-get and slapt-src.\n\n"
                        "Run without arguments to open the graphical interface.\n"
                        "With arguments, Silk works in the terminal only:\n\n"
                        "Usage: silk command [options] [programs]\n\n"),
                     SILK_VERSION)
              // TRANSLATORS: keep the commands and options as they are; the descriptions start at column 31
              << tr("commands:\n"
                 "    u, update                 retrieve metadata of packages and SlackBuilds,\n"
                 "                              and upgrade your system\n"
                 "    s, search  programs       search packages and SlackBuilds\n"
                 "    b, build   programs       download packages / build SlackBuilds\n"
                 "    i, install programs       install packages / build and install SlackBuilds\n"
                 "    c, clean                  clean caches (downloads, build directories);\n"
                 "                              shows their size and asks first, unless -y\n"
                 "    r, remove  programs       remove packages (removepkg, once; with -[1-4] through\n"
                 "                              those tools); warns first when installed packages\n"
                 "                              use their shared libraries\n"
                 "    l, list                   list packages\n"
                 "    info programs             show details of installed packages: version, size,\n"
                 "                              description, earlier versions (no root needed)\n"
                 "    libs                      list installed programs and libraries that need a\n"
                 "                              shared library nothing provides, and what would fix\n"
                 "                              it (no root needed)\n"
                 "    changelog programs        show the ChangeLog entries newer than the installed\n"
                 "                              version, marking security fixes (no root needed;\n"
                 "                              read from the tools' last refresh)\n\n"
                 "where programs is a list of space separated package names.\n\n"
                 "options:\n"
                 "    -y                        do not prompt (install, upgrade, clean, remove),\n"
                 "                              assume yes\n"
                 "    --force                   run even while another package tool (slackpkg,\n"
                 "                              sbopkg, installpkg, ...) is at work\n"
                 "    -f, --files               with info: also list the package's files\n"
                 "    -p, --plugins             with libs: also plugins and modules\n"
                 "    -[1-4]                    select which tools run, and in which order;\n"
                 "                              for example 'silk u -31' updates with tool 3,\n"
                 "                              then tool 1\n"
                 "    -h, --help                show this help\n"
                 "    --version                 show the version\n\n")
              << tr("Tools, numbered in their order of execution:") << "\n";
    int n = 0;
    for (ToolId t : enabledTools(s))
        std::cout << "    " << ++n << "  " << toolName(t) << (toolAvailable(t) ? "" : "  " + tr("(not installed)"))
                  << "\n";
    if (!n) std::cout << "    " << tr("(none enabled)") << "\n";
    std::cout << "\n"
              << fmt(tr("The tools, their order and colours are set in the graphical interface\n"
                        "(File > Preferences) and stored in %s.\n\n"
                        "Commands run as root through sudo when Silk is started by a normal user.\n"),
                     configPath());
}

} // namespace

CliArgs parseCli(const std::vector<std::string>& args) {
    CliArgs a;
    if (args.empty()) return a;
    const std::string& c = args[0];
    if (c == "-h" || c == "--help" || c == "help") {
        a.cmd = Cmd::Help;
        return a;
    }
    if (c == "--version" || c == "-v") {
        a.cmd = Cmd::Version;
        return a;
    }
    if (c == "u" || c == "update") a.cmd = Cmd::Update;
    else if (c == "s" || c == "search") a.cmd = Cmd::Search;
    else if (c == "b" || c == "build") a.cmd = Cmd::Build;
    else if (c == "i" || c == "install") a.cmd = Cmd::Install;
    else if (c == "c" || c == "clean") a.cmd = Cmd::Clean;
    else if (c == "r" || c == "remove") a.cmd = Cmd::Remove;
    else if (c == "l" || c == "list") a.cmd = Cmd::List;
    else if (c == "info") a.cmd = Cmd::Info;
    else if (c == "libs") a.cmd = Cmd::Libs;
    else if (c == "changelog") a.cmd = Cmd::Changelog;
    else {
        a.error = fmt(tr("unknown command '%s'"), c);
        return a;
    }

    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& x = args[i];
        if (x == "-h" || x == "--help") {
            a.cmd = Cmd::Help;
            return a;
        }
        if (x == "-f" || x == "--files") {
            if (a.cmd != Cmd::Info) {
                a.error = fmt(tr("option '%s' only applies to the %s command"), x, "info");
                return a;
            }
            a.files = true;
        } else if (x == "-p" || x == "--plugins") {
            if (a.cmd != Cmd::Libs) {
                a.error = fmt(tr("option '%s' only applies to the %s command"), x, "libs");
                return a;
            }
            a.plugins = true;
        } else if (x == "-y") {
            a.yes = true;
        } else if (x == "--force") {
            a.force = true;
        } else if (x.size() > 1 && x[0] == '-' && x.find_first_not_of("1234", 1) == std::string::npos) {
            a.sequence = x.substr(1);
        } else if (x[0] == '-') {
            a.error = fmt(tr("unknown option '%s'"), x);
            return a;
        } else if (!isValidPackageName(x)) {
            a.error = fmt(tr("invalid package name '%s'"), x);
            return a;
        } else {
            a.programs.push_back(x);
        }
    }
    bool needPrograms = a.cmd == Cmd::Search || a.cmd == Cmd::Build || a.cmd == Cmd::Install ||
                        a.cmd == Cmd::Remove || a.cmd == Cmd::Info || a.cmd == Cmd::Changelog;
    if (needPrograms && a.programs.empty()) a.error = tr("this command needs one or more package names");
    return a;
}

// silk libs: lists the installed programs and libraries that need a shared
// library nothing on the system provides, with what would fix each one.
// Plugins and modules only with -p. Returns 1 when something is listed.
int runLibs(bool plugins) {
    LibCheckResult r = checkLibraries();
    std::map<std::string, std::vector<const MissingLib*>> byPackage;
    size_t pluginCount = 0;
    for (const auto& m : r.missing) {
        if (m.plugin) ++pluginCount;
        if (!m.plugin || plugins) byPackage[m.package].push_back(&m);
    }
    for (const auto& kv : byPackage) {
        std::cout << ansiFor("#C62828") << kv.first << reset() << "\n";
        std::set<std::string> fixes;
        for (const auto* m : kv.second) {
            std::cout << "    " << fmt(tr("%s needs %s"), m->file, m->library) << (m->plugin ? "  " + tr("(plugin)") : "")
                      << "\n";
            fixes.insert(fixText(*m));
        }
        for (const auto& f : fixes) std::cout << "    -> " << f << "\n";
    }
    size_t shown = r.missing.size() - (plugins ? 0 : pluginCount);
    std::string summary = fmt(trn("%zu file checked", "%zu files checked", r.filesChecked), r.filesChecked) + "; " +
                          (byPackage.empty() ? tr("no program or library is missing anything")
                                             : fmt(trn("%zu package with missing libraries",
                                                       "%zu packages with missing libraries", byPackage.size()),
                                                   byPackage.size()));
    if (pluginCount && !plugins)
        summary += "; " + fmt(trn("%zu plugin or module needs libraries that are not installed (silk libs -p shows it)",
                                  "%zu plugins or modules need libraries that are not installed (silk libs -p shows "
                                  "them)",
                                  pluginCount),
                              pluginCount);
    std::cout << (byPackage.empty() ? "" : "\n") << summary << ".\n";
    if (!r.haveFileLists)
        std::cout << tr("slackpkg's file lists are missing, so the Slackware packages that have a library cannot\n"
                        "be named; 'slackpkg update' downloads them.")
                  << "\n";
    activity::write("RESULT", summary);
    return shown ? 1 : 0;
}

// silk r: before removing, shows the installed packages that use the shared
// libraries of the packages being removed (they would no longer start or
// load) and asks whether to go on; without a terminal, refuses unless -y.
// Returns true when the removal may go ahead.
bool confirmRemoval(const CliArgs& a) {
    InstalledMap inst = readInstalled();
    std::vector<std::string> ids;
    for (const auto& n : a.programs) {
        auto it = inst.find(n);
        if (it != inst.end()) ids.push_back(it->second);
    }
    if (ids.empty()) return true;
    const LibIndex libs = buildLibIndex();
    // the SlackBuild packages only what is removed needs: listed, not removed
    {
        std::vector<std::string> names;
        for (const auto& n : a.programs)
            if (inst.count(n)) names.push_back(n);
        auto unused = unusedDependencies(readReverseIndex(), inst, names, [&](const std::string& name) {
            std::vector<std::string> users;
            auto it = inst.find(name);
            if (it == inst.end()) return users;
            for (const auto& u : libraryUsers(libs, it->second)) {
                PkgId p;
                if (splitPackage(u.package, p) && std::find(users.begin(), users.end(), p.name) == users.end())
                    users.push_back(p.name);
            }
            return users;
        });
        if (!unused.empty()) {
            std::string list;
            for (const auto& u : unused) list += (list.empty() ? "" : " ") + u.name;
            std::cout << tr("No longer needed by anything installed (SlackBuild dependencies of what is removed):")
                      << "\n";
            for (const auto& u : unused) {
                std::string by;
                for (const auto& b : u.neededBy) by += (by.empty() ? "" : ", ") + b;
                std::cout << "    " << u.name << "  (" << fmt(tr("needed by %s"), by) << ")\n";
            }
            std::cout << fmt(tr("They stay installed. Remove them too with: %s"), "silk r " + list) << "\n\n";
            activity::write("INFO", "no longer needed after the removal: " + list);
        }
    }
    std::vector<LibUser> broken = brokenByRemoval(libs, ids);
    if (broken.empty()) return true;
    std::map<std::string, std::vector<const LibUser*>> byPackage;
    for (const auto& u : broken) byPackage[u.package].push_back(&u);
    std::cout << ansiFor("#C62828")
              << tr("These installed packages use shared libraries of what is being removed;\n"
                    "they will no longer start or load:")
              << reset() << "\n";
    size_t lines = 0;
    for (int pass = 0; pass < 2; ++pass)   // packages whose programs need them first, plugins only last
        for (const auto& kv : byPackage) {
            std::set<std::string> libs;
            bool onlyPlugins = true;
            for (const auto* u : kv.second) {
                libs.insert(u->library);
                if (!u->plugin) onlyPlugins = false;
            }
            if (onlyPlugins != (pass == 1) || ++lines > 20) continue;
            std::string list;
            for (const auto& l : libs) list += (list.empty() ? "" : ", ") + l;
            std::cout << "    " << kv.first << ": " << list << (onlyPlugins ? "  " + tr("(plugins only)") : "") << "\n";
        }
    if (byPackage.size() > 20)
        std::cout << "    ... "
                  << fmt(trn("and %zu more package", "and %zu more packages", byPackage.size() - 20), byPackage.size() - 20)
                  << "\n";
    activity::write("WARN", "removal breaks " + std::to_string(byPackage.size()) +
                                " installed package(s) using its shared libraries");
    if (a.yes) return true;
    if (!isatty(STDIN_FILENO)) {
        std::cerr << "silk: " << tr("nothing removed: no terminal to ask; use -y to remove anyway.") << "\n";
        return false;
    }
    std::cout << tr("Remove anyway? [y/N] ") << std::flush;
    std::string answer;
    std::getline(std::cin, answer);
    if (saysYes(answer)) return true;
    std::cout << tr("Nothing removed.") << "\n";
    activity::write("RESULT", "removal cancelled by the user");
    return false;
}

// Before update, install or build: warns when a file system the tools write
// to has less free space than advised and asks whether to start; -y or
// --force start after the warning; without a terminal to ask, stops.
// Returns whether to go on.
static bool spaceAllowed(const std::vector<ToolId>& tools, const CliArgs& a) {
    auto low = lowSpace(batchDirs(tools));
    if (low.empty()) return true;
    std::string what;
    std::cout << ansiFor("#C62828") << tr("Little free disk space where the tools write:") << reset() << "\n";
    for (const auto& l : low) {
        std::cout << "    " << describe(l) << "\n";
        what += (what.empty() ? "" : "; ") + describe(l);
    }
    std::cout << tr("A build or download that fills the disk fails part way. Free some space\n"
                    "first ('silk c' cleans the caches), or start anyway if the packages are small.")
              << "\n";
    if (a.yes || a.force) {
        std::cout << fmt(tr("Starting anyway (%s)."), a.yes ? "-y" : "--force") << "\n\n";
        activity::write("WARN", "low disk space (" + what + "); started anyway");
        return true;
    }
    if (!isatty(STDIN_FILENO)) {
        std::cerr << "silk: " << tr("not started: no terminal to ask; use -y or --force to start anyway.") << "\n";
        activity::write("RESULT", "low disk space (" + what + "); not started");
        return false;
    }
    std::cout << tr("Start anyway? [y/N] ") << std::flush;
    std::string answer;
    std::getline(std::cin, answer);
    if (saysYes(answer)) {
        activity::write("WARN", "low disk space (" + what + "); started anyway");
        return true;
    }
    std::cout << tr("Not started.") << "\n";
    activity::write("RESULT", "low disk space (" + what + "); cancelled by the user");
    return false;
}

// Before a command that runs the tools as root: stops when another package
// tool is at work (or slackpkg left a lock), unless force. Returns whether to
// go on.
static bool otherToolsAllowed(bool force) {
    OtherTools other = findOtherTools(getpid());
    if (other.empty()) return true;
    std::cout << ansiFor("#C62828") << tr("Another package tool is at work:") << reset() << "\n";
    for (const auto& t : other.running) std::cout << "    " << describe(t) << "\n";
    for (const auto& l : other.staleLocks)
        std::cout << "    "
                  << fmt(tr("%s: a slackpkg lock left behind; slackpkg will not run until it is\n"
                            "        removed (as root: %s)"),
                         l, "rm " + l)
                  << "\n";
    std::string what;
    for (const auto& t : other.running) what += (what.empty() ? "" : ", ") + t.command;
    for (const auto& l : other.staleLocks) what += (what.empty() ? "" : ", ") + l;
    if (force) {
        std::cout << fmt(tr("Going on anyway (%s)."), "--force") << "\n\n";
        activity::write("WARN", "another package tool at work (" + what + "); going on (--force)");
        return true;
    }
    std::cerr << "silk: "
              << tr("running two package tools at once can leave the package database\n"
                    "inconsistent; wait for it to finish, or use --force to run anyway.")
              << "\n";
    activity::write("RESULT", "not run: another package tool at work (" + what + ")");
    return false;
}

int runCli(int argc, char** argv) {
    initTerminalTranslations();
    g_colour = isatty(STDOUT_FILENO) && getenv("NO_COLOR") == nullptr &&
               std::string(getenv("TERM") ? getenv("TERM") : "dumb") != "dumb";
    Settings s = loadSettings();
    CliArgs a = parseCli(std::vector<std::string>(argv + 1, argv + argc));

    if (a.cmd == Cmd::Help) {
        printHelp(s);
        return 0;
    }
    if (a.cmd == Cmd::Version) {
        std::cout << "silk " SILK_VERSION "\n";
        return 0;
    }
    if (!a.error.empty()) {
        std::cerr << "silk: " << a.error << "\n" << tr("Try 'silk --help' for more information.") << "\n";
        return 2;
    }
    activity::open("terminal");
    {
        std::string cmdline = "silk";
        for (int i = 1; i < argc; ++i) cmdline += std::string(" ") + argv[i];
        activity::write("ACTION", cmdline);
    }
    if (a.cmd == Cmd::Info) {   // reads the package database only: no root, no tools
        InstalledMap inst = readInstalled();
        SeriesMap series = readSeries();
        ReverseIndex index = readReverseIndex();
        bool all = true;
        for (size_t i = 0; i < a.programs.size(); ++i) {
            if (i) std::cout << "\n" << std::string(60, '-') << "\n\n";
            all = printInfo(a.programs[i], a.files, inst, series, index) && all;
        }
        return all ? 0 : 1;
    }
    if (a.cmd == Cmd::Libs) return runLibs(a.plugins);   // reads files only: no root, no tools
    if (a.cmd == Cmd::Changelog) return runChangelog(a.programs, s);   // reads files only: no root, no tools
    if (geteuid() != 0 && access("/usr/bin/sudo", X_OK) != 0) {
        std::cerr << "silk: " << tr("run as root, or install sudo") << "\n";
        return 1;
    }

    std::vector<ToolId> tools = enabledTools(s);
    std::vector<ToolId> selected;
    if (a.sequence.empty()) {
        selected = tools;
    } else {
        for (char d : a.sequence) {
            size_t n = static_cast<size_t>(d - '0');
            if (n < 1 || n > tools.size()) {
                std::cerr << "silk: " << fmt(tr("there is no tool number %s (see 'silk --help')"), std::string(1, d))
                          << "\n";
                return 2;
            }
            selected.push_back(tools[n - 1]);
        }
    }
    if (selected.empty()) {
        std::cerr << "silk: " << tr("no package manager is enabled (see 'silk --help')") << "\n";
        return 1;
    }

    // Silk reads the tools' output; a different version may print it differently.
    {
        InstalledMap inst = readInstalled();
        for (const auto& v : toolVersions(inst))
            if (v.differs() && std::find(selected.begin(), selected.end(), v.tool) != selected.end())
            {
                std::cout << ansiFor("#B26A00")
                          << fmt(tr("Note: %s %s is installed, but Silk was tested with %s."), toolName(v.tool),
                                 v.installed, v.testedText())
                          << reset() << "\n";
                activity::write("WARN", std::string(toolName(v.tool)) + " " + v.installed +
                                            " installed, tested with " + v.testedText());
            }
    }

    // Two package tools at once can leave the package database inconsistent.
    if (a.cmd != Cmd::Search && a.cmd != Cmd::List && !otherToolsAllowed(a.force)) return 1;

    if (a.cmd == Cmd::Remove && !confirmRemoval(a)) return 1;
    if ((a.cmd == Cmd::Update || a.cmd == Cmd::Install || a.cmd == Cmd::Build) && !spaceAllowed(selected, a))
        return 1;

    if (a.cmd == Cmd::Update) {
        // Silk's own held list: only sbopkg's upgrade is run by name here; the
        // other tools upgrade all they offer and do not know the list.
        const auto held = readSilkHeld();
        std::string others;
        for (ToolId t : selected)
            if (t != ToolId::Sbopkg && t != ToolId::Pkgtools) others += (others.empty() ? "" : ", ") + std::string(toolName(t));
        if (!held.empty() && !others.empty())
            note(fmt(tr("Held in Silk: %s. Only sbopkg leaves them out here; %s upgrade all they offer (slackpkg, "
                        "slapt-get and sbopkg also keep their own lists: Hold selected in the window adds them there "
                        "too)."),
                     joined(held), others));
    }

    int result = 0;
    const time_t started = time(nullptr);
    if (a.cmd == Cmd::Remove && a.sequence.empty()) {
        // Removing is the same whichever tool installed the package: removepkg,
        // once (through every tool it ran again for nothing, and slapt-get asked).
        // -[1-4] still removes through the tools chosen.
        Runner r;
        r.makeflags = makeflagsFor(s.makeJobs);
        result = r.run(cat({"/sbin/removepkg"}, a.programs));
        std::cout << std::endl;
        selected.clear();
    }
    for (ToolId t : selected) {
        if (g_interrupted) break;
        if (!toolAvailable(t)) {
            note(fmt(tr("%s is not installed; skipped."), toolName(t)));
            continue;
        }
        Runner r;
        r.makeflags = makeflagsFor(s.makeJobs);
        for (const auto& ts : s.tools)
            if (ts.id == t) r.colour = ts.colour;
        int c = 0;
        switch (t) {
        case ToolId::SlaptGet: c = runSlaptGet(r, a); break;
        case ToolId::SlaptSrc: c = runSlaptSrc(r, a); break;
        case ToolId::Sbopkg: c = runSbopkg(r, a); break;
        case ToolId::Slackpkg: c = runSlackpkg(r, a); break;
        case ToolId::Pkgtools: break;
        }
        if (c && !result) result = c;
        std::cout << std::endl;
    }
    if (a.cmd == Cmd::Update || a.cmd == Cmd::Install) {
        auto found = findNewConfigs(started - 1);
        if (!found.empty()) {
            std::cout << ansiFor("#C62828") << tr("New configuration files were installed:") << reset() << "\n";
            for (const auto& n : found) std::cout << "    " << n.path << "\n";
            std::cout << tr("Compare them with your current files and merge them: open Silk without\n"
                            "arguments (File > Configuration files), or run 'slackpkg new-config'.")
                      << "\n";
        }
    }
    activity::write("RESULT", "finished, exit code " + std::to_string(result ? 1 : 0) +
                                  (g_interrupted ? " (interrupted)" : ""));
    if (g_interrupted) {
        std::cerr << tr("Silk execution aborted.") << "\n";
        return 130;
    }
    return result ? 1 : 0;
}

} // namespace silk
