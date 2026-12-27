// Silk - the root helper (see helper.h for what it is and its protocol).
// Reading requests, the list of allowed actions (buildPlan), running the
// commands with a clean environment, and the actions it does itself:
// reading and writing configuration files.
#include "helper.h"
#include "common.h"
#include "newconfig.h"
#include "caches.h"
#include "configfiles.h"

#include <cctype>
#include <cerrno>
#include <cstdio>
#include <sstream>
#include <fstream>
#include <climits>
#include <cstdlib>
#include <csignal>
#include <cstring>
#include <map>
#include <poll.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>

namespace silk {

namespace {

// ---------------------------------------------------------------- I/O helpers

// Writes all of s to fd. If the GUI has gone away (the pipe is closed), the
// helper simply ends.
void writeAll(int fd, const std::string& s) {
    size_t off = 0;
    while (off < s.size()) {
        ssize_t n = write(fd, s.data() + off, s.size() - off);
        if (n < 0) {
            if (errno == EINTR) continue;
            _exit(0);   // GUI went away
        }
        off += static_cast<size_t>(n);
    }
}

// Sends one message to the GUI: "<tag> TAB <text>" on one line (line breaks
// in text become spaces).
void send(char tag, const std::string& text) {
    std::string s;
    s.reserve(text.size() + 3);
    s += tag;
    s += '\t';
    for (char c : text) s += (c == '\n' || c == '\r') ? ' ' : c;
    s += '\n';
    writeAll(STDOUT_FILENO, s);
}

// Collects the data read from a file descriptor and hands it out line by
// line. With splitCR, a carriage return also ends a line (progress
// counters), and pop() says so.
struct LineBuf {
    int fd;
    bool splitCR;
    std::string buf;
    bool eof = false;

    // Read whatever is available. Returns false on EOF/error.
    bool fill() {
        char tmp[8192];
        ssize_t n = read(fd, tmp, sizeof tmp);
        if (n < 0) {
            if (errno == EINTR || errno == EAGAIN) return true;
            eof = true;
            return false;
        }
        if (n == 0) {
            eof = true;
            return false;
        }
        buf.append(tmp, static_cast<size_t>(n));
        return true;
    }

    // byCR (optional) tells whether the line ended with a lone '\r', i.e. it
    // is a progress indicator that redraws itself.
    bool pop(std::string& line, bool* byCR = nullptr) {
        if (byCR) *byCR = false;
        size_t p = splitCR ? buf.find_first_of("\r\n") : buf.find('\n');
        if (p == std::string::npos) {
            if (eof && !buf.empty()) {
                line.swap(buf);
                buf.clear();
                return true;
            }
            return false;
        }
        size_t skip = 1;
        if (buf[p] == '\r') {
            if (p + 1 == buf.size() && !eof) return false;   // wait: may be "\r\n"
            if (p + 1 < buf.size() && buf[p + 1] == '\n') skip = 2;
            else if (byCR) *byCR = true;
        }
        line = buf.substr(0, p);
        buf.erase(0, p + skip);
        return true;
    }
};

// The fields of a request line, separated by TABs.
std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> out;
    size_t start = 0;
    for (;;) {
        size_t p = line.find('\t', start);
        out.push_back(line.substr(start, p == std::string::npos ? std::string::npos : p - start));
        if (p == std::string::npos) break;
        start = p + 1;
    }
    return out;
}

// A command line for display: the arguments separated by spaces.
std::string joinArgs(const std::vector<std::string>& v) {
    std::string s;
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += ' ';
        s += v[i];
    }
    return s;
}

// Environment sent by the GUI (ENV requests: proxies, MAKEFLAGS), passed on
// to every command.
std::map<std::string, std::string> g_guiEnv;

// ---------------------------------------------------------------- execution

