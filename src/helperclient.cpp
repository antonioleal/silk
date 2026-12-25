// Silk - HelperClient (see helperclient.h).
#include "helperclient.h"

#include <wx/event.h>

#include <atomic>
#include <cerrno>
#include <climits>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

// What the reader thread and the GUI share. owner is cleared (under mtx) when
// the HelperClient is destroyed, so a thread that outlives it never touches
// the window; alive guards callbacks already queued.
struct HelperClient::Shared {
    std::mutex mtx;
    wxEvtHandler* owner = nullptr;   // guarded by mtx; null once the client is gone
    bool alive = true;               // GUI thread only
    std::atomic<bool> finished{false};
    LineFn onLine;
    ExitFn onExit;
};

HelperClient::HelperClient(wxEvtHandler* owner, LineFn onLine, ExitFn onExit)
    : m_sh(std::make_shared<Shared>()) {
    m_sh->owner = owner;
    m_sh->onLine = std::move(onLine);
    m_sh->onExit = std::move(onExit);
}

HelperClient::~HelperClient() {
    m_sh->alive = false;
    {
        std::lock_guard<std::mutex> lk(m_sh->mtx);
        m_sh->owner = nullptr;
    }
    if (m_in >= 0) close(m_in);   // helper sees EOF, kills its child and exits
    if (m_pid > 0 && !m_sh->finished) kill(m_pid, SIGTERM);   // e.g. pkexec still authenticating
    if (m_reader.joinable()) {
        if (m_sh->finished) m_reader.join();
        else m_reader.detach();   // the thread only touches the shared state
    }
}

// The reader thread: reads the helper's output from fd, splits it into lines
// and queues each one for the GUI thread; at the end waits for the helper
// process (pid) and queues the "ended" callback.
static void readerLoop(std::shared_ptr<HelperClient::Shared> sh, int fd, pid_t pid) {
    auto postLine = [&](std::string line) {
        std::lock_guard<std::mutex> lk(sh->mtx);
        if (!sh->owner) return;
        sh->owner->CallAfter([sh, line] {
            if (sh->alive && sh->onLine) sh->onLine(line);
        });
    };
    std::string buf;
    char tmp[8192];
    for (;;) {
        ssize_t n = read(fd, tmp, sizeof tmp);
        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (n == 0) break;
        buf.append(tmp, static_cast<size_t>(n));
        size_t p;
        while ((p = buf.find('\n')) != std::string::npos) {
            postLine(buf.substr(0, p));
            buf.erase(0, p + 1);
        }
    }
    if (!buf.empty()) postLine(buf);
    close(fd);
    waitpid(pid, nullptr, 0);
    sh->finished = true;
    std::lock_guard<std::mutex> lk(sh->mtx);
    if (sh->owner)
        sh->owner->CallAfter([sh] {
            if (sh->alive && sh->onExit) sh->onExit();
        });
}

bool HelperClient::Start(std::string& error, bool checkOnly) {
    char self[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0) {
        error = "cannot determine the path of this program";
        return false;
    }
    self[n] = '\0';

    std::vector<std::string> argv;
    const char* mode = checkOnly ? "--helper-check" : "--helper";
    if (geteuid() == 0) {
        argv = {self, mode};
    } else {
        if (access("/usr/bin/pkexec", X_OK) != 0) {
            error = "pkexec (polkit) is not installed; it is needed to obtain root privileges";
            return false;
        }
        argv = {"/usr/bin/pkexec", self, mode};
    }

    int toChild[2], fromChild[2];
    if (pipe2(toChild, O_CLOEXEC) != 0) {
        error = strerror(errno);
        return false;
    }
    if (pipe2(fromChild, O_CLOEXEC) != 0) {
        error = strerror(errno);
        close(toChild[0]);
        close(toChild[1]);
        return false;
    }

    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, toChild[0], STDIN_FILENO);
    posix_spawn_file_actions_adddup2(&fa, fromChild[1], STDOUT_FILENO);
    posix_spawn_file_actions_adddup2(&fa, fromChild[1], STDERR_FILENO);

    std::vector<char*> cargv;
    for (auto& a : argv) cargv.push_back(const_cast<char*>(a.c_str()));
    cargv.push_back(nullptr);

    pid_t pid;
    int rc = posix_spawn(&pid, cargv[0], &fa, nullptr, cargv.data(), environ);
    posix_spawn_file_actions_destroy(&fa);
    close(toChild[0]);
    close(fromChild[1]);
    if (rc != 0) {
        error = std::string("cannot start helper: ") + strerror(rc);
        close(toChild[1]);
        close(fromChild[0]);
        return false;
    }
    m_pid = pid;
    m_in = toChild[1];
    m_reader = std::thread(readerLoop, m_sh, fromChild[0], pid);
    return true;
}

bool HelperClient::Send(const std::vector<std::string>& fields) {
    if (m_in < 0) return false;
    std::string s;
    for (size_t i = 0; i < fields.size(); ++i) {
        if (i) s += '\t';
        for (char c : fields[i]) s += (c == '\t' || c == '\n' || c == '\r') ? ' ' : c;
    }
    s += '\n';
    size_t off = 0;
    while (off < s.size()) {
        ssize_t n = write(m_in, s.data() + off, s.size() - off);
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        off += static_cast<size_t>(n);
    }
    return true;
}
