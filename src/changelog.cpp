// Silk - the changelogs of pending updates (see changelog.h).
#include "changelog.h"
#include "slackbuilds.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>

namespace silk {

namespace fs = std::filesystem;

namespace {

std::vector<std::string> readLines(const std::string& path) {
    std::vector<std::string> v;
    std::ifstream f(path);
    std::string l;
    while (std::getline(f, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        v.push_back(l);
    }
    return v;
}

bool isSeparator(const std::string& l) { return l.rfind("+--", 0) == 0; }

// "category/name" or "path/name-version-arch-build.txz" at the start of an
// unindented line, followed by ":" and a space (or the end of the line).
// Output: item filled. Returns false for any other line.
bool parseItemLine(const std::string& l, ChangeItem& item) {
    if (l.empty() || std::isspace(static_cast<unsigned char>(l[0]))) return false;
    size_t colon = l.find(':');
    if (colon == std::string::npos || colon == 0) return false;
    if (colon + 1 < l.size() && l[colon + 1] != ' ' && l[colon + 1] != '\t') return false;
    std::string path = l.substr(0, colon);
    if (path.find_first_of(" \t") != std::string::npos) return false;
    size_t slash = path.rfind('/');
    if (slash == std::string::npos || slash + 1 == path.size()) return false;   // no path, or a directory
    std::string last = path.substr(slash + 1);
    PkgId id;
    std::string base = stripPkgExt(last);
    if (base != last && splitPackage(base, id)) {   // a package file
        item.name = id.name;
        item.id = base;
    } else if (path.find('/') == slash) {   // "category/name": one level, SBo
        item.name = last;
        item.id.clear();
    } else {
        return false;
    }
    item.text = trim(l);
    return true;
}

// The version an SBo item names ("Updated for version 3.5.6."), or "".
std::string sboVersion(const std::string& text) {
    size_t p = text.find("version ");
    if (p == std::string::npos) return "";
    p += 8;
    size_t e = p;
    while (e < text.size() && !std::isspace(static_cast<unsigned char>(text[e]))) ++e;
    std::string v = text.substr(p, e - p);
    while (!v.empty() && (v.back() == '.' || v.back() == ',' || v.back() == ')' || v.back() == ';')) v.pop_back();
    if (v.empty() || !std::isdigit(static_cast<unsigned char>(v[0]))) return "";
    return v;
}

// True when item is newer than the installed "version-arch-build" (true when
// that cannot be told: the item names no version).
bool newerThanInstalled(const ChangeItem& item, const std::string& installed) {
    if (!item.id.empty()) return supersedes(versionOf(item.id), installed);
    std::string v = sboVersion(item.text);
    if (v.empty()) return true;
    PkgId inst;
    std::string instVersion = splitPackage("x-" + installed, inst) ? inst.version : installed;
    return compareVersions(v, instVersion) > 0;
}

// The first part of a package name: "kernel" for "kernel-generic".
std::string stemOf(const std::string& name) { return name.substr(0, name.find('-')); }

// True when two packages listed together are parts of one update: the same
// stem (kernel-generic and kernel-headers, openssl and openssl-solibs, vim
// and vim-gvim), or one name holds the other's stem (aaa_glibc-solibs and
// glibc). Packages that are only listed one after the other (l/zstd, then
// n/net-snmp with its own text) are not.
bool related(const ChangeItem& a, const ChangeItem& b) {
    std::string sa = stemOf(a.name), sb = stemOf(b.name);
    if (sa == sb) return true;
    if (sb.size() >= 4 && a.name.find(sb) != std::string::npos) return true;
    return sa.size() >= 4 && b.name.find(sa) != std::string::npos;
}

} // namespace

ChangeLog parseChangeLog(const Lines& lines) {
    ChangeLog log;
    ChangeEntry entry;
    bool haveDate = false;
    size_t groupStart = 0;     // first item of the group the indented text belongs to
    bool lastWasItem = false;  // a new item after text starts a new group
    bool inText = false;       // indented text belongs to the current group
    std::vector<bool> hasText;   // per item of the entry: indented text followed it
    auto finish = [&] {
        // A related package with no text of its own right after one with
        // text is part of that update: openssl, its text, then openssl-solibs.
        for (size_t i = 1; i < entry.items.size(); ++i) {
            ChangeItem& prev = entry.items[i - 1];
            ChangeItem& cur = entry.items[i];
            if (hasText[i] || !hasText[i - 1] || !related(prev, cur)) continue;
            size_t nl = prev.text.find('\n');
            if (nl == std::string::npos) continue;
            cur.text += prev.text.substr(nl);
            cur.security = prev.security;
            hasText[i] = true;
        }
        hasText.clear();
        if (haveDate || !entry.items.empty()) log.push_back(std::move(entry));
        entry = ChangeEntry();
        haveDate = false;
        groupStart = 0;
        lastWasItem = false;
        inText = false;
    };
    for (const auto& l : lines) {
        if (isSeparator(l)) {
            finish();
            continue;
        }
        if (trim(l).empty()) continue;
        if (!haveDate) {   // the first line of an entry is its date
            entry.date = trim(l);
            haveDate = true;
            continue;
        }
        ChangeItem item;
        if (parseItemLine(l, item)) {
            // A group: related packages listed together; the text after it
            // is about all of them (the kernel packages).
            if (!lastWasItem || !related(entry.items.back(), item)) groupStart = entry.items.size();
            entry.items.push_back(item);
            hasText.push_back(false);
            lastWasItem = true;
            inText = true;
            continue;
        }
        lastWasItem = false;
        if (std::isspace(static_cast<unsigned char>(l[0])) && inText) {
            std::string t = l;
            while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back()))) t.pop_back();
            for (size_t i = groupStart; i < entry.items.size(); ++i) {
                hasText[i] = true;
                entry.items[i].text += "\n" + t;
                if (t.find("(* Security fix *)") != std::string::npos) entry.items[i].security = true;
            }
        } else {
            inText = false;   // free text of the entry: not about the packages above
        }
    }
    finish();
    return log;
}

