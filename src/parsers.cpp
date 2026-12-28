// Silk - the parsers declared in parsers.h. The comment above each parser
// shows the lines it reads; real examples are in tests/samples/.
#include "parsers.h"
#include "i18n.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <regex>

namespace silk {

namespace fs = std::filesystem;

InstalledMap readInstalled(const std::string& dir) {
    InstalledMap m;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        std::string file = it->path().filename().string();
        PkgId p;
        if (splitPackage(file, p)) m[p.name] = file;
    }
    return m;
}

std::string versionOf(const std::string& fullId) {
    PkgId p;
    if (!splitPackage(fullId, p)) return fullId;
    return p.version + "-" + p.arch + "-" + p.build;
}

std::string originOf(const std::string& build) {
    // A Slackware build starts with its number; anything else (a package
    // named outside the convention, e.g. "RealVNC-Connect-8.0.1-Linux-x64")
    // has no build tag to tell where it came from.
    if (build.empty() || !isdigit(static_cast<unsigned char>(build[0]))) return "";
    size_t i = 0;
    while (i < build.size() && isdigit(static_cast<unsigned char>(build[i]))) ++i;
    std::string tag = build.substr(i);
    if (tag.empty() || tag.rfind("_slack", 0) == 0) return "Slackware";
    if (tag == "_SBo") return "SlackBuilds.org";
    if (tag[0] == '_') tag.erase(0, 1);
    return tag;
}

namespace {
// The installed "version-arch-build" of a package, empty when not installed.
std::string installedVersion(const InstalledMap& inst, const std::string& name) {
    auto it = inst.find(name);
    return it == inst.end() ? "" : versionOf(it->second);
}
} // namespace

// "foo-1.0-x86_64-1 is to be upgraded to version 1.1-x86_64-1"
std::vector<PkgRow> parseSlaptGetUpgrades(const Lines& out) {
    static const std::regex re(R"(^\s*(\S+) is to be upgraded to version (\S+))");
    std::vector<PkgRow> rows;
    std::smatch m;
    for (const auto& l : out) {
        if (!std::regex_search(l, m, re)) continue;
        PkgId p;
        if (!splitPackage(m[1], p)) continue;
        PkgRow r;
        r.tool = ToolId::SlaptGet;
        r.id = r.name = p.name;
        r.installed = versionOf(m[1]);
        r.available = m[2];
        r.op = "upgrade";
        rows.push_back(r);
    }
    return rows;
}

// Compare "version-arch-build" strings: version first, then build number.
int compareFullVersions(const std::string& a, const std::string& b) {
    PkgId pa, pb;
    if (!splitPackage("x-" + a, pa) || !splitPackage("x-" + b, pb)) return compareVersions(a, b);
    int c = compareVersions(pa.version, pb.version);
    return c ? c : compareVersions(pa.build, pb.build);
}

std::string seriesFromLocation(const std::string& location) {
    std::string loc = location;
    if (loc.rfind("./", 0) == 0) loc.erase(0, 2);
    std::vector<std::string> parts;
    std::stringstream ss(loc);
    std::string part;
    while (std::getline(ss, part, '/'))
        if (!part.empty()) parts.push_back(part);
    if (parts.empty()) return "";
    if (parts[0].rfind("slackware", 0) == 0) return parts.size() > 1 ? parts[1] : "";
    if (parts[0] == "extra" || parts[0] == "pasture" || parts[0] == "testing") return parts[0];
    return "";   // patches/ and anything else: no series of its own
}

namespace {
// Records the series of one repository entry in m. Entries of the core
// series (slackware64/...) always win over extra/pasture/testing; entries in
// patches/ have no series of their own and are only remembered in
// patchesOnly, for finishSeries.
void addSeries(SeriesMap& m, std::set<std::string>& patchesOnly, const std::string& name,
               const std::string& location) {
    std::string s = seriesFromLocation(location);
    std::string loc = location.rfind("./", 0) == 0 ? location.substr(2) : location;
    if (s.empty()) {
        if (loc.rfind("patches", 0) == 0) patchesOnly.insert(name);
        return;
    }
    bool official = loc.rfind("slackware", 0) == 0;
    if (official || !m.count(name)) m[name] = s;
}
// Gives "patches" as series to the packages that exist only in patches/.
void finishSeries(SeriesMap& m, const std::set<std::string>& patchesOnly) {
    for (const auto& n : patchesOnly)
        if (!m.count(n)) m[n] = "patches";
}
} // namespace

