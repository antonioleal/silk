// Silk - implementation of held packages (holds.h).
#include "holds.h"
#include "config.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace silk {

namespace {

const char* kSboTail = "-[^-]*-[^-]*-[^-]*$";   // version, arch, build-tag of a package file name

// name for an extended regex: '.' and '+' are the only special characters a
// package name can hold
std::string ereEscape(const std::string& name) {
    std::string out;
    for (char c : name) {
        if (c == '.' || c == '+') out += '\\';
        out += c;
    }
    return out;
}

// name for a basic regex (grep without -E): only '.' is special
std::string breEscape(const std::string& name) {
    std::string out;
    for (char c : name) {
        if (c == '.') out += '\\';
        out += c;
    }
    return out;
}

// The reverse: "" when text is not exactly a name escaped this way.
std::string unescape(const std::string& text, bool extended) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (c == '\\') {
            if (i + 1 >= text.size()) return "";
            char n = text[++i];
            if (n != '.' && !(extended && n == '+')) return "";
            out += n;
        } else if (c == '.' || (extended && c == '+')) {
            return "";   // unescaped: a pattern, not a name
        } else {
            out += c;
        }
    }
    return isValidPackageName(out) ? out : "";
}

std::vector<std::string> splitLines(const std::string& content) {
    std::vector<std::string> lines;
    std::stringstream ss(content);
    std::string l;
    while (std::getline(ss, l)) lines.push_back(l);
    return lines;
}

std::string joinLines(const std::vector<std::string>& lines) {
    std::string out;
    for (const auto& l : lines) out += l + "\n";
    return out;
}

// The package a list line (slackpkg or sbopkg blacklist) holds by itself, or "".
std::string lineName(ToolId tool, const std::string& line) {
    std::string t = trim(line);
    if (t.empty() || t[0] == '#') return "";
    if (tool == ToolId::Sbopkg) {
        const std::string tail = kSboTail;
        if (t.size() > tail.size() + 1 && t[0] == '^' && t.compare(t.size() - tail.size(), tail.size(), tail) == 0)
            return unescape(t.substr(1, t.size() - tail.size() - 1), false);
        return isValidPackageName(t) ? t : "";   // a plain name (also hides names containing it)
    }
    return unescape(t, true);   // slackpkg
}

// slapt-getrc: the index of the active EXCLUDE= line, or -1.
int excludeLine(const std::vector<std::string>& lines) {
    for (size_t i = 0; i < lines.size(); ++i)
        if (trim(lines[i]).rfind("EXCLUDE=", 0) == 0) return static_cast<int>(i);
    return -1;
}

std::vector<std::string> excludeItems(const std::string& line) {
    std::string v = trim(line).substr(8);
    std::vector<std::string> items;
    std::stringstream ss(v);
    std::string it;
    while (std::getline(ss, it, ','))
        if (!trim(it).empty()) items.push_back(trim(it));
    return items;
}

// The package an EXCLUDE item holds by itself ("^name$"), or "".
std::string itemName(const std::string& item) {
    if (item.size() < 3 || item.front() != '^' || item.back() != '$') return "";
    return unescape(item.substr(1, item.size() - 2), true);
}

} // namespace

std::string holdFile(ToolId tool) {
    switch (tool) {
    case ToolId::Slackpkg: return "/etc/slackpkg/blacklist";
    case ToolId::SlaptGet: return "/etc/slapt-get/slapt-getrc";
    case ToolId::Sbopkg: return "/etc/sbopkg/blacklist";
    default: return "";
    }
}

std::vector<std::string> heldNames(ToolId tool, const std::string& content) {
    std::vector<std::string> out;
    auto lines = splitLines(content);
    if (tool == ToolId::SlaptGet) {
        int i = excludeLine(lines);
        if (i >= 0)
            for (const auto& it : excludeItems(lines[i])) {
                std::string n = itemName(it);
                if (!n.empty()) out.push_back(n);
            }
    } else if (tool == ToolId::Slackpkg || tool == ToolId::Sbopkg) {
        for (const auto& l : lines) {
            std::string n = lineName(tool, l);
            if (!n.empty()) out.push_back(n);
        }
    }
    return out;
}

std::string addHold(ToolId tool, const std::string& content, const std::string& name) {
    if (holdFile(tool).empty() || !isValidPackageName(name)) return content;
    for (const auto& n : heldNames(tool, content))
        if (n == name) return content;
    auto lines = splitLines(content);
    if (tool == ToolId::SlaptGet) {
        const std::string item = "^" + ereEscape(name) + "$";
        int i = excludeLine(lines);
        if (i < 0) {
            lines.push_back("EXCLUDE=" + item);
        } else {
            std::string& l = lines[i];
            while (!l.empty() && isspace(static_cast<unsigned char>(l.back()))) l.pop_back();
            l += (excludeItems(l).empty() ? "" : ",") + item;
        }
    } else {
        lines.push_back(tool == ToolId::Sbopkg ? "^" + breEscape(name) + kSboTail : ereEscape(name));
    }
    return joinLines(lines);
}

std::string removeHold(ToolId tool, const std::string& content, const std::string& name) {
    if (holdFile(tool).empty()) return content;
    bool held = false;
    for (const auto& n : heldNames(tool, content)) held |= n == name;
    if (!held) return content;
    auto lines = splitLines(content);
    if (tool == ToolId::SlaptGet) {
        int i = excludeLine(lines);
        std::string kept;
        for (const auto& it : excludeItems(lines[i]))
            if (itemName(it) != name) kept += (kept.empty() ? "" : ",") + it;
        lines[i] = "EXCLUDE=" + kept;
    } else {
        std::vector<std::string> keptLines;
        for (const auto& l : lines)
            if (lineName(tool, l) != name) keptLines.push_back(l);
        lines.swap(keptLines);
    }
    return joinLines(lines);
}

// ---------------------------------------------------------------- Silk's own list

std::string silkHeldPath() {
    std::string conf = configPath();
    return conf.substr(0, conf.rfind('/') + 1) + "silk-held";
}

std::vector<std::string> parseSilkHeld(const std::string& content) {
    std::vector<std::string> out;
    for (const auto& l : splitLines(content)) {
        std::string t = trim(l);
        if (!t.empty() && t[0] != '#' && isValidPackageName(t)) out.push_back(t);
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

std::string formatSilkHeld(const std::vector<std::string>& names) {
    std::string out = "# Packages Silk does not offer or upgrade, one per line (Hold selected, Held...).\n";
    for (const auto& n : parseSilkHeld(joinLines(names))) out += n + "\n";
    return out;
}

std::vector<std::string> readSilkHeld() {
    std::ifstream in(silkHeldPath());
    if (!in) return {};
    std::stringstream ss;
    ss << in.rdbuf();
    return parseSilkHeld(ss.str());
}

bool writeSilkHeld(const std::vector<std::string>& names) {
    const std::string path = silkHeldPath(), tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!(out << formatSilkHeld(names))) return false;
    }
    return rename(tmp.c_str(), path.c_str()) == 0;
}

} // namespace silk
