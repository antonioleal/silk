// Silk - finding the .new configuration files that packages installed
// (see newconfig.h).
#include "newconfig.h"

#include <algorithm>
#include <filesystem>
#include <sys/stat.h>

namespace silk {

namespace fs = std::filesystem;

namespace {

const char* kRoots[] = {"/etc/", "/var/yp/", "/usr/share/vim/"};

// Never offered, as in slackpkg's looknew()
const char* kExcluded[] = {"rc.inet1.conf.new", "rc.wireless.conf.new", "group.new",
                           "passwd.new",        "shadow.new",           "gshadow.new"};

bool hasPrefix(const std::string& s, const std::string& p) { return s.compare(0, p.size(), p) == 0; }

} // namespace

bool isNewConfigPath(const std::string& p) {
    if (p.size() > 4096 || p.size() < 5 || p.compare(p.size() - 4, 4, ".new") != 0) return false;
    bool rooted = false;
    for (const char* r : kRoots)
        if (hasPrefix(p, r) && p.size() > std::string(r).size() + 4) rooted = true;
    if (!rooted) return false;
    for (unsigned char c : p) {
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' ||
                  c == '.' || c == '_' || c == '-' || c == '+' || c == '@';
        if (!ok) return false;
    }
    if (p.find("//") != std::string::npos || p.find("/./") != std::string::npos ||
        p.find("/../") != std::string::npos)
        return false;
    std::string base = p.substr(p.rfind('/') + 1);
    if (base == ".new") return false;
    for (const char* e : kExcluded)
        if (base == e) return false;
    return true;
}

std::vector<NewConfig> findNewConfigs(time_t newerThan) {
    std::vector<NewConfig> out;
    for (const char* root : kRoots) {
        std::error_code ec;
        std::string dir(root);
        dir.pop_back();
        for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
             !ec && it != end; it.increment(ec)) {
            std::string path = it->path().string();
            if (!isNewConfigPath(path)) continue;
            struct stat st;
            if (lstat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode)) continue;
            // ctime, not mtime: installpkg keeps the file times from the
            // package, but the change time is set when the file is installed
            // (slackpkg's ONLY_NEW_DOTNEW uses -cnewer for the same reason).
            if (st.st_ctime < newerThan) continue;
            NewConfig n;
            n.path = path;
            n.current = path.substr(0, path.size() - 4);
            struct stat cur;
            n.currentExists = lstat(n.current.c_str(), &cur) == 0;
            n.installed = st.st_ctime;
            out.push_back(n);
        }
    }
    std::sort(out.begin(), out.end(), [](const NewConfig& a, const NewConfig& b) { return a.path < b.path; });
    return out;
}

} // namespace silk