// "slackware64 bash 5.1.016 x86_64 1 bash-5.1.016-x86_64-1 ./slackware64/a txz"
SeriesMap parseSlackpkgPkglist(const std::vector<std::string>& lines) {
    SeriesMap m;
    std::set<std::string> patchesOnly;
    for (const auto& l : lines) {
        std::stringstream ss(l);
        std::string repo, name, ver, arch, build, full, location;
        if (!(ss >> repo >> name >> ver >> arch >> build >> full >> location)) continue;
        addSeries(m, patchesOnly, name, location);
    }
    finishSeries(m, patchesOnly);
    return m;
}

// Blocks with "PACKAGE NAME:  bash-5.1.016-x86_64-1.txz" and
// "PACKAGE LOCATION:  ./slackware64/a"
SeriesMap parseSlaptGetPackageData(const std::vector<std::string>& lines) {
    SeriesMap m;
    std::set<std::string> patchesOnly;
    std::string name;
    for (const auto& l : lines) {
        if (l.rfind("PACKAGE NAME:", 0) == 0) {
            PkgId p;
            name = splitPackage(stripPkgExt(trim(l.substr(13))), p) ? p.name : "";
        } else if (l.rfind("PACKAGE LOCATION:", 0) == 0 && !name.empty()) {
            addSeries(m, patchesOnly, name, trim(l.substr(17)));
            name.clear();
        }
    }
    finishSeries(m, patchesOnly);
    return m;
}

namespace {
// All lines of a text file; empty when it cannot be read.
std::vector<std::string> readLines(const std::string& path) {
    std::vector<std::string> v;
    std::ifstream f(path);
    std::string l;
    while (std::getline(f, l)) v.push_back(l);
    return v;
}

// Where slapt-get keeps its package_data: WORKINGDIR from slapt-getrc
// (default /var/cache/slapt-get).
std::string slaptGetPackageData() {
    std::string dir = "/var/cache/slapt-get";
    for (const auto& l : readLines("/etc/slapt-get/slapt-getrc"))
        if (l.rfind("WORKINGDIR=", 0) == 0) dir = trim(l.substr(11));
    return dir + "/package_data";
}
} // namespace

SeriesMap readSeries() {
    SeriesMap m = parseSlackpkgPkglist(readLines("/var/lib/slackpkg/pkglist"));
    if (!m.empty()) return m;
    return parseSlaptGetPackageData(readLines(slaptGetPackageData()));
}

