// Silk - the tools' configuration files Silk may edit (see configfiles.h):
// the fixed list, the checks before saving, and the hex encoding.
#include "configfiles.h"

#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

namespace silk {

namespace {

struct Entry {
    ToolId tool;
    const char* path;
    const char* description;
    bool shell;   // read by bash: syntax can be checked
};

// in the default order of the tools
const Entry kFiles[] = {
    {ToolId::Slackpkg, "/etc/slackpkg/slackpkg.conf", "slackpkg: options", true},
    {ToolId::Slackpkg, "/etc/slackpkg/mirrors", "slackpkg: the mirror to use (exactly one enabled)", false},
    {ToolId::Slackpkg, "/etc/slackpkg/blacklist", "slackpkg: packages it never upgrades or removes", false},
    {ToolId::Slackpkg, "/etc/slackpkg/slackpkgplus.conf", "slackpkg+: extra repositories, priorities, options", true},
    {ToolId::Sbopkg, "/etc/sbopkg/sbopkg.conf", "sbopkg: repository, directories, options", true},
    {ToolId::Sbopkg, "/etc/sbopkg/blacklist", "sbopkg: packages never offered for upgrade", false},
    {ToolId::SlaptGet, "/etc/slapt-get/slapt-getrc", "slapt-get: package sources, excludes, working directory", false},
    {ToolId::SlaptSrc, "/etc/slapt-get/slapt-srcrc", "slapt-src: SlackBuild sources, build directory, jobs", false},
};

// The entry of the fixed list for a path, or nullptr when it is not listed.
const Entry* find(const std::string& path) {
    for (const auto& e : kFiles)
        if (path == e.path) return &e;
    return nullptr;
}

// True when the text has an uncommented "key=..." line.
bool hasActiveKey(const std::string& content, const std::string& key) {
    std::stringstream ss(content);
    std::string l;
    while (std::getline(ss, l))
        if (trim(l).rfind(key + "=", 0) == 0) return true;
    return false;
}

} // namespace

std::vector<ToolConfigFile> toolConfigFiles() {
    std::vector<ToolConfigFile> v;
    for (const auto& e : kFiles) {
        struct stat st;
        if (toolAvailable(e.tool) && lstat(e.path, &st) == 0 && S_ISREG(st.st_mode))
            v.push_back({e.tool, e.path, e.description});
    }
    return v;
}

bool isEditableConfig(const std::string& path) { return find(path) != nullptr; }

std::vector<std::string> enabledMirrors(const std::string& content) {
    std::vector<std::string> v;
    std::stringstream ss(content);
    std::string l;
    while (std::getline(ss, l)) {
        std::string t = trim(l);
        if (t.empty() || t[0] == '#') continue;
        v.push_back(t);
    }
    return v;
}

std::vector<std::string> checkConfig(const std::string& path, const std::string& content) {
    std::vector<std::string> problems;
    const Entry* e = find(path);
    if (!e) return {"this file cannot be edited by Silk"};
    if (content.size() > kMaxConfigSize) problems.push_back("the file is larger than Silk allows (256 KB)");
    if (content.find('\0') != std::string::npos) problems.push_back("the text contains a NUL character");

    if (path == "/etc/slackpkg/mirrors") {
        auto m = enabledMirrors(content);
        if (m.empty()) problems.push_back("no mirror is enabled: slackpkg needs exactly one uncommented line");
        else if (m.size() > 1)
            problems.push_back(std::to_string(m.size()) + " mirrors are enabled: slackpkg uses exactly one");
    }
    if ((path == "/etc/slapt-get/slapt-getrc" || path == "/etc/slapt-get/slapt-srcrc") &&
        !hasActiveKey(content, "SOURCE"))
        problems.push_back("there is no SOURCE= line: nothing to install from");
    if (path == "/etc/slapt-get/slapt-getrc" && !hasActiveKey(content, "WORKINGDIR"))
        problems.push_back("there is no WORKINGDIR= line");
    if (path == "/etc/slapt-get/slapt-srcrc" && !hasActiveKey(content, "BUILDDIR"))
        problems.push_back("there is no BUILDDIR= line");

    if (e->shell) {   // bash -n: parse only, nothing is executed
        char tmpl[] = "/tmp/silk-check-XXXXXX";
        int fd = mkstemp(tmpl);
        if (fd >= 0) {
            ssize_t ignored = write(fd, content.data(), content.size());
            (void)ignored;
            close(fd);
            std::vector<std::string> out;
            // bash -n can report an error and still exit 0 (an unclosed "(" for
            // example), and says nothing about a file without errors
            if (runAndCapture({"/bin/bash", "-n", tmpl}, out) != 0 || !out.empty()) {
                std::string msg = "shell syntax error";
                for (const auto& o : out) msg += ": " + trim(o.substr(o.find(':') == std::string::npos ? 0 : o.find(':') + 1));
                problems.push_back(msg);
            }
            unlink(tmpl);
        }
    }
    return problems;
}

std::string toHex(const std::string& data) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    out.reserve(data.size() * 2);
    for (unsigned char c : data) {
        out += digits[c >> 4];
        out += digits[c & 15];
    }
    return out;
}

bool fromHex(const std::string& hex, std::string& data) {
    if (hex.size() % 2) return false;
    auto val = [](char c) {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        return -1;
    };
    data.clear();
    data.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        int hi = val(hex[i]), lo = val(hex[i + 1]);
        if (hi < 0 || lo < 0) return false;
        data += static_cast<char>(hi * 16 + lo);
    }
    return true;
}

} // namespace silk