std::vector<PackageChange> changesFor(const ChangeLog& log, const std::string& name, const std::string& installed,
                                      size_t max) {
    std::vector<PackageChange> out;
    for (const auto& e : log)
        for (const auto& item : e.items) {
            if (item.name != name) continue;
            if (!installed.empty() && !newerThanInstalled(item, installed)) return out;
            out.push_back({e.date, item.text, item.security});
            if (out.size() >= max) return out;
        }
    return out;
}

std::vector<std::string> changelogFiles(ToolId tool, const std::string& build) {
    std::vector<std::string> files;
    auto add = [&files](const std::string& path) {
        std::error_code ec;
        if (fs::is_regular_file(path, ec)) files.push_back(path);
    };
    switch (tool) {
    case ToolId::Slackpkg: {
        add("/var/lib/slackpkg/ChangeLog.txt");
        std::vector<std::string> plus;   // slackpkg+ repositories, in name order
        std::error_code ec;
        for (const auto& f : fs::directory_iterator("/var/lib/slackpkg/ChangeLogs", ec))
            if (f.path().extension() == ".txt") plus.push_back(f.path().string());
        std::sort(plus.begin(), plus.end());
        for (const auto& p : plus) add(p);
        break;
    }
    case ToolId::SlaptGet: {
        std::string workdir = "/var/cache/slapt-get";
        std::vector<std::string> sources;
        for (const auto& raw : readLines("/etc/slapt-get/slapt-getrc")) {
            std::string l = trim(raw);
            if (l.rfind("WORKINGDIR=", 0) == 0) workdir = trim(l.substr(11));
            else if (l.rfind("SOURCE=", 0) == 0) sources.push_back(trim(l.substr(7)));
        }
        for (std::string url : sources) {
            size_t slash = url.rfind('/');   // ":OFFICIAL", ":PREFERRED"... after the URL
            size_t colon = url.rfind(':');
            if (colon != std::string::npos && slash != std::string::npos && colon > slash) url.erase(colon);
            if (url.empty()) continue;
            if (url.back() != '/') url += '/';
            for (char& c : url)
                if (c == '/') c = '#';
            add(workdir + "/." + url + "ChangeLog.txt");
        }
        break;
    }
    case ToolId::Sbopkg: add(sbopkgRepoDir() + "/ChangeLog.txt"); break;
    case ToolId::SlaptSrc: break;
    case ToolId::Pkgtools:
        if (build.find("_SBo") != std::string::npos) return changelogFiles(ToolId::Sbopkg);
        files = changelogFiles(ToolId::Slackpkg);
        for (const auto& f : changelogFiles(ToolId::SlaptGet)) files.push_back(f);
        break;
    }
    return files;
}

const ChangeLog& ChangeLogCache::get(const std::string& path) {
    auto it = m_logs.find(path);
    if (it == m_logs.end()) it = m_logs.emplace(path, parseChangeLog(readLines(path))).first;
    return it->second;
}

std::vector<PackageChange> pendingChanges(const std::vector<std::string>& files, const std::string& name,
                                          const std::string& available, const std::string& installed,
                                          ChangeLogCache& cache) {
    const ChangeLog* chosen = nullptr;
    const std::string wanted = available.empty() ? "" : name + "-" + available;
    for (int pass = 0; pass < 2 && !chosen; ++pass) {
        if (pass == 0 && wanted.empty()) continue;
        for (const auto& f : files) {
            const ChangeLog& log = cache.get(f);
            bool found = false;
            for (const auto& e : log) {
                for (const auto& item : e.items)
                    if (item.name == name && (pass == 1 || item.id == wanted)) {
                        found = true;
                        break;
                    }
                if (found) break;
            }
            if (found) {
                chosen = &log;
                break;
            }
        }
    }
    if (!chosen) return {};
    return changesFor(*chosen, name, installed);
}

const std::vector<std::string>& ChangeLogCache::files(ToolId tool) {
    auto it = m_files.find(tool);
    if (it == m_files.end()) it = m_files.emplace(tool, changelogFiles(tool)).first;
    return it->second;
}

bool hasSecurityFix(const PkgRow& row, const InstalledMap& inst, ChangeLogCache& cache) {
    if (row.tool == ToolId::SlaptSrc || row.tool == ToolId::Pkgtools) return false;
    auto it = inst.find(row.name);
    std::string installed = it == inst.end() ? "" : versionOf(it->second);
    for (const auto& c : pendingChanges(cache.files(row.tool), row.name, row.available, installed, cache))
        if (c.security) return true;
    return false;
}

} // namespace silk