// Blocks of "PACKAGE NAME:", "PACKAGE LOCATION:" and "PACKAGE DESCRIPTION:"
// lines; the first description line is "name: name (short description)", or
// just the name (then the next line with text is used).
std::vector<DistroPkg> parsePackagesTxt(const std::vector<std::string>& lines) {
    struct Entry {
        DistroPkg pkg;
        std::string location;
    };
    std::vector<Entry> entries;
    bool wantDesc = false;
    for (const auto& raw : lines) {
        std::string l = trim(raw);
        if (l.rfind("PACKAGE NAME:", 0) == 0) {
            PkgId p;
            std::string id = stripPkgExt(trim(l.substr(13)));
            entries.push_back({});
            if (splitPackage(id, p)) {
                entries.back().pkg.name = p.name;
                entries.back().pkg.version = versionOf(id);
            }
            wantDesc = false;
        } else if (entries.empty()) {
            continue;
        } else if (l.rfind("PACKAGE LOCATION:", 0) == 0) {
            entries.back().location = trim(l.substr(17));
        } else if (l.rfind("PACKAGE DESCRIPTION:", 0) == 0) {
            wantDesc = true;
        } else if (wantDesc) {
            // Usually "bsd-games: bsd-games (Classic BSD text games collection)".
            // Some first lines are only the name ("aspell-af: aspell-af"); then
            // the first line with real text is used.
            Entry& e = entries.back();
            std::string prefix = e.pkg.name + ":";
            if (l.rfind(prefix, 0) != 0) {
                wantDesc = false;
                continue;
            }
            std::string d = trim(l.substr(prefix.size()));
            size_t open = d.find('('), close = d.rfind(')');
            if (open != std::string::npos && close != std::string::npos && close > open)
                d = d.substr(open + 1, close - open - 1);
            if (d.empty() || d == e.pkg.name) continue;
            e.pkg.description = d;
            wantDesc = false;
        }
    }

    std::map<std::string, DistroPkg> byName;
    std::vector<DistroPkg> patched;
    for (auto& e : entries) {
        if (e.pkg.name.empty()) continue;
        std::string loc = e.location.rfind("./", 0) == 0 ? e.location.substr(2) : e.location;
        if (loc.rfind("patches", 0) == 0) {
            patched.push_back(e.pkg);
            continue;
        }
        e.pkg.series = seriesFromLocation(e.location);
        if (e.pkg.series.empty()) continue;   // not part of the release
        auto it = byName.find(e.pkg.name);
        if (it == byName.end() || loc.rfind("slackware", 0) == 0) byName[e.pkg.name] = e.pkg;
    }
    // patches/ carries the current version of released packages and always
    // replaces the original (its version can look lower: at 3.2.3 over 3.2.4).
    // When patches/ has several builds (old kernels), the newest one counts.
    std::map<std::string, DistroPkg> newestPatch;
    for (auto& p : patched) {
        auto it = newestPatch.find(p.name);
        if (it == newestPatch.end() || compareFullVersions(p.version, it->second.version) > 0) newestPatch[p.name] = p;
    }
    for (auto& kv : newestPatch) {
        DistroPkg p = kv.second;
        auto it = byName.find(p.name);
        if (it == byName.end()) {
            p.series = "patches";
            byName[p.name] = p;
        } else {
            it->second.version = p.version;
            if (it->second.description.empty()) it->second.description = p.description;
        }
    }
    std::vector<DistroPkg> out;
    for (auto& kv : byName) out.push_back(kv.second);
    return out;
}

std::string descriptionText(const std::string& d) {
    size_t open = d.find(" ("), close = d.rfind(')');
    if (open == std::string::npos || open == 0 || close != d.size() - 1 || close < open + 2 ||
        d.find_first_of(" \t") < open)   // one word, the name, before the parenthesis
        return d;
    return trim(d.substr(open + 2, close - open - 2));
}

std::vector<DistroPkg> readDistribution() {
    auto v = parsePackagesTxt(readLines("/var/lib/slackpkg/PACKAGES.TXT"));
    if (!v.empty()) return v;
    return parsePackagesTxt(readLines(slaptGetPackageData()));
}

std::vector<std::string> parseSlaptSrcDependencies(const std::vector<std::string>& lines,
                                                   const std::vector<std::string>& requested) {
    std::set<std::string> asked(requested.begin(), requested.end());
    std::vector<std::string> deps;
    for (const auto& l : lines) {
        std::string t = trim(l);
        if (t.rfind("INSTALL:", 0) != 0) continue;
        std::string name = trim(t.substr(8));
        if (!name.empty() && !asked.count(name) &&
            std::find(deps.begin(), deps.end(), name) == deps.end())
            deps.push_back(name);
    }
    return deps;
}

SlaptGetSimulation parseSlaptGetSimulation(const std::vector<std::string>& lines,
                                           const std::vector<std::string>& requested) {
    static const std::regex inst(R"(^\s*(\S+) is to be installed\s*$)");
    static const std::regex upg(R"(^\s*(\S+) is to be upgraded to version (\S+)\s*$)");
    static const std::regex rem(R"(^\s*(\S+) is to be removed\s*$)");
    std::set<std::string> asked(requested.begin(), requested.end());
    SlaptGetSimulation sim;
    std::smatch m;
    for (const auto& l : lines) {
        PkgId p;
        if (std::regex_match(l, m, inst)) {
            if (splitPackage(m[1], p) && !asked.count(p.name)) sim.install.push_back(m[1]);
        } else if (std::regex_match(l, m, upg)) {
            if (splitPackage(m[1], p) && !asked.count(p.name)) sim.upgrade.push_back(p.name + "-" + m[2].str());
        } else if (std::regex_match(l, m, rem)) {
            if (splitPackage(m[1], p)) sim.remove.push_back(m[1]);
        }
    }
    return sim;
}

