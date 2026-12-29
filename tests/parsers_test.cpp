// Silk's tests (build/silk-tests): the parsers, against real output in
// tests/samples/ and against the tools' own format strings (slapt-get/
// libslapt, slapt-src, sbopkg and slackpkg sources); the root helper's checks
// (allowed actions, arguments, check-only requests, ENV, .new files);
// the terminal mode's arguments; and the core modules (.new files, package
// records, dependencies, caches, configuration files, merging, activity log,
// changelogs, mirror status).
// Prints "all tests passed", or one FAIL line per failed check (exit code 1).
// "silk-tests --write-expect" rewrites the samples' .expect files instead.
#include "cli.h"
#include "config.h"
#include "helper.h"
#include "newconfig.h"
#include "pkginfo.h"
#include "slackbuilds.h"
#include "caches.h"
#include "revdeps.h"
#include "configfiles.h"
#include "activitylog.h"
#include "merge.h"
#include "libcheck.h"
#include "changelog.h"
#include "runningtools.h"
#include "mirrorstatus.h"
#include "holds.h"
#include "i18n.h"
#include "helptext.h"
#include <zlib.h>
#include <fstream>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include "parsers.h"

#include <cstdio>
#include <algorithm>
#include <filesystem>
#include <map>
#include <string>

using namespace silk;

// Number of failed checks; CHECK(cond) counts and reports a false condition.
static int failures = 0;
// variadic: a condition may hold commas of brace lists ({"a", "b"})
#define CHECK(...)                                                           \
    do {                                                                     \
        if (!(__VA_ARGS__)) {                                                \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #__VA_ARGS__); \
            ++failures;                                                      \
        }                                                                    \
    } while (0)

// What the right parser makes of one sample file: one short line per row
// (or per result), "(none)" when nothing was found. tool and file (the
// sample's name, e.g. "search.txt") choose the parser.
static std::vector<std::string> summarize(const std::string& tool, const std::string& file, const Lines& out) {
    InstalledMap none;
    std::vector<std::string> sum;
    auto rows = [&](const std::vector<PkgRow>& v) {
        for (const auto& r : v)
            sum.push_back(r.name + " | installed " + (r.installed.empty() ? "-" : r.installed) + " | available " +
                          (r.available.empty() ? "-" : r.available) + " | " + r.op);
    };
    std::string stem = file.substr(0, file.size() - 4);
    std::string arg = stem.find('-') == std::string::npos ? "" : stem.substr(stem.find('-') + 1);
    if (stem.rfind("search", 0) == 0) {
        if (tool == "slapt-get") rows(parseSlaptGetSearch(out, none));
        else if (tool == "slapt-src") rows(parseSlaptSrcList(out, none));
        else if (tool == "sbopkg") rows(parseSbopkgSearch(out, none));
        else if (tool == "slackpkg") rows(parseSlackpkgSearch(out));
    } else if (stem.rfind("upgrades", 0) == 0) {
        if (tool == "slapt-get") rows(parseSlaptGetUpgrades(out));
        else if (tool == "slackpkg") rows(parseSlackpkgList(out, none, "upgrade"));
    } else if (stem.rfind("newpkgs", 0) == 0 && tool == "slackpkg") {
        rows(parseSlackpkgList(out, none, "install"));
    } else if (stem.rfind("updates", 0) == 0 && tool == "sbopkg") {
        rows(parseSbopkgUpdates(out));
    } else if (stem.rfind("simulate", 0) == 0) {
        if (tool == "slapt-get") {
            auto sim = parseSlaptGetSimulation(out, {arg});
            for (const auto& id : sim.install) sum.push_back("install " + id);
            for (const auto& id : sim.upgrade) sum.push_back("upgrade " + id);
            for (const auto& id : sim.remove) sum.push_back("remove " + id);
        } else if (tool == "slapt-src") {
            for (const auto& d : parseSlaptSrcDependencies(out, {arg})) sum.push_back("dependency " + d);
        }
    } else if (stem.rfind("changelog", 0) == 0) {   // a ChangeLog.txt (excerpt): one line per package item
        for (const auto& e : parseChangeLog(out)) {
            if (e.items.empty()) sum.push_back(e.date + " | (no packages)");
            for (const auto& i : e.items) {
                size_t lines = static_cast<size_t>(std::count(i.text.begin(), i.text.end(), '\n'));
                sum.push_back(e.date + " | " + i.name + " | " + (i.id.empty() ? "-" : i.id) + " | " +
                              std::to_string(lines) + " text lines" + (i.security ? " | security" : ""));
            }
        }
    } else {
        sum.push_back("?? unknown kind of sample");
    }
    if (sum.empty()) sum.push_back("(none)");
    return sum;
}