// Starts a command as a new process group, with stdin from inFd, stdout and
// stderr into outFd, and a clean environment (fixed PATH, LANG=C, the proxy
// settings and MAKEFLAGS sent by the GUI, nothing else from the user). Returns its process id, or -1.
pid_t spawn(const std::vector<std::string>& argv, int inFd, int outFd) {
    std::vector<std::string> env = {
        "PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
        "HOME=/root", "USER=root", "LOGNAME=root", "SHELL=/bin/bash",
        "TERM=dumb", "LANG=C", "LC_ALL=C"};
    for (const auto& kv : g_guiEnv) env.push_back(kv.first + "=" + kv.second);

    // Use stdbuf so C programs flush output line by line into the pipe.
    std::vector<std::string> args;
    if (access("/usr/bin/stdbuf", X_OK) == 0) args = {"/usr/bin/stdbuf", "-oL", "-eL"};
    args.insert(args.end(), argv.begin(), argv.end());

    std::vector<char*> cargv, cenv;
    for (auto& a : args) cargv.push_back(const_cast<char*>(a.c_str()));
    cargv.push_back(nullptr);
    for (auto& e : env) cenv.push_back(const_cast<char*>(e.c_str()));
    cenv.push_back(nullptr);

    pid_t pid = fork();
    if (pid == 0) {
        setsid();   // own process group, so KILL reaches the whole tree
        dup2(inFd, STDIN_FILENO);
        dup2(outFd, STDOUT_FILENO);
        dup2(outFd, STDERR_FILENO);
        for (int fd = 3; fd < 1024; ++fd) close(fd);
        signal(SIGPIPE, SIG_DFL);
        if (chdir("/root") != 0 && chdir("/") != 0) _exit(126);
        execve(cargv[0], cargv.data(), cenv.data());
        _exit(127);
    }
    return pid;
}

// Runs one command, streaming output. Returns exit code; sets cancelled when
// a KILL request arrived. Exits the process if the GUI disappears.
int runStep(const std::vector<std::string>& argv, const std::string& feed, LineBuf& in,
            bool& cancelled) {
    int inP[2], outP[2];
    if (pipe2(inP, O_CLOEXEC) != 0 || pipe2(outP, O_CLOEXEC) != 0) {
        send('O', std::string("silk: pipe failed: ") + strerror(errno));
        return 1;
    }
    send('C', joinArgs(argv));
    pid_t pid = spawn(argv, inP[0], outP[1]);
    close(inP[0]);
    close(outP[1]);
    if (pid < 0) {
        close(inP[1]);
        close(outP[0]);
        send('O', std::string("silk: fork failed: ") + strerror(errno));
        return 1;
    }
    if (!feed.empty()) {
        ssize_t ignored = write(inP[1], feed.data(), feed.size());
        (void)ignored;
    }
    close(inP[1]);

    LineBuf out{outP[0], true, {}};
    bool exited = false, killedOnce = false;
    int status = 0;
    std::string line;
    for (;;) {
        pollfd fds[2] = {{outP[0], POLLIN, 0}, {in.fd, POLLIN, 0}};
        int nfds = in.eof ? 1 : 2;
        int r = poll(fds, nfds, 200);
        if (r < 0 && errno != EINTR) break;

        if (r > 0 && (fds[0].revents & (POLLIN | POLLHUP | POLLERR))) {
            out.fill();
            bool progress;
            while (out.pop(line, &progress)) {
                if (!progress) send('O', line);
                else if (!line.empty()) send('P', line);   // progress redraw: not logged
            }
            // Unfinished line redrawn with backspaces (slapt-src downloads):
            // show its current state as progress until the line is complete.
            if (!out.eof && out.buf.find('\b') != std::string::npos) send('P', out.buf);
            if (out.eof) break;
        }
        if (r > 0 && nfds == 2 && (fds[1].revents & (POLLIN | POLLHUP | POLLERR))) {
            in.fill();
            // Act on KILL now; keep any other complete request for later.
            std::string keep;
            size_t start = 0, nl;
            while ((nl = in.buf.find('\n', start)) != std::string::npos) {
                std::string req = in.buf.substr(start, nl - start);
                if (req == "KILL") {
                    cancelled = true;
                    kill(-pid, killedOnce ? SIGKILL : SIGTERM);
                    killedOnce = true;
                    send('O', "silk: interrupted by user");
                } else {
                    keep += req + '\n';
                }
                start = nl + 1;
            }
            in.buf = keep + in.buf.substr(start);
            if (in.eof) {   // GUI closed: stop everything and leave
                kill(-pid, SIGKILL);
                waitpid(pid, nullptr, 0);
                _exit(0);
            }
        }
        if (!exited && waitpid(pid, &status, WNOHANG) == pid) exited = true;
        // Child is gone but a daemon it started may keep the pipe open:
        // stop once no more output arrives.
        if (exited && r == 0) break;
    }
    close(outP[0]);
    if (!exited) waitpid(pid, &status, 0);
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
    return 1;
}

} // namespace