// The versions Silk was tested with. First tested on Slackware 15.0
// (2026-11-24). Every version listed here has its real output in
// tests/samples/<tool>-<version>/, checked by the tests.
std::vector<std::string> testedVersions(ToolId tool) {
    switch (tool) {
    case ToolId::SlaptGet: return {"0.11.11"};
    case ToolId::SlaptSrc: return {"0.3.9"};
    case ToolId::Sbopkg: return {"0.38.3"};
    case ToolId::Slackpkg: return {"15.0.10", "16.0.1"};
    case ToolId::Pkgtools: break;
    }
    return {};
}

bool ToolVersion::differs() const {
    return !installed.empty() && std::find(tested.begin(), tested.end(), installed) == tested.end();
}

std::string ToolVersion::testedText() const {
    std::string s;
    for (const auto& v : tested) s += (s.empty() ? "" : ", ") + v;
    return s;
}

std::string installedToolVersion(ToolId tool, const InstalledMap& inst) {
    auto it = inst.find(toolName(tool));   // the package has the tool's name
    PkgId p;
    if (it != inst.end() && splitPackage(it->second, p)) return p.version;
    return "";
}

std::string slackpkgPlusVersion(const InstalledMap& inst) {
    auto it = inst.find("slackpkg+");
    PkgId p;
    if (it != inst.end() && splitPackage(it->second, p)) return p.version;
    return "";
}

// 1.8.4 changed only its progress spinner and which repositories install-new
// uses, not what it prints
std::vector<std::string> slackpkgPlusTested() { return {"1.8.2", "1.8.4"}; }

std::vector<ToolVersion> toolVersions(const InstalledMap& inst) {
    std::vector<ToolVersion> v;
    for (ToolId t : managerTools()) v.push_back({t, installedToolVersion(t, inst), testedVersions(t)});
    return v;
}

bool isSatisfied(const PkgRow& r, const InstalledMap& inst) {
    auto it = inst.find(r.name);
    if (it == inst.end()) return false;
    if (r.available.empty()) return true;
    PkgId cur;
    if (!splitPackage(it->second, cur)) return false;
    // "version-arch-build" (binary tools) or just "version" (SlackBuild tools)
    if (std::count(r.available.begin(), r.available.end(), '-') >= 2)
        return !supersedes(r.available, versionOf(it->second));
    return compareVersions(cur.version, r.available) >= 0;
}

// Whether version a ("ver-arch-build") replaces b. A Slackware patch build
// ("1_slack15.0") always replaces the original release build ("1"), even when
// its version looks lower: at-3.2.3 patched over 3.2.4, ksh93 1.0.10 over
// 1.0_20220114. Otherwise the newer version wins.
bool supersedes(const std::string& a, const std::string& b) {
    PkgId pa, pb;
    if (splitPackage("x-" + a, pa) && splitPackage("x-" + b, pb)) {
        bool patchA = pa.build.find("_slack") != std::string::npos;
        bool patchB = pb.build.find("_slack") != std::string::npos;
        bool plainB = pb.build.find_first_not_of("0123456789") == std::string::npos;
        bool plainA = pa.build.find_first_not_of("0123456789") == std::string::npos;
        if (patchA && plainB) return true;
        if (patchB && plainA) return false;
    }
    return compareFullVersions(a, b) > 0;
}

