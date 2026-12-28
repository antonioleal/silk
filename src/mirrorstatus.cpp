// Silk - the state of the package managers' mirrors. See mirrorstatus.h.
#include "mirrorstatus.h"

#include "activitylog.h"
#include "i18n.h"
#include "slackbuilds.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sys/stat.h>

namespace silk {

namespace fs = std::filesystem;

namespace {

std::vector<std::string> readAll(const std::string& path) {
    std::vector<std::string> v;
    std::ifstream f(path);
    std::string l;
    while (std::getline(f, l)) v.push_back(l);
    return v;
}

std::string firstLine(const std::string& path) {
    std::ifstream f(path);
    std::string l;
    std::getline(f, l);
    return l;
}

time_t mtimeOf(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0 ? st.st_mtime : 0;
}

// The value of KEY= lines in an rc file (slapt-getrc, slapt-srcrc): the last
// for single values, all of them for SOURCE.
std::vector<std::string> rcValues(const std::vector<std::string>& lines, const std::string& key) {
    std::vector<std::string> out;
    for (const auto& raw : lines) {
        std::string l = trim(raw);
        if (l.rfind(key + "=", 0) == 0) out.push_back(trim(l.substr(key.size() + 1)));
    }
    return out;
}

// A SOURCE without its ":OFFICIAL", ":PREFERRED"... flag, ending in "/".
std::string sourceUrl(std::string url) {
    size_t slash = url.rfind('/');
    size_t colon = url.rfind(':');
    if (colon != std::string::npos && slash != std::string::npos && colon > slash) url.erase(colon);
    if (!url.empty() && url.back() != '/') url += '/';
    return url;
}

// "25 Dec 2026" (UTC)
std::string day(time_t t) {
    char buf[32];
    struct tm tm;
    gmtime_r(&t, &tm);
    strftime(buf, sizeof buf, "%e %b %Y", &tm);
    return trim(buf);
}

const ToolId kTools[] = {ToolId::Slackpkg, ToolId::Sbopkg, ToolId::SlaptGet, ToolId::SlaptSrc};

} // namespace

time_t changeLogDate(const std::string& line) {
    char wday[8], mon[8], zone[16];
    int d, h, m, s, y;
    if (std::sscanf(line.c_str(), "%7s %7s %d %d:%d:%d %15s %d", wday, mon, &d, &h, &m, &s, zone, &y) != 8) return 0;
    static const char* months = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char* at = std::strlen(mon) == 3 ? std::strstr(months, mon) : nullptr;
    if (!at || (at - months) % 3 || d < 1 || d > 31 || y < 1990) return 0;
    struct tm tm = {};
    tm.tm_year = y - 1900;
    tm.tm_mon = static_cast<int>((at - months) / 3);
    tm.tm_mday = d;
    tm.tm_hour = h;
    tm.tm_min = m;
    tm.tm_sec = s;
    return timegm(&tm);
}

std::string slackwareRelease(const std::string& url) {
    std::string u = url;
    while (!u.empty() && u.back() == '/') u.pop_back();
    std::string last = u.substr(u.rfind('/') + 1);
    static const std::regex re("slackware(64|arm|aarch64)?-([0-9]+\\.[0-9]+|current)");
    return std::regex_match(last, re) ? last : "";
}

std::string refreshRecordPath() {
    std::string log = activity::path();
    return log.substr(0, log.rfind('/') + 1) + "refreshed";
}

std::map<ToolId, time_t> recordedRefreshes(const std::string& path) {
    std::map<ToolId, time_t> out;
    for (const auto& l : readAll(path.empty() ? refreshRecordPath() : path)) {
        char name[32];
        long long when;
        if (std::sscanf(l.c_str(), "%31s %lld", name, &when) != 2) continue;
        for (ToolId t : kTools)
            if (name == std::string(toolName(t))) out[t] = static_cast<time_t>(when);
    }
    return out;
}

void recordRefresh(ToolId tool, time_t when, const std::string& path) {
    const std::string file = path.empty() ? refreshRecordPath() : path;
    auto all = recordedRefreshes(file);
    all[tool] = when;
    std::error_code ec;
    fs::path dir = fs::path(file).parent_path();
    if (!dir.empty() && !fs::exists(dir, ec)) {
        fs::create_directories(dir, ec);
        fs::permissions(dir, fs::perms::owner_all, ec);
    }
    const std::string tmp = file + ".new";
    {
        std::ofstream f(tmp);
        if (!f) return;
        for (const auto& [t, w] : all) f << toolName(t) << ' ' << static_cast<long long>(w) << '\n';
        if (!f) return;
    }
    fs::rename(tmp, file, ec);
}

std::vector<MirrorInfo> readMirrors(ToolId tool, const MirrorPaths& paths) {
    std::vector<MirrorInfo> out;
    const auto record = recordedRefreshes(paths.record);
    auto it = record.find(tool);
    const time_t recorded = it == record.end() ? 0 : it->second;
    switch (tool) {
    case ToolId::Slackpkg: {
        MirrorInfo m;
        m.tool = tool;
        for (const auto& raw : readAll(paths.slackpkgMirrors)) {
            std::string l = trim(raw);
            if (!l.empty() && l[0] != '#') {
                m.source = l;
                break;
            }
        }
        m.release = slackwareRelease(m.source);
        const std::string log = paths.slackpkgData + "/ChangeLog.txt";
        m.changeLog = changeLogDate(firstLine(log));
        m.refreshed = std::max(mtimeOf(log), recorded);
        out.push_back(m);
        break;
    }
    case ToolId::SlaptGet: {
        auto rc = readAll(paths.slaptGetRc);
        auto work = rcValues(rc, "WORKINGDIR");
        const std::string workdir = work.empty() ? "/var/cache/slapt-get" : work.back();
        std::vector<std::pair<std::string, time_t>> files;   // the data files, with their times
        std::error_code ec;
        for (const auto& f : fs::directory_iterator(workdir, ec))
            files.emplace_back(f.path().filename().string(), mtimeOf(f.path().string()));
        for (const auto& raw : rcValues(rc, "SOURCE")) {
            MirrorInfo m;
            m.tool = tool;
            m.source = sourceUrl(raw);
            if (m.source.empty()) continue;
            m.release = slackwareRelease(m.source);
            std::string key = "." + m.source;   // slapt-get names its files after the URL, / as #
            std::replace(key.begin(), key.end(), '/', '#');
            for (const auto& [name, t] : files)   // its files (patches#PACKAGES.TXT is one of them)
                if (name.rfind(key, 0) == 0) m.refreshed = std::max(m.refreshed, t);
            m.changeLog = changeLogDate(firstLine(workdir + "/" + key + "ChangeLog.txt"));
            m.refreshed = std::max(m.refreshed, recorded);
            out.push_back(m);
        }
        break;
    }
    case ToolId::SlaptSrc: {
        auto rc = readAll(paths.slaptSrcRc);
        auto build = rcValues(rc, "BUILDDIR");
        const std::string builddir = build.empty() ? "/usr/src/slapt-src" : build.back();
        const time_t data = mtimeOf(builddir + "/slackbuilds_data");
        for (const auto& raw : rcValues(rc, "SOURCE")) {
            MirrorInfo m;
            m.tool = tool;
            m.source = sourceUrl(raw);
            if (m.source.empty()) continue;
            m.refreshed = std::max(data, recorded);
            out.push_back(m);
        }
        break;
    }
    case ToolId::Sbopkg: {
        MirrorInfo m;
        m.tool = tool;
        const std::string dir = sbopkgRepoDir(paths.sbopkgConf);
        std::string branch = dir.substr(dir.rfind('/') + 1);
        std::string rest = dir.substr(0, dir.rfind('/'));
        m.source = rest.substr(rest.rfind('/') + 1) + " " + branch;   // "SBo 15.0"
        m.changeLog = changeLogDate(firstLine(dir + "/ChangeLog.txt"));
        m.refreshed = recorded;   // rsync keeps the server's file times
        out.push_back(m);
        break;
    }
    case ToolId::Pkgtools: break;
    }
    return out;
}

std::vector<std::string> mirrorWarnings(const std::vector<MirrorInfo>& mirrors, time_t now, int staleDays) {
    std::vector<std::string> out;
    // not refreshed for a while: once per tool, by its newest refresh
    std::map<ToolId, time_t> newest;
    for (const auto& m : mirrors) newest[m.tool] = std::max(newest[m.tool], m.refreshed);
    for (ToolId t : kTools) {
        auto it = newest.find(t);
        if (it == newest.end() || it->second == 0) continue;
        long days = static_cast<long>((now - it->second) / 86400);
        if (days >= staleDays)
            out.push_back(fmt(trn("%s: its data was last refreshed %ld day ago.",
                                  "%s: its data was last refreshed %ld days ago.", static_cast<unsigned long>(days)),
                              toolName(t), days));
    }
    // behind another source of the same Slackware release: refreshed more than
    // a day after the other's newest entry appeared, and still without it
    for (const auto& m : mirrors) {
        if (m.release.empty() || m.changeLog == 0 || m.refreshed == 0) continue;
        const MirrorInfo* ahead = nullptr;
        for (const auto& o : mirrors)
            if (o.release == m.release && o.changeLog > m.changeLog && (!ahead || o.changeLog > ahead->changeLog))
                ahead = &o;
        if (!ahead || m.refreshed < ahead->changeLog + 86400) continue;
        // TRANSLATORS: e.g. "slackpkg: the mirror X is behind: its newest ChangeLog entry is of 3 Jan 2026, but
        // slapt-get's Y has one of 5 Jan 2026."
        out.push_back(fmt(tr("%s: the mirror %s is behind: its newest ChangeLog entry is of %s, but %s's %s has one "
                             "of %s."),
                          toolName(m.tool), m.source, day(m.changeLog), toolName(ahead->tool), ahead->source,
                          day(ahead->changeLog)));
    }
    return out;
}

std::vector<std::string> refreshProblems(ToolId tool, const std::vector<std::string>& output, int code) {
    std::vector<std::string> out;
    const std::string name = toolName(tool);
    std::set<std::string> seen;
    auto add = [&](const std::string& s) {
        if (seen.insert(s).second) out.push_back(s);
    };
    for (size_t i = 0; i < output.size(); ++i) {
        const std::string l = trim(stripAnsi(output[i]));
        switch (tool) {
        case ToolId::Slackpkg: {
            // "Error downloading from http://.../.": slackpkg could not get the ChangeLog
            const std::string err = "Error downloading from ";
            if (l.rfind(err, 0) == 0) {
                std::string src = l.substr(err.size());
                if (!src.empty() && src.back() == '.') src.pop_back();
                add(fmt(tr("%s: could not download from the mirror %s; it may be unreachable."), name, src));
            }
            // slackpkg 16 refreshes nothing (and exits 0) while slackpkg.conf is older than it
            if (l.find("Your slackpkg.conf is outdated") != std::string::npos)
                add(fmt(tr("%s: did nothing, because its slackpkg.conf is outdated (merge slackpkg.conf.new)."),
                        name));
            if (l.find("seems to be older than the last one") != std::string::npos)
                add(fmt(tr("%s: the mirror's file list is older than the one downloaded before; the mirror is "
                           "behind."),
                        name));
            break;
        }
        case ToolId::SlaptGet: {
            // "Retrieving package data [URL]...Failed" (the reason may follow)
            size_t open = l.find('['), close = l.find("]...");
            if (l.rfind("Retrieving ", 0) == 0 && open != std::string::npos && close != std::string::npos &&
                close > open) {
                std::string status = trim(l.substr(close + 4));
                bool failed = status.rfind("Failed", 0) == 0 ||
                              (status.empty() && i + 1 < output.size() &&
                               trim(stripAnsi(output[i + 1])).rfind("Failed", 0) == 0);
                if (failed)
                    add(fmt(tr("%s: could not download from the source %s; it may be unreachable."), name,
                            sourceUrl(l.substr(open + 1, close - open - 1))));
            }
            break;
        }
        case ToolId::SlaptSrc:
            if (l.rfind("Download failed", 0) == 0)
                add(fmt(tr("%s: %s; the source may be unreachable."), name, l));
            break;
        case ToolId::Sbopkg:
            if (l.rfind("rsync: ", 0) == 0 || l.rfind("rsync error", 0) == 0 || l.rfind("fatal: ", 0) == 0)
                add(fmt(tr("%s: could not sync with its repository (%s)."), name, l));
            break;
        case ToolId::Pkgtools: break;
        }
    }
    if (code != 0 && out.empty())
        out.push_back(fmt(tr("%s: the refresh failed (exit code %d); the data of its last refresh is used."), name,
                          code));
    return out;
}

std::string timeAgo(time_t then, time_t now) {
    long d = static_cast<long>(now - then);
    auto u = [](long v) { return static_cast<unsigned long>(v); };
    if (d < 60) return tr("just now");
    if (d < 3600) return fmt(trn("%ld minute ago", "%ld minutes ago", u(d / 60)), d / 60);
    if (d < 86400) return fmt(trn("%ld hour ago", "%ld hours ago", u(d / 3600)), d / 3600);
    return fmt(trn("%ld day ago", "%ld days ago", u(d / 86400)), d / 86400);
}

} // namespace silk