// See helper.h. Without keepOwner the result belongs to root:root and keeps
// the old mode without group/other write permission (0644 for a new file).
int writeConfigFile(const std::string& path, const std::string& content, std::string& msg,
                    const std::string& backupSuffix, bool keepOwner) {
    struct stat st;
    bool exists = lstat(path.c_str(), &st) == 0;
    if (exists && !S_ISREG(st.st_mode)) {
        msg = "silk: " + path + " is not a regular file (symbolic link?); not written";
        return 1;
    }
    std::string dir = path.substr(0, path.rfind('/'));
    char real[PATH_MAX];
    if (!realpath(dir.c_str(), real) || dir != real) {
        msg = "silk: the directory " + dir + " is missing or a symbolic link; not written";
        return 1;
    }
    // a merged file keeps its owner and mode; other files become root:root
    // without group/other write
    mode_t mode = exists ? (keepOwner ? (st.st_mode & 07777) : (st.st_mode & 0755)) : 0644;
    uid_t uid = keepOwner && exists ? st.st_uid : 0;
    gid_t gid = keepOwner && exists ? st.st_gid : 0;

    auto writeAll = [](int fd, const std::string& data) {
        size_t off = 0;
        while (off < data.size()) {
            ssize_t n = write(fd, data.data() + off, data.size() - off);
            if (n < 0) {
                if (errno == EINTR) continue;
                return false;
            }
            off += static_cast<size_t>(n);
        }
        return true;
    };
    auto writeTemp = [&](const std::string& target, const std::string& data, std::string& tmp) {
        std::string name = target + ".silk-XXXXXX";
        std::vector<char> buf(name.begin(), name.end());
        buf.push_back('\0');
        int fd = mkstemp(buf.data());
        if (fd < 0) return false;
        tmp = buf.data();
        bool ok = writeAll(fd, data) && fchown(fd, uid, gid) == 0 && fchmod(fd, mode) == 0 && fsync(fd) == 0;
        close(fd);
        if (!ok) unlink(tmp.c_str());
        return ok;
    };

    std::string backup;
    if (exists) {   // keep the previous version
        std::ifstream in(path, std::ios::binary);
        std::stringstream old;
        old << in.rdbuf();
        std::string tmp;
        if (!in || !writeTemp(path + backupSuffix, old.str(), tmp) ||
            rename(tmp.c_str(), (path + backupSuffix).c_str()) != 0) {
            msg = "silk: could not make the backup " + path + backupSuffix + "; not written";
            return 1;
        }
        backup = " (previous version kept as " + path + backupSuffix + ")";
    }
    std::string tmp;
    if (!writeTemp(path, content, tmp) || rename(tmp.c_str(), path.c_str()) != 0) {
        msg = std::string("silk: could not write ") + path + ": " + strerror(errno);
        return 1;
    }
    char m[8];
    std::snprintf(m, sizeof m, "%04o", static_cast<unsigned>(mode));
    msg = "saved " + path + (keepOwner ? ", mode " : ", root:root ") + m + backup;
    return 0;
}

// ---------------------------------------------------------------- whitelist

namespace {

// True when something (file, directory, link) exists at p.
bool exists(const std::string& p) {
    struct stat st;
    return lstat(p.c_str(), &st) == 0;
}

} // namespace

