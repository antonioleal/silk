// Silk - other package tools at work: see runningtools.h.
#include "runningtools.h"
#include "i18n.h"

#include <algorithm>
#include <cstdlib>
#include <dirent.h>
#include <fcntl.h>
#include <sys/file.h>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

namespace silk {

namespace {

std::string baseName(const std::string& p) {
    size_t s = p.rfind('/');
    return s == std::string::npos ? p : p.substr(s + 1);
}

bool isShell(const std::string& name) {
    static const std::set<std::string> shells = {"sh", "bash", "ash", "dash", "ksh", "zsh"};
    return shells.count(name) > 0;
}

bool hasAny(const std::vector<std::string>& args, const std::set<std::string>& flags) {
    for (const auto& a : args)
        if (flags.count(a)) return true;
    return false;
}

bool allDigits(const std::string& s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return isdigit(c); });
}

// The file's whole content, empty when it cannot be read.
std::string slurp(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

// /proc/PID/stat: the parent pid (field 4) and the start time in clock
// ticks after boot (field 22). The command name (field 2) may hold spaces
// and parentheses, so fields are counted after its last ')'.
bool readStat(const std::string& procDir, pid_t pid, pid_t& ppid, unsigned long long& startTicks) {
    std::string s = slurp(procDir + "/" + std::to_string(pid) + "/stat");
    size_t close = s.rfind(')');
    if (close == std::string::npos) return false;
    std::istringstream in(s.substr(close + 1));
    std::string field;
    // after ')': state(3) ppid(4) ... starttime(22)
    for (int n = 3; n <= 22 && in >> field; ++n) {
        if (n == 4) ppid = static_cast<pid_t>(std::atol(field.c_str()));
        if (n == 22) {
            startTicks = std::strtoull(field.c_str(), nullptr, 10);
            return true;
        }
    }
    return false;
}

// When the system started (/proc/stat "btime"), 0 when unknown.
time_t bootTime(const std::string& procDir) {
    std::istringstream in(slurp(procDir + "/stat"));
    std::string key;
    while (in >> key) {
        if (key == "btime") {
            long long t = 0;
            in >> t;
            return static_cast<time_t>(t);
        }
        in.ignore(1 << 20, '\n');
    }
    return 0;
}

} // namespace

std::string packageToolOf(const std::vector<std::string>& argv, std::string* command) {
    if (argv.empty()) return "";
    size_t i = 0;
    if (isShell(baseName(argv[0]))) {   // a script: "bash [-options] /usr/sbin/slackpkg ..."
        i = 1;
        while (i < argv.size() && !argv[i].empty() && argv[i][0] == '-') ++i;
        if (i >= argv.size()) return "";
    }
    const std::string tool = baseName(argv[i]);
    const std::vector<std::string> args(argv.begin() + static_cast<long>(i) + 1, argv.end());
    bool counts = false;
    if (tool == "installpkg" || tool == "upgradepkg" || tool == "removepkg" || tool == "pkgtool" ||
        tool == "sbopkg") {
        counts = true;
    } else if (tool == "slackpkg") {
        // slackpkg takes its lock except for these (core-functions.sh)
        std::string cmd;
        for (const auto& a : args)
            if (!a.empty() && a[0] != '-') {
                cmd = a;
                break;
            }
        counts = cmd != "search" && cmd != "file-search" && cmd != "help";
    } else if (tool == "slapt-get") {
        counts = hasAny(args, {"-u", "--update", "--upgrade", "--dist-upgrade", "-i", "--install", "--install-set",
                               "--remove", "--clean", "--autoclean", "--remove-obsolete"});
    } else if (tool == "slapt-src") {
        counts = hasAny(args, {"-u", "--update", "-b", "--build", "-i", "--install", "-f", "--fetch", "--clean"});
    }
    if (!counts) return "";
    if (command) {
        *command = tool;
        for (const auto& a : args) *command += " " + a;
    }
    return tool;
}