// "Ardour-9.10.0-x86_64-1_SBo [inst=yes]: Ardour (Professional Audio Editing)"
// slapt-get lists every known version (e.g. the original 15.0 build and the
// patched one); "--install name" always takes the newest, so keep only that.
std::vector<PkgRow> parseSlaptGetSearch(const Lines& out, const InstalledMap& inst) {
    static const std::regex re(R"(^\s*(\S+) \[inst=(\w+)\]:\s?(.*)$)");
    std::vector<PkgRow> rows;
    std::map<std::string, size_t> byName;
    std::smatch m;
    for (const auto& l : out) {
        if (!std::regex_match(l, m, re)) continue;
        PkgId p;
        if (!splitPackage(m[1], p)) continue;
        PkgRow r;
        r.tool = ToolId::SlaptGet;
        r.id = r.name = p.name;
        r.available = versionOf(m[1]);
        r.installed = installedVersion(inst, p.name);
        r.description = m[3];
        auto it = byName.find(r.name);
        if (it == byName.end()) {
            byName[r.name] = rows.size();
            rows.push_back(r);
        } else if (supersedes(r.available, rows[it->second].available)) {
            rows[it->second] = r;
        }
    }
    for (auto& r : rows) {
        if (r.installed.empty()) r.op = "install";
        else if (compareFullVersions(r.available, r.installed) > 0) r.op = "upgrade";
        // the same version again: reinstall it (an installed newer one is left as is)
        else if (compareFullVersions(r.available, r.installed) == 0) r.op = "reinstall";
        else r.op = "install";   // the version columns show that it is installed
    }
    return rows;
}

// "fennel:1.0.0 - Fennel (Lisp for Lua)": lines without "name:version - "
// (headers, messages) are ignored.
std::vector<PkgRow> parseSlaptSrcList(const Lines& out, const InstalledMap& inst) {
    std::vector<PkgRow> rows;
    for (const auto& l : out) {
        size_t colon = l.find(':');
        size_t dash = l.find(" - ");
        if (colon == std::string::npos || dash == std::string::npos || colon > dash) continue;
        std::string name = trim(l.substr(0, colon));
        std::string ver = trim(l.substr(colon + 1, dash - colon - 1));
        if (!isValidPackageName(name) || ver.empty() || ver.find(' ') != std::string::npos) continue;
        PkgRow r;
        r.tool = ToolId::SlaptSrc;
        r.id = r.name = name;
        r.available = ver;
        r.installed = installedVersion(inst, name);
        r.description = trim(l.substr(dash + 3));
        r.op = r.installed.empty() ? "install" : "upgrade";
        rows.push_back(r);
    }
    return rows;
}

int compareVersions(const std::string& a, const std::string& b) {
    // Segment-wise comparison: digit runs numerically, other runs as text.
    size_t i = 0, j = 0;
    auto isd = [](char c) { return c >= '0' && c <= '9'; };
    auto isal = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    while (i < a.size() || j < b.size()) {
        while (i < a.size() && !isd(a[i]) && !isal(a[i])) ++i;
        while (j < b.size() && !isd(b[j]) && !isal(b[j])) ++j;
        if (i >= a.size() || j >= b.size()) break;
        bool na = isd(a[i]), nb = isd(b[j]);
        size_t i2 = i, j2 = j;
        while (i2 < a.size() && (na ? isd(a[i2]) : isal(a[i2]))) ++i2;
        while (j2 < b.size() && (nb ? isd(b[j2]) : isal(b[j2]))) ++j2;
        std::string sa = a.substr(i, i2 - i), sb = b.substr(j, j2 - j);
        if (na && nb) {
            sa.erase(0, std::min(sa.find_first_not_of('0'), sa.size()));
            sb.erase(0, std::min(sb.find_first_not_of('0'), sb.size()));
            if (sa.size() != sb.size()) return sa.size() < sb.size() ? -1 : 1;
        } else if (na != nb) {
            return na ? 1 : -1;   // a number is newer than a letter suffix
        }
        int c = sa.compare(sb);
        if (c) return c < 0 ? -1 : 1;
        i = i2;
        j = j2;
    }
    bool ra = i < a.size(), rb = j < b.size();
    return ra == rb ? 0 : (ra ? 1 : -1);
}

// Same rule as slapt-src --upgrade-all: an installed package whose name has a
// SlackBuild with a newer version.
std::vector<PkgRow> slaptSrcUpgrades(const Lines& out, const InstalledMap& inst) {
    std::vector<PkgRow> rows;
    for (auto& r : parseSlaptSrcList(out, inst)) {
        auto it = inst.find(r.name);
        if (it == inst.end()) continue;
        PkgId p;
        if (!splitPackage(it->second, p)) continue;
        if (compareVersions(r.available, p.version) <= 0) continue;
        r.op = "upgrade";
        rows.push_back(r);
    }
    return rows;
}

