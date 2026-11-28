// Silk - the activity log (see activitylog.h): writing timestamped entries,
// keeping the file private, and rotating it by size.
#include "activitylog.h"
#include "common.h"

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sstream>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef SILK_VERSION
#define SILK_VERSION "2.0.0"
#endif

namespace silk {
namespace activity {

namespace {

FILE* g_file = nullptr;
std::string g_path;

// Where the log lives: $XDG_STATE_HOME/silk, by default ~/.local/state/silk.
std::string stateDir() {
    const char* xdg = getenv("XDG_STATE_HOME");
    if (xdg && *xdg) return std::string(xdg) + "/silk";
    const char* home = getenv("HOME");
    return std::string(home ? home : "/tmp") + "/.local/state/silk";
}

// Creates dir and its parents (mode 0700); existing ones are left as they are.
void makeDirs(const std::string& dir) {
    std::string cur;
    std::stringstream ss(dir);
    std::string part;
    while (std::getline(ss, part, '/')) {
        if (part.empty()) continue;
        cur += "/" + part;
        mkdir(cur.c_str(), 0700);   // existing directories are fine
    }
}

// The current local time as "YYYY-MM-DD HH:MM:SS.mmm".
std::string timestamp() {
    using namespace std::chrono;
    auto now = system_clock::now();
    std::time_t t = system_clock::to_time_t(now);
    int ms = static_cast<int>(duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000);
    char buf[40];
    std::strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    char out[48];
    std::snprintf(out, sizeof out, "%s.%03d", buf, ms);
    return out;
}

// Opens the log for appending, created private (0600) and kept private
// even if it was created otherwise.
FILE* openPrivate(const std::string& path) {
    int fd = ::open(path.c_str(), O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0600);
    if (fd < 0) return nullptr;
    fchmod(fd, 0600);
    FILE* f = fdopen(fd, "a");
    if (!f) close(fd);
    return f;
}

// After a write: when the log has grown beyond kMaxSize, rotates the files
// and continues in a new, private silk.log.
void reopenIfLarge() {
    if (!g_file) return;
    long size = ftell(g_file);
    if (size < 0 || static_cast<std::size_t>(size) < kMaxSize) return;
    fclose(g_file);
    rotate(g_path, kKeep);
    g_file = openPrivate(g_path);   // the new file must be private too
}

} // namespace

std::string path() {
    if (g_path.empty()) g_path = stateDir() + "/silk.log";
    return g_path;
}

void rotate(const std::string& base, int keep) {
    std::remove((base + "." + std::to_string(keep)).c_str());
    for (int i = keep - 1; i >= 1; --i)
        std::rename((base + "." + std::to_string(i)).c_str(), (base + "." + std::to_string(i + 1)).c_str());
    std::rename(base.c_str(), (base + ".1").c_str());
}

void open(const std::string& mode) {
    if (g_file) return;
    path();
    makeDirs(stateDir());
    struct stat st;
    if (stat(g_path.c_str(), &st) == 0 && static_cast<std::size_t>(st.st_size) >= kMaxSize) rotate(g_path, kKeep);
    g_file = openPrivate(g_path);   // package names and paths: keep it private
    if (!g_file) return;
    write("SESSION", "---- Silk " SILK_VERSION " started (" + mode + "), pid " + std::to_string(getpid()) +
                         ", uid " + std::to_string(getuid()) + " ----");
}

void write(const std::string& kind, const std::string& text) {
    if (!g_file) return;
    std::string ts = timestamp();
    std::stringstream ss(text);
    std::string line;
    bool any = false;
    while (std::getline(ss, line)) {
        any = true;
        std::fprintf(g_file, "%s [%s] %s\n", ts.c_str(), kind.c_str(), line.c_str());
    }
    if (!any) std::fprintf(g_file, "%s [%s]\n", ts.c_str(), kind.c_str());
    std::fflush(g_file);
    reopenIfLarge();
}

} // namespace activity
} // namespace silk