OtherTools findOtherTools(pid_t self, const std::string& procDir, const std::string& lockDir) {
    struct Proc {
        pid_t ppid = 0;
        unsigned long long start = 0;
    };
    std::map<pid_t, Proc> procs;
    std::vector<RunningTool> found;
    std::set<pid_t> slackpkgPids;   // every slackpkg, read-only ones too

    if (DIR* d = opendir(procDir.c_str())) {
        while (dirent* e = readdir(d)) {
            std::string name = e->d_name;
            if (!allDigits(name)) continue;
            pid_t pid = static_cast<pid_t>(std::atol(name.c_str()));
            Proc p;
            if (!readStat(procDir, pid, p.ppid, p.start)) continue;   // gone meanwhile
            procs[pid] = p;
            std::string raw = slurp(procDir + "/" + name + "/cmdline");
            if (raw.empty()) continue;   // kernel threads
            std::vector<std::string> argv;
            size_t pos = 0;
            while (pos < raw.size()) {
                size_t end = raw.find('\0', pos);
                if (end == std::string::npos) end = raw.size();
                argv.push_back(raw.substr(pos, end - pos));
                pos = end + 1;
            }
            std::string cmd;
            std::string tool = packageToolOf(argv, &cmd);
            if (!argv.empty()) {   // any slackpkg, for its locks
                std::vector<std::string> a = argv;
                size_t i = isShell(baseName(a[0])) ? 1 : 0;
                while (i && i < a.size() && !a[i].empty() && a[i][0] == '-') ++i;
                if (i < a.size() && baseName(a[i]) == "slackpkg") slackpkgPids.insert(pid);
            }
            if (!tool.empty()) found.push_back({pid, tool, cmd, 0});
        }
        closedir(d);
    }

    // Silk's own: self and everything descended from it.
    auto own = [&](pid_t pid) {
        for (int depth = 0; pid > 1 && depth < 64; ++depth) {
            if (pid == self) return true;
            auto it = procs.find(pid);
            if (it == procs.end()) return false;
            pid = it->second.ppid;
        }
        return false;
    };
    const time_t boot = bootTime(procDir);
    const long hz = sysconf(_SC_CLK_TCK);
    OtherTools out;
    for (auto& t : found) {
        if (own(t.pid)) continue;
        // a tool started by another tool (sbopkg -> installpkg) is shown once, as the outer one
        bool inner = false;
        for (pid_t p = procs[t.pid].ppid; p > 1 && !inner; p = procs.count(p) ? procs[p].ppid : 0)
            inner = std::any_of(found.begin(), found.end(), [p](const RunningTool& o) { return o.pid == p; });
        if (inner) continue;
        if (boot > 0 && hz > 0) t.started = boot + static_cast<time_t>(procs[t.pid].start / static_cast<unsigned long long>(hz));
        out.running.push_back(t);
    }

    // slackpkg refuses to run while any /var/lock/slackpkg.PID exists; one
    // whose slackpkg is no longer running stays until removed by hand.
    if (DIR* d = opendir(lockDir.c_str())) {
        while (dirent* e = readdir(d)) {
            std::string name = e->d_name;
            if (name.rfind("slackpkg.", 0) != 0) continue;
            std::string num = name.substr(9);
            pid_t pid = allDigits(num) ? static_cast<pid_t>(std::atol(num.c_str())) : 0;
            if (pid && slackpkgPids.count(pid)) continue;   // its slackpkg is running (listed above, or Silk's)
            out.staleLocks.push_back(lockDir + "/" + name);
        }
        closedir(d);
    }
    std::sort(out.staleLocks.begin(), out.staleLocks.end());
    std::sort(out.running.begin(), out.running.end(),
              [](const RunningTool& a, const RunningTool& b) { return a.pid < b.pid; });
    return out;
}

std::string describe(const RunningTool& t) {
    std::string s = t.command + " (" + fmt(tr("pid %d"), t.pid);
    if (t.started) {
        char buf[32];
        struct tm tmv;
        localtime_r(&t.started, &tmv);
        bool today = false;
        time_t now = time(nullptr);
        struct tm nowTm;
        localtime_r(&now, &nowTm);
        today = tmv.tm_year == nowTm.tm_year && tmv.tm_yday == nowTm.tm_yday;
        strftime(buf, sizeof buf, today ? "%H:%M" : "%Y-%m-%d %H:%M", &tmv);
        s += ", " + fmt(tr("running since %s"), buf);
    }
    return s + ")";
}

bool lockSingleInstance(const std::string& path, pid_t* other) {
    if (other) *other = 0;
    int fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0) return true;   // no lock possible: do not keep Silk from starting
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
        if (other) {
            char buf[32] = {};
            ssize_t n = pread(fd, buf, sizeof buf - 1, 0);
            if (n > 0) *other = static_cast<pid_t>(std::atol(buf));
        }
        ::close(fd);
        return false;
    }
    // ours until the process ends (the kernel releases it then, even after a crash)
    std::string pid = std::to_string(getpid()) + "\n";
    if (ftruncate(fd, 0) == 0 && pwrite(fd, pid.data(), pid.size(), 0) < 0) {
        // the pid is only shown to a second Silk; the lock holds without it
    }
    return true;
}

namespace {

// The socket's address; false when path does not fit in it.
bool unixAddress(const std::string& path, sockaddr_un& addr) {
    addr = {};
    addr.sun_family = AF_UNIX;
    if (path.empty() || path.size() >= sizeof addr.sun_path) return false;
    std::copy(path.begin(), path.end(), addr.sun_path);
    return true;
}

// Reads a line (without the newline) from fd within timeoutMs; empty on
// timeout, error or end of file.
std::string readLine(int fd, int timeoutMs) {
    std::string line;
    char c;
    while (line.size() < 64) {
        pollfd p{fd, POLLIN, 0};
        if (poll(&p, 1, timeoutMs) <= 0) return {};
        if (read(fd, &c, 1) != 1) return {};
        if (c == '\n') return line;
        line += c;
    }
    return {};
}

} // namespace

int listenShowRequests(const std::string& path) {
    sockaddr_un addr;
    if (!unixAddress(path, addr)) return -1;
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (fd < 0) return -1;
    ::unlink(path.c_str());   // left by a Silk that ended without removing it
    mode_t old = umask(0177);  // 0600: only this user may ask
    int ok = bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr);
    umask(old);
    if (ok != 0 || listen(fd, 4) != 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

bool serveShowRequest(int fd, int timeoutMs) {
    if (readLine(fd, timeoutMs) != "show") return false;
    ssize_t n = send(fd, "ok\n", 3, MSG_NOSIGNAL);
    (void)n;   // the asking Silk falls back to its message without the answer
    return true;
}

bool askToShow(const std::string& path, int timeoutMs) {
    sockaddr_un addr;
    if (!unixAddress(path, addr)) return false;
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return false;
    bool ok = connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0 && send(fd, "show\n", 5, MSG_NOSIGNAL) == 5 &&
              readLine(fd, timeoutMs) == "ok";
    ::close(fd);
    return ok;
}

} // namespace silk