// Blocks written by sbopkg -c:
//   foo:
//     POTENTIAL UPDATE
//     Installed version:  foo-1.0-x86_64-1_SBo
//     Repo version:  foo-1.1-x86_64-1_SBo
// sbopkg compares only the digits of the versions, so a change of letters
// alone (1.5.5a -> 1.5.5c) is an "UNCLASSIFIED VERSION CHANGE"; it is offered
// when compareVersions finds the repository's version newer, as for slapt-src.
std::vector<PkgRow> parseSbopkgUpdates(const Lines& out) {
    static const std::regex head(R"(^([A-Za-z0-9_+][A-Za-z0-9._+-]*):\s*$)");
    static const std::regex inst(R"(^\s*Installed version:\s+(\S+))");
    static const std::regex repo(R"(^\s*Repo version:\s+(\S+))");
    std::vector<PkgRow> rows;
    std::string name, installed;
    bool potential = false, unclassified = false;
    std::smatch m;
    for (const auto& l : out) {
        if (std::regex_match(l, m, head)) {
            name = m[1];
            installed.clear();
            potential = unclassified = false;
        } else if (name.empty()) {
            continue;
        } else if (l.find("POTENTIAL UPDATE") != std::string::npos) {
            potential = true;
        } else if (l.find("UNCLASSIFIED VERSION CHANGE") != std::string::npos) {
            unclassified = true;
        } else if (std::regex_search(l, m, inst)) {
            installed = versionOf(m[1]);
        } else if (std::regex_search(l, m, repo)) {
            std::string available = versionOf(m[1]);
            PkgId a, b;
            bool newer = unclassified && splitPackage("x-" + available, a) && splitPackage("x-" + installed, b) &&
                         compareVersions(a.version, b.version) > 0;
            if (potential || newer) {
                PkgRow r;
                r.tool = ToolId::Sbopkg;
                r.id = r.name = name;
                r.installed = installed;
                r.available = available;
                r.op = "upgrade";
                if (newer) r.description = tr("sbopkg could not classify this version change");
                rows.push_back(r);
            }
            name.clear();
        }
    }
    return rows;
}

// "category/name   version" after "Found the following matches for ..."
std::vector<PkgRow> parseSbopkgSearch(const Lines& out, const InstalledMap& inst) {
    static const std::regex re(R"(^([A-Za-z0-9_+.-]+)/([A-Za-z0-9_+][A-Za-z0-9._+-]*)\s+(\S+)\s*$)");
    std::vector<PkgRow> rows;
    std::smatch m;
    for (const auto& l : out) {
        if (!std::regex_match(l, m, re)) continue;
        PkgRow r;
        r.tool = ToolId::Sbopkg;
        r.id = r.name = m[2];
        r.available = m[3];
        r.installed = installedVersion(inst, r.name);
        // the description is not in this output: the window takes it from the
        // repository's index (as the category)
        r.op = r.installed.empty() ? "install" : "upgrade";
        rows.push_back(r);
    }
    return rows;
}

// slackpkg (batch mode) prints one package file name per line before
// "Total package(s): N". With slackpkg+ installed, each line also carries the
// repository first, under a "[ Repository ] [ Package ]" header:
// "  patches      zstd-1.6.0-x86_64-1_slack15.0.txz".
std::vector<PkgRow> parseSlackpkgList(const Lines& out, const InstalledMap& inst,
                                      const std::string& op) {
    std::vector<PkgRow> rows;
    for (const auto& raw : out) {
        std::istringstream ss(raw);
        std::vector<std::string> tok;
        for (std::string t; ss >> t;) tok.push_back(t);
        if (tok.empty() || tok.size() > 2) continue;
        const std::string& file = tok.back();
        std::string repo = tok.size() == 2 ? tok[0] : "";
        if (file.find('/') != std::string::npos) continue;
        // slackpkg+'s rows name the package file: require its extension
        if (!repo.empty() && (stripPkgExt(file) == file || repo[0] == '[')) continue;
        std::string id = stripPkgExt(file);
        PkgId p;
        if (!splitPackage(id, p) || !isValidPackageName(p.name)) continue;
        PkgRow r;
        r.tool = ToolId::Slackpkg;
        r.id = r.name = p.name;
        r.available = versionOf(id);
        r.installed = installedVersion(inst, p.name);
        if (op == "install") r.description = tr("new package");   // the slackpkg+ repository is left out
        r.op = op;
        rows.push_back(r);
    }
    return rows;
}

