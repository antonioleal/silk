// Silk - user settings (~/.config/silk.conf), shared by the GUI and the
// terminal mode. Plain C++ so the terminal mode works without a display.
#pragma once

#include "common.h"

#include <string>
#include <vector>

namespace silk {

// The setting of one package manager: whether it is used, and its colour in
// the lists and the log.
struct ToolSetting {
    ToolId id;
    bool enabled;
    std::string colour;   // "#RRGGBB"
};

// All of Silk's settings, as stored in silk.conf.
struct Settings {
    std::vector<ToolSetting> tools;   // the four managers, in execution order
    bool refreshFirst = true;         // GUI: refresh repository data before checking updates
    int logFontSize = 10;             // GUI: points, for the log and other monospace text (6-24)
    bool darkMode = false;            // GUI: use the dark variant of the GTK theme
    bool tray = false;                // GUI: show an icon in the system tray
    bool autoCheck = false;           // GUI (tray): check for updates automatically
    int autoCheckHours = 24;          // ... every this many hours (1-40)
    long long lastAutoCheck = 0;      // time of the last automatic check (seconds since 1970), 0 = never
    int makeJobs = 0;                 // parallel build jobs (MAKEFLAGS=-jN) for builds; 0 = not set by Silk
    std::string language;            // GUI: "de", "pt", ... (i18n.h); empty = the system's (the locale)
};

// The limits of Settings::makeJobs (when set).
constexpr int kMaxMakeJobs = 256;

// "-jN" for Settings::makeJobs, empty when it is 0.
std::string makeflagsFor(int jobs);

// The limits of Settings::autoCheckHours.
constexpr int kMinAutoCheckHours = 1, kMaxAutoCheckHours = 40;

// True when Silk was started with --autostart (at login).
extern bool g_autostart;

// Starting Silk at login: ~/.config/autostart/silk.desktop (or under
// $XDG_CONFIG_HOME), which runs "<program> --autostart".
std::string autostartPath();
// True when that file exists (and is not marked Hidden=true).
bool autostartEnabled();
// Writes the file for the given program path, or removes it. Returns false,
// with the reason in err, when that fails.
bool setAutostart(bool on, const std::string& program, std::string& err);

// Where the settings file is: $XDG_CONFIG_HOME/silk.conf, by default
// ~/.config/silk.conf. A silk-gui.conf from the development versions is
// renamed to it the first time.
std::string configPath();

// The default colour of a tool, "#RRGGBB" (empty for Pkgtools); with dark,
// the lighter one used on a dark background.
std::string defaultColour(ToolId id, bool dark = false);

// Reads the settings; missing or invalid values get their defaults (tools
// enabled when installed, default colours, font size 9, light mode).
Settings loadSettings();

// Writes the settings (to a temporary file, then renamed into place).
// Returns false when the file could not be written.
bool saveSettings(const Settings& s);

// Enabled tools in order; their 1-based position is the number used by
// the terminal mode's -[1-4] option and shown in the GUI status bar.
std::vector<ToolId> enabledTools(const Settings& s);

} // namespace silk
