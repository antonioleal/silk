// Silk - reading an installed package's details from the pkgtools database
// (see pkginfo.h): its record, install script and earlier versions.
#include "pkginfo.h"
#include "common.h"
#include "parsers.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <sys/stat.h>

namespace silk {

namespace fs = std::filesystem;

namespace {

// The rest of a "KEY: value" line after the key, without surrounding spaces.
std::string valueAfter(const std::string& line, const std::string& key) {
    return trim(line.substr(key.size()));
}

// The modification time of a file (0 when it does not exist). For package
// records it is when that version was installed.
time_t fileTime(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0 ? st.st_mtime : 0;
}

} // namespace

PkgInfo parsePackageRecord(const std::vector<std::string>& lines) {
    PkgInfo info;
    enum { Header, Description, Files } part = Header;
    std::vector<std::string> desc;
    for (const auto& raw : lines) {
        std::string line = raw;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (part == Files) {
            if (line.empty() || line == "./" || line.rfind("install/", 0) == 0) continue;
            info.files.push_back("/" + line);
            continue;
        }
        if (line.rfind("PACKAGE NAME:", 0) == 0) {
            info.id = valueAfter(line, "PACKAGE NAME:");
            PkgId p;
            if (splitPackage(info.id, p)) {
                info.name = p.name;
                info.version = p.version;
                info.arch = p.arch;
                info.build = p.build;
            }
        } else if (line.rfind("COMPRESSED PACKAGE SIZE:", 0) == 0) {
            info.compressedSize = valueAfter(line, "COMPRESSED PACKAGE SIZE:");
        } else if (line.rfind("UNCOMPRESSED PACKAGE SIZE:", 0) == 0) {
            info.uncompressedSize = valueAfter(line, "UNCOMPRESSED PACKAGE SIZE:");
        } else if (line.rfind("PACKAGE LOCATION:", 0) == 0) {
            info.location = valueAfter(line, "PACKAGE LOCATION:");
        } else if (line.rfind("PACKAGE DESCRIPTION:", 0) == 0) {
            part = Description;
        } else if (line.rfind("FILE LIST:", 0) == 0) {
            part = Files;
        } else if (part == Description) {
            // "name: text"; the name is the package's, but match any "word:"
            size_t colon = line.find(':');
            desc.push_back(colon == std::string::npos ? line : line.substr(colon + 1));
        }
    }

    // Text after "name:" without the single separating space.
    for (auto& d : desc) {
        if (!d.empty() && d[0] == ' ') d.erase(0, 1);
        while (!d.empty() && (d.back() == ' ' || d.back() == '\t')) d.pop_back();
    }
    while (!desc.empty() && desc.back().empty()) desc.pop_back();

    // First line: "name (summary)" -> summary.
    if (!desc.empty()) {
        std::string first = trim(desc[0]);
        size_t open = first.find('(');
        size_t close = open == std::string::npos ? std::string::npos : first.find(')', open);
        if (close != std::string::npos)
            info.summary = first.substr(open + 1, close - open - 1);
        else if (first != info.name)
            info.summary = first;
    }

    // Columns or ASCII art (a gap of 4+ spaces between words): keep it all
    // as written, including the first line (aalib's drawing starts there).
    static const std::regex columns(R"(\S {4,}\S)");
    for (const auto& d : desc)
        if (std::regex_search(d, columns)) info.preformatted = true;
    if (info.preformatted) {
        std::string text;
        for (size_t k = 1; k < desc.size(); ++k) text += (k > 1 ? "\n" : "") + desc[k];
        // the first line's drawing belongs to the picture too
        std::string first = desc.empty() ? "" : desc[0];
        size_t close = first.find(')');
        std::string rest = close == std::string::npos ? "" : first.substr(close + 1);
        if (rest.find_first_not_of(' ') != std::string::npos)
            text = std::string(close + 1, ' ') + rest + (text.empty() ? "" : "\n") + text;
        while (!text.empty() && text[0] == '\n') text.erase(0, 1);
        info.description = text;
        return info;
    }

    // Otherwise flow lines into paragraphs; blank lines separate paragraphs
    // and list items ("- ", "* ", ... or indented lines) keep their own line.
    auto isMarker = [](const std::string& t) {
        return t.size() > 1 && t[1] == ' ' && (t[0] == '-' || t[0] == '*' || t[0] == '+' || t[0] == 'o');
    };
    std::string text;
    bool lineOpen = false, paraBreak = false;
    for (size_t k = 1; k < desc.size(); ++k) {
        const std::string& l = desc[k];
        size_t lead = l.find_first_not_of(' ');
        if (lead == std::string::npos) {
            if (lineOpen) paraBreak = true;
            continue;
        }
        std::string t = l.substr(lead);
        bool marker = isMarker(t);
        bool indented = lead >= 2;
        if (paraBreak) {
            text += "\n\n";
            paraBreak = false;
            lineOpen = false;
        }
        std::string piece = (indented && !marker ? "    " : "") + t;
        if (!lineOpen) text += piece;
        else if (marker || indented) text += "\n" + piece;
        else text += " " + t;
        lineOpen = true;
    }
    info.description = text;
    return info;
}

bool parseRemovedName(const std::string& file, std::string& id, std::string& replaced) {
    static const std::string tag = "-upgraded-";
    size_t pos = file.rfind(tag);
    replaced.clear();
    if (pos == std::string::npos) {
        id = file;
        return true;
    }
    id = file.substr(0, pos);
    std::string date = file.substr(pos + tag.size());   // 2025-11-22,09:54:14
    std::replace(date.begin(), date.end(), ',', ' ');
    replaced = date;
    return !id.empty();
}

std::string readPackageSummary(const std::string& id, const std::string& root) {
    if (!isValidPackageName(id)) return "";   // also keeps "/" and ".." out of the path
    std::ifstream f(root + "/packages/" + id);
    std::vector<std::string> lines;
    std::string l;
    while (std::getline(f, l) && l.rfind("FILE LIST:", 0) != 0) lines.push_back(l);
    PkgInfo info = parsePackageRecord(lines);
    if (!info.summary.empty()) return info.summary;
    // a first line of only the name ("aspell-en: aspell-en"): the first
    // line with real text, as the Slackware tab does
    std::istringstream rest(info.description);
    while (std::getline(rest, l))
        if (!trim(l).empty()) return trim(l);
    return "";
}

bool readPackageInfo(const std::string& id, PkgInfo& info, const std::string& root) {
    if (!isValidPackageName(id)) return false;   // also keeps "/" and ".." out of the path
    const std::string record = root + "/packages/" + id;
    std::ifstream f(record);
    if (!f) return false;
    std::vector<std::string> lines;
    std::string l;
    while (std::getline(f, l)) lines.push_back(l);
    info = parsePackageRecord(lines);
    if (info.id.empty()) info.id = id;
    info.installed = fileTime(record);

    std::ifstream script(root + "/scripts/" + id);
    if (script) {
        std::stringstream ss;
        ss << script.rdbuf();
        info.installScript = ss.str();
    }

    std::error_code ec;
    for (fs::directory_iterator it(root + "/removed_packages", ec), end; !ec && it != end; it.increment(ec)) {
        std::string file = it->path().filename().string();
        PkgHistoryEntry h;
        PkgId p;
        if (!parseRemovedName(file, h.id, h.replaced) || !splitPackage(h.id, p) || p.name != info.name) continue;
        h.version = versionOf(h.id);
        h.installed = fileTime(it->path().string());
        info.history.push_back(h);
    }
    std::sort(info.history.begin(), info.history.end(),
              [](const PkgHistoryEntry& a, const PkgHistoryEntry& b) { return a.installed < b.installed; });
    return true;
}

} // namespace silk
