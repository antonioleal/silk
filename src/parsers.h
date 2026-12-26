// Silk - reading what the package managers print, and Slackware's own
// package data, into structures the rest of Silk works with: rows for the
// lists, the installed packages, the Slackware series and release, the
// dependencies a tool would add, version comparisons, and which versions of
// the tools Silk was tested with. Every parser is tested against real output
// in tests/samples/.
#pragma once

#include "common.h"

#include <map>
#include <string>
#include <vector>

namespace silk {

// One package in a list of the GUI (Updates, Search, Slackware, Installed):
// which tool offers it, its versions, and what would be done with it.
struct PkgRow {
    ToolId tool = ToolId::Pkgtools;
    std::string id;           // what is passed to the tool (name, or full id for removepkg)
    std::string name;
    std::string installed;    // installed version-arch-build, empty if not installed
    std::string available;    // version offered by the tool
    std::string description;
    std::string origin;       // where an installed package came from: Slackware, SlackBuilds.org, ...
    std::string series;       // Slackware series (a, ap, kde, n, ...), for Slackware's own packages
    std::string op;           // helper action applied to this row: upgrade/install/remove
    bool checked = false;     // ticked in the list
    bool security = false;    // an update whose ChangeLog marks a security fix (changelog.h)
};

// The installed packages: name -> full package id (name-version-arch-build).
using InstalledMap = std::map<std::string, std::string>;

// Reads the installed packages from the pkgtools database.
// Input: dir, the directory with one record per installed package.
// Returns the map; empty if the directory cannot be read.
InstalledMap readInstalled(const std::string& dir = "/var/lib/pkgtools/packages");

// "bash-5.1.016-x86_64-1" -> "5.1.016-x86_64-1" (everything after the name).
// Returns fullId unchanged when it is not a package id.
std::string versionOf(const std::string& fullId);

// Where a package comes from, from its build tag: "Slackware" for "1" or
// "1_slack15.0", "SlackBuilds.org" for "1_SBo", otherwise the tag itself
// ("1alien" -> "alien"); empty when the build does not start with a number
// (a package named outside the convention).
std::string originOf(const std::string& build);

// Compares two version numbers part by part, numbers as numbers
// ("1.10" > "1.9"). Returns -1 when a is older, 0 when equal, 1 when newer.
int compareVersions(const std::string& a, const std::string& b);

// Compares two "version-arch-build" strings: the version first, then the
// build number. Returns -1, 0 or 1 like compareVersions.
int compareFullVersions(const std::string& a, const std::string& b);

// True when version a ("version-arch-build") replaces version b. A Slackware
// patch build ("..._slack15.0") always replaces the original release build,
// even when its version looks lower (at 3.2.3 replaced 3.2.4); otherwise the
// newer version wins.
bool supersedes(const std::string& a, const std::string& b);

// The Slackware series of each official package: name -> "a", "ap", "kde",
// ...; "extra", "pasture" or "testing" for those directories, "patches" for
// packages that only exist in patches/.
using SeriesMap = std::map<std::string, std::string>;

// The series from a repository location: "./slackware64/a" -> "a",
// "./extra/aspell-word-lists" -> "extra"; empty for patches/ and anything else.
std::string seriesFromLocation(const std::string& location);

// The series map from slackpkg's /var/lib/slackpkg/pkglist (one package per
// line: repository, name, version, arch, build, id, location, extension).
SeriesMap parseSlackpkgPkglist(const std::vector<std::string>& lines);

// The series map from slapt-get's package_data ("PACKAGE NAME:" /
// "PACKAGE LOCATION:" blocks).
SeriesMap parseSlaptGetPackageData(const std::vector<std::string>& lines);

// The series map of this system: slackpkg's pkglist, or else slapt-get's
// package_data; empty when neither has been downloaded.
SeriesMap readSeries();

// One package of the Slackware release (core series, extra, pasture,
// testing), with the newest version from patches/ when there is one.
struct DistroPkg {
    std::string name;
    std::string version;       // version-arch-build
    std::string series;        // a, ap, ..., extra, pasture, testing, patches
    std::string description;   // short description
};

// The release from a PACKAGES.TXT (slackpkg) or package_data (slapt-get)
// text: one DistroPkg per package, a patches/ build replacing the original.
std::vector<DistroPkg> parsePackagesTxt(const std::vector<std::string>& lines);

// A short description without the name in front, as the Slackware tab shows
// it: "tigervnc (VNC server and client)" -> "VNC server and client". Text
// that is not "name (description)" is kept as it is.
std::string descriptionText(const std::string& d);

// The release on this system: slackpkg's PACKAGES.TXT, or else slapt-get's
// package_data; empty when neither has been downloaded.
std::vector<DistroPkg> readDistribution();

// "slapt-src -t --install <names>" prints "INSTALL: <name>" for every
// SlackBuild it would build, dependencies first.
// Input: its output, and the names that were asked for.
// Returns the other names, i.e. the dependencies, in build order.
std::vector<std::string> parseSlaptSrcDependencies(const std::vector<std::string>& lines,
                                                   const std::vector<std::string>& requested);

// What "slapt-get --install --simulate <names>" says the transaction would
// also do, apart from the packages that were asked for. It prints, per
// package (from slapt-get's transaction.c):
//   name-version is to be installed
//   name-oldversion is to be upgraded to version newversion
//   name-version is to be removed            (conflicts)
struct SlaptGetSimulation {
    std::vector<std::string> install;   // full ids (name-version-arch-build) of dependencies
    std::vector<std::string> upgrade;   // full ids of the new versions of other packages
    std::vector<std::string> remove;    // full ids of installed packages it would remove
};

// Input: the simulation's output, and the names that were asked for.
// Returns what else would be installed, upgraded or removed.
SlaptGetSimulation parseSlaptGetSimulation(const std::vector<std::string>& lines,
                                           const std::vector<std::string>& requested);

// The installed version of a package manager and the versions Silk was
// tested with. Only the version number is compared, never the architecture,
// build number or tag. When a new version has been checked (its output added
// to tests/samples/<tool>-<version>/ and the parsers adapted so that every
// listed version passes), add it to testedVersions().
struct ToolVersion {
    ToolId tool;
    std::string installed;              // e.g. "0.11.11"; empty when not installed
    std::vector<std::string> tested;    // e.g. {"0.11.11"}
    bool differs() const;               // installed, and not one of the tested versions
    std::string testedText() const;     // "0.11.11, 0.12.0"
};

// The versions of a tool Silk was tested with.
std::vector<std::string> testedVersions(ToolId tool);

// The installed version of a tool ("0.11.11"), from the installed packages;
// empty when it is not installed.
std::string installedToolVersion(ToolId tool, const InstalledMap& inst);

// slackpkg+ (package "slackpkg+"), which adds third-party repositories to
// slackpkg: its installed version ("1.8.2"), or empty when it is not
// installed; and the versions Silk was tested with.
std::string slackpkgPlusVersion(const InstalledMap& inst);
std::vector<std::string> slackpkgPlusTested();

// Installed and tested versions of the four package managers.
std::vector<ToolVersion> toolVersions(const InstalledMap& inst);

// True when the installed copy of r.name is at least r.available (or simply
// installed, when r.available is empty). Used to check, after an install or
// upgrade, that it really happened.
bool isSatisfied(const PkgRow& r, const InstalledMap& inst);

// The lines of a tool's output.
using Lines = std::vector<std::string>;

// The parsers below turn a tool's output into rows for the GUI's lists.
// inst, where given, fills in the installed versions.

// "slapt-get --upgrade --simulate": "<id> is to be upgraded to version <v>".
std::vector<PkgRow> parseSlaptGetUpgrades(const Lines& out);

// "slapt-get --search": "<id> [inst=yes|no]: description". Only the newest
// version of each package is kept (slapt-get lists them all).
std::vector<PkgRow> parseSlaptGetSearch(const Lines& out, const InstalledMap& inst);

// "slapt-src --list" and "--search": "name:version - description".
std::vector<PkgRow> parseSlaptSrcList(const Lines& out, const InstalledMap& inst);

// From "slapt-src --list": the installed packages that have a newer
// SlackBuild (the same rule as "slapt-src --upgrade-all").
std::vector<PkgRow> slaptSrcUpgrades(const Lines& out, const InstalledMap& inst);

// "sbopkg -c": blocks marked "POTENTIAL UPDATE", and "UNCLASSIFIED VERSION
// CHANGE" ones whose repository version compareVersions finds newer
// (packages newer than the repository are not offered).
std::vector<PkgRow> parseSbopkgUpdates(const Lines& out);

// "sbopkg -g": "category/name   version".
std::vector<PkgRow> parseSbopkgSearch(const Lines& out, const InstalledMap& inst);

// slackpkg's package lists in batch mode (upgrade-all / install-new): one
// package file name per line. op becomes each row's action: "upgrade" or
// "install".
std::vector<PkgRow> parseSlackpkgList(const Lines& out, const InstalledMap& inst,
                                      const std::string& op);

// "slackpkg search": "[ installed ] / [uninstalled] / [  upgrade  ] - id".
std::vector<PkgRow> parseSlackpkgSearch(const Lines& out);

} // namespace silk
