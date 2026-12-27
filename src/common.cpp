// Silk - implementation of the shared basics declared in common.h.
#include "common.h"

#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

namespace silk {

namespace {
// What Silk knows about one tool: its id, its name and where its program is.
struct ToolInfo {
    ToolId id;
    const char* name;
    const char* binary;
};

// Every tool Silk knows. The paths are where Slackware and the SlackBuilds
// install them.
const ToolInfo kTools[] = {
    {ToolId::SlaptGet, "slapt-get", "/usr/sbin/slapt-get"},
    {ToolId::SlaptSrc, "slapt-src", "/usr/bin/slapt-src"},
    {ToolId::Sbopkg, "sbopkg", "/usr/sbin/sbopkg"},
    {ToolId::Slackpkg, "slackpkg", "/usr/sbin/slackpkg"},
    {ToolId::Pkgtools, "pkgtools", "/sbin/removepkg"},
};

// The entry of kTools for a tool (the first one if the id were unknown,
// which cannot happen for a valid ToolId).
const ToolInfo& info(ToolId id) {
    for (const auto& t : kTools)
        if (t.id == id) return t;
    return kTools[0];
}
} // namespace

const std::vector<ToolId>& managerTools() {
    static const std::vector<ToolId> v = {ToolId::Slackpkg, ToolId::Sbopkg, ToolId::SlaptGet,
                                          ToolId::SlaptSrc};   // the default order
    return v;
}

const char* toolName(ToolId id) { return info(id).name; }
const char* toolBinary(ToolId id) { return info(id).binary; }

bool toolFromName(const std::string& name, ToolId& out) {
    for (const auto& t : kTools)
        if (name == t.name) {
            out = t.id;
            return true;
        }
    return false;
}

bool toolAvailable(ToolId id) { return access(toolBinary(id), X_OK) == 0; }

bool isValidPackageName(const std::string& s) {
    if (s.empty() || s.size() > 200) return false;
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        bool alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (i == 0) {
            if (!(alnum || c == '_' || c == '+')) return false;
        } else if (!(alnum || c == '_' || c == '+' || c == '-' || c == '.')) {
            return false;
        }
    }
    return true;
}

bool splitPackage(const std::string& full, PkgId& p) {
    auto b = full.rfind('-');
    if (b == std::string::npos || b == 0) return false;
    auto a = full.rfind('-', b - 1);
    if (a == std::string::npos || a == 0) return false;
    auto v = full.rfind('-', a - 1);
    if (v == std::string::npos || v == 0) return false;
    p.name = full.substr(0, v);
    p.version = full.substr(v + 1, a - v - 1);
    p.arch = full.substr(a + 1, b - a - 1);
    p.build = full.substr(b + 1);
    return !p.version.empty() && !p.arch.empty() && !p.build.empty();
}

std::string stripPkgExt(const std::string& s) {
    static const char* exts[] = {".txz", ".tgz", ".tbz", ".tlz"};
    for (const char* e : exts) {
        size_t n = 4;
        if (s.size() > n && s.compare(s.size() - n, n, e) == 0) return s.substr(0, s.size() - n);
    }
    return s;
}

std::string stripAnsi(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == 0x1b) {
            if (i + 1 < s.size() && s[i + 1] == '[') {
                i += 2;
                while (i < s.size() && !(s[i] >= '@' && s[i] <= '~')) ++i;
            } else if (i + 1 < s.size()) {
                ++i;
            }
            continue;
        }
        if (c == '\b') {   // progress counters redraw themselves with backspaces
            if (!out.empty()) out.pop_back();
            continue;
        }
        if (c == '\t' || c >= 0x20 || c >= 0x80) {
            if (c != 0x7f) out += static_cast<char>(c);
        }
    }
    return out;
}

// In a forked child: closes every descriptor from 3 up, so the program run
// gets only stdin, stdout and stderr. Only async-signal-safe calls (the parent
// may have other threads). close_range() is a system call since Linux 5.9 but
// not in glibc before 2.34, hence syscall(); older kernels get the loop.
static void closeFdsFrom3(long maxFd) {
#ifdef SYS_close_range
    if (syscall(SYS_close_range, 3U, ~0U, 0U) == 0) return;
#endif
    for (long f = 3; f < maxFd; ++f) close(static_cast<int>(f));
}

int runAndCapture(const std::vector<std::string>& argv, std::vector<std::string>& lines) {
    if (argv.empty()) return -1;
    // O_CLOEXEC: a program started at the same time by another thread must
    // not inherit the write end, or the read below would wait for it to end.
    int fd[2];
    if (pipe2(fd, O_CLOEXEC) != 0) return -1;
    std::vector<char*> cargv;
    for (const auto& a : argv) cargv.push_back(const_cast<char*>(a.c_str()));
    cargv.push_back(nullptr);
    long maxFd = sysconf(_SC_OPEN_MAX);   // for the fallback loop; not safe to ask after fork
    if (maxFd < 0 || maxFd > 65536) maxFd = 65536;
    pid_t pid = fork();
    if (pid < 0) {
        close(fd[0]);
        close(fd[1]);
        return -1;
    }
    if (pid == 0) {   // the child: stdin from /dev/null, stdout and stderr into the pipe
        int devnull = open("/dev/null", O_RDONLY);
        if (devnull >= 0) dup2(devnull, STDIN_FILENO);
        dup2(fd[1], STDOUT_FILENO);
        dup2(fd[1], STDERR_FILENO);
        for (int f = 0; f <= 2; ++f) fcntl(f, F_SETFD, 0);   // in case the pipe was already 0-2
        closeFdsFrom3(maxFd);   // also the pipe and /dev/null, now on 0-2
        execv(cargv[0], cargv.data());
        _exit(127);
    }
    close(fd[1]);   // the parent reads everything, then splits it into lines
    std::string buf;
    char tmp[4096];
    ssize_t n;
    while ((n = read(fd[0], tmp, sizeof tmp)) != 0) {
        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }
        buf.append(tmp, static_cast<size_t>(n));
    }
    close(fd[0]);
    size_t start = 0, nl;
    while ((nl = buf.find('\n', start)) != std::string::npos) {
        lines.push_back(buf.substr(start, nl - start));
        start = nl + 1;
    }
    if (start < buf.size()) lines.push_back(buf.substr(start));
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t");
    return s.substr(a, b - a + 1);
}

std::string privateTempDir() { return privateTempDir(getenv("XDG_RUNTIME_DIR")); }

std::string privateTempDir(const char* runtimeDir) {
    struct stat st;
    if (runtimeDir && runtimeDir[0] == '/' && lstat(runtimeDir, &st) == 0 && S_ISDIR(st.st_mode) &&
        st.st_uid == geteuid() && (st.st_mode & 077) == 0)
        return runtimeDir;
    return "/tmp";
}

TempFile::TempFile(const std::string& prefix, const std::string& content, const std::string& dir) {
    std::string tmpl = dir + "/" + prefix + "-XXXXXX";
    int fd = mkstemp(tmpl.data());   // mode 0600: only this user can read it
    if (fd < 0) return;
    size_t done = 0;
    while (done < content.size()) {
        ssize_t n = write(fd, content.data() + done, content.size() - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        done += static_cast<size_t>(n);
    }
    if (close(fd) != 0 || done != content.size()) {
        unlink(tmpl.c_str());
        return;
    }
    m_path = tmpl;
}

TempFile::~TempFile() {
    if (!m_path.empty()) unlink(m_path.c_str());
}

} // namespace silk