// slackpkg:
// "[ installed ] - name-ver-arch-build"
// "[uninstalled] - name-ver-arch-build"
// "[  upgrade  ] - installed-id --> available-id"   (or "--> id" on the next line)
// slackpkg+ adds the repository, in the layout chosen by TERSESEARCH in
// slackpkgplus.conf:
//   on:   "[inst] patches : id"   (inst, upgr, unin, mask)
//   tiny: "[I] patches : id"      (I, U, -, M)
//   off:  "installed  patches  id" (installed, upgrade, uninstalled,
//         uninstalled(masked))
// An upgrade's installed id may carry its own repository: "repo:id --> id".
// Masked rows are copies hidden by a repository of higher priority; the
// package also appears from that repository, so they are left out.
std::vector<PkgRow> parseSlackpkgSearch(const Lines& out) {
    static const std::regex re(R"(^\[\s*(installed|uninstalled|upgrade)\s*\]\s*-\s*(.*)$)");
    static const std::regex plusTerse(R"(^\[(inst|upgr|unin|mask|I|U|-|M)\]\s+(\S+)\s*:\s*(.*)$)");
    static const std::regex plusOff(R"(^(installed|upgrade|uninstalled|uninstalled\(masked\))\s+(\S+)\s+(.*)$)");
    static const std::map<std::string, std::string> terseStatus = {
        {"inst", "installed"}, {"I", "installed"}, {"upgr", "upgrade"},  {"U", "upgrade"},
        {"unin", "uninstalled"}, {"-", "uninstalled"}, {"mask", "masked"}, {"M", "masked"},
        {"uninstalled(masked)", "masked"}};
    std::vector<PkgRow> rows;
    std::smatch m;
    bool pendingArrow = false;
    for (const auto& l : out) {
        std::string t = trim(l);
        if (pendingArrow && t.rfind("-->", 0) == 0) {
            std::string id = trim(t.substr(3));
            rows.back().available = versionOf(stripPkgExt(id));
            pendingArrow = false;
            continue;
        }
        pendingArrow = false;
        std::string status, repo, rest;
        if (std::regex_match(t, m, re)) {
            status = m[1];
            rest = m[2];
        } else if (std::regex_match(t, m, plusTerse) || std::regex_match(t, m, plusOff)) {
            status = m[1];
            repo = m[2];
            rest = m[3];
            auto s = terseStatus.find(status);
            if (s != terseStatus.end()) status = s->second;
            if (status == "masked") continue;
        } else {
            continue;
        }
        std::string left = rest, right;
        size_t arrow = rest.find("-->");
        if (arrow != std::string::npos) {
            left = rest.substr(0, arrow);
            right = trim(rest.substr(arrow + 3));
        }
        left = trim(left);
        size_t sp = left.find_first_of(" /");
        std::string first = sp == std::string::npos ? left : left.substr(0, sp);
        if (!repo.empty() && first.find(':') != std::string::npos) first = first.substr(first.find(':') + 1);
        PkgId p;
        if (!splitPackage(stripPkgExt(first), p)) continue;
        PkgRow r;
        r.tool = ToolId::Slackpkg;
        r.id = r.name = p.name;
        if (status == "uninstalled") {
            r.available = versionOf(stripPkgExt(first));
            r.op = "install";
        } else if (status == "installed") {
            r.installed = r.available = versionOf(stripPkgExt(first));
            r.op = "reinstall";   // the version columns show that it is up to date
        } else {
            r.installed = versionOf(stripPkgExt(first));
            r.op = "upgrade";
            if (!right.empty()) r.available = versionOf(stripPkgExt(right));
            else pendingArrow = true;
        }
        // slackpkg gives no description: the window takes it from the package list
        // (the slackpkg+ repository is left out)
        rows.push_back(r);
    }
    return rows;
}

} // namespace silk
