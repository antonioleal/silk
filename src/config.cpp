// Silk - reading and writing the settings file silk.conf (see config.h),
// a simple INI file.
#include "config.h"

#include "i18n.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace silk {

namespace fs = std::filesystem;

namespace {

// $XDG_CONFIG_HOME, by default ~/.config.
std::string configDir() {
    const char* xdg = getenv("XDG_CONFIG_HOME");
    if (xdg && *xdg) return xdg;
    const char* home = getenv("HOME");
    return std::string(home ? home : "") + "/.config";
}

// section -> key -> value
using Ini = std::map<std::string, std::map<std::string, std::string>>;

// Reads an INI file: "[section]" lines and "key=value" lines; "#" and ";"
// start comments. Returns section -> key -> value (empty if unreadable).
Ini readIni(const std::string& path) {
    Ini ini;
    std::ifstream f(path);
    std::string line, section;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = trim(line.substr(1, line.size() - 2));
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        ini[section][trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    return ini;
}

// The value of key in section sec, or def when it is not there.
std::string get(const Ini& ini, const std::string& sec, const std::string& key, const std::string& def) {
    auto s = ini.find(sec);
    if (s == ini.end()) return def;
    auto k = s->second.find(key);
    return k == s->second.end() ? def : k->second;
}

// True for a colour written as "#RRGGBB".
bool isColour(const std::string& c) {
    if (c.size() != 7 || c[0] != '#') return false;
    for (size_t i = 1; i < 7; ++i)
        if (!isxdigit(static_cast<unsigned char>(c[i]))) return false;
    return true;
}

} // namespace

std::string configPath() {
    std::string dir = configDir();
    std::string path = dir + "/silk.conf";
    // One-time migration from the name used during development.
    std::error_code ec;
    if (!fs::exists(path, ec) && fs::exists(dir + "/silk-gui.conf", ec))
        fs::rename(dir + "/silk-gui.conf", path, ec);
    return path;
}

std::string defaultColour(ToolId id, bool dark) {
    switch (id) {
    case ToolId::SlaptGet: return dark ? "#4DD0E1" : "#00838F";
    case ToolId::SlaptSrc: return dark ? "#FFB74D" : "#B26A00";
    case ToolId::Sbopkg: return dark ? "#81C784" : "#2E7D32";
    case ToolId::Slackpkg: return dark ? "#64B5F6" : "#1565C0";
    case ToolId::Pkgtools: break;
    }
    return "";
}

Settings loadSettings() {
    Ini ini = readIni(configPath());
    Settings s;

    std::set<ToolId> seen;
    std::stringstream order(get(ini, "Tools", "Order", "slackpkg,sbopkg,slapt-get,slapt-src"));
    std::string name;
    while (std::getline(order, name, ',')) {
        ToolId id;
        if (!toolFromName(trim(name), id) || id == ToolId::Pkgtools || seen.count(id)) continue;
        seen.insert(id);
        s.tools.push_back({id, false, ""});
    }
    for (ToolId id : managerTools())
        if (!seen.count(id)) s.tools.push_back({id, false, ""});

    for (auto& t : s.tools) {
        std::string sec = std::string("Tools/") + toolName(t.id);
        // default: enabled when the program is installed
        std::string en = get(ini, sec, "Enabled", toolAvailable(t.id) ? "1" : "0");
        t.enabled = (en == "1" || en == "true" || en == "yes");
        t.colour = get(ini, sec, "Colour", "");
        if (!isColour(t.colour)) t.colour = defaultColour(t.id);
    }
    std::string rf = get(ini, "Options", "RefreshFirst", "1");
    s.refreshFirst = (rf == "1" || rf == "true" || rf == "yes");
    try {
        s.logFontSize = std::stoi(get(ini, "Options", "LogFontSize", "10"));
    } catch (...) {
        s.logFontSize = 10;
    }
    s.logFontSize = std::max(6, std::min(24, s.logFontSize));
    std::string dm = get(ini, "Options", "DarkMode", "0");
    s.darkMode = (dm == "1" || dm == "true" || dm == "yes");
    std::string trayOn = get(ini, "Options", "Tray", "0");
    s.tray = (trayOn == "1" || trayOn == "true" || trayOn == "yes");
    std::string ac = get(ini, "Options", "AutoCheck", "0");
    s.autoCheck = (ac == "1" || ac == "true" || ac == "yes");
    try {
        s.autoCheckHours = std::stoi(get(ini, "Options", "AutoCheckHours", "24"));
    } catch (...) {
        s.autoCheckHours = 24;
    }
    s.autoCheckHours = std::max(kMinAutoCheckHours, std::min(kMaxAutoCheckHours, s.autoCheckHours));
    try {
        s.lastAutoCheck = std::stoll(get(ini, "Options", "LastAutoCheck", "0"));
    } catch (...) {
        s.lastAutoCheck = 0;
    }
    if (s.lastAutoCheck < 0) s.lastAutoCheck = 0;
    try {
        s.makeJobs = std::stoi(get(ini, "Options", "MakeJobs", "0"));
    } catch (...) {
        s.makeJobs = 0;
    }
    if (s.makeJobs < 0 || s.makeJobs > kMaxMakeJobs) s.makeJobs = 0;
    s.language = get(ini, "Options", "Language", "");
    if (s.language != "en" && std::string(nativeLanguageName(s.language)) == "English") s.language.clear();
    return s;
}

std::string makeflagsFor(int jobs) { return jobs > 0 ? "-j" + std::to_string(jobs) : ""; }

bool saveSettings(const Settings& s) {
    std::string path = configPath();
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp);
        if (!f) return false;
        f << "[Tools]\nOrder=";
        for (size_t i = 0; i < s.tools.size(); ++i) f << (i ? "," : "") << toolName(s.tools[i].id);
        f << "\n";
        for (const auto& t : s.tools)
            f << "[Tools/" << toolName(t.id) << "]\nEnabled=" << (t.enabled ? 1 : 0) << "\nColour=" << t.colour
              << "\n";
        f << "[Options]\nRefreshFirst=" << (s.refreshFirst ? 1 : 0) << "\nLogFontSize=" << s.logFontSize
          << "\nDarkMode=" << (s.darkMode ? 1 : 0) << "\nTray=" << (s.tray ? 1 : 0)
          << "\nAutoCheck=" << (s.autoCheck ? 1 : 0) << "\nAutoCheckHours=" << s.autoCheckHours
          << "\nLastAutoCheck=" << s.lastAutoCheck << "\nMakeJobs=" << s.makeJobs << "\nLanguage=" << s.language << "\n";
        if (!f) return false;
    }
    fs::rename(tmp, path, ec);
    return !ec;
}