// Runs every sample in tests/samples/<tool>-<version>/ through its parser and
// compares the summary with the .expect file next to it. With write, the
// .expect files are (re)written instead, to be reviewed with git diff.
// Returns the number of samples that did not match.
static int checkSamples(bool write) {
    namespace fs = std::filesystem;
    int problems = 0, checked = 0;
    std::error_code ec;
    for (const auto& dir : fs::directory_iterator(SILK_SAMPLES_DIR, ec)) {
        if (!dir.is_directory()) continue;
        std::string name = dir.path().filename().string();   // <tool>-<version>
        std::string tool = name.substr(0, name.rfind('-'));
        for (const auto& f : fs::directory_iterator(dir.path())) {
            std::string file = f.path().filename().string();
            if (f.path().extension() != ".txt") continue;
            Lines out;
            std::ifstream in(f.path());
            std::string l;
            while (std::getline(in, l)) out.push_back(stripAnsi(l));
            auto sum = summarize(tool, file, out);
            fs::path expect = f.path();
            expect.replace_extension(".expect");
            if (write) {
                std::ofstream o(expect);
                for (const auto& x : sum) o << x << "\n";
                continue;
            }
            Lines want;
            std::ifstream e(expect);
            while (std::getline(e, l)) want.push_back(l);
            ++checked;
            if (want != sum) {
                ++problems;
                std::printf("FAIL sample %s/%s: parser result differs from %s\n", name.c_str(), file.c_str(),
                            expect.filename().c_str());
                for (const auto& x : sum) std::printf("   got:  %s\n", x.c_str());
                for (const auto& x : want) std::printf("   want: %s\n", x.c_str());
            }
        }
    }
    if (!write && checked == 0) {
        std::printf("FAIL no samples found in %s\n", SILK_SAMPLES_DIR);
        ++problems;
    }
    return problems;
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--write-expect") {
        checkSamples(true);
        std::printf("expect files written in %s; review them with git diff\n", SILK_SAMPLES_DIR);
        return 0;
    }
    failures += checkSamples(false);

    InstalledMap inst = {
        {"Ardour", "Ardour-9.9.0-x86_64-1_SBo"},
        {"foo", "foo-1.0-x86_64-1_SBo"},
        {"bash", "bash-5.1.016-x86_64-1"},
        {"openssl", "openssl-1.1.1w-x86_64-1_slack15.0"},
    };

    {   // slapt-get --upgrade --simulate
        Lines out = {"Reading Package Lists...Done",
                     "The following packages will be upgraded:",
                     "  openssl",
                     "openssl-1.1.1w-x86_64-1_slack15.0 is to be upgraded to version 1.1.1zb-x86_64-1_slack15.0",
                     "lib-foo-bar-2.0-x86_64-1 is to be installed",
                     "1 upgraded, 0 reinstalled, 1 newly installed, 0 to remove, 0 not upgraded."};
        auto r = parseSlaptGetUpgrades(out);
        CHECK(r.size() == 1);
        CHECK(r[0].name == "openssl");
        CHECK(r[0].installed == "1.1.1w-x86_64-1_slack15.0");
        CHECK(r[0].available == "1.1.1zb-x86_64-1_slack15.0");
        CHECK(r[0].op == "upgrade");
    }
    {   // slapt-get --search
        Lines out = {"Ardour-9.10.0-x86_64-1_SBo [inst=no]: Ardour (Professional Audio Editing)",
                     "zita-ajbridge-0.8.4-x86_64-1_SBo [inst=yes]: zita-ajbridge (bridge)"};
        auto r = parseSlaptGetSearch(out, inst);
        CHECK(r.size() == 2);
        CHECK(r[0].name == "Ardour" && r[0].available == "9.10.0-x86_64-1_SBo");
        CHECK(r[0].installed == "9.9.0-x86_64-1_SBo" && r[0].op == "upgrade");
        CHECK(r[0].description == "Ardour (Professional Audio Editing)");
        CHECK(r[1].name == "zita-ajbridge" && r[1].op == "install");
    }
    {   // slapt-src --list / --search
        Lines out = {"foo:1.2 - foo (a test program)", "bar-baz:3.0 - bar baz", "garbage line"};
        auto all = parseSlaptSrcList(out, inst);
        CHECK(all.size() == 2);
        CHECK(all[1].name == "bar-baz" && all[1].available == "3.0" && all[1].op == "install");
        auto up = slaptSrcUpgrades(out, inst);
        CHECK(up.size() == 1 && up[0].name == "foo" && up[0].installed == "1.0-x86_64-1_SBo");
        // older SlackBuild than installed: not an upgrade
        auto none = slaptSrcUpgrades({"foo:0.9 - foo"}, inst);
        CHECK(none.empty());
    }
    {   // sbopkg -c
        Lines out = {"Listing installed SBo repository for Slackware 15.0 packages and flagging",
                     "potential updates...",
                     "",
                     "Ardour:",
                     "  POTENTIAL UPDATE",
                     "  Installed version:  Ardour-9.9.0-x86_64-1_SBo",
                     "  Repo version:  Ardour-9.10.0-x86_64-1_SBo",
                     "foo:",
                     "  INSTALLED PACKAGE IS NEWER THAN REPO",
                     "  Installed version:  foo-1.0-x86_64-1_SBo",
                     "  Repo version:  foo-0.9-x86_64-1_SBo"};
        auto r = parseSbopkgUpdates(out);
        CHECK(r.size() == 1);
        CHECK(r[0].name == "Ardour" && r[0].available == "9.10.0-x86_64-1_SBo");
        CHECK(r[0].installed == "9.9.0-x86_64-1_SBo");
    }
    {   // sbopkg -c: a change of letters only is unclassified; offered when the repository's is newer
        Lines out = {"plus42:", "  UNCLASSIFIED VERSION CHANGE",
                     "  Installed version:  plus42-1.5.5a-x86_64-1_SBo",
                     "  Repo version:  plus42-1.5.5c-x86_64-1_SBo",
                     "bar:", "  UNCLASSIFIED VERSION CHANGE",
                     "  Installed version:  bar-2.0b-x86_64-1_SBo",
                     "  Repo version:  bar-2.0a-x86_64-1_SBo"};
        auto r = parseSbopkgUpdates(out);
        CHECK(r.size() == 1);
        CHECK(r[0].name == "plus42" && r[0].op == "upgrade" && r[0].installed == "1.5.5a-x86_64-1_SBo" &&
              r[0].available == "1.5.5c-x86_64-1_SBo" && !r[0].description.empty());
    }
    {   // sbopkg -g
        Lines out = {"Found the following matches for ardour:", "NAME                VERSION",
                     "audio/Ardour        9.10.0", "audio/ardour-lv2    1.0"};
        auto r = parseSbopkgSearch(out, inst);
        CHECK(r.size() == 2);
        CHECK(r[0].name == "Ardour" && r[0].available == "9.10.0" && r[0].op == "upgrade");
        CHECK(r[1].name == "ardour-lv2" && r[1].op == "install");
        CHECK(r[0].description.empty());   // filled from the repository's index by the window
    }
    {   // slackpkg upgrade-all (batch, answer n)
        Lines out = {"Looking for packages to upgrade. Please wait... DONE", "",
                     "openssl-1.1.1zb-x86_64-1_slack15.0.txz", "bash-5.1.016-x86_64-2_slack15.0.txz", "",
                     "Total package(s): 2", "", "Do you wish to upgrade selected packages (Y/n)? n"};
        auto r = parseSlackpkgList(out, inst, "upgrade");
        CHECK(r.size() == 2);
        CHECK(r[0].name == "openssl" && r[0].installed == "1.1.1w-x86_64-1_slack15.0");
        CHECK(r[0].available == "1.1.1zb-x86_64-1_slack15.0");
        CHECK(r[1].name == "bash" && r[1].op == "upgrade");
        // with slackpkg+: the repository is not put in the description
        Lines plus = {"[ Repository               ] [ Package                                  ]",
                      "  patches                      zstd-1.6.0-x86_64-1_slack15.0.txz         ",
                      "  extra                        tigervnc-1.16.2-x86_64-5_slack15.0.txz    ",
                      "Total package(s): 2"};
        auto u = parseSlackpkgList(plus, inst, "upgrade");
        auto n = parseSlackpkgList(plus, inst, "install");
        CHECK(u.size() == 2 && u[0].name == "zstd" && u[0].description.empty());
        CHECK(n.size() == 2 && n[1].name == "tigervnc" && n[1].description == "new package");
    }
    {   // slackpkg search
        Lines out = {"The list below shows all packages with name matching \"ssl\".", "",
                     "[ installed ] - bash-5.1.016-x86_64-1",
                     "[uninstalled] - libressl-3.5.3-x86_64-1",
                     "[  upgrade  ] - openssl-1.1.1w-x86_64-1_slack15.0 --> openssl-1.1.1zb-x86_64-1_slack15.0",
                     "[  upgrade  ] - glibc-2.33-x86_64-5 / glibc-2.33-x86_64-6",
                     "            --> glibc-2.33-x86_64-7_slack15.0"};
        auto r = parseSlackpkgSearch(out);
        CHECK(r.size() == 4);
        CHECK(r[0].name == "bash" && r[0].installed == "5.1.016-x86_64-1" && r[0].op == "reinstall");
        CHECK(r[1].name == "libressl" && r[1].installed.empty() && r[1].op == "install");
        CHECK(r[2].name == "openssl" && r[2].available == "1.1.1zb-x86_64-1_slack15.0");
        CHECK(r[3].name == "glibc" && r[3].available == "2.33-x86_64-7_slack15.0");
    }
    {   // slackpkg search with slackpkg+ (TERSESEARCH on / tiny / off); masked rows are left out
        Lines out = {"[upgr] patches     : slackware64:zstd-1.5.2-x86_64-1 --> zstd-1.6.0-x86_64-1_slack15.0",
                     "[unin] extra       : libressl-3.5.3-x86_64-1",
                     "[mask] slackware64 : openssl-1.1.1m-x86_64-1",
                     "[I] patches : openssl-1.1.1zh-x86_64-1_slack15.0",
                     "[M] slackware64 : openssl-solibs-1.1.1m-x86_64-1",
                     "[ Status ] [ Repository ] [ Package ]",
                     "  installed      patches      bash-5.1.016-x86_64-1",
                     "  uninstalled(masked)  slackware64  curl-7.81.0-x86_64-1"};
        auto r = parseSlackpkgSearch(out);
        CHECK(r.size() == 4);
        CHECK(r[0].name == "zstd" && r[0].op == "upgrade" && r[0].installed == "1.5.2-x86_64-1" &&
              r[0].available == "1.6.0-x86_64-1_slack15.0" && r[0].description.empty());
        CHECK(r[1].name == "libressl" && r[1].op == "install" && r[1].installed.empty());
        CHECK(r[2].name == "openssl" && r[2].installed == "1.1.1zh-x86_64-1_slack15.0" &&
              r[2].description.empty());   // no repository in the description
        CHECK(r[3].name == "bash" && r[3].installed == "5.1.016-x86_64-1");
    }
    {   // real capture: slapt-get lists the original 15.0 build and the patched one
        InstalledMap i2 = {{"brotli", "brotli-1.2.1-x86_64-1_slack15.0"}, {"curl", "curl-7.81.0-x86_64-1"}};
        Lines out = {"brotli-1.0.9-x86_64-7 [inst=no]: brotli (Brotli compression format)",
                     "brotli-1.2.1-x86_64-1_slack15.0 [inst=yes]: brotli (Brotli compression format)",
                     "curl-7.81.0-x86_64-1 [inst=yes]: curl (command line URL data transfer tool)",
                     "curl-8.17.0-x86_64-1_slack15.0 [inst=no]: curl (command line URL data transfer tool)"};
        auto r = parseSlaptGetSearch(out, i2);
        CHECK(r.size() == 2);
        CHECK(r[0].name == "brotli" && r[0].available == "1.2.1-x86_64-1_slack15.0" && r[0].op == "reinstall");
        CHECK(r[0].description == "brotli (Brotli compression format)");   // no "(installed)": see the versions
        CHECK(r[1].name == "curl" && r[1].available == "8.17.0-x86_64-1_slack15.0" && r[1].op == "upgrade");
    }
    {   // real capture: sbopkg -c with "Note:" lines and only newer-than-repo packages
        Lines out = {"[ Checking for potential updates ]", "  0%[        ]", "VASSAL:",
                     "  INSTALLED PACKAGE IS NEWER THAN REPO",
                     "  Installed version:  VASSAL-3.8.2-x86_64-1_SBo",
                     "  Repo version:  VASSAL-3.8.1-x86_64-1_SBo",
                     "antigravity-cli:", "  INSTALLED PACKAGE IS NEWER THAN REPO",
                     "  Installed version:  antigravity-cli-1.5.15-x86_64-1_SBo",
                     "  Repo version:  antigravity-cli-1.5.10-x86_64-1_SBo",
                     "  Note: repo version not obtainable by standard method, may be inaccurate.",
                     "", "Potential update list complete."};
        CHECK(parseSbopkgUpdates(out).empty());
    }
    {   // real capture: slackpkg with nothing to upgrade
        Lines out = {"", "Checking local integrity... DONE", "Looking for packages to upgrade. Please wait... DONE", "",
                     "No packages match the pattern for upgrade. Try:", "", "\t/usr/sbin/slackpkg install|reinstall ", ""};
        CHECK(parseSlackpkgList(out, inst, "upgrade").empty());
    }
    {   // isSatisfied: after slapt-get upgraded expat, slackpkg's row is done too
        InstalledMap now = {{"expat", "expat-2.11.0-x86_64-1_slack15.0"}, {"figlet", "figlet-2.2.5-x86_64-2_SBo"}};
        PkgRow r;
        r.name = "expat";
        r.available = "2.11.0-x86_64-1_slack15.0";
        CHECK(isSatisfied(r, now));
        r.available = "2.12.0-x86_64-1_slack15.0";
        CHECK(!isSatisfied(r, now));
        r.name = "figlet";
        r.available = "2.2.5";   // SlackBuild version only
        CHECK(isSatisfied(r, now));
        r.name = "cowsay";
        CHECK(!isSatisfied(r, now));
        CHECK(compareFullVersions("1.16.0-x86_64-4_slack15.0", "1.16.0-x86_64-3") > 0);
    }
    {   // helpers
        CHECK(compareVersions("1.10", "1.9") == 1);
        CHECK(compareVersions("2.0", "2.0") == 0);
        CHECK(compareVersions("1.0", "1.0.1") == -1);
        CHECK(compareVersions("9.10.0", "9.9.0") == 1);
        CHECK(compareVersions("1.2a", "1.2") == 1);
        CHECK(originOf("1_SBo") == "SlackBuilds.org");
        CHECK(originOf("1") == "Slackware");
        CHECK(originOf("3_slack15.0") == "Slackware");
        CHECK(originOf("1alien") == "alien");
        CHECK(originOf("x64").empty());   // "RealVNC-Connect-8.0.1-Linux-x64": no build number
        CHECK(originOf("").empty());
        CHECK(stripAnsi("\033[1;36mhello\033[0m") == "hello");
        CHECK(stripAnsi("Fetching...  0%\b\b\b\b 50%\b\b\b\b100%") == "Fetching...100%");
        CHECK(isValidPackageName("gtk+3"));
        CHECK(!isValidPackageName("-rf"));
        CHECK(!isValidPackageName("a;b"));
        CHECK(!isValidPackageName("a b"));
        CHECK(!isValidPackageName("$(x)"));
    }
    {   // helper whitelist
        Plan p;
        std::string err;
        CHECK(buildPlan("slapt-get", "install", {"foo", "bar"}, p, err));
        CHECK(p.steps.size() == 1 && p.steps[0].back() == "bar");
        // slapt-src without its own dependency lookup (a dependency was skipped)
        CHECK(buildPlan("slapt-src", "install-nodep", {"chrpath", "letos"}, p, err));
        CHECK(p.steps.size() == 1 &&
              p.steps[0] == std::vector<std::string>({"/usr/bin/slapt-src", "-y", "-n", "--install", "chrpath", "letos"}));
        CHECK(!buildPlan("slapt-get", "install-nodep", {"foo"}, p, err));   // slapt-src only
        // reinstalling the installed version: slackpkg and slapt-get only
        CHECK(buildPlan("slapt-get", "reinstall", {"bash"}, p, err));
        CHECK(p.steps.size() == 1 &&
              p.steps[0] == std::vector<std::string>({"/usr/sbin/slapt-get", "-y", "--install", "--reinstall", "bash"}));
        CHECK(buildPlan("slackpkg", "reinstall", {"bash"}, p, err));
        CHECK(p.steps.size() == 1 && p.steps[0].back() == "bash" && p.steps[0][p.steps[0].size() - 2] == "reinstall");
        CHECK(!buildPlan("sbopkg", "reinstall", {"foo"}, p, err));
        CHECK(!buildPlan("slapt-src", "reinstall", {"foo"}, p, err));
        CHECK(!buildPlan("sbopkg", "install-nodep", {"foo"}, p, err));
        CHECK(!buildPlan("slapt-get", "install", {"foo;rm"}, p, err));
        CHECK(!buildPlan("slapt-get", "install", {"--remove"}, p, err));
        CHECK(!buildPlan("bash", "install", {"foo"}, p, err));
        CHECK(!buildPlan("slackpkg", "remove", {"foo"}, p, err));
        CHECK(!buildPlan("slapt-get", "search", {}, p, err));
        CHECK(buildPlan("pkgtools", "remove", {"foo-1.0-x86_64-1_SBo"}, p, err));
        CHECK(p.steps[0][0] == "/sbin/removepkg");
        // install-tool: only a known name; address and checksum come from the helper
        CHECK(buildPlan("pkgtools", "install-tool", {"sbopkg"}, p, err) && p.stopOnError && p.steps.size() == 6);
        CHECK(p.steps[2][0] == "/usr/bin/curl" && p.steps[2].back() == toolPackage("sbopkg")->url);
        CHECK(p.steps[3] == std::vector<std::string>({"/bin/sha256sum", "-c", "-"}));
        CHECK(p.feed == std::string(toolPackage("sbopkg")->sha256) + "  /var/cache/silk/sbopkg-0.38.3-noarch-1_wsr.tgz\n");
        CHECK(p.steps[4] == std::vector<std::string>({"/sbin/upgradepkg", "--install-new",
                                                      "/var/cache/silk/sbopkg-0.38.3-noarch-1_wsr.tgz"}));
        CHECK(!buildPlan("pkgtools", "install-tool", {"slapt-get"}, p, err));   // built from SBo instead
        CHECK(!buildPlan("pkgtools", "install-tool", {"https://example.org/x.tgz"}, p, err));
        CHECK(!buildPlan("pkgtools", "install-tool", {"sbopkg", "x"}, p, err));
        CHECK(!buildPlan("pkgtools", "install-tool", {}, p, err));
        CHECK(!buildPlan("sbopkg", "install-tool", {"sbopkg"}, p, err));
        CHECK(std::string(toolPackage("sbopkg")->sha256).size() == 64);
        // slackpkg: Slackware's package for the release and machine
        CHECK(toolPackage("sbopkg", "", "") && toolPackage("sbopkg", "15.0", "aarch64"));
        CHECK(std::string(toolPackage("slackpkg", "15.0", "x86_64")->url).find("/slackware64-15.0/") != std::string::npos);
        CHECK(std::string(toolPackage("slackpkg", "15.0", "x86")->url).find("/slackware-15.0/") != std::string::npos);
        CHECK(std::string(toolPackage("slackpkg", "current", "x86_64")->url).find("/slackware64-current/") != std::string::npos);
        CHECK(std::string(toolPackage("slackpkg", "current", "x86")->url).find("/slackware-current/") != std::string::npos);
        CHECK(!toolPackage("slackpkg", "14.2", "x86_64") && !toolPackage("slackpkg", "15.0", "aarch64") &&
              !toolPackage("slackpkg", "", ""));
        CHECK(std::string(toolPackage("slackpkg", "current", "x86")->sha256).size() == 64);
        if (const ToolPackage* tp = toolPackage("slackpkg")) {   // on a Slackware 15.0 or -current machine
            CHECK(buildPlan("pkgtools", "install-tool", {"slackpkg"}, p, err) && p.steps[2].back() == tp->url);
            CHECK(p.feed == std::string(tp->sha256) + "  /var/cache/silk/" + tp->file + "\n");
        }
        CHECK(buildPlan("sbopkg", "refresh", {}, p, err) && p.feed == "C\n");   // a new sbopkg's first question
        CHECK(buildPlan("sbopkg", "install", {"a", "b"}, p, err));
        CHECK(p.steps[0].back() == "a b");
        CHECK(buildPlan("slackpkg", "upgrade", {"openssl"}, p, err) && p.feed == "K\n");
    }

    {   // root helper: every action it accepts, its arguments, and what it refuses
        Plan p;
        std::string err;
        auto ok = [&](const char* tool, const char* action, std::vector<std::string> args) {
            err.clear();
            return buildPlan(tool, action, args, p, err) && err.empty();
        };
        auto refused = [&](const char* tool, const char* action, std::vector<std::string> args) {
            err.clear();
            return !buildPlan(tool, action, args, p, err) && !err.empty();   // always with a reason
        };
        using V = std::vector<std::string>;
        // the package managers: the actions and their exact commands
        CHECK(ok("slapt-get", "refresh", {}) && p.steps == std::vector<V>{{"/usr/sbin/slapt-get", "--update"}});
        CHECK(ok("slapt-get", "upgrades", {}) &&
              p.steps == std::vector<V>{{"/usr/sbin/slapt-get", "--upgrade", "--simulate"}});
        CHECK(ok("slapt-get", "search", {"vim"}) && p.steps == std::vector<V>{{"/usr/sbin/slapt-get", "--search", "vim"}});
        CHECK(ok("slapt-get", "upgrade", {"vim"}) &&
              p.steps == std::vector<V>{{"/usr/sbin/slapt-get", "-y", "--install", "vim"}});
        CHECK(ok("slapt-src", "refresh", {}) && p.steps == std::vector<V>{{"/usr/bin/slapt-src", "--update"}});
        CHECK(ok("slapt-src", "list", {}) && p.steps == std::vector<V>{{"/usr/bin/slapt-src", "--list"}});
        CHECK(ok("slapt-src", "search", {"vim"}) && p.steps == std::vector<V>{{"/usr/bin/slapt-src", "--search", "vim"}});
        CHECK(ok("slapt-src", "install", {"vim"}) &&
              p.steps == std::vector<V>{{"/usr/bin/slapt-src", "-y", "--install", "vim"}});
        CHECK(ok("slapt-src", "upgrade-nodep", {"a", "b"}) &&
              p.steps == std::vector<V>{{"/usr/bin/slapt-src", "-y", "-n", "--install", "a", "b"}});
        CHECK(ok("sbopkg", "refresh", {}) && p.steps == std::vector<V>{{"/usr/sbin/sbopkg", "-r"}});
        CHECK(ok("sbopkg", "upgrades", {}) && p.steps == std::vector<V>{{"/usr/sbin/sbopkg", "-c"}});
        CHECK(ok("sbopkg", "search", {"vim"}) && p.steps == std::vector<V>{{"/usr/sbin/sbopkg", "-g", "vim"}});
        CHECK(ok("sbopkg", "upgrade", {"a", "b"}) &&
              p.steps == std::vector<V>{{"/usr/sbin/sbopkg", "-B", "-e", "continue", "-i", "a b"}});
        const V sp = {"/usr/sbin/slackpkg", "-dialog=off", "-batch=on"};
        auto slackpkg = [&](V extra) {
            V v = sp;
            v.insert(v.end(), extra.begin(), extra.end());
            return std::vector<V>{v};
        };
        CHECK(ok("slackpkg", "refresh", {}) && p.steps == slackpkg({"-default_answer=y", "update"}));
        CHECK(ok("slackpkg", "upgrades", {}) && p.steps == slackpkg({"-default_answer=n", "upgrade-all"}));
        CHECK(ok("slackpkg", "newpkgs", {}) && p.steps == slackpkg({"-default_answer=n", "install-new"}));
        CHECK(ok("slackpkg", "search", {"vim"}) && p.steps == slackpkg({"search", "vim"}));
        CHECK(ok("slackpkg", "install", {"vim"}) && p.steps == slackpkg({"-default_answer=y", "install", "vim"}));
        CHECK(ok("slackpkg", "reinstall", {"a", "b"}) &&
              p.steps == slackpkg({"-default_answer=y", "reinstall", "a", "b"}));
        // nothing is run through a shell and no command takes its path from the request
        for (const char* t : {"slapt-get", "slapt-src", "sbopkg", "slackpkg"})
            for (const char* a : {"refresh", "upgrades", "list", "newpkgs", "search", "install", "upgrade"})
                if (ok(t, a, std::string(a) == "search" || std::string(a) == "install" || std::string(a) == "upgrade"
                                 ? V{"vim"} : V{}))
                    for (const auto& step : p.steps)
                        CHECK(step[0][0] == '/' && step[0] != "/bin/sh" && step[0] != "/bin/bash");

        // wrong number of arguments
        CHECK(refused("slapt-get", "refresh", {"x"}));
        CHECK(refused("slackpkg", "upgrades", {"x"}));
        CHECK(refused("slapt-get", "search", {}));
        CHECK(refused("sbopkg", "search", {"a", "b"}));
        CHECK(refused("slackpkg", "install", {}));
        CHECK(refused("slapt-src", "install", {}));
        CHECK(ok("slapt-get", "install", V(1000, "a")));
        CHECK(refused("slapt-get", "install", V(1001, "a")));
        CHECK(refused("pkgtools", "remove", V(1001, "a")));
        // unknown tools and actions
        CHECK(refused("", "refresh", {}));
        CHECK(refused("SLAPT-GET", "refresh", {}));
        CHECK(refused("slapt-get", "", {}));
        CHECK(refused("slapt-get", "remove", {"vim"}));           // removing is removepkg's (pkgtools)
        CHECK(refused("sbopkg", "remove", {"vim"}));
        CHECK(refused("slackpkg", "clean-system", {}));
        CHECK(refused("slackpkg", "list", {}));
        CHECK(refused("slapt-get", "newpkgs", {}));
        CHECK(refused("pkgtools", "refresh", {}));
        CHECK(refused("pkgtools", "install", {"vim"}));
        CHECK(refused("slapt-get", "write-config", {"/etc/slapt-get/slapt-getrc", "61"}));   // pkgtools only
        // package names: no options, no shell or path characters, no spaces
        // (sbopkg gets the names joined in one argument)
        for (const char* bad : {"-y", "--remove", "a b", "a;b", "a|b", "a&b", "$(id)", "`id`", "a/b", "../x", "a\nb",
                                "a\tb", "", "*", "a'b", "a\"b", "a>b", "a<b", "~root"}) {
            CHECK(refused("sbopkg", "install", {"ok", bad}));
            CHECK(refused("slackpkg", "install", {bad}));
            CHECK(refused("slapt-get", "search", {bad}));
            CHECK(refused("pkgtools", "remove", {bad}));
        }
        CHECK(ok("slapt-get", "install", {"gtk+3", "libstdc++-compat", "python3.11", "font_x"}));

        // removepkg: package names only, any number
        CHECK(ok("pkgtools", "remove", {"a-1-x86_64-1", "b-2-noarch-1_SBo"}) &&
              p.steps == std::vector<V>{{"/sbin/removepkg", "a-1-x86_64-1", "b-2-noarch-1_SBo"}});
        CHECK(refused("pkgtools", "remove", {}));

        // write-config: a configuration file from the fixed list, and its contents in hex
        CHECK(ok("pkgtools", "write-config", {"/etc/slackpkg/mirrors", toHex("http://x/\n")}));
        CHECK(p.writePath == "/etc/slackpkg/mirrors" && p.writeContent == "http://x/\n" && p.steps.empty() &&
              p.backupSuffix == ".silk.bak" && !p.keepOwner);
        CHECK(ok("pkgtools", "write-config", {"/etc/slackpkg/mirrors", ""}) && p.writeContent.empty());
        CHECK(refused("pkgtools", "write-config", {"/etc/passwd", toHex("x")}));
        CHECK(refused("pkgtools", "write-config", {"/etc/slackpkg/../passwd", toHex("x")}));
        CHECK(refused("pkgtools", "write-config", {"/etc/slackpkg/mirrors", "6"}));     // odd length
        CHECK(refused("pkgtools", "write-config", {"/etc/slackpkg/mirrors", "zz"}));    // not hex
        CHECK(refused("pkgtools", "write-config", {"/etc/slackpkg/mirrors", std::string(2 * kMaxConfigSize + 2, '6')}));
        CHECK(ok("pkgtools", "write-config", {"/etc/slackpkg/mirrors", std::string(2 * kMaxConfigSize, '6')}));
        CHECK(refused("pkgtools", "write-config", {"/etc/slackpkg/mirrors"}));
        CHECK(refused("pkgtools", "write-config", {"/etc/slackpkg/mirrors", "61", "61"}));
        // config-merge: only a .new file that passes every check
        CHECK(refused("pkgtools", "config-merge", {"/etc/passwd.new", toHex("x")}));
        CHECK(refused("pkgtools", "config-merge", {"/etc/does-not-exist.conf.new", toHex("x")}));
        CHECK(refused("pkgtools", "config-merge", {"/etc/x.new"}));
        CHECK(refused("slackpkg", "config-merge", {"/etc/x.new", toHex("x")}));
        // the other config-* actions take only .new paths, also when mixed with good ones
        for (const char* a : {"config-diff", "config-overwrite", "config-read", "config-remove"}) {
            CHECK(refused("pkgtools", a, {}));
            CHECK(refused("pkgtools", a, {"vim"}));                  // a package name is not a path
            CHECK(refused("pkgtools", a, {"/tmp/x.new"}));
            CHECK(refused("pkgtools", a, {"/etc/does-not-exist.conf.new"}));
        }
        // clean-cache: only the known caches, by name; the directories come from the tools' files
        CHECK(refused("pkgtools", "clean-cache", {}));
        CHECK(refused("pkgtools", "clean-cache", {"/var/cache/slapt-get"}));
        CHECK(refused("pkgtools", "clean-cache", {"home"}));
        CHECK(refused("pkgtools", "clean-cache", V(7, "slapt-get-packages")));
        CHECK(refused("slapt-get", "clean-cache", {"slapt-get-packages"}));
        // install-tool: see above

        // the check-only helper (tray icon, no password): refresh and list
        // updates of a package manager, without arguments
        for (const char* t : {"slackpkg", "sbopkg", "slapt-get", "slapt-src"}) {
            for (const char* a : {"refresh", "upgrades", "list", "newpkgs"}) {
                CHECK(isCheckAction(t, a, {}));
                CHECK(!isCheckAction(t, a, {"x"}));
            }
            for (const char* a : {"install", "upgrade", "reinstall", "install-nodep", "search", "remove", "write-config",
                                  "config-merge", "config-overwrite", "config-read", "config-remove", "config-diff",
                                  "clean-cache", "install-tool", "", "REFRESH"})
                CHECK(!isCheckAction(t, a, {}));
        }
        for (const char* a : {"refresh", "upgrades", "list", "newpkgs", "remove", "install-tool", "clean-cache"})
            CHECK(!isCheckAction("pkgtools", a, {}));
        CHECK(!isCheckAction("", "refresh", {}) && !isCheckAction("bash", "refresh", {}));
        // and what it accepts only reads: no install, no answer "yes" to slackpkg's questions
        for (const char* t : {"slackpkg", "sbopkg", "slapt-get", "slapt-src"})
            for (const char* a : {"upgrades", "list", "newpkgs"})
                if (ok(t, a, {}))
                    for (const auto& step : p.steps)
                        for (const auto& w : step)
                            CHECK(w != "--install" && w != "-i" && w != "-default_answer=y" && w != "-y");

        // ENV requests: the proxy variables with any value; MAKEFLAGS only "-jN", N 1-256
        for (const char* n : {"http_proxy", "https_proxy", "ftp_proxy", "no_proxy", "HTTP_PROXY", "HTTPS_PROXY",
                              "FTP_PROXY", "NO_PROXY"}) {
            CHECK(allowedEnv(n, "http://proxy.example:3128/"));
            CHECK(allowedEnv(n, ""));
        }
        for (const char* v : {"", "-j1", "-j9", "-j16", "-j99", "-j100", "-j256"}) CHECK(allowedEnv("MAKEFLAGS", v));
        for (const char* v : {"-j0", "-j00", "-j01", "-j257", "-j999", "-j1000", "-j", "j16", "16", "-l4", "-j 4",
                              "-j4 ", " -j4", "-j4 -l2", "-j4;id", "-j8 CC=evil", "-j08", "-j4\n", "-J4", "--jobs=4", "-j+4", "-j-4"})
            CHECK(!allowedEnv("MAKEFLAGS", v));
        for (const char* n : {"PATH", "LD_PRELOAD", "LD_LIBRARY_PATH", "HOME", "SHELL", "IFS", "BASH_ENV", "ENV",
                              "makeflags", "MAKEFLAGS ", "http_proxy ", "", "SBO_ARCH", "TMP", "OUTPUT"})
            CHECK(!allowedEnv(n, "-j4"));
    }

    {   // held packages: the line each tool's list gets, and reading them back
        using VS = std::vector<std::string>;
        CHECK(holdFile(ToolId::Slackpkg) == "/etc/slackpkg/blacklist");
        CHECK(holdFile(ToolId::SlaptGet) == "/etc/slapt-get/slapt-getrc");
        CHECK(holdFile(ToolId::Sbopkg) == "/etc/sbopkg/blacklist");
        CHECK(holdFile(ToolId::SlaptSrc).empty() && holdFile(ToolId::Pkgtools).empty());

        // slackpkg: a line with the name ('+' and '.' escaped); patterns are not names
        const std::string sp = "# This is a blacklist file.\nkernel-generic\n[0-9]+_SBo\nwxGTK3-3.2.1-x86_64-1alien\n"
                               "kdenlive-21.12.*\n";
        CHECK(heldNames(ToolId::Slackpkg, sp) == (VS{"kernel-generic"}));
        std::string sp2 = addHold(ToolId::Slackpkg, sp, "gtk+3");
        CHECK(sp2 == sp + "gtk\\+3\n");
        sp2 = addHold(ToolId::Slackpkg, sp2, "python3.11");
        CHECK(sp2.find("\npython3\\.11\n") != std::string::npos);
        CHECK(heldNames(ToolId::Slackpkg, sp2) == (VS{"kernel-generic", "gtk+3", "python3.11"}));
        CHECK(addHold(ToolId::Slackpkg, sp2, "gtk+3") == sp2);                      // held already
        CHECK(removeHold(ToolId::Slackpkg, removeHold(ToolId::Slackpkg, sp2, "gtk+3"), "python3.11") == sp);
        CHECK(removeHold(ToolId::Slackpkg, sp, "kdenlive") == sp);                  // a pattern: left alone
        CHECK(removeHold(ToolId::Slackpkg, sp, "kernel-generic") ==
              "# This is a blacklist file.\n[0-9]+_SBo\nwxGTK3-3.2.1-x86_64-1alien\nkdenlive-21.12.*\n");
        CHECK(addHold(ToolId::Slackpkg, "", "vim") == "vim\n");
        CHECK(addHold(ToolId::Slackpkg, "x", "vim") == "x\nvim\n");                // no newline at the end before
        CHECK(addHold(ToolId::Slackpkg, sp, "a b") == sp && addHold(ToolId::Slackpkg, sp, "-x") == sp);   // not names

        // sbopkg: anchored to the whole package file name; a plain name also counts
        const std::string sb = "# blacklist\ndwm\nardour\n";
        CHECK(heldNames(ToolId::Sbopkg, sb) == (VS{"dwm", "ardour"}));
        std::string sb2 = addHold(ToolId::Sbopkg, sb, "MuseScore");
        CHECK(sb2 == sb + "^MuseScore-[^-]*-[^-]*-[^-]*$\n");
        sb2 = addHold(ToolId::Sbopkg, sb2, "python3.11-x");
        CHECK(sb2.find("^python3\\.11-x-[^-]*-[^-]*-[^-]*$") != std::string::npos);
        CHECK(heldNames(ToolId::Sbopkg, sb2) == (VS{"dwm", "ardour", "MuseScore", "python3.11-x"}));
        CHECK(addHold(ToolId::Sbopkg, sb2, "dwm") == sb2);                         // a plain line holds it already
        CHECK(removeHold(ToolId::Sbopkg, sb, "dwm") == "# blacklist\nardour\n");  // the plain line goes too
        CHECK(removeHold(ToolId::Sbopkg, sb2, "MuseScore").find("MuseScore") == std::string::npos);
        CHECK(removeHold(ToolId::Sbopkg, sb, "nothing") == sb);
        CHECK(addHold(ToolId::Sbopkg, "", "gtk+3") == "^gtk+3-[^-]*-[^-]*-[^-]*$\n");   // '+' is plain in grep's regex

        // slapt-get: an item of EXCLUDE=, the other items and lines kept
        const std::string sg = "WORKINGDIR=/var/cache/slapt-get\nEXCLUDE=^kernel-(generic|huge|modules|firmware)$\n"
                               "SOURCE=https://x/:OFFICIAL\n";
        CHECK(heldNames(ToolId::SlaptGet, sg).empty());                            // a pattern
        std::string sg2 = addHold(ToolId::SlaptGet, sg, "vim");
        CHECK(sg2.find("\nEXCLUDE=^kernel-(generic|huge|modules|firmware)$,^vim$\nSOURCE=") != std::string::npos);
        sg2 = addHold(ToolId::SlaptGet, sg2, "gtk+3");
        CHECK(sg2.find(",^vim$,^gtk\\+3$\n") != std::string::npos);
        CHECK(heldNames(ToolId::SlaptGet, sg2) == (VS{"vim", "gtk+3"}));
        CHECK(addHold(ToolId::SlaptGet, sg2, "vim") == sg2);
        CHECK(removeHold(ToolId::SlaptGet, removeHold(ToolId::SlaptGet, sg2, "vim"), "gtk+3") == sg);
        CHECK(addHold(ToolId::SlaptGet, "WORKINGDIR=/x\n", "vim") == "WORKINGDIR=/x\nEXCLUDE=^vim$\n");   // no EXCLUDE yet
        CHECK(addHold(ToolId::SlaptGet, "EXCLUDE=\n", "vim") == "EXCLUDE=^vim$\n");                      // an empty one
        CHECK(addHold(ToolId::SlaptGet, "#EXCLUDE=^a$\n", "vim") == "#EXCLUDE=^a$\nEXCLUDE=^vim$\n");   // commented out
        CHECK(removeHold(ToolId::SlaptGet, "EXCLUDE=^vim$\n", "vim") == "EXCLUDE=\n");
        CHECK(heldNames(ToolId::SlaptGet, "EXCLUDE=^a$, ^b$ ,^c.*$,d\n") == (VS{"a", "b"}));

        // Silk's own list: names only, sorted, each once
        CHECK(parseSilkHeld("# c\n\npartclone\n  MuseScore \nbad name\npartclone\n") == (VS{"MuseScore", "partclone"}));
        CHECK(formatSilkHeld({"b", "a", "b", "-x"}).find("\na\nb\n") != std::string::npos);
        CHECK(parseSilkHeld(formatSilkHeld({"gtk+3", "zstd"})) == (VS{"gtk+3", "zstd"}));
        CHECK(parseSilkHeld(formatSilkHeld({})).empty());
        {
            const char* old = getenv("XDG_CONFIG_HOME");
            const std::string saved = old ? old : "";
            char dir[] = "/tmp/silk-held-test-XXXXXX";
            CHECK(mkdtemp(dir) != nullptr);
            setenv("XDG_CONFIG_HOME", dir, 1);
            CHECK(silkHeldPath() == std::string(dir) + "/silk-held");
            CHECK(readSilkHeld().empty());                                         // no file yet
            CHECK(writeSilkHeld({"partclone", "MuseScore"}));
            CHECK(readSilkHeld() == (VS{"MuseScore", "partclone"}));
            unlink((std::string(dir) + "/silk-held").c_str());
            rmdir(dir);
            if (old) setenv("XDG_CONFIG_HOME", saved.c_str(), 1);
            else unsetenv("XDG_CONFIG_HOME");
        }

        // slapt-src and pkgtools keep no list: nothing changes
        CHECK(addHold(ToolId::SlaptSrc, "x\n", "vim") == "x\n" && heldNames(ToolId::SlaptSrc, "vim\n").empty());
        CHECK(removeHold(ToolId::Pkgtools, "vim\n", "vim") == "vim\n");
        // the files on this system can be read (no root needed to see what is held)
        for (ToolId t : {ToolId::Slackpkg, ToolId::SlaptGet, ToolId::Sbopkg}) {
            std::ifstream in(holdFile(t));
            if (in) {
                std::stringstream ss;
                ss << in.rdbuf();
                for (const auto& n : heldNames(t, ss.str())) CHECK(isValidPackageName(n));
            }
        }
    }

    {   // free space before a batch: the directories, one warning per file system
        // fake file systems: /tmp on its own (2 GB free), the rest on / (40 GB),
        // /var/cache on a nearly full one (300 MB)
        struct Fake {
            static bool fn(const std::string& p, std::uint64_t& dev, std::uint64_t& free) {
                if (p.rfind("/tmp", 0) == 0) { dev = 2; free = 2ull << 30; }
                else if (p.rfind("/var/cache", 0) == 0) { dev = 3; free = 300ull << 20; }
                else if (p.rfind("/nowhere", 0) == 0) return false;
                else { dev = 1; free = 40ull << 30; }
                return true;
            }
        };
        std::vector<BatchDir> d = {{"/tmp/SBo", "sbopkg builds", true},
                                   {"/var/cache/sbopkg", "sbopkg sources", false},
                                   {"/tmp", "built packages", false},
                                   {"/nowhere", "x", true},
                                   {"/", "installed packages", false}};
        auto low = lowSpace(d, Fake::fn);
        CHECK(low.size() == 2);
        CHECK(low[0].dirs == std::vector<std::string>({"/tmp/SBo", "/tmp"}) && low[0].advised == kBuildSpace &&
              low[0].freeBytes == (2ull << 30));
        CHECK(low[1].dirs == std::vector<std::string>({"/var/cache/sbopkg"}) && low[1].advised == kOtherSpace);
        CHECK(describe(low[0]) == "/tmp/SBo, /tmp (sbopkg builds, built packages): 2.0 GB free, 5.0 GB advised");
        // the same /tmp without the builds: enough
        CHECK(lowSpace({{"/tmp", "built packages", false}, {"/", "installed packages", false}}, Fake::fn).empty());
        CHECK(lowSpace({}, Fake::fn).empty());

        // the directories of each tool, / last, each once
        CHECK(batchDirs({}).empty() && batchDirs({ToolId::Pkgtools}).empty());
        auto sb = batchDirs({ToolId::Sbopkg, ToolId::SlaptSrc});
        CHECK(!sb.empty() && sb.back().dir == "/" && sb.back().what == "installed packages");
        int builds = 0, tmp = 0;
        for (const auto& b : sb) {
            CHECK(!b.dir.empty() && b.dir[0] == '/');
            builds += b.build;
            tmp += b.dir == "/tmp";
        }
        CHECK(builds >= 1 && tmp == 1);   // sbopkg's OUTPUT (default /tmp) and slapt-src's packages: one entry
        auto bin = batchDirs({ToolId::Slackpkg, ToolId::SlaptGet});
        CHECK(bin.size() >= 2 && bin.back().dir == "/");
        for (const auto& b : bin) CHECK(!b.build);

        // the real thing: a directory not made yet counts as its parent
        std::uint64_t dev1 = 0, free1 = 0, dev2 = 0, free2 = 0;
        CHECK(freeSpace("/tmp/silk-does-not-exist/a/b", dev1, free1) && freeSpace("/tmp", dev2, free2));
        CHECK(dev1 == dev2 && free1 > 0);
        CHECK(freeSpace("/", dev1, free1) && free1 > 0);
    }

    {   // SlackBuild dependencies no longer needed after a removal
        using VS = std::vector<std::string>;
        // X needs Y and Z; Y needs W and libslack; Z needs W; W needs V (not installed);
        // S (stays) needs Z2; X needs Z2 too; X needs gtk (Slackware's own);
        // C1 and C2 need each other (a circle), X needs C1; P needs Q, P stays
        SlackBuildRepo repo;
        auto sb = [&](const std::string& n, VS deps) { repo[n] = SlackBuild{n, "1", deps, false}; };
        sb("X", {"Y", "Z", "Z2", "gtk", "C1"});
        sb("Y", {"W", "libslack"});
        sb("Z", {"W"});
        sb("W", {"V"});
        sb("S", {"Z2"});
        sb("C1", {"C2"});
        sb("C2", {"C1"});
        sb("P", {"Q"});
        ReverseIndex idx;
        indexSlackBuilds(idx, repo);
        InstalledMap inst;
        for (const char* n : {"X", "Y", "Z", "W", "S", "Z2", "C1", "C2", "P", "Q", "libslack"})
            inst[n] = std::string(n) + "-1-x86_64-1_SBo";
        inst["gtk"] = "gtk-3.24-x86_64-1";   // Slackware's own: never offered
        auto names = [](const std::vector<UnusedDep>& v) {
            VS out;
            for (const auto& d : v) out.push_back(d.name);
            return out;
        };
        auto u = unusedDependencies(idx, inst, {"X"});
        // nearest first; Z2 stays (S needs it), gtk is not a SlackBuild, V is not installed
        CHECK(names(u) == (VS{"C1", "Y", "Z", "C2", "W", "libslack"}));
        CHECK(u[4].neededBy == (VS{"Y", "Z"}));                                   // W: both are going too
        CHECK(u[0].neededBy == (VS{"C2", "X"}));
        // removing both X and S frees Z2 as well
        CHECK(names(unusedDependencies(idx, inst, {"X", "S"})) == (VS{"C1", "Y", "Z", "Z2", "C2", "W", "libslack"}));
        // a slapt-get package that requires W keeps W
        indexSlaptGetData(idx, {"PACKAGE NAME:  tool-1-x86_64-1.txz", "PACKAGE REQUIRED:  W"});
        inst["tool"] = "tool-1-x86_64-1";
        CHECK(names(unusedDependencies(idx, inst, {"X"})) == (VS{"C1", "Y", "Z", "C2", "libslack"}));
        inst.erase("tool");   // not installed: does not count
        CHECK(names(unusedDependencies(idx, inst, {"X"})).size() == 6);
        // a program that stays and uses libslack's libraries keeps it; one that goes does not
        auto libs = [](const std::string& n) { return n == "libslack" ? VS{"gimp"} : VS{}; };
        inst["gimp"] = "gimp-2.10-x86_64-1";
        CHECK(names(unusedDependencies(idx, inst, {"X"}, libs)) == (VS{"C1", "Y", "Z", "C2", "W"}));
        CHECK(names(unusedDependencies(idx, inst, {"X", "gimp"}, libs)).size() == 6);
        // a library used by another candidate counts as needed by it
        auto libs2 = [](const std::string& n) { return n == "libslack" ? VS{"Z"} : VS{}; };
        u = unusedDependencies(idx, inst, {"X"}, libs2);
        CHECK(u.back().name == "libslack" && u.back().neededBy == (VS{"Y", "Z"}));
        // nothing for a package without SlackBuild data, or not installed
        CHECK(unusedDependencies(idx, inst, {"gtk"}).empty() && unusedDependencies(idx, inst, {"P2"}).empty());
        CHECK(unusedDependencies(idx, inst, {}).empty());
        // P stays: removing Q alone offers nothing (Q's requirer P stays; Q is the removed one)
        CHECK(unusedDependencies(idx, inst, {"Q"}).empty());

        // what the user ticked: a ticked one stays while a candidate needing it stays
        u = unusedDependencies(idx, inst, {"X"});
        CHECK(unusedToRemove(u, {}).empty());
        CHECK(unusedToRemove(u, {"Y", "Z", "W"}) == (VS{"Y", "Z", "W"}));
        CHECK(unusedToRemove(u, {"W"}).empty());                                  // Y and Z stay: W stays
        CHECK(unusedToRemove(u, {"Y", "W"}) == (VS{"Y"}));                         // Z stays: W stays
        CHECK(unusedToRemove(u, {"C1"}).empty() && unusedToRemove(u, {"C1", "C2"}) == (VS{"C1", "C2"}));
        CHECK(unusedToRemove(u, {"libslack"}).empty() && unusedToRemove(u, {"Y", "libslack"}) == (VS{"Y", "libslack"}));
    }

    {   // private temporary files: $XDG_RUNTIME_DIR when it is safe, else /tmp
        char tmpl[] = "/tmp/silk-test-tmpXXXXXX";
        char real[PATH_MAX];
        std::string dir = realpath(mkdtemp(tmpl), real) ? real : tmpl;   // mode 0700, ours
        CHECK(privateTempDir(dir.c_str()) == dir);
        CHECK(privateTempDir(nullptr) == "/tmp");
        CHECK(privateTempDir("") == "/tmp");
        CHECK(privateTempDir("run/user/1000") == "/tmp");             // not absolute
        CHECK(privateTempDir((dir + "/missing").c_str()) == "/tmp");
        CHECK(symlink(dir.c_str(), (dir + "/link").c_str()) == 0);
        CHECK(privateTempDir((dir + "/link").c_str()) == "/tmp");      // a symbolic link
        mkdir((dir + "/open").c_str(), 0700);
        chmod((dir + "/open").c_str(), 0755);
        CHECK(privateTempDir((dir + "/open").c_str()) == "/tmp");      // others may look in
        chmod((dir + "/open").c_str(), 0710);
        CHECK(privateTempDir((dir + "/open").c_str()) == "/tmp");
        std::ofstream(dir + "/file") << "x";
        chmod((dir + "/file").c_str(), 0600);
        CHECK(privateTempDir((dir + "/file").c_str()) == "/tmp");      // not a directory
        CHECK(privateTempDir("/") == "/tmp");                          // root's, and open
        const char* rt = getenv("XDG_RUNTIME_DIR");
        CHECK(privateTempDir() == privateTempDir(rt));

        std::string path;
        {
            TempFile t("silk-test", "line 1\nline 2", dir);
            CHECK(t.ok() && t.path().rfind(dir + "/silk-test-", 0) == 0 && t.path().size() == dir.size() + 17);
            path = t.path();
            std::ifstream in(path);
            std::stringstream ss;
            ss << in.rdbuf();
            CHECK(ss.str() == "line 1\nline 2");
            struct stat st;
            CHECK(stat(path.c_str(), &st) == 0 && (st.st_mode & 0777) == 0600 && st.st_uid == geteuid());
            TempFile t2("silk-test", "", dir);                             // an empty one, another name
            CHECK(t2.ok() && t2.path() != path);
        }
        CHECK(access(path.c_str(), F_OK) != 0);                         // removed with the object
        {
            TempFile big("silk-test", std::string(3 * 1024 * 1024, 'x'), dir);   // written in full
            struct stat st;
            CHECK(big.ok() && stat(big.path().c_str(), &st) == 0 && st.st_size == 3 * 1024 * 1024);
        }
        CHECK(!TempFile("silk-test", "x", dir + "/missing").ok());       // no such directory
        {
            TempFile d("silk-test", "x");                                 // the default place
            CHECK(d.ok() && d.path().rfind(privateTempDir() + "/silk-test-", 0) == 0);
        }
        unlink((dir + "/link").c_str());
        unlink((dir + "/file").c_str());
        rmdir((dir + "/open").c_str());
        rmdir(dir.c_str());
        CHECK(access(dir.c_str(), F_OK) != 0);                          // nothing left behind
    }

    {   // root helper: the file checks of a .new path (in a private directory)
        char tmpl[] = "/tmp/silk-test-newXXXXXX";
        char real[PATH_MAX];
        std::string dir = realpath(mkdtemp(tmpl), real) ? real : tmpl;
        auto put = [](const std::string& f) { std::ofstream(f) << "x\n"; };
        put(dir + "/a.conf.new");
        CHECK(isPlainNewFile(dir + "/a.conf.new"));                 // no current file
        put(dir + "/a.conf");
        CHECK(isPlainNewFile(dir + "/a.conf.new"));                 // current file a regular file
        CHECK(!isPlainNewFile(dir + "/a.conf"));                     // not a .new file
        CHECK(!isPlainNewFile(dir + "/missing.new"));
        CHECK(!isPlainNewFile(dir + "//a.conf.new"));                // not the canonical path
        CHECK(!isPlainNewFile(dir + "/./a.conf.new"));
        mkdir((dir + "/sub").c_str(), 0700);
        CHECK(!isPlainNewFile(dir + "/sub/../a.conf.new"));
        mkdir((dir + "/d.new").c_str(), 0700);
        CHECK(!isPlainNewFile(dir + "/d.new"));                      // a directory
        CHECK(symlink((dir + "/a.conf.new").c_str(), (dir + "/link.new").c_str()) == 0);
        CHECK(!isPlainNewFile(dir + "/link.new"));                   // the .new file is a link
        CHECK(symlink(dir.c_str(), (dir + "/linkdir").c_str()) == 0);
        CHECK(!isPlainNewFile(dir + "/linkdir/a.conf.new"));         // a link in its path
        put(dir + "/b.conf.new");
        CHECK(symlink("/etc/passwd", (dir + "/b.conf").c_str()) == 0);
        CHECK(!isPlainNewFile(dir + "/b.conf.new"));                 // the current file is a link
        put(dir + "/c.conf.new");
        mkdir((dir + "/c.conf").c_str(), 0700);
        CHECK(!isPlainNewFile(dir + "/c.conf.new"));                 // the current file is a directory
        CHECK(mkfifo((dir + "/f.new").c_str(), 0600) == 0);
        CHECK(!isPlainNewFile(dir + "/f.new"));                      // a fifo
        for (const char* f : {"a.conf.new", "a.conf", "link.new", "linkdir", "b.conf.new", "b.conf", "c.conf.new",
                              "f.new"})
            unlink((dir + "/" + f).c_str());
        for (const char* d : {"sub", "d.new", "c.conf", ""}) rmdir((dir + "/" + d).c_str());
        CHECK(access(dir.c_str(), F_OK) != 0);                       // all cleaned up
    }

    {   // terminal mode arguments (same as the original silk)
        using C = CliArgs::Cmd;
        auto a = parseCli({"u", "-y", "-31"});
        CHECK(a.cmd == C::Update && a.yes && a.sequence == "31" && a.error.empty());
        a = parseCli({"install", "figlet", "cowsay"});
        CHECK(a.cmd == C::Install && a.programs.size() == 2 && a.error.empty());
        a = parseCli({"s", "ardour"});
        CHECK(a.cmd == C::Search && a.programs[0] == "ardour");
        CHECK(parseCli({"--help"}).cmd == C::Help);
        a = parseCli({"libs"});
        CHECK(a.cmd == C::Libs && a.error.empty() && !a.plugins);
        a = parseCli({"libs", "--plugins"});
        CHECK(a.cmd == C::Libs && a.error.empty() && a.plugins);
        CHECK(parseCli({"libs", "-p"}).plugins);
        CHECK(!parseCli({"r", "foo", "-p"}).error.empty());   // -p belongs to libs
        CHECK(parseCli({"i", "foo", "--help"}).cmd == C::Help);
        CHECK(parseCli({"--version"}).cmd == C::Version);
        CHECK(parseCli({}).cmd == C::None);
        CHECK(!parseCli({"x"}).error.empty());               // unknown command
        CHECK(!parseCli({"i"}).error.empty());               // needs programs
        CHECK(!parseCli({"r", "foo;rm"}).error.empty());     // unsafe name
        CHECK(!parseCli({"u", "-5"}).error.empty());         // no tool 5
        CHECK(!parseCli({"u", "--bogus"}).error.empty());    // unknown option
        a = parseCli({"u", "--force"});
        CHECK(a.cmd == C::Update && a.force && a.error.empty());
        CHECK(parseCli({"l"}).error.empty() && parseCli({"c"}).error.empty());
        a = parseCli({"info", "eisl", "-f"});
        CHECK(a.cmd == C::Info && a.files && a.programs[0] == "eisl" && a.error.empty());
        CHECK(!parseCli({"info"}).error.empty());               // needs a name
        a = parseCli({"changelog", "vim", "openssl"});
        CHECK(a.cmd == CliArgs::Cmd::Changelog && a.error.empty() && a.programs.size() == 2);
        CHECK(!parseCli({"changelog"}).error.empty());          // needs a name
        CHECK(!parseCli({"changelog", "vim", "-f"}).error.empty());   // -f is for info
        CHECK(!parseCli({"i", "foo", "-f"}).error.empty());     // -f only for info
    }

    {   // .new configuration files
        CHECK(isNewConfigPath("/etc/slapt-get/slapt-srcrc.new"));
        CHECK(isNewConfigPath("/etc/ssh/sshd_config.new"));
        CHECK(isNewConfigPath("/usr/share/vim/vimrc.new"));
        CHECK(!isNewConfigPath("/etc/passwd.new"));            // never offered
        CHECK(!isNewConfigPath("/etc/shadow.new"));
        CHECK(!isNewConfigPath("/etc/rc.d/rc.inet1.conf.new"));
        CHECK(!isNewConfigPath("/tmp/foo.new"));               // outside the allowed places
        CHECK(!isNewConfigPath("/etc/../root/x.new"));
        CHECK(!isNewConfigPath("/etc/foo.conf"));               // not a .new file
        CHECK(!isNewConfigPath("/etc/a b.new"));
        CHECK(!isNewConfigPath("etc/foo.new"));
        Plan p;
        std::string err;
        CHECK(!buildPlan("pkgtools", "config-remove", {"/etc/passwd.new"}, p, err));
        CHECK(!buildPlan("pkgtools", "config-overwrite", {"/tmp/x.new"}, p, err));
        CHECK(!buildPlan("pkgtools", "config-remove", {"/etc/does-not-exist.conf.new"}, p, err));
        CHECK(!buildPlan("slapt-get", "config-remove", {"/etc/x.new"}, p, err));
        CHECK(!buildPlan("pkgtools", "remove", {"/etc/x.new"}, p, err));   // paths only for config-*
    }

    {   // Slackware series (lines from the real pkglist / package_data)
        CHECK(seriesFromLocation("./slackware64/a") == "a");
        CHECK(seriesFromLocation("./slackware/kde") == "kde");
        CHECK(seriesFromLocation("./extra/aspell-word-lists") == "extra");
        CHECK(seriesFromLocation("./patches/packages") == "");
        Lines pkglist = {
            "extra aspell-af 0.50_0 x86_64 5 aspell-af-0.50_0-x86_64-5 ./extra/aspell-word-lists txz",
            "patches curl 8.17.0 x86_64 1_slack15.0 curl-8.17.0-x86_64-1_slack15.0 ./patches/packages txz",
            "slackware64 bash 5.1.016 x86_64 1 bash-5.1.016-x86_64-1 ./slackware64/a txz",
            "slackware64 curl 7.81.0 x86_64 1 curl-7.81.0-x86_64-1 ./slackware64/n txz",
            "patches kernel-generic 5.15.223 x86_64 1 kernel-generic-5.15.223-x86_64-1 ./patches/packages/linux-5.15.223 txz",
            "slackware64 kernel-generic 5.15.19 x86_64 2 kernel-generic-5.15.19-x86_64-2 ./slackware64/a txz",
            "patches onlypatched 1.0 x86_64 1_slack15.0 onlypatched-1.0-x86_64-1_slack15.0 ./patches/packages txz"};
        auto m = parseSlackpkgPkglist(pkglist);
        CHECK(m["bash"] == "a");
        CHECK(m["curl"] == "n");                 // patched package keeps its series
        CHECK(m["kernel-generic"] == "a");
        CHECK(m["aspell-af"] == "extra");
        CHECK(m["onlypatched"] == "patches");
        Lines pd = {"PACKAGE NAME:  bash-5.1.016-x86_64-1.txz",
                    "PACKAGE MIRROR:  https://slackware.osuosl.org/slackware64-15.0/",
                    "PACKAGE PRIORITY:  2", "PACKAGE LOCATION:  ./slackware64/a",
                    "PACKAGE NAME:  bsd-games-2.17-x86_64-3.txz", "PACKAGE LOCATION:  ./slackware64/y"};
        auto m2 = parseSlaptGetPackageData(pd);
        CHECK(m2["bash"] == "a" && m2["bsd-games"] == "y");
    }

    {   // patches replace originals even when their version looks lower (real cases)
        CHECK(supersedes("3.2.3-x86_64-1_slack15.0", "3.2.4-x86_64-1"));                       // at
        CHECK(!supersedes("3.2.4-x86_64-1", "3.2.3-x86_64-1_slack15.0"));
        CHECK(supersedes("1.0.10-x86_64-1_slack15.0", "1.0_20220114_e569f23e-x86_64-1"));      // ksh93
        CHECK(supersedes("8.17.0-x86_64-1_slack15.0", "7.81.0-x86_64-1"));
        CHECK(supersedes("5.15.223-x86_64-1", "5.15.209-x86_64-1"));                            // newest kernel
        InstalledMap i3 = {{"at", "at-3.2.3-x86_64-1_slack15.0"}};
        auto r = parseSlaptGetSearch({"at-3.2.4-x86_64-1 [inst=no]: at (delayed command execution)",
                                      "at-3.2.3-x86_64-1_slack15.0 [inst=yes]: at (delayed command execution)"},
                                     i3);
        CHECK(r.size() == 1 && r[0].available == "3.2.3-x86_64-1_slack15.0" && r[0].op == "reinstall");
        Lines txt = {"PACKAGE NAME:  at-3.2.4-x86_64-1.txz", "PACKAGE LOCATION:  ./slackware64/ap", "",
                     "PACKAGE NAME:  at-3.2.3-x86_64-1_slack15.0.txz", "PACKAGE LOCATION:  ./patches/packages", ""};
        auto d = parsePackagesTxt(txt);
        CHECK(d.size() == 1 && d[0].version == "3.2.3-x86_64-1_slack15.0" && d[0].series == "ap");
    }
    {   // PACKAGES.TXT (real format)
        Lines txt = {"PACKAGE NAME:  bsd-games-2.17-x86_64-3.txz", "PACKAGE LOCATION:  ./slackware64/y",
                     "PACKAGE SIZE (compressed):  1904 K", "PACKAGE SIZE (uncompressed):  6400 K",
                     "PACKAGE DESCRIPTION:", "bsd-games: bsd-games (Classic BSD text games collection)",
                     "bsd-games: ", "",
                     "PACKAGE NAME:  curl-7.81.0-x86_64-1.txz", "PACKAGE LOCATION:  ./slackware64/n",
                     "PACKAGE DESCRIPTION:", "curl: curl (command line URL data transfer tool)", "",
                     "PACKAGE NAME:  curl-8.17.0-x86_64-1_slack15.0.txz", "PACKAGE LOCATION:  ./patches/packages",
                     "PACKAGE DESCRIPTION:", "curl: curl (command line URL data transfer tool)", "",
                     "PACKAGE NAME:  aspell-af-0.50_0-x86_64-5.txz",
                     "PACKAGE LOCATION:  ./extra/aspell-word-lists", "PACKAGE DESCRIPTION:",
                     "aspell-af: aspell-af", "aspell-af:", "aspell-af: GNU Aspell Afrikaans Word List Package.",
                     "aspell-af:", ""};
        auto d = parsePackagesTxt(txt);
        CHECK(d.size() == 3);
        std::map<std::string, DistroPkg> by;
        for (auto& x : d) by[x.name] = x;
        CHECK(by["bsd-games"].series == "y" && by["bsd-games"].version == "2.17-x86_64-3");
        CHECK(by["bsd-games"].description == "Classic BSD text games collection");
        CHECK(by["curl"].series == "n" && by["curl"].version == "8.17.0-x86_64-1_slack15.0");
        CHECK(by["aspell-af"].series == "extra");
        CHECK(by["aspell-af"].description == "GNU Aspell Afrikaans Word List Package.");
    }

    {   // package record (real format)
        Lines rec = {"PACKAGE NAME:     bsd-games-2.17-x86_64-3",
                     "COMPRESSED PACKAGE SIZE:     1.9M",
                     "UNCOMPRESSED PACKAGE SIZE:     6.3M",
                     "PACKAGE LOCATION: /var/cache/slapt-get/./slackware64/y/bsd-games-2.17-x86_64-3.txz",
                     "PACKAGE DESCRIPTION:",
                     "bsd-games: bsd-games (Classic BSD text games collection)",
                     "bsd-games: ",
                     "bsd-games: Games that go in /usr/games: adventure arithmetic atc backgammon",
                     "bsd-games:  banner battlestar",
                     "bsd-games:",
                     "bsd-games: Adds a call to 'fortune' to /etc/profile.d/.",
                     "FILE LIST:", "./", "etc/", "etc/profile.d/", "etc/profile.d/bsd-games-login-fortune.sh",
                     "install/", "install/doinst.sh", "usr/games/adventure"};
        PkgInfo i = parsePackageRecord(rec);
        {   // the short description alone, read from a record on disk
            char tmpl[] = "/tmp/silk-test-XXXXXX";
            std::string root = mkdtemp(tmpl);
            std::filesystem::create_directory(root + "/packages");
            {
                std::ofstream o(root + "/packages/bsd-games-2.17-x86_64-3");
                for (const auto& l : rec) o << l << "\n";
            }
            CHECK(readPackageSummary("bsd-games-2.17-x86_64-3", root) == "Classic BSD text games collection");
            CHECK(readPackageSummary("missing-1.0-x86_64-1", root).empty());
            {
                std::ofstream o(root + "/packages/aspell-en-2020.12.07_0-x86_64-5");
                o << "PACKAGE NAME:     aspell-en-2020.12.07_0-x86_64-5\nPACKAGE DESCRIPTION:\naspell-en: aspell-en\n"
                     "aspell-en:\naspell-en: GNU Aspell 0.60 English Dictionary Package.\naspell-en:\nFILE LIST:\n./\n";
            }
            CHECK(readPackageSummary("aspell-en-2020.12.07_0-x86_64-5", root) ==
                  "GNU Aspell 0.60 English Dictionary Package.");
            CHECK(readPackageSummary("../x-1-x86_64-1", root).empty());
            std::filesystem::remove_all(root);
        }
        CHECK(i.name == "bsd-games" && i.version == "2.17" && i.arch == "x86_64" && i.build == "3");
        CHECK(i.compressedSize == "1.9M" && i.uncompressedSize == "6.3M");
        CHECK(i.summary == "Classic BSD text games collection");
        CHECK(i.description ==
              "Games that go in /usr/games: adventure arithmetic atc backgammon banner battlestar\n\n"
              "Adds a call to 'fortune' to /etc/profile.d/.");
        CHECK(i.files.size() == 4 && i.files[0] == "/etc/" && i.files.back() == "/usr/games/adventure");
        CHECK(!i.preformatted);

        // list items keep their own lines (M2Crypto, dehydrated)
        PkgInfo m = parsePackageRecord({"PACKAGE NAME:     M2Crypto-0.38.0-x86_64-3", "PACKAGE DESCRIPTION:",
                                        "M2Crypto: M2Crypto (cryptography toolkit for Python)", "M2Crypto:",
                                        "M2Crypto: M2Crypto provides:", "M2Crypto: - RSA, DSA, DH",
                                        "M2Crypto: - SSL functionality", "M2Crypto:", "FILE LIST:"});
        CHECK(m.description == "M2Crypto provides:\n- RSA, DSA, DH\n- SSL functionality");
        PkgInfo dh = parsePackageRecord({"PACKAGE NAME:     dehydrated-0.7.1-noarch-1_slack15.0",
                                         "PACKAGE DESCRIPTION:", "dehydrated: dehydrated (ACME client)",
                                         "dehydrated: Features:",
                                         "dehydrated:   Signing of a list of domains.",
                                         "dehydrated:   Renewal if a cert is about to expire.", "FILE LIST:"});
        CHECK(dh.description == "Features:\n    Signing of a list of domains.\n    Renewal if a cert is about to expire.");

        // columns / ASCII art are kept as written (real records)
        PkgInfo a = parsePackageRecord(
            {"PACKAGE NAME:     aalib-1.4rc5-x86_64-8", "PACKAGE DESCRIPTION:",
             "aalib: aalib (ASCII Art library)               _1l1vlvlvlvlvlvlvlvlvvl=.",
             "aalib:                                     __111llvl+' __...._   +1lv11=.",
             "aalib: AA-lib is an ASCII art graphics     _11vllvlv+  =vlvlvl1=  /1vlvv1i=_",
             "aalib: the example to the right :^)      =lvlvlvlvl1   +1vv1v1lv  _llvlvlvlvl", "FILE LIST:"});
        CHECK(a.preformatted && a.summary == "ASCII Art library");
        CHECK(a.description.rfind("                         ", 0) == 0);   // first line's drawing kept, aligned
        CHECK(a.description.find("AA-lib is an ASCII art graphics     _11vllvlv+") != std::string::npos);
        PkgInfo al = parsePackageRecord({"PACKAGE NAME:     alsa-utils-1.2.5.1-x86_64-1", "PACKAGE DESCRIPTION:",
                                         "alsa-utils: alsa-utils (Advanced Linux Sound Architecture utilities) ",
                                         "alsa-utils: command line audio utilities for use with ALSA:",
                                         "alsa-utils:  alsactl        (manage soundcard settings)",
                                         "alsa-utils:  amixer         (adjust mixer settings)", "FILE LIST:"});
        CHECK(al.preformatted && al.summary == "Advanced Linux Sound Architecture utilities");
        CHECK(al.description == "command line audio utilities for use with ALSA:\n alsactl        (manage soundcard "
                                "settings)\n amixer         (adjust mixer settings)");
        std::string id, when;
        CHECK(parseRemovedName("eisl-5.57-x86_64-1_SBo-upgraded-2025-11-22,09:54:14", id, when));
        CHECK(id == "eisl-5.57-x86_64-1_SBo" && when == "2025-11-22 09:54:14");
        CHECK(parseRemovedName("eisl-5.55-x86_64-1_SBo", id, when) && id == "eisl-5.55-x86_64-1_SBo" && when.empty());
        PkgInfo none;
        CHECK(!readPackageInfo("../../etc/passwd", none));
    }

    {   // tool versions: only the version number counts
        InstalledMap tv = {{"slapt-get", "slapt-get-0.11.11-x86_64-1"},
                           {"slapt-src", "slapt-src-0.3.9-x86_64-1_SBo"},
                           {"sbopkg", "sbopkg-0.38.3-noarch-1_wsr"},
                           {"slackpkg", "slackpkg-15.0.11-noarch-1_slack15.0"}};
        auto v = toolVersions(tv);
        CHECK(v.size() == 4);
        // in the default order: slackpkg, sbopkg, slapt-get, slapt-src
        CHECK(v[0].tool == ToolId::Slackpkg && v[0].installed == "15.0.11" && v[0].differs());
        CHECK(v[1].tool == ToolId::Sbopkg && v[1].installed == "0.38.3" && !v[1].differs());    // _wsr tag ignored
        CHECK(v[2].tool == ToolId::SlaptGet && v[2].installed == "0.11.11" && !v[2].differs());
        CHECK(v[3].tool == ToolId::SlaptSrc && v[3].installed == "0.3.9" && !v[3].differs());   // _SBo tag ignored
        CHECK(!toolVersions({})[0].differs());                 // not installed: no warning
        ToolVersion two{ToolId::SlaptGet, "0.12.0", {"0.11.11", "0.12.0"}};
        CHECK(!two.differs() && two.testedText() == "0.11.11, 0.12.0");   // any listed version is fine
        two.installed = "0.13.0";
        CHECK(two.differs());
        CHECK(installedToolVersion(ToolId::SlaptSrc, {{"slapt-src", "slapt-src-0.3.9-x86_64-1_SBo"}}) == "0.3.9");
        CHECK(slackpkgPlusVersion({{"slackpkg+", "slackpkg+-1.8.2-noarch-1_SBo"}}) == "1.8.2");
        CHECK(slackpkgPlusVersion({{"slackpkg", "slackpkg-15.0.10-noarch-1"}}).empty());
    }

    {   // running a program without a shell
        Lines out;
        CHECK(runAndCapture({"/bin/echo", "a b", "$(x)"}, out) == 0 && out.size() == 1 && out[0] == "a b $(x)");
        out.clear();
        CHECK(runAndCapture({"/bin/sh", "-c", "exit 3"}, out) == 3);
        out.clear();
        CHECK(runAndCapture({"/nonexistent/program"}, out) == 127);
    }
    {   // slapt-get simulation: real output, plus the formats of transaction.c
        Lines real = {"Reading Package Lists...Done", "The following NEW packages will be installed:",
                      "  slapt-update-service ", "0 upgraded, 0 reinstalled, 1 newly installed, 0 to remove, 0 not upgraded.",
                      "Need to get 36.0kB of archives.", "slapt-update-service-0.5.4-x86_64-1 is to be installed", "Done"};
        auto s0 = parseSlaptGetSimulation(real, {"slapt-update-service"});
        CHECK(s0.install.empty() && s0.upgrade.empty() && s0.remove.empty());
        Lines deps = {"gslapt-0.5.6-x86_64-4 is to be installed", "libnotify-0.7.9-x86_64-3 is to be installed",
                      "slapt-update-service-0.5.4-x86_64-1 is to be installed",
                      "polkit-0.120-x86_64-3 is to be upgraded to version 0.120-x86_64-4_slack15.0",
                      "oldtool-1.0-x86_64-1 is to be removed"};
        auto s1 = parseSlaptGetSimulation(deps, {"slapt-update-service"});
        CHECK(s1.install.size() == 2 && s1.install[0] == "gslapt-0.5.6-x86_64-4");
        CHECK(s1.upgrade.size() == 1 && s1.upgrade[0] == "polkit-0.120-x86_64-4_slack15.0");
        CHECK(s1.remove.size() == 1 && s1.remove[0] == "oldtool-1.0-x86_64-1");
    }
    {   // slapt-src simulation (real output)
        auto d = parseSlaptSrcDependencies({"INSTALL: libtorrent-rasterbar", "INSTALL: qbittorrent"}, {"qbittorrent"});
        CHECK(d.size() == 1 && d[0] == "libtorrent-rasterbar");
        CHECK(parseSlaptSrcDependencies({"INSTALL: figlet"}, {"figlet"}).empty());
        CHECK(parseSlaptSrcDependencies({"Unable to find all specified slackbuilds."}, {"x"}).empty());
    }

    {   // SlackBuild dependency tree (FreeFem's real requirements)
        SlackBuildRepo repo = parseSlaptSrcData(
            {"SLACKBUILD NAME: FreeFem", "SLACKBUILD VERSION: 4.14",
             "SLACKBUILD REQUIRES: arpack-ng camd hdf5 suitesparse",
             "SLACKBUILD NAME: camd", "SLACKBUILD REQUIRES: suitesparseconfig",
             "SLACKBUILD NAME: hdf5", "SLACKBUILD REQUIRES: libaec",
             "SLACKBUILD NAME: suitesparse", "SLACKBUILD REQUIRES: OpenBLAS %README%",
             "SLACKBUILD NAME: arpack-ng", "SLACKBUILD REQUIRES:",
             "SLACKBUILD NAME: suitesparseconfig", "SLACKBUILD NAME: libaec", "SLACKBUILD NAME: OpenBLAS"});
        CHECK(repo["suitesparse"].readme && repo["suitesparse"].deps.size() == 1);
        InstalledMap none;
        std::vector<std::string> problems;
        auto tree = walkDependencies(repo, {"FreeFem"}, none, problems);
        std::vector<std::string> order;
        for (auto& n : tree) order.push_back(n.name);
        // same order as "slapt-src -t --install FreeFem" printed on the test system
        CHECK((order == std::vector<std::string>{"arpack-ng", "suitesparseconfig", "camd", "libaec", "hdf5",
                                                 "OpenBLAS", "suitesparse"}));
        CHECK(tree[1].neededBy == "camd" && tree[1].depth == 2 && tree[2].neededBy == "FreeFem");
        CHECK(problems.size() == 1);   // suitesparse's %README%

        // installed dependencies stay in the tree, marked installed
        InstalledMap some = {{"hdf5", "hdf5-1.14-x86_64-1_SBo"}};
        problems.clear();
        tree = walkDependencies(repo, {"FreeFem"}, some, problems);
        CHECK(tree.size() == 7 && tree[4].name == "hdf5" && tree[4].installed == "1.14-x86_64-1_SBo");

        // requirement that is not a SlackBuild: fine if installed, a problem if not
        repo["x"] = SlackBuild{"x", "1", {"glibc", "nosuch"}, false};
        problems.clear();
        tree = walkDependencies(repo, {"x"}, {{"glibc", "glibc-2.33-x86_64-5"}}, problems);
        CHECK(tree.empty() && problems.size() == 1 && problems[0].find("nosuch") != std::string::npos);

        // circular dependencies are reported, not followed forever
        repo["a"] = SlackBuild{"a", "1", {"b"}, false};
        repo["b"] = SlackBuild{"b", "1", {"a"}, false};
        problems.clear();
        walkDependencies(repo, {"a"}, none, problems);
        CHECK(!problems.empty() && problems[0].find("circular") != std::string::npos);

        // build order of selected packages: each after what it depends on
        using VS = std::vector<std::string>;
        SlackBuildRepo bo;
        auto sb = [&](const std::string& n, VS deps) { bo[n] = SlackBuild{n, "1", deps, false}; };
        sb("A", {"B"});
        sb("B", {"C", "D"});
        sb("C", {});
        sb("D", {});
        CHECK(buildOrder(bo, {"A", "B", "C", "D"}) == (VS{"C", "D", "B", "A"}));
        CHECK(buildOrder(bo, {"D", "C", "B", "A"}) == (VS{"D", "C", "B", "A"}));   // already right: unchanged
        CHECK(buildOrder(bo, {"B", "A", "D", "C"}) == (VS{"D", "C", "B", "A"}));
        CHECK(buildOrder(bo, {"A", "C"}) == (VS{"C", "A"}));                       // through B, not selected
        CHECK(buildOrder(bo, {"A"}) == (VS{"A"}));
        CHECK(buildOrder(bo, {}).empty());
        CHECK(buildOrder(bo, {"A", "B", "A", "B"}) == (VS{"B", "A"}));             // given twice: once
        // unrelated packages keep their order; unknown names stay where they can
        sb("E", {});
        CHECK(buildOrder(bo, {"E", "A", "zzz", "C"}) == (VS{"E", "zzz", "C", "A"}));
        // a missing dependency Silk adds (X) that itself needs a selected upgrade (B)
        sb("A2", {"X"});
        sb("X", {"B"});
        CHECK(buildOrder(bo, {"X", "A2", "B"}) == (VS{"B", "X", "A2"}));
        // a diamond: F needs G and H, both need I
        sb("F", {"G", "H"});
        sb("G", {"I"});
        sb("H", {"I"});
        sb("I", {});
        CHECK(buildOrder(bo, {"F", "H", "G", "I"}) == (VS{"I", "H", "G", "F"}));
        // a circle (P needs Q, Q needs P) does not hang; R after both
        sb("P", {"Q"});
        sb("Q", {"P"});
        sb("R", {"P"});
        auto circ = buildOrder(bo, {"R", "P", "Q"});
        CHECK(circ == (VS{"P", "Q", "R"}));
        // the real FreeFem tree: the requested package after its dependencies
        auto ff = buildOrder(repo, {"FreeFem", "OpenBLAS", "hdf5", "libaec"});
        CHECK(ff == (VS{"OpenBLAS", "libaec", "hdf5", "FreeFem"}));

        auto info = parseInfoFile("vlc", {"PRGNAM=\"vlc\"", "VERSION=\"3.0.24\"",
                                          "REQUIRES=\"libass lua %README%\"", "MAINTAINER=\"x\""});
        CHECK(info.version == "3.0.24" && info.deps.size() == 2 && info.readme);

        // descriptions without the name in front, as the Slackware tab shows them
        CHECK(descriptionText("tigervnc (VNC server and client)") == "VNC server and client");
        CHECK(descriptionText("perl-Foo (a (nested) one)") == "a (nested) one");
        CHECK(descriptionText("Blu-Ray Disc playback library") == "Blu-Ray Disc playback library");
        CHECK(descriptionText("two words (x)") == "two words (x)");
        CHECK(descriptionText("a: b") == "a: b");
        CHECK(descriptionText("") == "");
        // categories and descriptions from both data files
        auto idx = parseSlackBuildsTxt({"SLACKBUILD NAME: 3D-ICE", "SLACKBUILD LOCATION: ./academic/3D-ICE",
                                        "SLACKBUILD SHORT DESCRIPTION: 3D-ICE (thermal simulator)",
                                        "SLACKBUILD NAME: 0ad", "SLACKBUILD SOURCEURL: http://x/",
                                        "SLACKBUILD LOCATION: games/0ad/", "SLACKBUILD VERSION: 0.27.0",
                                        "SLACKBUILD SHORT DESCRIPTION: 0ad (RTS Game of Ancient Warfare)",
                                        "SLACKBUILD NAME: odd", "SLACKBUILD LOCATION: odd"});
        CHECK(idx.size() == 3 && idx["3D-ICE"].category == "academic" && idx["0ad"].category == "games");
        CHECK(idx["3D-ICE"].description == "3D-ICE (thermal simulator)");
        CHECK(idx["0ad"].description == "0ad (RTS Game of Ancient Warfare)" && idx["odd"].category.empty());

        // what a SlackBuild script makes: arch, build and tag
        std::vector<std::string> script = {"PRGNAM=sslh", "VERSION=${VERSION:-2.3.1}", "BUILD=${BUILD:-2}",
                                           "TAG=${TAG:-_SBo}\t", "if [ -z \"$ARCH\" ]; then",
                                           "  case \"$( uname -m )\" in", "    i?86) ARCH=i586 ;;",
                                           "       *) ARCH=$( uname -m ) ;;", "  esac", "fi"};
        CHECK(slackBuildPackageVersion(script, "2.3.1", "x86_64") == "2.3.1-x86_64-2_SBo");
        CHECK(slackBuildPackageVersion(script, "2.3.1", "i686") == "2.3.1-i586-2_SBo");
        CHECK(slackBuildPackageVersion(script, "2.3.1", "armv7l") == "2.3.1-arm-2_SBo");
        CHECK(slackBuildPackageVersion({"ARCH=noarch", "BUILD=\"${BUILD:-3}\"", "TAG=${TAG:-\"_SBo\"}"}, "1.0",
                                       "x86_64") == "1.0-noarch-3_SBo");
        CHECK(slackBuildPackageVersion({"ARCH=x86_64"}, "1.0", "i686") == "1.0-x86_64-1_SBo");   // fixed arch, defaults
        // only top-level assignments count; comments after the value are ignored
        CHECK(slackBuildPackageVersion({"ARCH=i586\t# hardcoded for 32bit", "  BUILD=\"$ARCH-slackware-linux\" \\",
                                        "    x86_64) ARCH=x86_64 ;;", "      ARCH=i686"},
                                       "1.0", "x86_64") == "1.0-i586-1_SBo");
        CHECK(slackBuildPackageVersion({"ARCH=${ARCH:-$(uname -m)}", "BUILD=${BUILD:-1}\"$VERSION\" \\"}, "1.0",
                                       "x86_64") == "1.0-x86_64-1_SBo");
    }

    {   // caches
        CacheKind k;
        CHECK(cacheKindFromName("sbopkg-sources", k) && k == CacheKind::SbopkgSources);
        CHECK(!cacheKindFromName("/etc", k));
        CHECK(humanSize(512) == "512 bytes" && humanSize(1536) == "1.5 KB");
        CHECK(humanSize(1932735283ULL) == "1.8 GB");
        Plan p;
        std::string err;
        CHECK(!buildPlan("pkgtools", "clean-cache", {"etc"}, p, err));
        CHECK(!buildPlan("pkgtools", "clean-cache", {"/var/cache/sbopkg"}, p, err));   // names only, never paths
        CHECK(buildPlan("pkgtools", "clean-cache", {"slapt-get-packages"}, p, err) &&
              p.steps[0].back() == "--clean");
        std::vector<std::string> argv;
        if (cleanCommand(CacheKind::SbopkgPackages, argv, err)) {   // never "everything in /tmp"
            CHECK(argv[0] == "/usr/bin/find" && argv[3] == "1");
            CHECK(std::find(argv.begin(), argv.end(), "-mindepth") == argv.end());
        }
    }

    {   // reverse dependencies
        auto f = parseRequiredField(" glibc-solibs | glibc,openssl-solibs|openssl,gtk+3 >= 3.24");
        CHECK((f == std::vector<std::string>{"glibc-solibs", "glibc", "openssl-solibs", "openssl", "gtk+3"}));
        ReverseIndex idx;
        // FreeFem -> camd -> suitesparseconfig; Gabedit -> gtkglext -> pangox-compat (real REQUIRES)
        SlackBuildRepo repo = parseSlaptSrcData({"SLACKBUILD NAME: FreeFem", "SLACKBUILD REQUIRES: camd hdf5",
                                                  "SLACKBUILD NAME: camd", "SLACKBUILD REQUIRES: suitesparseconfig",
                                                  "SLACKBUILD NAME: other", "SLACKBUILD REQUIRES: camd",
                                                  "SLACKBUILD NAME: suitesparseconfig"});
        indexSlackBuilds(idx, repo);
        indexSlaptGetData(idx, {"PACKAGE NAME:  gslapt-0.5.6-x86_64-4.txz",
                                "PACKAGE REQUIRED:  gtk+3,openssl|openssl-solibs,slapt-get"});
        InstalledMap none;
        auto all = reverseDependencies(idx, "suitesparseconfig", none, false);
        CHECK(all.size() == 3);
        CHECK(all[0].name == "camd" && all[0].depth == 1 && all[0].via == "suitesparseconfig");
        CHECK(all[1].name == "FreeFem" && all[1].depth == 2 && all[1].via == "camd");
        CHECK(all[2].name == "other" && all[2].source == "SlackBuild");
        // only installed: followed only through installed packages
        InstalledMap inst = {{"camd", "camd-2.4.6-x86_64-1_SBo"}, {"FreeFem", "FreeFem-4.14-x86_64-1_SBo"}};
        auto mine = reverseDependencies(idx, "suitesparseconfig", inst, true);
        CHECK(mine.size() == 2 && mine[0].installed == "2.4.6-x86_64-1_SBo");
        auto viaGet = reverseDependencies(idx, "openssl-solibs", none, false);
        CHECK(viaGet.size() == 1 && viaGet[0].name == "gslapt" && viaGet[0].source == "slapt-get");
        CHECK(reverseDependencies(idx, "nothing", none, false).empty());

        // the other way: what a package needs, directly and through others
        auto needs = dependencies(idx, "FreeFem", inst);
        CHECK(needs.size() == 3);
        if (needs.size() == 3) {
            CHECK(needs[0].name == "camd" && needs[0].depth == 1 && needs[0].installed == "2.4.6-x86_64-1_SBo");
            CHECK(needs[1].name == "hdf5" && needs[1].depth == 1 && needs[1].installed.empty());
            CHECK(needs[2].name == "suitesparseconfig" && needs[2].depth == 2 && needs[2].via == "camd");
        }
        auto gs = dependencies(idx, "gslapt", none);
        CHECK(gs.size() == 4 && gs[0].source == "slapt-get");   // gtk+3, openssl, openssl-solibs, slapt-get
        CHECK(dependencies(idx, "suitesparseconfig", none).empty());
    }

    {   // configuration files
        std::string d;
        CHECK(toHex("A\tb\n\xff") == "4109620aff" && fromHex("4109620aff", d) && d == "A\tb\n\xff");
        CHECK(!fromHex("4g", d) && !fromHex("abc", d));
        CHECK(isEditableConfig("/etc/slackpkg/mirrors") && !isEditableConfig("/etc/passwd"));
        CHECK(!isEditableConfig("/etc/slackpkg/../passwd"));
        CHECK(isEditableConfig("/etc/slackpkg/slackpkgplus.conf"));
        CHECK(checkConfig("/etc/slackpkg/slackpkgplus.conf", "REPOPLUS=( slackpkgplus )\n").empty());
        CHECK(!checkConfig("/etc/slackpkg/slackpkgplus.conf", "REPOPLUS=( slackpkgplus\n").empty());   // shell syntax
        auto mirrors = checkConfig("/etc/slackpkg/mirrors",
                                   "# http://a/\nhttp://ftp.gwdg.de/pub/linux/slackware/slackware64-15.0/\n");
        CHECK(mirrors.empty());
        CHECK(checkConfig("/etc/slackpkg/mirrors", "# none\n").size() == 1);
        CHECK(checkConfig("/etc/slackpkg/mirrors", "http://a/\nhttp://b/\n").size() == 1);
        CHECK(checkConfig("/etc/slapt-get/slapt-getrc", "WORKINGDIR=/x\n# SOURCE=y\n").size() == 1);
        CHECK(checkConfig("/etc/sbopkg/sbopkg.conf", "export TMP=${TMP:-/tmp/SBo}\n").empty());
        CHECK(checkConfig("/etc/sbopkg/sbopkg.conf", "if then fi (\n").size() == 1);   // bash -n
        CHECK(!checkConfig("/etc/passwd", "x").empty());
        Plan p;
        std::string err;
        CHECK(buildPlan("pkgtools", "write-config", {"/etc/slackpkg/mirrors", toHex("http://a/\n")}, p, err) &&
              p.writePath == "/etc/slackpkg/mirrors" && p.writeContent == "http://a/\n");
        CHECK(!buildPlan("pkgtools", "write-config", {"/etc/passwd", toHex("x")}, p, err));
        CHECK(!buildPlan("pkgtools", "write-config", {"/etc/slackpkg/mirrors", "zz"}, p, err));
        CHECK(!buildPlan("slackpkg", "write-config", {"/etc/slackpkg/mirrors", toHex("x")}, p, err));

        // the safe write itself, in a scratch directory (needs root for chown:
        // run the tests under "unshare -r" to cover it)
        if (geteuid() == 0) {
            char tmpl[] = "/tmp/silk-test-XXXXXX";
            std::string dir = mkdtemp(tmpl);
            std::string f = dir + "/conf";
            { std::ofstream o(f); o << "old\n"; }
            chmod(f.c_str(), 0666);
            std::string msg;
            CHECK(writeConfigFile(f, "new\n", msg) == 0);
            std::ifstream n(f), b(f + ".silk.bak");
            std::string nl, bl;
            std::getline(n, nl);
            std::getline(b, bl);
            CHECK(nl == "new" && bl == "old");
            struct stat st;
            CHECK(stat(f.c_str(), &st) == 0 && (st.st_mode & 0777) == 0644 && st.st_uid == 0);
            CHECK(symlink(f.c_str(), (dir + "/link").c_str()) == 0);
            CHECK(writeConfigFile(dir + "/link", "x", msg) == 1);   // symlinks refused
            std::string cmd = "rm -rf " + dir;
            CHECK(std::system(cmd.c_str()) == 0);
        }
    }

    {   // other package tools at work: which command lines count
        auto tool = [](std::vector<std::string> argv) { return packageToolOf(argv); };
        std::string cmd;
        CHECK(packageToolOf({"/bin/bash", "/usr/sbin/slackpkg", "-batch=on", "upgrade-all"}, &cmd) == "slackpkg");
        CHECK(cmd == "slackpkg -batch=on upgrade-all");
        CHECK(tool({"/bin/bash", "/usr/sbin/slackpkg", "update"}) == "slackpkg");
        CHECK(tool({"/bin/bash", "/usr/sbin/slackpkg", "info", "vim"}) == "slackpkg");   // takes the lock too
        CHECK(tool({"/bin/bash", "/usr/sbin/slackpkg", "search", "vim"}).empty());       // no lock
        CHECK(tool({"/bin/bash", "/usr/sbin/slackpkg", "file-search", "libz"}).empty());
        CHECK(tool({"bash", "-e", "/usr/sbin/sbopkg", "-i", "plus42"}) == "sbopkg");
        CHECK(tool({"/bin/bash", "/usr/sbin/sbopkg", "-g", "vim"}) == "sbopkg");   // every sbopkg takes its lock
        CHECK(tool({"/bin/sh", "/sbin/installpkg", "foo-1-x86_64-1.txz"}) == "installpkg");
        CHECK(tool({"/bin/sh", "/sbin/upgradepkg", "--install-new", "foo.txz"}) == "upgradepkg");
        CHECK(tool({"/bin/sh", "/sbin/removepkg", "foo"}) == "removepkg");
        CHECK(tool({"/usr/sbin/slapt-get", "--upgrade"}) == "slapt-get");
        CHECK(tool({"/usr/sbin/slapt-get", "-i", "foo"}) == "slapt-get");
        CHECK(tool({"slapt-get", "--search", "vim"}).empty());
        CHECK(tool({"slapt-get", "--available"}).empty());
        CHECK(tool({"/usr/bin/slapt-src", "-b", "foo"}) == "slapt-src");
        CHECK(tool({"/usr/bin/slapt-src", "--list"}).empty());
        CHECK(tool({"vim", "/etc/slackpkg/slackpkg.conf"}).empty());
        CHECK(tool({"less", "/usr/sbin/slackpkg"}).empty());
        CHECK(tool({"/bin/bash"}).empty());
        CHECK(tool({}).empty());

        // a fake /proc: Silk (100) with its helper (101) running slackpkg (102);
        // someone else's sbopkg (200) running installpkg (201); a search (300)
        char tmpl[] = "/tmp/silk-proc-XXXXXX";
        std::string dir = mkdtemp(tmpl);
        std::string proc = dir + "/proc", lock = dir + "/lock";
        mkdir(proc.c_str(), 0755);
        mkdir(lock.c_str(), 0755);
        auto put = [](const std::string& f, const std::string& t) { std::ofstream o(f, std::ios::binary); o << t; };
        put(proc + "/stat", "cpu 1 2 3\nbtime 1700000000\nprocesses 5\n");
        auto addProc = [&](int pid, int ppid, std::vector<std::string> argv) {
            std::string d = proc + "/" + std::to_string(pid);
            mkdir(d.c_str(), 0755);
            // the name may hold spaces and parentheses
            put(d + "/stat", std::to_string(pid) + " (a (b) c) S " + std::to_string(ppid) +
                                 " 1 1 0 -1 0 0 0 0 0 0 0 0 0 20 0 1 0 " + std::to_string(sysconf(_SC_CLK_TCK) * 60) + " 0 0\n");
            std::string raw;
            for (const auto& a : argv) raw += a + std::string(1, '\0');
            put(d + "/cmdline", raw);
        };
        addProc(1, 0, {"/sbin/init"});
        addProc(100, 1, {"/usr/bin/silk"});
        addProc(101, 100, {"/usr/bin/silk", "--helper"});
        addProc(102, 101, {"/bin/bash", "/usr/sbin/slackpkg", "update"});
        addProc(200, 1, {"/bin/bash", "/usr/sbin/sbopkg", "-i", "foo"});
        addProc(201, 200, {"/bin/sh", "/sbin/installpkg", "foo-1-x86_64-1_SBo.tgz"});
        addProc(300, 1, {"/bin/bash", "/usr/sbin/slackpkg", "search", "vim"});
        put(lock + "/slackpkg.102", "");   // Silk's own slackpkg: not stale
        put(lock + "/slackpkg.300", "");   // a running slackpkg: not stale
        put(lock + "/slackpkg.999", "");   // gone: stale
        OtherTools o = findOtherTools(100, proc, lock);
        CHECK(o.running.size() == 1);   // sbopkg, once (its installpkg is part of it)
        CHECK(!o.running.empty() && o.running[0].pid == 200 && o.running[0].command == "sbopkg -i foo");
        CHECK(!o.running.empty() && o.running[0].started == 1700000000 + 60);
        CHECK(o.staleLocks.size() == 1 && o.staleLocks[0] == lock + "/slackpkg.999");
        CHECK(!o.running.empty() && describe(o.running[0]).find("sbopkg -i foo (pid 200, running since ") == 0);
        CHECK(findOtherTools(200, proc, lock).running.size() == 1);   // seen from sbopkg: Silk's slackpkg
        // one Silk at a time: a second lock on the same file fails, with the holder's pid
        std::string lockFile = dir + "/silk.lock";
        pid_t holder = -1;
        CHECK(lockSingleInstance(lockFile, &holder) && holder == 0);
        CHECK(!lockSingleInstance(lockFile, &holder) && holder == getpid());
        CHECK(lockSingleInstance(dir + "/no/such/dir/silk.lock"));   // cannot lock: Silk still starts
        // a second Silk asks the running one to show its window
        std::string sock = dir + "/silk.sock";
        CHECK(!askToShow(sock, 200));   // nobody listening: the second Silk shows its message
        put(sock, "");                  // left over by an earlier Silk
        int lfd = listenShowRequests(sock);
        CHECK(lfd >= 0);
        struct stat sst;
        CHECK(stat(sock.c_str(), &sst) == 0 && S_ISSOCK(sst.st_mode) && (sst.st_mode & 0777) == 0600);
        CHECK(!askToShow(sock, 200));   // listening but not answering (a hung Silk): no "ok"
        for (int a; (a = accept4(lfd, nullptr, nullptr, SOCK_CLOEXEC)) >= 0;) close(a);   // drop that request
        pid_t asker = fork();
        if (asker == 0) _exit(askToShow(sock, 2000) ? 0 : 1);
        pollfd lp{lfd, POLLIN, 0};
        CHECK(poll(&lp, 1, 2000) == 1);
        int conn = accept4(lfd, nullptr, nullptr, SOCK_CLOEXEC);
        CHECK(conn >= 0 && serveShowRequest(conn));
        if (conn >= 0) close(conn);
        int askerStatus = -1;
        CHECK(waitpid(asker, &askerStatus, 0) == asker && WIFEXITED(askerStatus) && WEXITSTATUS(askerStatus) == 0);
        close(lfd);
        CHECK(listenShowRequests(dir + "/" + std::string(120, 'x')) == -1);   // too long for a socket address
        std::string cmdRm = "rm -rf " + dir;
        CHECK(std::system(cmdRm.c_str()) == 0);
    }

    {   // MAKEFLAGS: the setting (what the helper accepts: see the root helper's checks)
        CHECK(makeflagsFor(0).empty() && makeflagsFor(8) == "-j8");
    }

    {   // activity log rotation: base -> .1 -> .2 ..., the oldest dropped
        char tmpl[] = "/tmp/silk-log-XXXXXX";
        std::string dir = mkdtemp(tmpl);
        std::string base = dir + "/silk.log";
        auto put = [](const std::string& f, const std::string& t) { std::ofstream o(f); o << t; };
        auto get = [](const std::string& f) { std::ifstream i(f); std::string t; std::getline(i, t); return t; };
        put(base, "now");
        put(base + ".1", "one");
        put(base + ".2", "two");
        activity::rotate(base, 2);
        CHECK(get(base + ".1") == "now" && get(base + ".2") == "one");
        std::ifstream gone(base);
        CHECK(!gone.good());
        std::string cmd = "rm -rf " + dir;
        CHECK(std::system(cmd.c_str()) == 0);
    }

    {   // merging a .new file
        char tmpl[] = "/tmp/silk-merge-XXXXXX";
        std::string dir = mkdtemp(tmpl);
        std::string mine = dir + "/conf", theirs = dir + "/conf.new";
        { std::ofstream o(mine); o << "# header\nJOBS=5\nOLD=1\nKEEP=1"; }   // no final newline
        { std::ofstream o(theirs); o << "# header\nJOBS=auto\nKEEP=1\nNEWOPT=yes\n"; }
        std::vector<MergeBlock> blocks;
        std::string err;
        CHECK(diffForMerge(mine, theirs, blocks, err));
        // # header | change(JOBS=5,OLD=1 / JOBS=auto) | KEEP=1 | change(-/NEWOPT=yes)
        std::vector<const MergeBlock*> changes;
        for (auto& b : blocks)
            if (b.change) changes.push_back(&b);
        CHECK(changes.size() == 2);
        if (changes.size() == 2) {
        CHECK(changes[0]->mine.size() == 2 && changes[0]->theirs.size() == 1 && changes[0]->theirs[0] == "JOBS=auto");
        CHECK(changes[1]->mine.empty() && changes[1]->theirs[0] == "NEWOPT=yes");
        CHECK(defaultPick(*changes[0]) == Pick::Mine && defaultPick(*changes[1]) == Pick::New);
        }
        CHECK(mergeText(blocks, {Pick::Mine, Pick::New}) == "# header\nJOBS=5\nOLD=1\nKEEP=1\nNEWOPT=yes\n");
        CHECK(mergeText(blocks, {Pick::New, Pick::Mine}) == "# header\nJOBS=auto\nKEEP=1\n");
        CHECK(mergeText(blocks, {Pick::Both, Pick::New}) == "# header\nJOBS=5\nOLD=1\nJOBS=auto\nKEEP=1\nNEWOPT=yes\n");
        CHECK(!diffForMerge(dir + "/missing", theirs, blocks, err));

        Plan p;
        CHECK(!buildPlan("pkgtools", "config-merge", {"/etc/passwd.new", toHex("x")}, p, err));
        CHECK(!buildPlan("pkgtools", "config-merge", {theirs, toHex("x")}, p, err));   // not under /etc
        if (geteuid() == 0) {   // owner and mode kept, backup as .orig (run under "unshare -r")
            chmod(mine.c_str(), 0640);
            std::string msg;
            CHECK(writeConfigFile(mine, "merged\n", msg, ".orig", true) == 0);
            struct stat st;
            CHECK(stat(mine.c_str(), &st) == 0 && (st.st_mode & 0777) == 0640);
            std::ifstream orig(mine + ".orig");
            std::string first;
            std::getline(orig, first);
            CHECK(first == "# header");
        }
        std::string cmd = "rm -rf " + dir;
        CHECK(std::system(cmd.c_str()) == 0);
    }

    {   // a log rotated in the middle of a run stays private (it did not, once)
        char tmpl[] = "/tmp/silk-state-XXXXXX";
        std::string dir = mkdtemp(tmpl);
        setenv("XDG_STATE_HOME", dir.c_str(), 1);
        activity::open("test");
        std::string line(200, 'x');
        for (std::size_t written = 0; written < activity::kMaxSize + activity::kMaxSize / 10; written += line.size())
            activity::write("OUT", line);
        struct stat cur, old;
        CHECK(stat((dir + "/silk/silk.log").c_str(), &cur) == 0 && (cur.st_mode & 0777) == 0600);
        CHECK(stat((dir + "/silk/silk.log.1").c_str(), &old) == 0 && (old.st_mode & 0777) == 0600);
        std::string cmd = "rm -rf " + dir;
        CHECK(std::system(cmd.c_str()) == 0);
    }

    {   // missing shared libraries, on a small fake system
        namespace fs = std::filesystem;
        char tmpl[] = "/tmp/silk-libcheck-XXXXXX";
        std::string dir = mkdtemp(tmpl);
        std::string root = dir + "/root", recs = dir + "/packages", lists = dir + "/lists";
        fs::create_directories(root + "/usr/bin");
        fs::create_directories(root + "/usr/libexec/x");
        fs::create_directories(root + "/lib64");
        fs::create_directories(recs);
        fs::create_directories(lists);
        // a real program: /bin/true needs libc.so.6, which the fake lib64 lacks
        fs::copy_file("/bin/true", root + "/usr/bin/prog");
        fs::copy_file("/bin/true", root + "/usr/libexec/x/plug");
        ElfDeps deps;
        CHECK(readElfDeps(root + "/usr/bin/prog", deps));
        CHECK(std::find(deps.needed.begin(), deps.needed.end(), "libc.so.6") != deps.needed.end());
        CHECK(!readElfDeps(SILK_SAMPLES_DIR "/README.md", deps));   // not ELF
        auto record = [&](const std::string& id, const std::string& filesList) {
            std::ofstream(recs + "/" + id) << "PACKAGE NAME:     " << id << "\nFILE LIST:\n./\n" << filesList;
        };
        record("prog-1.0-x86_64-1_SBo", "usr/bin/\nusr/bin/prog\nusr/libexec/x/plug\n");
        auto gz = [&](const std::string& name, const std::string& text) {
            gzFile f = gzopen((lists + "/" + name).c_str(), "wb");
            gzputs(f, text.c_str());
            gzclose(f);
        };
        LibCheckPaths p;
        p.root = root;
        p.packages = recs;
        p.fileLists = lists;
        p.libDirs = {root + "/lib64"};

        // no file lists: found, but nothing known about a fix
        auto r = checkLibraries(p);
        CHECK(!r.haveFileLists);
        CHECK(r.filesChecked == 2);
        CHECK(r.missing.size() == 2);
        if (r.missing.size() == 2) {
            CHECK(r.missing[0].file == "/usr/bin/prog" && !r.missing[0].plugin);
            CHECK(r.missing[1].file == "/usr/libexec/x/plug" && r.missing[1].plugin);
            CHECK(r.missing[0].library == "libc.so.6" && r.missing[0].fix == LibFix::Unknown);
        }

        // in the release (glibc's own naming, libc-2.33.so), patches/ preferred
        gz("slackware64-filelist.gz",
           "./a/aaa_glibc-solibs-2.33-x86_64-5.txz ./ lib64/ lib64/incoming/libc-2.33.so\n"
           "./a/other-1-x86_64-1.txz ./ usr/bin/other\n");
        gz("patches-filelist.gz",
           "./patches/packages/aaa_glibc-solibs-2.33-x86_64-6_slack15.0.txz ./ lib64/incoming/libc-2.33.so\n");
        r = checkLibraries(p);
        CHECK(r.haveFileLists && r.missing.size() == 2);
        if (!r.missing.empty()) {
            CHECK(r.missing[0].fix == LibFix::Install && r.missing[0].fixName == "aaa_glibc-solibs");
            CHECK(r.missing[0].detail == "aaa_glibc-solibs-2.33-x86_64-6_slack15.0 has it");
            CHECK(fixText(r.missing[0]) == "install aaa_glibc-solibs (aaa_glibc-solibs-2.33-x86_64-6_slack15.0 has it)");
        }
        // the provider is installed, but not with the library: upgrade it
        record("aaa_glibc-solibs-2.30-x86_64-1", "lib64/\n");
        r = checkLibraries(p);
        CHECK(!r.missing.empty() && r.missing[0].fix == LibFix::Upgrade);

        // only an older version of the library: nothing to rebuild
        fs::remove(lists + "/slackware64-filelist.gz");
        fs::remove(lists + "/patches-filelist.gz");
        std::ofstream(root + "/lib64/libc.so.5") << "x";
        r = checkLibraries(p);
        CHECK(!r.missing.empty() && r.missing[0].fix == LibFix::Unknown &&
              r.missing[0].detail == "only libc.so.5 is installed");
        // a newer version, from another package: rebuild the one that needs it
        std::ofstream(root + "/lib64/libc.so.7.1") << "x";
        record("newc-7.1-x86_64-1", "lib64/\nlib64/libc.so.7.1\n");
        r = checkLibraries(p);
        CHECK(!r.missing.empty() && r.missing[0].fix == LibFix::Rebuild && r.missing[0].fixName == "newc");
        if (!r.missing.empty()) CHECK(fixText(r.missing[0]) == "rebuild prog (newc has libc.so.7.1 now)");
        // the file list has newc's libc.so.6.9.0, which matches libc.so.6, but newc is
        // installed in exactly that build and libc.so.6 is still missing (its soname is
        // libc.so.6.9, as with KDE's libraries): reinstalling newc cannot help, so the
        // fix is still to rebuild the needer
        gz("slackware64-filelist.gz", "./l/newc-7.1-x86_64-1.txz ./ lib64/libc.so.6.9.0\n");
        r = checkLibraries(p);
        CHECK(!r.missing.empty() && r.missing[0].fix == LibFix::Rebuild && r.missing[0].fixName == "newc");
        fs::remove(lists + "/slackware64-filelist.gz");

        // a private copy in its own package, or one next to the program: not missing
        record("prog-1.0-x86_64-1_SBo", "usr/bin/prog\nusr/libexec/x/plug\nopt/prog/libc.so.6\n");
        r = checkLibraries(p);
        CHECK(r.missing.empty());
        record("prog-1.0-x86_64-1_SBo", "usr/bin/prog\nusr/libexec/x/plug\n");
        std::ofstream(root + "/usr/bin/libc.so.6") << "x";
        std::ofstream(root + "/usr/libexec/x/libc.so.6") << "x";
        r = checkLibraries(p);
        CHECK(r.missing.empty());
        // found in the library directory: not missing
        fs::remove(root + "/usr/bin/libc.so.6");
        fs::remove(root + "/usr/libexec/x/libc.so.6");
        std::ofstream(root + "/lib64/libc.so.6") << "x";
        r = checkLibraries(p);
        CHECK(r.missing.empty());
        // a dangling link is not a library
        fs::remove(root + "/lib64/libc.so.6");
        fs::create_symlink(root + "/lib64/nothing", root + "/lib64/libc.so.6");
        r = checkLibraries(p);
        CHECK(r.missing.size() == 2);
        fs::remove_all(dir);
    }

    {   // library index: who uses a package's libraries, what a removal breaks
        namespace fs = std::filesystem;
        char tmpl[] = "/tmp/silk-libindex-XXXXXX";
        std::string dir = mkdtemp(tmpl);
        std::string root = dir + "/root", recs = dir + "/packages";
        fs::create_directories(root + "/usr/bin");
        fs::create_directories(root + "/usr/libexec/x");
        fs::create_directories(root + "/lib64");
        fs::create_directories(root + "/lib64b");
        fs::create_directories(recs);
        fs::copy_file("/bin/true", root + "/usr/bin/prog");
        fs::copy_file("/bin/true", root + "/usr/libexec/x/plug");
        // glibc's way: the record lists lib64/incoming/libc-2.33.so, the
        // file is lib64/libc-2.33.so, libc.so.6 links to it
        std::ofstream(root + "/lib64/libc-2.33.so") << "x";
        fs::create_symlink("libc-2.33.so", root + "/lib64/libc.so.6");
        auto record = [&](const std::string& id, const std::string& filesList) {
            std::ofstream(recs + "/" + id) << "PACKAGE NAME:     " << id << "\nFILE LIST:\n./\n" << filesList;
        };
        const std::string glibc = "aaa_glibc-solibs-2.33-x86_64-5", prog = "prog-1.0-x86_64-1_SBo";
        record(glibc, "lib64/\nlib64/incoming/\nlib64/incoming/libc-2.33.so\n");
        record(prog, "usr/bin/prog\nusr/libexec/x/plug\n");
        LibCheckPaths p;
        p.root = root;
        p.packages = recs;
        p.fileLists = dir + "/none";
        p.libDirs = {root + "/lib64", root + "/lib64b"};

        auto ix = buildLibIndex(p);
        CHECK(ix.check.missing.empty());
        auto users = libraryUsers(ix, glibc);
        CHECK(users.size() == 2);
        if (users.size() == 2) {
            CHECK(users[0].package == prog && users[0].file == "/usr/bin/prog" && !users[0].plugin);
            CHECK(users[0].library == "libc.so.6" && users[0].provider == glibc);
            CHECK(users[1].file == "/usr/libexec/x/plug" && users[1].plugin);
        }
        CHECK(libraryUsers(ix, prog).empty());
        auto used = librariesUsed(ix, prog);   // the other way: what prog's files use
        CHECK(used.size() == 2 && used[0].provider == glibc && used[0].library == "libc.so.6");
        CHECK(librariesUsed(ix, glibc).empty());
        CHECK(brokenByRemoval(ix, {glibc}).size() == 2);
        CHECK(brokenByRemoval(ix, {glibc, prog}).empty());   // removed together: nothing left to break
        CHECK(brokenByRemoval(ix, {prog}).empty());

        // the same file in two packages: removing one of them breaks nothing
        const std::string glibc2 = "glibc-2.33-x86_64-5";
        record(glibc2, "lib64/incoming/libc-2.33.so\n");
        ix = buildLibIndex(p);
        CHECK(libraryUsers(ix, glibc2).size() == 2);
        CHECK(brokenByRemoval(ix, {glibc}).empty());
        CHECK(brokenByRemoval(ix, {glibc2}).empty());
        CHECK(brokenByRemoval(ix, {glibc, glibc2}).size() == 2);

        // another package with a copy in a later library directory: survives
        std::ofstream(root + "/lib64b/libc.so.6") << "x";
        record("altc-1-x86_64-1", "lib64b/libc.so.6\n");
        ix = buildLibIndex(p);
        CHECK(brokenByRemoval(ix, {glibc, glibc2}).empty());
        CHECK(libraryUsers(ix, "altc-1-x86_64-1").empty());   // the loader takes lib64's copy
        fs::remove_all(dir);
    }

    {   // the defaults when there is no silk.conf
        char tmpl[] = "/tmp/silk-test-XXXXXX";
        std::string dir = mkdtemp(tmpl);
        const char* old = getenv("XDG_CONFIG_HOME");
        std::string saved = old ? old : "";
        setenv("XDG_CONFIG_HOME", dir.c_str(), 1);
        Settings d = loadSettings();
        if (old) setenv("XDG_CONFIG_HOME", saved.c_str(), 1);
        else unsetenv("XDG_CONFIG_HOME");
        std::filesystem::remove_all(dir);
        CHECK(d.tools.size() == 4 && d.tools[0].id == ToolId::Slackpkg && d.tools[1].id == ToolId::Sbopkg &&
              d.tools[2].id == ToolId::SlaptGet && d.tools[3].id == ToolId::SlaptSrc);
        CHECK(d.logFontSize == 10);
        CHECK(!d.tray && !d.autoCheck && d.autoCheckHours == 24 && d.lastAutoCheck == 0);
        CHECK(d.makeJobs == 0);   // MAKEFLAGS left alone
    }

    {   // tray settings saved and read back; the interval kept within 1-40;
        // the autostart entry written and removed
        char tmpl[] = "/tmp/silk-test-XXXXXX";
        std::string dir = mkdtemp(tmpl);
        const char* old = getenv("XDG_CONFIG_HOME");
        std::string saved = old ? old : "";
        setenv("XDG_CONFIG_HOME", dir.c_str(), 1);
        Settings s = loadSettings();
        s.tray = true;
        s.autoCheck = true;
        s.autoCheckHours = 6;
        s.lastAutoCheck = 1767000000;
        CHECK(saveSettings(s));
        Settings r = loadSettings();
        CHECK(r.tray && r.autoCheck && r.autoCheckHours == 6 && r.lastAutoCheck == 1767000000);
        s.makeJobs = 8;   // parallel build jobs, kept within 0-256 (0 = not set)
        CHECK(saveSettings(s) && loadSettings().makeJobs == 8);
        s.makeJobs = 999;
        CHECK(saveSettings(s) && loadSettings().makeJobs == 0);
        s.makeJobs = 0;
        for (auto [given, kept] : std::initializer_list<std::pair<int, int>>{{0, 1}, {41, 40}, {-5, 1}, {40, 40}, {1, 1}}) {
            s.autoCheckHours = given;
            CHECK(saveSettings(s) && loadSettings().autoCheckHours == kept);
        }
        std::string err;
        CHECK(autostartPath() == dir + "/autostart/silk.desktop");
        CHECK(!autostartEnabled());
        CHECK(setAutostart(true, "/usr/bin/silk", err) && autostartEnabled());
        {
            std::ifstream f(autostartPath());
            std::stringstream ss;
            ss << f.rdbuf();
            CHECK(ss.str().find("\nExec=/usr/bin/silk --autostart\n") != std::string::npos);
            CHECK(ss.str().rfind("[Desktop Entry]\n", 0) == 0);
        }
        CHECK(!setAutostart(true, "/home/me/my silk", err) && !err.empty());   // would need quoting
        CHECK(!setAutostart(true, "silk", err));                               // not an absolute path
        CHECK(autostartEnabled());                                             // the good one stays
        CHECK(setAutostart(false, "", err) && !autostartEnabled());
        CHECK(setAutostart(false, "", err));                                   // already gone: fine
        if (old) setenv("XDG_CONFIG_HOME", saved.c_str(), 1);
        else unsetenv("XDG_CONFIG_HOME");
        std::filesystem::remove_all(dir);
    }

    {   // runAndCapture: the program gets stdin, stdout and stderr only, not
        // other open descriptors (here one opened without O_CLOEXEC)
        int leak = open("/dev/null", O_RDONLY);
        CHECK(leak > 2);
        Lines out;
        std::string probe = "[ -e /proc/$$/fd/" + std::to_string(leak) + " ] && echo leaked || echo clean; "
                            "[ -e /proc/$$/fd/1 ] && echo stdout; echo err >&2";
        int code = runAndCapture({"/bin/sh", "-c", probe}, out);
        close(leak);
        CHECK(code == 0);
        CHECK(out == (Lines{"clean", "stdout", "err"}));
    }

    {   // changelogs: the pending changes of a package, from the samples
        auto load = [](const std::string& path) {
            Lines out;
            std::ifstream in(std::string(SILK_SAMPLES_DIR) + "/" + path);
            std::string l;
            while (std::getline(in, l)) out.push_back(l);
            return parseChangeLog(out);
        };
        ChangeLog slack = load("slackpkg-15.0.10/changelog.txt");
        ChangeLog sbo = load("sbopkg-0.38.3/changelog.txt");
        CHECK(slack.size() == 8);

        // newer than the installed version only, newest first
        auto lz4 = changesFor(slack, "lz4", "1.11.1-x86_64-1_slack15.0");
        CHECK(lz4.size() == 1 && lz4[0].security && lz4[0].date == "Fri Dec 25 23:50:39 UTC 2026");
        CHECK(lz4.size() == 1 && lz4[0].text.rfind("patches/packages/lz4-1.12.0", 0) == 0);
        CHECK(changesFor(slack, "lz4", "1.12.0-x86_64-1_slack15.0").empty());   // up to date
        // the kernel packages share the text after their group
        auto kmod = changesFor(slack, "kernel-modules", "6.12.121-x86_64-1");
        CHECK(kmod.size() == 1 && kmod[0].security);
        CHECK(kmod.size() == 1 && kmod[0].text.find("Dirty Wrap") != std::string::npos);
        // ... also across directories (extra/linux-6.12.121, patches/packages/linux-5.15.227),
        // stopping at the installed version in the same entry
        auto kgen = changesFor(slack, "kernel-generic", "5.15.227-x86_64-1");
        CHECK(kgen.size() == 2 && kgen[1].security && kgen[1].date == "Mon Dec  7 01:54:00 UTC 2026");
        CHECK(kgen.size() == 2 && kgen[1].text.find("FINAL 5.15") != std::string::npos);
        // a package right after another's text, same directory and status: openssl-solibs, vim-gvim, sendmail-cf
        auto solibs = changesFor(slack, "openssl-solibs", "1.1.1zg-x86_64-1_slack15.0");
        CHECK(solibs.size() == 1 && solibs[0].security);
        auto gvim = changesFor(slack, "vim-gvim", "9.1.2000-x86_64-1_slack15.0");
        CHECK(gvim.size() == 1 && gvim[0].security);
        auto cf = changesFor(slack, "sendmail-cf", "8.18.1-noarch-1_slack15.0");
        CHECK(cf.size() == 1 && !cf[0].security && cf[0].text.find("bugfix release") != std::string::npos);
        // listed next to another package, in another directory: not its text
        auto zstd = changesFor(slack, "zstd", "1.5.0-x86_64-1");
        CHECK(zstd.size() == 1 && zstd[0].text == "l/zstd-1.5.1-x86_64-1.txz:  Upgraded.");
        auto snmp = changesFor(slack, "net-snmp", "5.9.1-x86_64-3");
        CHECK(snmp.size() == 1 && snmp[0].text.find("/etc/default/snmpd") != std::string::npos);
        // a free text line of an entry is no package
        for (const auto& e : slack)
            for (const auto& i : e.items) CHECK(i.name != "These");
        // a release build is replaced by a patch build (supersedes)
        CHECK(changesFor(slack, "vim", "8.2.3868-x86_64-1").size() == 1);
        // not installed: every entry, up to max
        CHECK(changesFor(slack, "vim", "").size() == 2);
        CHECK(changesFor(slack, "vim", "", 1).size() == 1);

        // SBo: "Updated for version X", never a security mark
        auto plus = changesFor(sbo, "plus42", "1.5.5a-x86_64-1_SBo");
        CHECK(plus.size() == 2);
        CHECK(plus.size() == 2 && plus[0].text == "academic/plus42: Updated for version 1.5.6" && !plus[0].security);
        CHECK(plus.size() == 2 && plus[1].date == "Sat Dec 19 01:20:55 UTC 2026");
        CHECK(changesFor(sbo, "plus42", "1.5.6-x86_64-1_SBo").empty());
        CHECK(changesFor(sbo, "plus42", "2.0-x86_64-1_SBo").empty());   // built newer than the repository
        CHECK(changesFor(sbo, "free42", "3.5.5c-x86_64-1_SBo").size() == 1);
    }

    {   // mirror status: dates, releases, warnings, refresh problems, the files
        const time_t dec25 = changeLogDate("Fri Dec 25 23:50:39 UTC 2026");
        CHECK(dec25 == 1798242639);
        CHECK(changeLogDate("Sat Dec 19 01:20:55 UTC 2026") == dec25 - 6 * 86400 - 22 * 3600 - 29 * 60 - 44);
        CHECK(changeLogDate("patches/packages/lz4-1.12.0-x86_64-1_slack15.0.txz:  Upgraded.") == 0);
        CHECK(changeLogDate("") == 0);
        CHECK(changeLogDate("Fri Foo 25 23:50:39 UTC 2026") == 0);
        CHECK(slackwareRelease("http://ftp.gwdg.de/pub/linux/slackware/slackware64-15.0/") == "slackware64-15.0");
        CHECK(slackwareRelease("https://mirrors.kernel.org/slackware/slackware-current") == "slackware-current");
        CHECK(slackwareRelease("file:///mnt/slackwarearm-15.0/") == "slackwarearm-15.0");
        CHECK(slackwareRelease("http://slackware.uk/salix/x86_64/15.0/").empty());
        CHECK(slackwareRelease("http://www.slackbuilds.org/slackbuilds/15.0/").empty());
        CHECK(timeAgo(1000, 1030) == "just now");
        CHECK(timeAgo(1000, 1000 + 60) == "1 minute ago");
        CHECK(timeAgo(1000, 1000 + 7200) == "2 hours ago");
        CHECK(timeAgo(1000, 1000 + 3 * 86400 + 5) == "3 days ago");

        const time_t now = dec25 + 3 * 86400;
        MirrorInfo pkg{ToolId::Slackpkg, "http://a/slackware64-15.0/", "slackware64-15.0", now - 3600, dec25};
        MirrorInfo get{ToolId::SlaptGet, "http://b/slackware64-15.0/", "slackware64-15.0", now - 3600, dec25};
        MirrorInfo sbo{ToolId::Sbopkg, "SBo 15.0", "", 0, dec25};
        CHECK(mirrorWarnings({pkg, get, sbo}, now).empty());
        // behind: refreshed two days after the other's newest entry, still without it
        get.changeLog = dec25 - 5 * 86400;
        auto w = mirrorWarnings({pkg, get}, now);
        CHECK(w.size() == 1 && w[0].find("slapt-get: the mirror http://b/slackware64-15.0/ is behind") == 0 &&
              w[0].find("20 Dec 2026") != std::string::npos && w[0].find("25 Dec 2026") != std::string::npos);
        // refreshed soon after the other's entry appeared: the mirror may still be syncing
        get.refreshed = dec25 + 3600;
        CHECK(mirrorWarnings({pkg, get}, now).empty());
        // another release is not compared
        get.refreshed = now - 3600;
        get.release = "slackware64-current";
        CHECK(mirrorWarnings({pkg, get}, now).empty());
        // not refreshed for a week (once per tool)
        pkg.refreshed = now - 8 * 86400;
        w = mirrorWarnings({pkg}, now);
        CHECK(w.size() == 1 && w[0] == "slackpkg: its data was last refreshed 8 days ago.");
        CHECK(mirrorWarnings({pkg}, now, 9).empty());

        auto p = refreshProblems(ToolId::Slackpkg, {"", "Error downloading from http://a/slackware64-15.0/.",
                                                    "Please check your mirror and try again."}, 0);
        CHECK(p.size() == 1 && p[0] == "slackpkg: could not download from the mirror http://a/slackware64-15.0/; it may be unreachable.");
        p = refreshProblems(ToolId::Slackpkg, {"\t\tFILELIST.TXT seems to be older than the last one."}, 0);
        CHECK(p.size() == 1 && p[0].find("is behind") != std::string::npos);
        CHECK(refreshProblems(ToolId::Slackpkg, {"Updating the package lists..."}, 0).empty());
        p = refreshProblems(ToolId::Slackpkg, {"", "Your slackpkg.conf is outdated. Please, edit it using slackpkg.conf.new"}, 0);
        CHECK(p.size() == 1 && p[0].find("slackpkg.conf is outdated") != std::string::npos);
        p = refreshProblems(ToolId::SlaptGet, {"Retrieving package data [http://b/slackware64-15.0/]...Failed",
                                               "Failed to download: Couldn't resolve host name",
                                               "Retrieving patch list [http://b/slackware64-15.0/]...Failed",
                                               "Retrieving ChangeLog.txt [http://c/x/]...Done"}, 1);
        CHECK(p.size() == 1 && p[0] == "slapt-get: could not download from the source http://b/slackware64-15.0/; it may be unreachable.");
        p = refreshProblems(ToolId::SlaptGet, {"Retrieving package data [http://b/x/]...", "Failed to download: timeout"}, 1);
        CHECK(p.size() == 1 && p[0].find("http://b/x/") != std::string::npos);
        p = refreshProblems(ToolId::Sbopkg, {"rsync: [Receiver] failed to connect to slackbuilds.org: Connection refused (111)"}, 1);
        CHECK(p.size() == 1 && p[0].find("could not sync with its repository") != std::string::npos);
        p = refreshProblems(ToolId::SlaptSrc, {"Download failed: Couldn't resolve host name"}, 1);
        CHECK(p.size() == 1 && p[0].find("the source may be unreachable") != std::string::npos);
        p = refreshProblems(ToolId::Sbopkg, {"something else"}, 2);
        CHECK(p.size() == 1 && p[0] == "sbopkg: the refresh failed (exit code 2); the data of its last refresh is used.");

        char tmpl[] = "/tmp/silk-mirror-XXXXXX";
        std::string dir = mkdtemp(tmpl);
        namespace fs = std::filesystem;
        auto write = [](const std::string& path, const std::string& text, time_t when) {
            fs::create_directories(fs::path(path).parent_path());
            std::ofstream(path) << text;
            struct timespec ts[2] = {{when, 0}, {when, 0}};
            utimensat(AT_FDCWD, path.c_str(), ts, 0);
        };
        MirrorPaths mp;
        mp.slackpkgMirrors = dir + "/mirrors";
        mp.slackpkgData = dir + "/slackpkg";
        mp.slaptGetRc = dir + "/slapt-getrc";
        mp.slaptSrcRc = dir + "/slapt-srcrc";
        mp.sbopkgConf = dir + "/sbopkg.conf";
        mp.record = dir + "/state/refreshed";
        write(mp.slackpkgMirrors, "# http://old/slackware64-15.0/\n\nhttp://a/slackware64-15.0/\nhttp://b/slackware64-15.0/\n", 0);
        write(mp.slackpkgData + "/ChangeLog.txt", "Fri Dec 25 23:50:39 UTC 2026\nl/x.txz: Upgraded.\n", now - 100);
        auto m = readMirrors(ToolId::Slackpkg, mp);
        CHECK(m.size() == 1 && m[0].source == "http://a/slackware64-15.0/" && m[0].release == "slackware64-15.0" &&
              m[0].changeLog == dec25 && m[0].refreshed == now - 100);
        write(mp.slaptGetRc, "WORKINGDIR=" + dir + "/work\nSOURCE=http://b/slackware64-15.0/:OFFICIAL\nSOURCE=http://c/extra\n", 0);
        write(dir + "/work/.http:##b#slackware64-15.0#ChangeLog.txt", "Sat Dec 19 01:20:55 UTC 2026\n", now - 500);
        write(dir + "/work/.http:##b#slackware64-15.0#patches#PACKAGES.TXT", "x", now - 200);
        m = readMirrors(ToolId::SlaptGet, mp);
        CHECK(m.size() == 2 && m[0].source == "http://b/slackware64-15.0/" && m[0].refreshed == now - 200 &&
              m[0].changeLog == changeLogDate("Sat Dec 19 01:20:55 UTC 2026"));
        CHECK(m.size() == 2 && m[1].source == "http://c/extra/" && m[1].refreshed == 0 && m[1].changeLog == 0 &&
              m[1].release.empty());
        write(mp.sbopkgConf, "REPO_ROOT=${REPO_ROOT:-" + dir + "/sbo}\nREPO_BRANCH=${REPO_BRANCH:-15.0}\n", 0);
        write(dir + "/sbo/SBo/15.0/ChangeLog.txt", "Fri Dec 25 23:50:39 UTC 2026\n", 0);
        m = readMirrors(ToolId::Sbopkg, mp);
        CHECK(m.size() == 1 && m[0].source == "SBo 15.0" && m[0].changeLog == dec25 && m[0].refreshed == 0);
        // Silk's record: sbopkg's refresh time, and newer than slapt-get's files
        recordRefresh(ToolId::Sbopkg, now - 60, mp.record);
        recordRefresh(ToolId::SlaptGet, now - 30, mp.record);
        CHECK(recordedRefreshes(mp.record).size() == 2);
        CHECK(readMirrors(ToolId::Sbopkg, mp)[0].refreshed == now - 60);
        CHECK(readMirrors(ToolId::SlaptGet, mp)[0].refreshed == now - 30);
        write(mp.slaptSrcRc, "BUILDDIR=" + dir + "/src\nSOURCE=http://www.slackbuilds.org/slackbuilds/15.0/\n", 0);
        write(dir + "/src/slackbuilds_data", "x", now - 7);
        m = readMirrors(ToolId::SlaptSrc, mp);
        CHECK(m.size() == 1 && m[0].refreshed == now - 7 && m[0].source == "http://www.slackbuilds.org/slackbuilds/15.0/");
        fs::remove_all(dir);
    }

    // translations: the formatter and the translator hook
    {
        CHECK(fmt("%s of %zu (%d%%)", "a", size_t(3), -2) == "a of 3 (-2%)");
        CHECK(fmt("%2$s, then %1$s", "one", "two") == "two, then one");
        CHECK(fmt("%ld minutes ago", 5L) == "5 minutes ago");
        CHECK(fmt("%s and %s", "only") == "only and ");   // a missing argument: nothing
        CHECK(fmt("100%") == "100%");
        CHECK(fmt("(%%README%%)") == "(%README%)");
        setTranslator({[](const char* t) { return std::string(t) == "Ready" ? std::string("Pronto") : std::string(t); },
                       [](const char* one, const char* many, unsigned long n) {
                           return std::string(n == 1 ? one : many) + "!";
                       }});
        CHECK(tr("Ready") == "Pronto" && tr("Other") == "Other");
        CHECK(trn("%zu file", "%zu files", 1) == "%zu file!" && trn("%zu file", "%zu files", 2) == "%zu files!");
        CHECK(std::string(nativeLanguageName("pt")) == "Português" && std::string(nativeLanguageName("en")) == "English");
        setTranslator({nullptr, nullptr});
        CHECK(tr("Ready") == "Ready");
    }

    // help pages: every translation has English's topics, with the same markup
    // (every tag, in order) and the same <tt> texts (commands, files, options)
    {
        auto markup = [](const std::string& html) {
            std::vector<std::string> out;
            for (size_t i = html.find('<'); i != std::string::npos; i = html.find('<', i + 1)) {
                size_t end = html.find('>', i);
                if (end == std::string::npos) break;
                out.push_back(html.substr(i, end - i + 1));
                if (out.back() == "<tt>") {
                    size_t close = html.find("</tt>", end);
                    out.push_back(html.substr(end + 1, close - end - 1));
                }
            }
            return out;
        };
        const auto& en = helpTopics("");
        CHECK(&helpTopics("xx") == &en && &helpTopics("pt_PT.UTF-8") == &helpTopics("pt"));
        for (const char* lang : translatedLanguages()) {
            const auto& t = helpTopics(lang);
            CHECK(&t != &en && t.size() == en.size());
            for (size_t i = 0; i < t.size() && i < en.size(); ++i) {
                auto a = markup(en[i].html), b = markup(t[i].html);
                size_t d = 0;
                while (d < a.size() && d < b.size() && a[d] == b[d]) ++d;
                if (d < a.size() || d < b.size())
                    std::printf("help %s, topic %zu (%s): '%s' where English has '%s'\n", lang, i, en[i].title,
                                d < b.size() ? b[d].c_str() : "(end)", d < a.size() ? a[d].c_str() : "(end)");
                CHECK(a == b);
            }
        }
    }

    if (failures) std::printf("%d failure(s)\n", failures);
    else std::printf("all tests passed\n");
    return failures ? 1 : 0;
}
