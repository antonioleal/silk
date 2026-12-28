// Silk - helpers shared by the windows of the graphical interface: text
// conversion, fonts, light and dark mode, colours, list rows, the diff view,
// the logo, background scans.
#pragma once

#include "common.h"
#include "parsers.h"
#include "revdeps.h"

#include <wx/wx.h>
#include <wx/listctrl.h>

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace silk {
struct LibIndex;
}

namespace silk::gui {

using silk::PkgRow;
using silk::ToolId;

// Text between Silk (UTF-8 std::string) and wxWidgets.
wxString U(const std::string& s);
std::string S(const wxString& s);

// Monospace font for the log, diffs and scripts; size set in Preferences.
extern int g_monoSize;
wxFont MonoFont();

// ---- light and dark mode

extern bool g_themeDark;   // the GTK theme is dark by itself (found at startup)
extern bool g_dark;        // the windows are dark: Preferences > Dark mode, or a dark theme

// Dark mode (Preferences): asks GTK for the dark variant of the theme, or,
// when off, for what the desktop asked for, and sets g_dark. Called before
// the main window is made and when the setting changes.
void ApplyDarkMode(bool on);

// The colour of disabled text (Silk's notes in the log, diff headers), made
// opaque on the background bg. Dark themes make it partly transparent, which
// a text control ignores: it would be as bright as the normal text.
wxColour GreyText(const wxColour& bg);

// The colours that carry a meaning, readable on the current background.
enum class Hue { Warning, Error, Added, Removed, Hunk };
wxColour HueColour(Hue h);

// A label showing text as it is. A plain wxStaticText takes '&' as the mark
// of a keyboard shortcut: it would hide the '&' of "rc.foo start&", or of a
// package description, so text from files and packages goes through here.
wxStaticText* PlainText(wxWindow* parent, const wxString& text, long style = 0);

// ---- lists

// The row a keyboard command acts on: the focused one, or else the first
// selected one; -1 when there is none.
long CurrentRow(wxListCtrl* list);

// Calls open with a row of list when the keyboard's Menu key or Shift + F10
// is pressed on the list (the context menu commands of the keyboard; a
// right-click is the list's own event).
void OnMenuKey(wxListCtrl* list, std::function<void(long item)> open);

// Calls activate with a row of list on a right-click on it, a double-click,
// Enter, or the Menu key (as in the main window's lists, where a right-click
// opens a package's information). A plain click only selects the row.
void LinkRows(wxListCtrl* list, std::function<void(long item)> activate);

// Natural order for list cells: runs of digits compare as numbers ("2.10"
// after "2.9", "libfoo.so.10" after "libfoo.so.9"), the rest character by
// character, ignoring case. Returns <0, 0 or >0.
int NaturalCompare(const wxString& a, const wxString& b);

// Sorts a report list by a column when its heading is clicked; a second
// click reverses the order. The heading shows an arrow. Rows keep their
// colours. Returns a function that sorts again, for a list that was
// refilled.
std::function<void()> MakeSortable(wxListCtrl* list);

// Package information: opens another package, named, from one of its lists.
using OpenPackageFn = std::function<void(const std::string& name)>;

// Makes the rows of list open the package named in their first column when
// it is installed (see LinkRows).
void LinkPackages(wxListCtrl* list, const silk::InstalledMap& installed, OpenPackageFn open);

// ---- tools

// A package manager's settings as edited in the Preferences dialog.
struct ToolCfg {
    ToolId id;
    bool enabled;
    wxColour colour;
};

// A tool's default colour (wxNullColour for Pkgtools, which has none), for
// a dark background or a light one.
wxColour DefaultColour(ToolId id, bool dark = g_dark);

// A tool colour still at the default for the other background becomes the
// default for this one (dark true: a dark background); chosen colours stay.
wxColour AdaptColour(ToolId id, const wxColour& c, bool dark);

// ---- background work

// Lets a background thread hand its result to a window safely. The window
// owns one and calls Detach() when it is destroyed; a thread that finishes
// later then simply drops its result. (wx removes events already queued for
// a destroyed window.)
struct AsyncTarget {
    explicit AsyncTarget(wxEvtHandler* h) : handler(h) {}
    void Detach() {
        std::lock_guard<std::mutex> lock(mtx);
        handler = nullptr;
    }
    std::mutex mtx;
    wxEvtHandler* handler;
};

// Scans the installed programs and libraries (silk::buildLibIndex) in a
// background thread; done is called on the GUI thread with the result,
// unless target was detached meanwhile.
using LibIndexPtr = std::shared_ptr<const silk::LibIndex>;
void BuildLibIndexInBackground(std::shared_ptr<AsyncTarget> target, std::function<void(LibIndexPtr)> done);

// ---- diffs, menus, logo

// The main window's own menu and key commands.
enum { ID_NEWCONFIGS = wxID_HIGHEST + 1, ID_CLEANCACHES, ID_TOOLCONFIG, ID_LIBCHECK, ID_INSTALLTOOLS, ID_TAB1 };   // ID_TAB1..+3: Alt+1..4

// A read-only text control showing a unified diff, added lines green,
// removed lines red.
wxTextCtrl* DiffText(wxWindow* parent, const std::vector<std::string>& lines);

// Shows a diff. With ask, the dialog asks a question (problems shown in
// orange above the buttons) and returns true for Yes; otherwise it only
// shows the diff and returns false.
bool ShowDiff(wxWindow* parent, const wxString& title, const std::vector<std::string>& lines,
              const wxString& ask = "", const wxString& problems = "");

// The logo compiled into the executable, scaled to size x size pixels.
wxBitmap Logo(int size);

// wxMessageBox (same arguments and answers), with the buttons in Silk's
// language: GTK would name its stock Yes/No/OK/Cancel buttons in the
// system's language.
int MessageBox(const wxString& message, const wxString& caption = "Silk", long style = wxOK | wxCENTRE,
               wxWindow* parent = nullptr);

} // namespace silk::gui