bool g_autostart = false;

std::string autostartPath() { return configDir() + "/autostart/silk.desktop"; }

bool autostartEnabled() {
    Ini ini = readIni(autostartPath());
    auto sec = ini.find("Desktop Entry");
    if (sec == ini.end()) return false;
    auto hidden = sec->second.find("Hidden");
    return hidden == sec->second.end() || hidden->second != "true";
}

bool setAutostart(bool on, const std::string& program, std::string& err) {
    std::string path = autostartPath();
    std::error_code ec;
    if (!on) {
        fs::remove(path, ec);
        if (ec) err = fmt(tr("could not remove %s: %s"), path, ec.message());
        return !ec;
    }
    // the path goes into Exec unquoted: refuse what would need quoting
    if (program.empty() || program[0] != '/' ||
        program.find_first_of(" \t\n\"'\\$`%;&|<>()") != std::string::npos) {
        err = fmt(tr("the program path cannot be used in an autostart entry: %s"), program);
        return false;
    }
    fs::create_directories(fs::path(path).parent_path(), ec);
    std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp);
        f << "[Desktop Entry]\n"
             "Type=Application\n"
             "Name=Silk\n"
             "Comment=Silk at login: tray icon and automatic update checks\n"
             "Exec=" << program << " --autostart\n"
             "Icon=silk\n"
             "Terminal=false\n"
             "X-GNOME-Autostart-enabled=true\n";
        if (!f) {
            err = fmt(tr("could not write %s"), tmp);
            return false;
        }
    }
    fs::rename(tmp, path, ec);
    if (ec) err = fmt(tr("could not write %s: %s"), path, ec.message());
    return !ec;
}

std::vector<ToolId> enabledTools(const Settings& s) {
    std::vector<ToolId> v;
    for (const auto& t : s.tools)
        if (t.enabled) v.push_back(t.id);
    return v;
}

} // namespace silk
