// Silk - implementation of the shared basics declared in common.h.
#include "common.h"

#include <cerrno>
#include <fcntl.h>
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
    static const std::vector<ToolId> v = {ToolId::Slackpkg, ToolId::SlaptGet, ToolId::SlaptSrc,
                                          ToolId::Sbopkg};   // the default order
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

int runAndCapture(const std::vector<std::string>& argv, std::vector<std::string>& lines) {
    if (argv.empty()) return -1;
    int fd[2];
    if (pipe(fd) != 0) return -1;
    std::vector<char*> cargv;
    for (const auto& a : argv) cargv.push_back(const_cast<char*>(a.c_str()));
    cargv.push_back(nullptr);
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
        close(fd[0]);
        close(fd[1]);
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

} // namespace silk
