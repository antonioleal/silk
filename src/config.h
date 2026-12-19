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
};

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