bool isPlainNewFile(const std::string& p) {
    if (p.size() < 5 || p.compare(p.size() - 4, 4, ".new") != 0) return false;
    struct stat st;
    if (lstat(p.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) return false;
    char real[PATH_MAX];
    if (!realpath(p.c_str(), real) || p != real) return false;
    // the current file, if present, must not be a symlink either
    const std::string cur = p.substr(0, p.size() - 4);
    if (lstat(cur.c_str(), &st) == 0 && !S_ISREG(st.st_mode)) return false;
    return true;
}

namespace {

// A .new file the helper may act on: allowed name and location
// (isNewConfigPath), and a plain file (isPlainNewFile).
bool isSafeNewConfig(const std::string& p) { return isNewConfigPath(p) && isPlainNewFile(p); }

} // namespace

const ToolPackage* toolPackage(const std::string& name, const std::string& release, const std::string& arch) {
    // sbopkg is not on SlackBuilds.org: its own release package. slackpkg is
    // Slackware's own, one package per release and machine; -current's is
    // replaced when Slackware rebuilds it, and then its download fails here
    // until the entry is updated. A new package needs its file name,
    // address and SHA-256 here.
    static const ToolPackage kPackages[] = {
        {"sbopkg", nullptr, nullptr, "sbopkg-0.38.3-noarch-1_wsr.tgz",
         "https://github.com/sbopkg/sbopkg/releases/download/0.38.3/sbopkg-0.38.3-noarch-1_wsr.tgz",
         "b8de23f069ee48800e198007ba25df25bfa8f92ff5705e852b1b1cab58523355"},
        {"slackpkg", "15.0", "x86_64", "slackpkg-15.0.10-noarch-1.txz",
         "https://mirrors.slackware.com/slackware/slackware64-15.0/slackware64/ap/slackpkg-15.0.10-noarch-1.txz",
         "817bd8cafb92719a82c47547d461efca8dae043640a3d431a8e89538550ae41f"},
        {"slackpkg", "15.0", "x86", "slackpkg-15.0.10-noarch-1.txz",
         "https://mirrors.slackware.com/slackware/slackware-15.0/slackware/ap/slackpkg-15.0.10-noarch-1.txz",
         "c82b4eb80b3a72bd5fd0e3870fd4619f5516cd103dee13b94242be19513a6186"},
        {"slackpkg", "current", "x86_64", "slackpkg-16.0.1-noarch-3.txz",
         "https://mirrors.slackware.com/slackware/slackware64-current/slackware64/ap/slackpkg-16.0.1-noarch-3.txz",
         "0b3d40bfc95d294307c61932125e7d5745f43602a585d81931aa2e03951745c8"},
        {"slackpkg", "current", "x86", "slackpkg-16.0.1-noarch-3.txz",
         "https://mirrors.slackware.com/slackware/slackware-current/slackware/ap/slackpkg-16.0.1-noarch-3.txz",
         "345102e0ccbd4b89f0dbd02702e28598354239707b5e9b7ad9240fc18924c607"},
    };
    for (const auto& p : kPackages)
        if (name == p.name && (!p.release || release == p.release) && (!p.arch || arch == p.arch)) return &p;
    return nullptr;
}

const ToolPackage* toolPackage(const std::string& name) {
    std::ifstream sv("/etc/slackware-version");
    std::string line, release;
    std::getline(sv, line);
    while (!line.empty() && isspace(static_cast<unsigned char>(line.back()))) line.pop_back();
    if (line == "Slackware 15.0") release = "15.0";
    else if (line.size() > 10 && line.compare(0, 10, "Slackware ") == 0 && line.back() == '+') release = "current";
    struct utsname u;
    std::string arch;
    if (uname(&u) == 0) {
        std::string m = u.machine;
        if (m == "x86_64") arch = "x86_64";
        else if (m.size() == 4 && m[0] == 'i' && m.compare(2, 2, "86") == 0) arch = "x86";
    }
    return toolPackage(name, release, arch);
}

bool buildPlan(const std::string& toolStr, const std::string& action,
               const std::vector<std::string>& args, Plan& plan, std::string& err) {
    ToolId tool;
    if (!toolFromName(toolStr, tool)) {
        err = "unknown tool '" + toolStr + "'";
        return false;
    }
    if (args.size() > 1000) {
        err = "too many arguments";
        return false;
    }
    // Writing a tool's configuration file: an exact path from the fixed list
    // and the new contents, hex encoded (the protocol is line based).
    if (action == "write-config") {
        plan = Plan();
        if (tool != ToolId::Pkgtools || args.size() != 2) {
            err = "wrong arguments for write-config";
            return false;
        }
        if (!isEditableConfig(args[0])) {
            err = "'" + args[0] + "' is not a configuration file Silk may write";
            return false;
        }
        if (args[1].size() > 2 * kMaxConfigSize || !fromHex(args[1], plan.writeContent)) {
            err = "invalid or too large contents";
            return false;
        }
        plan.writePath = args[0];
        return true;
    }

    // Merging a .new file: its path and the merged contents (hex). The
    // current file is replaced (kept as .orig) and the .new file removed.
    if (action == "config-merge") {
        plan = Plan();
        if (tool != ToolId::Pkgtools || args.size() != 2) {
            err = "wrong arguments for config-merge";
            return false;
        }
        if (!isSafeNewConfig(args[0])) {
            err = "not an allowed .new configuration file: '" + args[0] + "'";
            return false;
        }
        if (args[1].size() > 2 * kMaxConfigSize || !fromHex(args[1], plan.writeContent)) {
            err = "invalid or too large contents";
            return false;
        }
        plan.writePath = args[0].substr(0, args[0].size() - 4);
        plan.backupSuffix = ".orig";
        plan.keepOwner = true;
        plan.removeAfter = args[0];
        return true;
    }

    // Configuration-file actions take paths of .new files; everything else
    // takes package names.
    const bool configAction = action.rfind("config-", 0) == 0;
    for (const auto& a : args) {
        if (configAction) {
            if (!isSafeNewConfig(a)) {
                err = "not an allowed .new configuration file: '" + a + "'";
                return false;
            }
        } else if (!isValidPackageName(a)) {
            err = "invalid package name '" + a + "'";
            return false;
        }
    }

    const std::string bin = toolBinary(tool);
    auto needArgs = [&](size_t min, size_t max) {
        if (args.size() < min || args.size() > max) {
            err = "wrong number of arguments for " + action;
            return false;
        }
        return true;
    };
    auto withArgs = [&](std::vector<std::string> v) {
        v.insert(v.end(), args.begin(), args.end());
        return v;
    };
    plan = Plan();

    switch (tool) {
    case ToolId::SlaptGet:
        if (action == "refresh" && needArgs(0, 0)) plan.steps = {{bin, "--update"}};
        else if (action == "upgrades" && needArgs(0, 0)) plan.steps = {{bin, "--upgrade", "--simulate"}};
        else if (action == "search" && needArgs(1, 1)) plan.steps = {withArgs({bin, "--search"})};
        else if ((action == "install" || action == "upgrade") && needArgs(1, 1000))
            plan.steps = {withArgs({bin, "-y", "--install"})};
        else if (action == "reinstall" && needArgs(1, 1000))
            plan.steps = {withArgs({bin, "-y", "--install", "--reinstall"})};
        break;
    case ToolId::SlaptSrc:
        if (action == "refresh" && needArgs(0, 0)) plan.steps = {{bin, "--update"}};
        else if (action == "list" && needArgs(0, 0)) plan.steps = {{bin, "--list"}};
        else if (action == "search" && needArgs(1, 1)) plan.steps = {withArgs({bin, "--search"})};
        else if ((action == "install" || action == "upgrade") && needArgs(1, 1000))
            plan.steps = {withArgs({bin, "-y", "--install"})};
        // the user skipped a missing dependency: slapt-src must not look for
        // dependencies (-n); Silk lists the ones to build, in build order
        else if ((action == "install-nodep" || action == "upgrade-nodep") && needArgs(1, 1000))
            plan.steps = {withArgs({bin, "-y", "-n", "--install"})};
        break;
    case ToolId::Sbopkg:
        if (action == "refresh" && needArgs(0, 0)) {
            plan.steps = {{bin, "-r"}};
            // A new sbopkg asks once whether to create its directories,
            // "(C)reate or (A)bort?", and asks again forever on no answer.
            plan.feed = "C\n";
        } else if (action == "upgrades" && needArgs(0, 0)) plan.steps = {{bin, "-c"}};
        else if (action == "search" && needArgs(1, 1)) plan.steps = {withArgs({bin, "-g"})};
        else if ((action == "install" || action == "upgrade") && needArgs(1, 1000)) {
            std::string list;
            for (const auto& a : args) list += (list.empty() ? "" : " ") + a;
            plan.steps = {{bin, "-B", "-e", "continue", "-i", list}};
        }
        break;
    case ToolId::Slackpkg: {
        const std::vector<std::string> base = {bin, "-dialog=off", "-batch=on"};
        auto cmd = [&](std::initializer_list<std::string> extra, bool addArgs) {
            std::vector<std::string> v = base;
            v.insert(v.end(), extra);
            if (addArgs) v.insert(v.end(), args.begin(), args.end());
            return v;
        };
        // After an install/upgrade slackpkg asks what to do with .new config
        // files. In batch mode (slackpkg 15.0.10, 16.0.1) it uses the default answer,
        // which is not a valid choice, so the old files are kept; the "K"
        // below covers versions that read the answer from stdin instead.
        plan.feed = "K\n";
        if (action == "refresh" && needArgs(0, 0)) plan.steps = {cmd({"-default_answer=y", "update"}, false)};
        else if (action == "upgrades" && needArgs(0, 0))
            plan.steps = {cmd({"-default_answer=n", "upgrade-all"}, false)};
        else if (action == "newpkgs" && needArgs(0, 0))
            plan.steps = {cmd({"-default_answer=n", "install-new"}, false)};
        else if (action == "search" && needArgs(1, 1)) plan.steps = {cmd({"search"}, true)};
        else if (action == "install" && needArgs(1, 1000))
            plan.steps = {cmd({"-default_answer=y", "install"}, true)};
        else if (action == "upgrade" && needArgs(1, 1000))
            plan.steps = {cmd({"-default_answer=y", "upgrade"}, true)};
        else if (action == "reinstall" && needArgs(1, 1000))
            plan.steps = {cmd({"-default_answer=y", "reinstall"}, true)};
        break;
    }
    case ToolId::Pkgtools:
        if (action == "remove" && needArgs(1, 1000)) {
            plan.steps = {withArgs({"/sbin/removepkg"})};
        } else if (action == "install-tool" && needArgs(1, 1)) {
            // A package manager Silk can install from a fixed address. The
            // GUI only names it: the address and the SHA-256 of the file are
            // fixed here, and nothing is installed unless the file matches.
            const ToolPackage* tp = toolPackage(args[0]);
            if (!tp) {
                err = "no package to install for '" + args[0] + "' on this system";
                return false;
            }
            const std::string dir = "/var/cache/silk", file = dir + "/" + tp->file;
            plan.steps = {{"/bin/mkdir", "-p", "-m", "0700", dir},
                          {"/bin/rm", "-f", file},
                          {"/usr/bin/curl", "-fsSL", "--proto", "=https", "--proto-redir", "=https", "-o", file, tp->url},
                          {"/bin/sha256sum", "-c", "-"},
                          {"/sbin/upgradepkg", "--install-new", file},
                          {"/bin/rm", "-f", file}};
            plan.feed = std::string(tp->sha256) + "  " + file + "\n";   // read by sha256sum -c -
            plan.stopOnError = true;
        } else if (action == "config-diff" && needArgs(1, 1)) {
            const std::string cur = args[0].substr(0, args[0].size() - 4);
            plan.steps = {{"/usr/bin/diff", "-u", exists(cur) ? cur : "/dev/null", args[0]}};
        } else if (action == "config-overwrite" && needArgs(1, 200)) {
            // Like slackpkg's "Overwrite": keep the current file as .orig,
            // then put the new one in place. Stop at the first failure so a
            // file is never replaced without its backup.
            for (const auto& n : args) {
                const std::string cur = n.substr(0, n.size() - 4);
                // --remove-destination: an existing .orig (even a symlink) is
                // removed first, so the copy never writes through a link
                if (exists(cur)) plan.steps.push_back({"/bin/cp", "-p", "--remove-destination", cur, cur + ".orig"});
                plan.steps.push_back({"/bin/mv", "-f", n, cur});
            }
            plan.stopOnError = true;
        } else if (action == "config-read" && needArgs(1, 1)) {
            plan.readPath = args[0];   // checked above like every .new path
        } else if (action == "config-remove" && needArgs(1, 200)) {
            plan.steps = {withArgs({"/bin/rm", "-f"})};
        } else if (action == "clean-cache" && needArgs(1, 6)) {
            // The directories come from the tools' configuration, read here as
            // root; the GUI only names which caches to clean.
            for (const auto& a : args) {
                CacheKind kind;
                std::vector<std::string> argv;
                if (!cacheKindFromName(a, kind)) {
                    err = "unknown cache '" + a + "'";
                    return false;
                }
                if (!cleanCommand(kind, argv, err)) return false;
                plan.steps.push_back(argv);
            }
        }
        break;
    }

    if (plan.steps.empty() && plan.readPath.empty()) {
        if (err.empty()) err = "action '" + action + "' is not supported by " + toolStr;
        return false;
    }
    return true;
}

bool isCheckAction(const std::string& tool, const std::string& action, const std::vector<std::string>& args) {
    ToolId id;
    if (!toolFromName(tool, id) || id == ToolId::Pkgtools || !args.empty()) return false;
    return action == "refresh" || action == "upgrades" || action == "list" || action == "newpkgs";
}

int runHelper(bool checkOnly) {
    if (geteuid() != 0) {
        fprintf(stderr, "silk --helper must run as root (it is started through pkexec)\n");
        return 1;
    }
    signal(SIGPIPE, SIG_IGN);
    umask(022);
    send('R', "ready");

    LineBuf in{STDIN_FILENO, false, {}};
    std::string line;
    for (;;) {
        while (in.pop(line)) {
            auto f = splitTabs(line);
            if (f.empty()) continue;
            if (f[0] == "QUIT") return 0;
            if (f[0] == "ENV" && f.size() == 3 && allowedEnv(f[1], f[2])) {
                if (f[2].empty()) g_guiEnv.erase(f[1]);
                else g_guiEnv[f[1]] = f[2];
                continue;
            }
            if (f[0] != "RUN" || f.size() < 3) continue;

            Plan plan;
            std::string err;
            std::vector<std::string> args(f.begin() + 3, f.end());
            if (checkOnly && !isCheckAction(f[1], f[2], args)) {
                send('O', "silk: request refused: the check-only helper only refreshes and lists updates");
                send('X', "2");
                continue;
            }
            if (!buildPlan(f[1], f[2], args, plan, err)) {
                send('O', "silk: request refused: " + err);
                send('X', "2");
                continue;
            }
            int code = 0;
            if (!plan.readPath.empty()) {   // send a .new file and its current file back
                send('C', "read " + plan.readPath);
                code = 0;
                const std::string files[2] = {plan.readPath.substr(0, plan.readPath.size() - 4), plan.readPath};
                const char* names[2] = {"current", "new"};
                for (int i = 0; i < 2; ++i) {
                    std::ifstream in(files[i], std::ios::binary);
                    if (!in) {
                        if (i == 0) continue;   // no current file: nothing to send
                        send('O', "silk: cannot read " + files[i]);
                        code = 1;
                        break;
                    }
                    std::stringstream ss;
                    ss << in.rdbuf();
                    if (ss.str().size() > kMaxConfigSize) {
                        send('O', "silk: " + files[i] + " is too large");
                        code = 1;
                        break;
                    }
                    send('D', std::string(names[i]) + " " + toHex(ss.str()));
                    send('O', "read " + files[i] + " (" + std::to_string(ss.str().size()) + " bytes)");
                }
                send('X', std::to_string(code));
                continue;
            }
            if (!plan.writePath.empty()) {
                send('C', "write " + plan.writePath);
                std::string msg;
                code = writeConfigFile(plan.writePath, plan.writeContent, msg, plan.backupSuffix, plan.keepOwner);
                send('O', msg);
                if (code == 0 && !plan.removeAfter.empty()) {
                    if (unlink(plan.removeAfter.c_str()) == 0) send('O', "removed " + plan.removeAfter);
                    else send('O', "silk: could not remove " + plan.removeAfter + ": " + strerror(errno));
                }
                send('X', std::to_string(code));
                continue;
            }
            bool cancelled = false;
            for (const auto& step : plan.steps) {
                int c = runStep(step, plan.feed, in, cancelled);
                if (c != 0) code = c;
                if (cancelled) {
                    code = 130;
                    break;
                }
                if (c != 0 && plan.stopOnError) {
                    send('O', "silk: stopped after a failed step");
                    break;
                }
            }
            send('X', std::to_string(code));
        }
        if (in.eof) return 0;
        pollfd p = {STDIN_FILENO, POLLIN, 0};
        if (poll(&p, 1, -1) < 0 && errno != EINTR) return 1;
        in.fill();
    }
}

bool allowedEnv(const std::string& name, const std::string& value) {
    static const char* proxies[] = {"http_proxy", "https_proxy", "ftp_proxy", "no_proxy",
                                    "HTTP_PROXY", "HTTPS_PROXY", "FTP_PROXY", "NO_PROXY"};
    for (const char* n : proxies)
        if (name == n) return true;
    if (name != "MAKEFLAGS") return false;
    if (value.empty()) return true;   // unset
    // "-jN" only, N from 1 to 256: nothing else reaches make as root
    if (value.size() < 3 || value.size() > 5 || value.compare(0, 2, "-j") != 0 || value[2] == '0') return false;
    for (size_t i = 2; i < value.size(); ++i)
        if (!isdigit(static_cast<unsigned char>(value[i]))) return false;
    return std::stoi(value.substr(2)) <= 256;
}

} // namespace silk
