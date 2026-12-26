// Silk - the graphical interface: the main window with its four tabs and
// the log, and every dialog (confirmation, dependency tree, package
// information, configuration files and merge, tool configuration, clean
// caches, preferences, help, about). It runs as the user; everything that
// needs root goes through the helper (HelperClient, helper.cpp).
#include "common.h"
#include "config.h"
#include "newconfig.h"
#include "pkginfo.h"
#include "slackbuilds.h"
#include "caches.h"
#include "revdeps.h"
#include "configfiles.h"
#include "activitylog.h"
#include "merge.h"
#include "helptext.h"
#include "helper.h"
#include "helperclient.h"
#include "parsers.h"
#include "libcheck.h"
#include "changelog.h"
#include "runningtools.h"

#include <wx/wx.h>
#ifdef __WXGTK__
#include <gtk/gtk.h>
#ifdef GDK_WINDOWING_X11
// From <gdk/gdkx.h>, which is not included: its X11 macros (None, Status...)
// clash with names used here.
extern "C" guint32 gdk_x11_get_server_time(GdkWindow* window);
#endif
#endif
#include <wx/clrpicker.h>
#include <wx/filename.h>
#include <wx/listctrl.h>
#include <wx/notebook.h>
#include <wx/rearrangectrl.h>
#include <wx/splitter.h>
#include <wx/spinctrl.h>
#include <wx/srchctrl.h>
#include <wx/tokenzr.h>
#include <wx/hyperlink.h>
#include <wx/html/htmlwin.h>
#include <wx/mstream.h>
#include <wx/display.h>
#include <wx/weakref.h>
#include <wx/taskbar.h>
#include <wx/graphics.h>
#include <wx/imaglist.h>

#include <gio/gio.h>

#include <algorithm>
#include <climits>
#include <csignal>
#include <ctime>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <mutex>
#include <thread>
#include <set>
#include <sstream>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>

using silk::PkgRow;
using silk::ToolId;

namespace silk::gui {

wxString U(const std::string& s) { return wxString::FromUTF8(s.c_str()); }
std::string S(const wxString& s) { return std::string(s.utf8_str()); }

// Monospace font for the log, diffs and scripts; size set in Preferences.
int g_monoSize = 10;
wxFont MonoFont() { return wxFontInfo(g_monoSize).Family(wxFONTFAMILY_TELETYPE); }

// ---- light and dark mode

bool g_themeDark = false;   // the GTK theme is dark by itself (found at startup)
bool g_dark = false;        // the windows are dark: Preferences > Dark mode, or a dark theme

// wxWidgets keeps the system colours it has read; this makes it read them
// again from the theme.
void ForgetSystemColours() {
#ifdef __WXGTK__
    if (GtkSettings* gs = gtk_settings_get_default()) g_object_notify(G_OBJECT(gs), "gtk-theme-name");
#endif
}

#ifdef __WXGTK__
// The dark variant of an icon theme ("breeze" -> "breeze-dark"), where the
// icon themes are installed; empty when there is none. Icons such as those
// of the OK and Cancel buttons are drawn for one background: on the other
// one they are hard to see.
std::string DarkIconTheme(const std::string& theme) {
    std::vector<std::string> dirs;
    const char* home = getenv("HOME");
    const char* dataHome = getenv("XDG_DATA_HOME");
    if (dataHome && *dataHome) dirs.push_back(std::string(dataHome) + "/icons");
    else if (home) dirs.push_back(std::string(home) + "/.local/share/icons");
    if (home) dirs.push_back(std::string(home) + "/.icons");
    const char* dataDirs = getenv("XDG_DATA_DIRS");
    std::stringstream ss(dataDirs && *dataDirs ? dataDirs : "/usr/local/share:/usr/share");
    for (std::string d; std::getline(ss, d, ':');)
        if (!d.empty()) dirs.push_back(d + "/icons");
    for (const char* suffix : {"-dark", "-Dark"})
        for (const auto& d : dirs)
            if (wxFileName::FileExists(d + "/" + theme + suffix + "/index.theme")) return theme + suffix;
    return "";
}
#endif

// Dark mode (Preferences): asks GTK for the dark variant of the theme, or,
// when off, for what the desktop asked for, and sets g_dark. Called before
// the main window is made and when the setting changes.
void ApplyDarkMode(bool on) {
#ifdef __WXGTK__
    static bool first = true;
    static gboolean desktopPrefersDark = FALSE;
    GtkSettings* gs = gtk_settings_get_default();
    if (gs) {
        if (first) {
            g_object_get(gs, "gtk-application-prefer-dark-theme", &desktopPrefersDark, nullptr);
            g_themeDark = wxSystemSettings::GetAppearance().IsDark();
        }
        g_object_set(gs, "gtk-application-prefer-dark-theme", on ? TRUE : desktopPrefersDark, nullptr);
        // the icons too, when the icon theme has a dark variant
        static std::string desktopIcons, darkIcons;
        if (first) {
            gchar* icons = nullptr;
            g_object_get(gs, "gtk-icon-theme-name", &icons, nullptr);
            desktopIcons = icons ? icons : "";
            g_free(icons);
            if (!g_themeDark && !desktopIcons.empty()) darkIcons = DarkIconTheme(desktopIcons);
        }
        if (!darkIcons.empty())
            g_object_set(gs, "gtk-icon-theme-name", (on ? darkIcons : desktopIcons).c_str(), nullptr);
        // That is not enough under KDE: its colour scheme is copied to
        // ~/.config/gtk-3.0/colors.css, which GTK reads with a higher priority
        // than the theme. So the dark variant goes above that too.
        static GtkCssProvider* darkCss = nullptr;   // owned by GTK
        GdkScreen* screen = gdk_screen_get_default();
        if (on && !darkCss && screen) {
            gchar* theme = nullptr;
            g_object_get(gs, "gtk-theme-name", &theme, nullptr);
            darkCss = gtk_css_provider_get_named(theme ? theme : "Adwaita", "dark");
            g_free(theme);
            if (darkCss)
                gtk_style_context_add_provider_for_screen(screen, GTK_STYLE_PROVIDER(darkCss),
                                                          GTK_STYLE_PROVIDER_PRIORITY_USER + 1);
        } else if (!on && darkCss && screen) {
            gtk_style_context_remove_provider_for_screen(screen, GTK_STYLE_PROVIDER(darkCss));
            darkCss = nullptr;
        }
        ForgetSystemColours();
    }
    first = false;
#else
    g_themeDark = wxSystemSettings::GetAppearance().IsDark();
#endif
    g_dark = on || g_themeDark;
}

// The colour of disabled text (Silk's notes in the log, diff headers), made
// opaque on the background bg. Dark themes make it partly transparent, which
// a text control ignores: it would be as bright as the normal text.
wxColour GreyText(const wxColour& bg) {
    wxColour c = wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT);
    double a = c.Alpha() / 255.0;
    auto mix = [a](unsigned char fg, unsigned char back) {
        return static_cast<unsigned char>(fg * a + back * (1 - a) + 0.5);
    };
    return wxColour(mix(c.Red(), bg.Red()), mix(c.Green(), bg.Green()), mix(c.Blue(), bg.Blue()));
}

// The colours that carry a meaning, readable on the current background.
enum class Hue { Warning, Error, Added, Removed, Hunk };
wxColour HueColour(Hue h) {
    switch (h) {
    case Hue::Warning: return wxColour(g_dark ? "#FFB74D" : "#B26A00");
    case Hue::Error: return wxColour(g_dark ? "#FF6B6B" : "#FF0000");
    case Hue::Added: return wxColour(g_dark ? "#81C784" : "#2E7D32");
    case Hue::Removed: return wxColour(g_dark ? "#EF9A9A" : "#C62828");
    case Hue::Hunk: return wxColour(g_dark ? "#64B5F6" : "#1565C0");
    }
    return wxNullColour;
}

// A label showing text as it is. A plain wxStaticText takes '&' as the mark
// of a keyboard shortcut: it would hide the '&' of "rc.foo start&", or of a
// package description, so text from files and packages goes through here.
wxStaticText* PlainText(wxWindow* parent, const wxString& text, long style = 0) {
    auto* st = new wxStaticText(parent, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, style);
    st->SetLabelText(text);
    return st;
}

// ============================================================== PkgList

// The columns a package list can show.
enum class Field { Name, Tool, Series, Status, Installed, Available, Description, Origin };

// One column of a package list: its heading, what it shows, its width.
struct ColumnDef {
    wxString title;
    Field field;
    int width;
};

// The text of one cell: field f of row r.
wxString FieldText(const PkgRow& r, Field f) {
    switch (f) {
    case Field::Name: return U(r.name);
    case Field::Tool: return r.tool == ToolId::Pkgtools ? wxString() : wxString(silk::toolName(r.tool));
    case Field::Series: return U(r.series);
    case Field::Status:
        if (r.installed.empty()) return "not installed";
        return silk::supersedes(r.available, r.installed) ? "older version installed" : "installed";
    case Field::Installed: return U(r.installed);
    case Field::Available: return U(r.available);
    case Field::Description: return U(r.description);
    case Field::Origin: return U(r.origin);
    }
    return {};
}

// The row a keyboard command acts on: the focused one, or else the first
// selected one; -1 when there is none.
long CurrentRow(wxListCtrl* list) {
    long item = list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_FOCUSED);
    if (item < 0) item = list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    return item;
}

// Calls open with a row of list when the keyboard's Menu key or Shift + F10
// is pressed on the list (the context menu commands of the keyboard; a
// right-click is the list's own event).
void OnMenuKey(wxListCtrl* list, std::function<void(long item)> open) {
    list->Bind(wxEVT_CONTEXT_MENU, [list, open](wxContextMenuEvent& e) {
        if (e.GetPosition() != wxDefaultPosition) {   // the mouse: wxEVT_LIST_ITEM_RIGHT_CLICK does it
            e.Skip();
            return;
        }
        long item = CurrentRow(list);
        if (item >= 0) open(item);
    });
}

// Calls activate with a row of list on a right-click on it, a double-click,
// Enter, or the Menu key (as in the main window's lists, where a right-click
// opens a package's information). A plain click only selects the row.
void LinkRows(wxListCtrl* list, std::function<void(long item)> activate) {
    auto go = [activate](long item) {
        if (item >= 0) activate(item);
    };
    list->Bind(wxEVT_LIST_ITEM_RIGHT_CLICK, [go](wxListEvent& e) { go(e.GetIndex()); });
    list->Bind(wxEVT_LIST_ITEM_ACTIVATED, [go](wxListEvent& e) { go(e.GetIndex()); });
    OnMenuKey(list, go);
}

// The mark of a security fix in a package list: a small amber triangle with an
// exclamation mark, size pixels square, on a transparent background.
wxBitmap SecurityMark(int size) {
    wxImage img(size, size);
    img.InitAlpha();
    std::fill_n(img.GetAlpha(), size * size, 0);
    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(img));
    if (gc) {
        double s = size, pen = std::max(1.0, std::round(s / 16));
        wxGraphicsPath tri = gc->CreatePath();
        tri.MoveToPoint(s / 2, pen);
        tri.AddLineToPoint(s - pen, s - pen);
        tri.AddLineToPoint(pen, s - pen);
        tri.CloseSubpath();
        gc->SetPen(wxPen(wxColour(0x80, 0x5b, 0x00), pen));
        gc->SetBrush(wxBrush(wxColour(0xf5, 0xc2, 0x11)));
        gc->DrawPath(tri);
        wxFont font(wxFontInfo(wxSize(0, static_cast<int>(s * 0.85))).Family(wxFONTFAMILY_SWISS).Bold());
        gc->SetFont(font, *wxBLACK);
        double w, h, descent, leading;
        gc->GetTextExtent("!", &w, &h, &descent, &leading);
        gc->DrawText("!", (s - w) / 2, s - 1.5 * pen - (h - descent));   // its baseline just above the bottom edge
        gc.reset();   // the image is complete once the context is gone
    }
    return wxBitmap(img);
}

// A report-mode list with check boxes, sorting and filtering.
class PkgList : public wxListCtrl {
public:
    PkgList(wxWindow* parent, std::vector<ColumnDef> cols, std::function<wxColour(ToolId)> colourFor)
        : wxListCtrl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                     wxLC_REPORT | wxLC_HRULES | wxLC_VRULES),
          m_cols(std::move(cols)), m_colourFor(std::move(colourFor)) {
        EnableCheckBoxes(true);
        // Images of the first column: 0 a blank (keeps the names aligned), 1
        // the security mark, between the check box and the name.
        int mark = FromDIP(16);
        auto* images = new wxImageList(mark, mark, true, 2);
        wxImage blank(mark, mark);
        blank.InitAlpha();
        std::fill_n(blank.GetAlpha(), mark * mark, 0);
        images->Add(wxBitmap(blank));
        images->Add(SecurityMark(mark));
        AssignImageList(images, wxIMAGE_LIST_SMALL);
        for (const auto& c : m_cols) AppendColumn(c.title, wxLIST_FORMAT_LEFT, FromDIP(c.width));
        Bind(wxEVT_LIST_COL_CLICK, &PkgList::OnColClick, this);
        Bind(wxEVT_LIST_ITEM_CHECKED, [this](wxListEvent& e) { SetChecked(e.GetIndex(), true); });
        Bind(wxEVT_LIST_ITEM_UNCHECKED, [this](wxListEvent& e) { SetChecked(e.GetIndex(), false); });
        Bind(wxEVT_LIST_ITEM_RIGHT_CLICK, [this](wxListEvent& e) {
            long item = e.GetIndex();
            if (item < 0 || !onInfo) return;
            size_t idx = static_cast<size_t>(GetItemData(item));
            if (idx < m_rows.size()) onInfo(m_rows[idx]);
        });
        OnMenuKey(this, [this](long item) {   // the keyboard's way to a right-click
            if (!onInfo) return;
            size_t idx = static_cast<size_t>(GetItemData(item));
            if (idx < m_rows.size()) onInfo(m_rows[idx]);
        });
        Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent& e) {   // double-click
            long i = e.GetIndex();
            CheckItem(i, !IsItemChecked(i));
            SetChecked(i, IsItemChecked(i));
        });
        // Space or Enter: tick the selected rows (several with Shift + arrows
        // or Shift + click). The list passes key presses here first; others
        // (and Ctrl + Space, which selects or deselects a row) go on to it.
        Bind(wxEVT_CHAR, [this](wxKeyEvent& e) {
            int key = e.GetKeyCode();
            if ((key != WXK_SPACE && key != WXK_RETURN && key != WXK_NUMPAD_ENTER) || e.ControlDown() ||
                e.AltDown()) {
                e.Skip();
                return;
            }
            ToggleSelected();
        });
        // Ctrl + A: tick every row shown (as the Select all button does) and
        // highlight them, so that Space then unticks them all. Ctrl + Shift + A:
        // untick every row shown (as Select none does).
        Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent& e) {
            if (e.GetKeyCode() != 'A' || !e.ControlDown() || e.AltDown()) {
                e.Skip();
                return;
            }
            if (e.ShiftDown()) {
                CheckAll(false);
                return;
            }
            CheckAll(true);
            if (GetItemCount() > 0) {
                long focus = GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_FOCUSED);
                SelectRange(0, GetItemCount() - 1, focus < 0 ? 0 : focus);
            }
        });
        // Mouse clicks on the rows go to the generic list's inner window.
        for (wxWindow* child : GetChildren())
            if (static_cast<void*>(child) == static_cast<void*>(m_mainWin))
                child->Bind(wxEVT_LEFT_DOWN, &PkgList::OnLeftDown, this);
    }

    std::function<void()> onChanged;
    std::function<void(PkgRow&)> annotate;   // fills derived fields (series) of new rows
    std::function<bool(const PkgRow&)> extraFilter;   // rows it rejects are hidden
    std::function<void(const PkgRow&)> onInfo;         // right-click on a row

    // Replaces all rows (each passed through annotate first) and redraws.
    void SetRows(std::vector<PkgRow> rows) {
        if (annotate)
            for (auto& r : rows) annotate(r);
        m_rows = std::move(rows);
        Rebuild();
    }
    // Adds rows after the existing ones (passed through annotate) and redraws.
    void AddRows(std::vector<PkgRow> rows) {
        if (annotate)
            for (auto& r : rows) annotate(r);
        m_rows.insert(m_rows.end(), rows.begin(), rows.end());
        Rebuild();
    }
    // Update rows in place; rows for which fn returns false are dropped.
    void Transform(const std::function<bool(PkgRow&)>& fn) {
        std::vector<PkgRow> kept;
        for (auto& r : m_rows)
            if (fn(r)) kept.push_back(r);
        m_rows.swap(kept);
        Rebuild();
    }
    // Shows only rows whose name, description, origin or series contain f
    // (ignoring case); an empty f shows all.
    void SetFilter(const wxString& f) {
        m_filter = f.Lower();
        Rebuild();
    }
    // Ticks or unticks every visible row.
    void CheckAll(bool on) {
        for (size_t i : m_visible) m_rows[i].checked = on;
        Rebuild();
    }
    // Only visible rows: never act on something the user cannot see.
    std::vector<PkgRow> CheckedRows() const {
        std::vector<PkgRow> out;
        for (size_t i : m_visible)
            if (m_rows[i].checked) out.push_back(m_rows[i]);
        return out;
    }
    size_t RowCount() const { return m_rows.size(); }
    size_t VisibleCount() const { return m_visible.size(); }
    // Rows marked as security fixes: all of them, or only the visible ones.
    size_t SecurityCount(bool visibleOnly) const {
        size_t n = 0;
        if (visibleOnly) {
            for (size_t i : m_visible) n += m_rows[i].security;
        } else {
            for (const auto& r : m_rows) n += r.security;
        }
        return n;
    }
    size_t CheckedCount() const { return CheckedRows().size(); }

    // After a change of dark mode: takes the colours of the new theme. GTK
    // redraws its own widgets, but this list (drawn by wxWidgets) and its
    // header keep the colours they were made with.
    void Recolour() {
        wxVisualAttributes attr = wxListCtrl::GetClassDefaultAttributes();
        SetBackgroundColour(attr.colBg);
        SetForegroundColour(attr.colFg);
        wxVisualAttributes header = wxPanel::GetClassDefaultAttributes();
        for (wxWindow* child : GetChildren())
            if (static_cast<void*>(child) == static_cast<void*>(m_headerWin)) {   // its class is not public
                child->SetOwnBackgroundColour(header.colBg);
                child->SetOwnForegroundColour(header.colFg);
            }
        Refresh();
    }

    // Recomputes which rows are visible (extraFilter and the text filter), sorts
    // them by the chosen column, and refills the control keeping the ticks.
    void Rebuild() {
        m_visible.clear();
        for (size_t i = 0; i < m_rows.size(); ++i) {
            if (extraFilter && !extraFilter(m_rows[i])) continue;
            if (!m_filter.empty()) {
                wxString hay =
                    (U(m_rows[i].name) + " " + U(m_rows[i].description) + " " + U(m_rows[i].origin) + " " +
                     U(m_rows[i].series)).Lower();
                if (!hay.Contains(m_filter)) continue;
            }
            m_visible.push_back(i);
        }
        if (m_sortCol >= 0) {
            Field f = m_cols[m_sortCol].field;
            std::stable_sort(m_visible.begin(), m_visible.end(), [&](size_t a, size_t b) {
                int c = FieldText(m_rows[a], f).CmpNoCase(FieldText(m_rows[b], f));
                return m_sortAsc ? c < 0 : c > 0;
            });
        }
        m_anchor = -1;   // positions change
        m_rebuilding = true;
        Freeze();
        DeleteAllItems();
        // Room for the security mark only in a list that shows one.
        bool marks = std::any_of(m_visible.begin(), m_visible.end(), [this](size_t i) { return m_rows[i].security; });
        for (size_t n = 0; n < m_visible.size(); ++n) {
            const PkgRow& r = m_rows[m_visible[n]];
            long item = InsertItem(static_cast<long>(n), FieldText(r, m_cols[0].field), marks ? (r.security ? 1 : 0) : -1);
            for (size_t c = 1; c < m_cols.size(); ++c) SetItem(item, static_cast<int>(c), FieldText(r, m_cols[c].field));
            SetItemData(item, static_cast<long>(m_visible[n]));
            if (r.checked) CheckItem(item, true);
            wxColour col = m_colourFor(r.tool);
            if (col.IsOk()) SetItemTextColour(item, col);
        }
        Thaw();
        m_rebuilding = false;
        if (onChanged) onChanged();
    }

private:
    // Records the tick of a shown item in its row (ignored while the control is
    // being refilled) and remembers it as the anchor for Shift+click.
    void SetChecked(long item, bool on) {
        if (m_rebuilding || item < 0) return;
        size_t idx = static_cast<size_t>(GetItemData(item));
        if (idx < m_rows.size()) m_rows[idx].checked = on;
        m_anchor = item;
        if (onChanged) onChanged();
    }

    // Ticks (on true) or unticks the shown items, recording it in their rows.
    void CheckItems(const std::vector<long>& items, bool on) {
        m_rebuilding = true;   // our own CheckItem calls must not re-enter SetChecked
        for (long i : items) {
            CheckItem(i, on);
            size_t idx = static_cast<size_t>(GetItemData(i));
            if (idx < m_rows.size()) m_rows[idx].checked = on;
        }
        m_rebuilding = false;
        if (onChanged) onChanged();
    }

    // Space or Enter: ticks the selected rows (the focused one when none is
    // selected), or unticks them when they are all ticked already.
    void ToggleSelected() {
        std::vector<long> items;
        for (long i = GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED); i >= 0;
             i = GetNextItem(i, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED))
            items.push_back(i);
        long focused = GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_FOCUSED);
        if (items.empty() && focused >= 0) items.push_back(focused);
        if (items.empty()) return;
        bool on = std::any_of(items.begin(), items.end(), [this](long i) { return !IsItemChecked(i); });
        m_anchor = focused >= 0 ? focused : items.back();
        CheckItems(items, on);
    }

    // Highlights the shown items lo to hi (and no others), with item focus
    // as the current one.
    void SelectRange(long lo, long hi, long focus) {
        for (long i = GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED); i >= 0;
             i = GetNextItem(i, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED))
            if (i < lo || i > hi) SetItemState(i, 0, wxLIST_STATE_SELECTED);
        for (long i = lo; i <= hi; ++i) SetItemState(i, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
        SetItemState(focus, wxLIST_STATE_FOCUSED, wxLIST_STATE_FOCUSED);
    }

    // Shift+click: tick (or untick) every row between the last row clicked
    // and this one, in the order shown, and highlight them. The new state is
    // the opposite of the clicked row's current state.
    void OnLeftDown(wxMouseEvent& e) {
        int flags = 0;
        long item = HitTest(e.GetPosition(), flags);
        if (item < 0 || !e.ShiftDown() || m_anchor < 0 || m_anchor >= GetItemCount()) {
            if (item >= 0) m_anchor = item;
            e.Skip();   // normal click
            return;
        }
        bool on = !IsItemChecked(item);
        long lo = std::min(m_anchor, item), hi = std::max(m_anchor, item);
        std::vector<long> items;
        for (long i = lo; i <= hi; ++i) items.push_back(i);
        m_anchor = item;
        CheckItems(items, on);
        SelectRange(lo, hi, item);
        // not skipped: the click is fully handled
    }
    // A click on a column heading: sort by that column, or reverse the order
    // when it already is the sort column.
    void OnColClick(wxListEvent& e) {
        int col = e.GetColumn();
        if (col < 0) return;
        m_sortAsc = (col == m_sortCol) ? !m_sortAsc : true;
        m_sortCol = col;
        Rebuild();
    }

    std::vector<ColumnDef> m_cols;
    std::function<wxColour(ToolId)> m_colourFor;
    std::vector<PkgRow> m_rows;
    std::vector<size_t> m_visible;
    wxString m_filter;
    int m_sortCol = 0;
    bool m_sortAsc = true;
    bool m_rebuilding = false;
    long m_anchor = -1;   // last row clicked, for Shift+click ranges
};

// ============================================================== confirmation

// One line of the confirmation list; dependencies are shown in italics.
// name is the package's (for its information). An optional line (a missing
// SlackBuild dependency) has a tick box: the user may untick it to skip
// building it; tool says which tool builds it.
struct ConfirmItem {
    ConfirmItem(const wxString& t = wxString(), bool dep = false, const std::string& n = std::string())
        : text(t), dependency(dep), name(n) {}
    wxString text;
    bool dependency = false;
    bool optional = false;
    bool checked = true;
    ToolId tool = ToolId::Pkgtools;
    std::string name;
};

// Asks before installing, upgrading or removing: the packages in a list,
// dependencies that will be built too in italics, and an optional warning.
// With onTree, a "Dependency tree..." button lets the user change the list:
// onTree may update items and warning and returns true when it did.
// Optional items get tick boxes; Items() gives their state afterwards.
// Right-clicking a package calls onInfo with its name and this dialog (the
// package information, shown on top of it). ShowModal() returns wxID_YES or
// wxID_NO.
class ConfirmDialog : public wxDialog {
public:
    using TreeFn = std::function<bool(std::vector<ConfirmItem>& items, wxString& warning)>;
    using InfoFn = std::function<void(const std::string& name, wxWindow* owner)>;

    ConfirmDialog(wxWindow* parent, const wxString& title, const wxString& question,
                  std::vector<ConfirmItem> items, const wxString& warning, TreeFn onTree = nullptr,
                  InfoFn onInfo = nullptr)
        : wxDialog(parent, wxID_ANY, title, wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_items(std::move(items)), m_warningText(warning), m_onTree(std::move(onTree)) {
        auto* s = new wxBoxSizer(wxVERTICAL);
        s->Add(PlainText(this, question), 0, wxALL, FromDIP(12));
        m_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(480, 240)),
                                wxLC_REPORT | wxLC_NO_HEADER | wxLC_SINGLE_SEL);
        m_list->AppendColumn("", wxLIST_FORMAT_LEFT, FromDIP(460));
        for (const auto& it : m_items)
            if (it.optional) m_checkable = true;
        if (m_checkable) {
            m_list->EnableCheckBoxes(true);
            auto toggled = [this](wxListEvent& e, bool on) {
                if (m_filling) return;
                size_t i = static_cast<size_t>(e.GetIndex());
                if (i >= m_items.size()) return;
                if (!m_items[i].optional) {   // only missing dependencies can be skipped
                    if (!on) CallAfter([this, i] { m_list->CheckItem(static_cast<long>(i), true); });
                    return;
                }
                m_items[i].checked = on;
                ShowSkipped();
            };
            m_list->Bind(wxEVT_LIST_ITEM_CHECKED, [toggled](wxListEvent& e) { toggled(e, true); });
            m_list->Bind(wxEVT_LIST_ITEM_UNCHECKED, [toggled](wxListEvent& e) { toggled(e, false); });
        }
        if (onInfo)
            LinkRows(m_list, [this, onInfo](long item) {
                size_t i = static_cast<size_t>(item);
                if (i < m_items.size() && !m_items[i].name.empty()) onInfo(m_items[i].name, this);
            });
        s->Add(m_list, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(12));
        m_legend = new wxStaticText(this, wxID_ANY,
                                    "Packages in italics are dependencies: they will also be installed, "
                                    "upgraded or rebuilt.");
        m_legend->SetFont(m_legend->GetFont().Italic());
        s->Add(m_legend, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));
        m_skipped = new wxStaticText(this, wxID_ANY, "");
        m_skipped->SetForegroundColour(HueColour(Hue::Warning));
        s->Add(m_skipped, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));
        m_warning = new wxStaticText(this, wxID_ANY, "");
        m_warning->SetForegroundColour(HueColour(Hue::Warning));
        s->Add(m_warning, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));

        auto* buttons = new wxBoxSizer(wxHORIZONTAL);
        if (m_onTree) {
            auto* tree = new wxButton(this, wxID_ANY, "Dependency tree...");
            tree->SetToolTip("See all dependencies, bottom-up, and choose installed ones to rebuild");
            tree->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
                if (m_onTree(m_items, m_warningText)) Fill();
            });
            buttons->Add(tree, 0, wxALIGN_CENTER_VERTICAL);
        }
        buttons->AddStretchSpacer();
        buttons->Add(CreateStdDialogButtonSizer(wxYES | wxNO | wxNO_DEFAULT), 0);
        s->Add(buttons, 0, wxEXPAND | wxALL, FromDIP(12));
        Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { EndModal(wxID_YES); }, wxID_YES);
        Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { EndModal(wxID_NO); }, wxID_NO);
        SetEscapeId(wxID_NO);
        SetSizer(s);
        Fill();
        Fit();
        CentreOnParent();
    }

    const std::vector<ConfirmItem>& Items() const { return m_items; }

private:
    // Fills the list from m_items, dependencies in italics, and shows the
    // explanation of italics only when there are any.
    void Fill() {
        m_filling = true;
        m_list->DeleteAllItems();
        wxFont italic = m_list->GetFont().Italic();
        bool anyDependency = false, anyOptional = false;
        for (size_t i = 0; i < m_items.size(); ++i) {
            long item = m_list->InsertItem(static_cast<long>(i), m_items[i].text);
            if (m_items[i].dependency) {
                m_list->SetItemFont(item, italic);
                anyDependency = true;
            }
            if (m_items[i].optional) anyOptional = true;
            if (m_checkable) m_list->CheckItem(item, !m_items[i].optional || m_items[i].checked);
        }
        m_filling = false;
        m_legend->SetLabelText(wxString("Packages in italics are dependencies: they will also be installed, "
                                        "upgraded or rebuilt.") +
                               (anyOptional ? " Untick a missing one to skip building it." : ""));
        m_legend->Wrap(FromDIP(480));
        m_legend->Show(anyDependency);
        ShowSkipped();
        m_warning->SetLabelText(m_warningText);
        m_warning->Wrap(FromDIP(480));
        m_warning->Show(!m_warningText.empty());
        Layout();
    }

    // The dependencies the user unticked, in orange: they are not built.
    void ShowSkipped() {
        wxString names;
        size_t n = 0;
        for (const auto& it : m_items)
            if (it.optional && !it.checked) names += (n++ ? ", " : "") + U(it.name);
        m_skipped->SetLabelText(n ? wxString::Format("Not built (unticked): %s. The build may fail without %s.",
                                                     names, n == 1 ? "it" : "them")
                                  : wxString());
        m_skipped->Wrap(FromDIP(480));
        m_skipped->Show(n > 0);
        Layout();
    }

    std::vector<ConfirmItem> m_items;
    wxString m_warningText;
    TreeFn m_onTree;
    bool m_checkable = false;   // there are optional items: tick boxes shown
    bool m_filling = false;     // Fill() is ticking rows: not the user
    wxListCtrl* m_list = nullptr;
    wxStaticText* m_legend = nullptr;
    wxStaticText* m_skipped = nullptr;
    wxStaticText* m_warning = nullptr;
};

// One dependency in the tree dialog: which tool builds it, the node, and
// whether it is ticked (built). Missing dependencies are ticked unless the
// user chose to skip them.
struct TreeEntry {
    ToolId tool;
    silk::DepNode node;
    bool checked = false;
};

// The whole dependency tree of the SlackBuilds being installed, bottom-up
// (every package after its own dependencies, which is also the build order),
// indented by depth. Missing dependencies are ticked and can be unticked to
// skip them; installed ones can be ticked to rebuild them. Changes entries in
// place when the user presses OK. Right-clicking a package calls onInfo with
// its name (the package information).
class DepTreeDialog : public wxDialog {
public:
    DepTreeDialog(wxWindow* parent, std::vector<TreeEntry>& entries, const wxString& problems,
                  std::function<void(const std::string&)> onInfo = nullptr)
        : wxDialog(parent, wxID_ANY, "Dependency tree", wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_entries(entries), m_work(entries) {
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* intro = new wxStaticText(
            this, wxID_ANY,
            "All dependencies, bottom-up: each package comes after the ones it needs, and ticked packages "
            "are built in this order, before the packages you chose. Missing dependencies are ticked: untick "
            "one to skip it (the build may then fail without it). Tick installed ones to rebuild them too.");
        intro->Wrap(FromDIP(820));
        s->Add(intro, 0, wxALL, FromDIP(12));

        m_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(840, 380)),
                                wxLC_REPORT | wxLC_HRULES | wxLC_SINGLE_SEL);
        m_list->EnableCheckBoxes(true);
        m_list->AppendColumn("Package", wxLIST_FORMAT_LEFT, FromDIP(230));
        m_list->AppendColumn("Version", wxLIST_FORMAT_LEFT, FromDIP(100));
        m_list->AppendColumn("Status", wxLIST_FORMAT_LEFT, FromDIP(290));
        m_list->AppendColumn("Needed by", wxLIST_FORMAT_LEFT, FromDIP(140));
        m_list->AppendColumn("Tool", wxLIST_FORMAT_LEFT, FromDIP(70));
        for (size_t i = 0; i < m_work.size(); ++i) {
            const auto& e = m_work[i];
            long item = m_list->InsertItem(static_cast<long>(i),
                                           wxString(' ', 4 * static_cast<size_t>(e.node.depth - 1)) + U(e.node.name));
            m_list->SetItem(item, 1, U(e.node.version));
            m_list->SetItem(item, 2, StatusText(e));
            m_list->SetItem(item, 3, U(e.node.neededBy));
            m_list->SetItem(item, 4, silk::toolName(e.tool));
            if (e.node.installed.empty()) m_list->SetItemFont(item, m_list->GetFont().Italic());
            if (e.checked) m_list->CheckItem(item, true);
        }
        auto toggled = [this](wxListEvent& e, bool on) {
            size_t i = static_cast<size_t>(e.GetIndex());
            if (i >= m_work.size()) return;
            m_work[i].checked = on;
            m_list->SetItem(static_cast<long>(i), 2, StatusText(m_work[i]));
            Count();
        };
        m_list->Bind(wxEVT_LIST_ITEM_CHECKED, [toggled](wxListEvent& e) { toggled(e, true); });
        m_list->Bind(wxEVT_LIST_ITEM_UNCHECKED, [toggled](wxListEvent& e) { toggled(e, false); });
        if (onInfo)
            LinkRows(m_list, [this, onInfo](long item) {
                if (item >= 0 && static_cast<size_t>(item) < m_work.size()) onInfo(m_work[static_cast<size_t>(item)].node.name);
            });
        s->Add(m_list, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(12));

        m_count = new wxStaticText(this, wxID_ANY, "");
        s->Add(m_count, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));
        if (!problems.empty()) {
            auto* p = PlainText(this, problems);
            p->SetForegroundColour(HueColour(Hue::Warning));
            p->Wrap(FromDIP(700));
            s->Add(p, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));
        }

        auto* row = new wxBoxSizer(wxHORIZONTAL);
        auto* all = new wxButton(this, wxID_ANY, "Rebuild all installed");
        auto* none = new wxButton(this, wxID_ANY, "Rebuild none");
        all->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { SetInstalled(true); });
        none->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { SetInstalled(false); });
        row->Add(all, 0, wxRIGHT, FromDIP(6));
        row->Add(none, 0);
        row->AddStretchSpacer();
        row->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0);
        s->Add(row, 0, wxEXPAND | wxALL, FromDIP(12));
        Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            m_entries = m_work;
            EndModal(wxID_OK);
        }, wxID_OK);
        SetSizerAndFit(s);
        Count();
        CentreOnParent();
    }

private:
    static wxString StatusText(const TreeEntry& e) {
        if (!e.node.installed.empty()) return "installed " + U(e.node.installed);
        return e.checked ? "missing - will be built" : "missing - skipped (unticked)";
    }

    // Ticks or unticks every installed dependency (missing ones keep their tick).
    void SetInstalled(bool on) {
        for (size_t i = 0; i < m_work.size(); ++i) {
            if (m_work[i].node.installed.empty()) continue;
            m_work[i].checked = on;
            m_list->CheckItem(static_cast<long>(i), on);
        }
        Count();
    }
    // Updates the summary line: how many dependencies, missing, installed, and
    // ticked for rebuilding.
    void Count() {
        size_t missing = 0, skipped = 0, rebuild = 0;
        for (const auto& e : m_work) {
            if (e.node.installed.empty()) {
                ++missing;
                if (!e.checked) ++skipped;
            } else if (e.checked) {
                ++rebuild;
            }
        }
        wxString skip = skipped ? wxString::Format(" (%zu skipped)", skipped) : wxString();
        m_count->SetLabel(wxString::Format("%zu dependencies: %zu missing%s, %zu installed; %zu to rebuild.",
                                           m_work.size(), missing, skip, m_work.size() - missing, rebuild));
    }

    std::vector<TreeEntry>& m_entries;
    std::vector<TreeEntry> m_work;
    wxListCtrl* m_list = nullptr;
    wxStaticText* m_count = nullptr;
};

// ============================================================== settings

// A package manager's settings as edited in the Preferences dialog.
struct ToolCfg {
    ToolId id;
    bool enabled;
    wxColour colour;
};

// A tool's default colour (wxNullColour for Pkgtools, which has none), for
// a dark background or a light one.
wxColour DefaultColour(ToolId id, bool dark = g_dark) {
    std::string c = silk::defaultColour(id, dark);
    return c.empty() ? wxNullColour : wxColour(U(c));
}

// A tool colour still at the default for the other background becomes the
// default for this one (dark true: a dark background); chosen colours stay.
wxColour AdaptColour(ToolId id, const wxColour& c, bool dark) {
    return c == DefaultColour(id, !dark) ? DefaultColour(id, dark) : c;
}

// Edit > Preferences: which package managers are used and in what order,
// their colours, the font size of the log and dark mode. Result(),
// FontSize() and DarkMode() give the edited values after ShowModal()
// returned wxID_OK.
class PrefsDialog : public wxDialog {
public:
    // The tray settings: tray (show the icon), autoCheck and hours (automatic
    // checks), atLogin (start Silk at login).
    struct TraySettings {
        bool tray, autoCheck;
        int hours;
        bool atLogin;
    };

    PrefsDialog(wxWindow* parent, const std::vector<ToolCfg>& tools, int fontSize, bool darkMode,
                const TraySettings& tray, int makeJobs)
        : wxDialog(parent, wxID_ANY, "Preferences", wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_tools(tools) {
        auto* top = new wxBoxSizer(wxVERTICAL);

        top->Add(new wxStaticText(this, wxID_ANY,
                                  "Package managers, in order of execution (untick to disable):"),
                 0, wxALL, 10);
        wxArrayString items;
        wxArrayInt order;
        for (size_t i = 0; i < m_tools.size(); ++i) {
            wxString label = silk::toolName(m_tools[i].id);
            if (!silk::toolAvailable(m_tools[i].id)) label += "  (not installed)";
            items.Add(label);
            order.Add(m_tools[i].enabled ? static_cast<int>(i) : ~static_cast<int>(i));
        }
        m_rearrange = new wxRearrangeCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(380, 140)),
                                          order, items);
        top->Add(m_rearrange, 1, wxEXPAND | wxLEFT | wxRIGHT, 10);

        auto* colours = new wxStaticBoxSizer(wxVERTICAL, this, "Colours");
        auto* grid = new wxFlexGridSizer(2, FromDIP(8), FromDIP(12));
        for (auto& t : m_tools) {
            grid->Add(new wxStaticText(colours->GetStaticBox(), wxID_ANY, silk::toolName(t.id)), 0,
                      wxALIGN_CENTER_VERTICAL);
            auto* picker = new wxColourPickerCtrl(colours->GetStaticBox(), wxID_ANY, t.colour);
            m_pickers[t.id] = picker;
            grid->Add(picker);
        }
        colours->Add(grid, 0, wxALL, 8);
        auto* reset = new wxButton(colours->GetStaticBox(), wxID_ANY, "Default colours");
        reset->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            for (auto& p : m_pickers) p.second->SetColour(DefaultColour(p.first, WillBeDark()));
        });
        colours->Add(reset, 0, wxLEFT | wxBOTTOM, 8);
        top->Add(colours, 0, wxEXPAND | wxALL, 10);

        auto* log = new wxStaticBoxSizer(wxHORIZONTAL, this, "Log");
        log->Add(new wxStaticText(log->GetStaticBox(), wxID_ANY, "Font size (points):"), 0,
                 wxALIGN_CENTER_VERTICAL | wxALL, 8);
        m_fontSize = new wxSpinCtrl(log->GetStaticBox(), wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                                    wxSP_ARROW_KEYS, 6, 24, fontSize);
        log->Add(m_fontSize, 0, wxALIGN_CENTER_VERTICAL | wxTOP | wxBOTTOM, 8);
        log->Add(new wxStaticText(log->GetStaticBox(), wxID_ANY, "(also Ctrl + mouse wheel over the log)"), 0,
                 wxALIGN_CENTER_VERTICAL | wxALL, 8);
        top->Add(log, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

        auto* look = new wxStaticBoxSizer(wxVERTICAL, this, "Appearance");
        m_dark = new wxCheckBox(look->GetStaticBox(), wxID_ANY, "Dark mode");
        m_dark->SetValue(darkMode);
        // the default tool colours follow the background
        m_dark->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
            for (auto& p : m_pickers) p.second->SetColour(AdaptColour(p.first, p.second->GetColour(), WillBeDark()));
        });
        look->Add(m_dark, 0, wxALL, 8);
        if (g_themeDark)
            look->Add(new wxStaticText(look->GetStaticBox(), wxID_ANY, "(the desktop theme is already dark)"), 0,
                      wxLEFT | wxRIGHT | wxBOTTOM, 8);
        top->Add(look, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

        auto* traySizer = new wxStaticBoxSizer(wxVERTICAL, this, "System tray and login");
        wxWindow* tb = traySizer->GetStaticBox();
        const bool available = wxTaskBarIcon::IsAvailable();
        m_tray = new wxCheckBox(tb, wxID_ANY, "Show an icon in the system tray");
        m_tray->SetValue(tray.tray && available);
        traySizer->Add(m_tray, 0, wxLEFT | wxRIGHT | wxTOP, 8);
        if (!available) {
            m_tray->Disable();
            auto* note = new wxStaticText(tb, wxID_ANY, "No system tray is available on this desktop.");
            note->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
            traySizer->Add(note, 0, wxLEFT | wxRIGHT | wxTOP, 8);
        }
        auto* every = new wxBoxSizer(wxHORIZONTAL);
        m_autoCheck = new wxCheckBox(tb, wxID_ANY, "Check for updates automatically, every");
        m_autoCheck->SetValue(tray.autoCheck);
        m_hours = new wxSpinCtrl(tb, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS,
                                 silk::kMinAutoCheckHours, silk::kMaxAutoCheckHours, tray.hours);
        m_hoursLabel = new wxStaticText(tb, wxID_ANY, "hours");
        every->Add(m_autoCheck, 0, wxALIGN_CENTER_VERTICAL);
        every->Add(m_hours, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
        every->Add(m_hoursLabel, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
        auto* indent = new wxBoxSizer(wxHORIZONTAL);   // under the tray check box: part of it
        indent->AddSpacer(FromDIP(24));
        indent->Add(every);
        traySizer->Add(indent, 0, wxLEFT | wxRIGHT | wxTOP, 8);
        m_atLogin = new wxCheckBox(tb, wxID_ANY, "Start Silk at login (in the tray when the icon is shown)");
        m_atLogin->SetValue(tray.atLogin);
        traySizer->Add(m_atLogin, 0, wxALL, 8);
        auto follow = [this] {   // automatic checks need the tray icon
            bool on = m_tray->GetValue();
            m_autoCheck->Enable(on);
            m_hours->Enable(on && m_autoCheck->GetValue());
            m_hoursLabel->Enable(on && m_autoCheck->GetValue());
        };
        m_tray->Bind(wxEVT_CHECKBOX, [follow](wxCommandEvent&) { follow(); });
        m_autoCheck->Bind(wxEVT_CHECKBOX, [follow](wxCommandEvent&) { follow(); });
        follow();
        top->Add(traySizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

        // MAKEFLAGS for the SlackBuilds sbopkg and slapt-src build
        auto* build = new wxStaticBoxSizer(wxVERTICAL, this, "Building (sbopkg, slapt-src)");
        wxWindow* bb = build->GetStaticBox();
        auto* jobsRow = new wxBoxSizer(wxHORIZONTAL);
        m_makeOn = new wxCheckBox(bb, wxID_ANY, "Parallel build jobs (MAKEFLAGS=-jN):");
        m_makeOn->SetValue(makeJobs > 0);
        const int cpus = std::max(1, static_cast<int>(sysconf(_SC_NPROCESSORS_ONLN)));
        m_makeJobs = new wxSpinCtrl(bb, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 1,
                                    silk::kMaxMakeJobs, makeJobs > 0 ? makeJobs : cpus);
        jobsRow->Add(m_makeOn, 0, wxALIGN_CENTER_VERTICAL);
        jobsRow->Add(m_makeJobs, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
        jobsRow->Add(new wxStaticText(bb, wxID_ANY, wxString::Format("(this computer has %d processors)", cpus)), 0,
                     wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
        build->Add(jobsRow, 0, wxLEFT | wxRIGHT | wxTOP, 8);
        auto* noteText = new wxStaticText(bb, wxID_ANY, "Unticked, Silk leaves MAKEFLAGS alone.");
        noteText->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        build->Add(noteText, 0, wxALL, 8);
        m_makeOn->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { m_makeJobs->Enable(m_makeOn->GetValue()); });
        m_makeJobs->Enable(m_makeOn->GetValue());
        top->Add(build, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

        top->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 10);
        SetSizerAndFit(top);
    }

    // The tray settings as edited.
    TraySettings Tray() const {
        return {m_tray->GetValue(), m_autoCheck->GetValue(), m_hours->GetValue(), m_atLogin->GetValue()};
    }

    int FontSize() const { return m_fontSize->GetValue(); }
    bool DarkMode() const { return m_dark->GetValue(); }
    // Parallel build jobs: 0 when Silk is not to set MAKEFLAGS.
    int MakeJobs() const { return m_makeOn->GetValue() ? m_makeJobs->GetValue() : 0; }

    // The tools as edited: order, enabled state and colour.
    std::vector<ToolCfg> Result() const {
        std::vector<ToolCfg> out;
        for (int o : m_rearrange->GetList()->GetCurrentOrder()) {
            bool on = o >= 0;
            ToolCfg t = m_tools[on ? o : ~o];
            t.enabled = on;
            t.colour = m_pickers.at(t.id)->GetColour();
            out.push_back(t);
        }
        return out;
    }

private:
    std::vector<ToolCfg> m_tools;
    wxRearrangeCtrl* m_rearrange;
    std::map<ToolId, wxColourPickerCtrl*> m_pickers;
    wxSpinCtrl* m_fontSize = nullptr;
    wxCheckBox* m_dark = nullptr;
    wxCheckBox* m_tray = nullptr;
    wxCheckBox* m_autoCheck = nullptr;
    wxSpinCtrl* m_hours = nullptr;
    wxStaticText* m_hoursLabel = nullptr;
    wxCheckBox* m_atLogin = nullptr;
    wxCheckBox* m_makeOn = nullptr;
    wxSpinCtrl* m_makeJobs = nullptr;
    // The background will be dark with the dialog's settings.
    bool WillBeDark() const { return m_dark->GetValue() || g_themeDark; }
};

// ============================================================== main frame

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

// What package information windows show besides the package itself: the
// installed packages, the dependencies and the shared libraries, as they
// were when the window was opened. Shared by a window and the ones opened
// from it, and kept while any of them is open.
struct PkgInfoSource {
    silk::InstalledMap installed;
    silk::ReverseIndex index;
    LibIndexPtr libs;
};
using PkgInfoSourcePtr = std::shared_ptr<const PkgInfoSource>;
class PkgInfoDialog;
void BuildLibIndexInBackground(std::shared_ptr<AsyncTarget> target, std::function<void(LibIndexPtr)> done) {
    std::thread([target, done] {
        LibIndexPtr index = std::make_shared<silk::LibIndex>(silk::buildLibIndex());
        std::lock_guard<std::mutex> lock(target->mtx);
        if (target->handler) target->handler->CallAfter([done, index] { done(index); });
    }).detach();
}


// One request for the helper: a tool's action with its arguments, plus
// what to do with the result. Jobs are queued in SilkFrame::m_queue and run
// one at a time (RunNext); onDone is called with the finished job, its
// output and exit code.
struct Job {
    Job(ToolId t, std::string a = {}, std::vector<std::string> v = {})
        : tool(t), action(std::move(a)), args(std::move(v)) {}
    ToolId tool;
    std::string action;
    std::vector<std::string> args;
    bool keepOutput = false;
    bool modifiesSystem = false;
    // Output too long to show (a whole repository listing): kept for the
    // parser, summarized in the log; only lines about installed packages go
    // to the activity log.
    bool quiet = false;
    std::function<void(Job&)> onDone;
    std::vector<std::string> output;
    std::vector<PkgRow> rows;             // rows this job acts on
    int code = 0;
    time_t started = 0;
};

// The main window: the tabs (Slackware, Updates, Search, Installed), the
// log below them, the menus and the status bar. It owns the helper
// connection and the job queue, and checks after every batch that what the
// tools said they did really happened.
class SilkTray;

class SilkFrame : public wxFrame {
public:
    SilkFrame();

    // ---- the tray icon (SilkTray) calls these
    // Shows the main window (from the tray) and brings it to the front.
    void ShowFromTray();
    // Tray menu "Check for updates": a background check now.
    void TrayCheck();
    // Tray menu "Quit": ends Silk (asks first if a package manager is running).
    void QuitFromTray();
    // True while the tray icon is shown.
    bool TrayActive() const { return m_tray != nullptr; }
    // True while jobs are running.
    bool Busy() const { return m_busy; }

    // Ctrl + mouse wheel over the log: one point larger (step > 0) or smaller.
    void ZoomLog(int step) {
        SetLogFontSize(g_monoSize + step);
        SetStatusText(wxString::Format("Log font size: %d points", g_monoSize));
    }
#ifdef __WXGTK__
    // True when a GTK widget is the log or inside it.
    bool IsLogWidget(GtkWidget* w) const {
        return m_logGtk && (w == m_logGtk || gtk_widget_is_ancestor(w, m_logGtk));
    }
    GtkWidget* m_logGtk = nullptr;

    // The log's vertical scroll position changed. It moved up while the text
    // and the visible height stayed the same: the user scrolled up, so new
    // output no longer pulls the view to the end. Back at the end, it does
    // again. Text growing, the oldest text being cut, Clear and a taller
    // window move it too, but never that way.
    void OnLogMoved(GtkAdjustment* a) {
        if (m_logUpdating) return;   // Freeze shows an empty view for a moment
        const double value = gtk_adjustment_get_value(a), upper = gtk_adjustment_get_upper(a),
                     page = gtk_adjustment_get_page_size(a);
        if (value < m_logValue && upper >= m_logUpper && page == m_logPage) m_logFollow = false;
        else if (value + page >= upper - 1) m_logFollow = true;
        m_logValue = value;
        m_logUpper = upper;
        m_logPage = page;
    }
    double m_logValue = 0, m_logUpper = 0, m_logPage = 0;
#endif
    // New log output scrolls to the end (false while the user reads further up).
    bool m_logFollow = true;
    bool m_logUpdating = false;   // Silk itself is changing the log text or styles

    // ---- used by the dialogs

    // True while a batch of jobs is running (the dialogs then wait).
    bool IsBusyNow() const { return m_busy; }
    // Called when a configuration-file job ends: its exit code and output.
    using ConfigDone = std::function<void(int code, const std::vector<std::string>& output)>;
    // Queues a pkgtools job (config-diff, config-merge, write-config, ...) on
    // the given paths; done is called with its result.
    void RunConfigJob(const std::string& action, const std::vector<std::string>& paths, ConfigDone done);
    // File > Review .new files: opens the dialog listing them.
    void ReviewNewConfigs();
    // File > Clean caches: opens the dialog.
    void CleanCaches();
    // File > Tool configuration: opens the editor of the tools' config files.
    void EditToolConfig();
    // File > Install package managers: slackpkg (Slackware's package), sbopkg
    // (its release package), and slapt-get and slapt-src (built from
    // SlackBuilds.org with sbopkg).
    void ChooseToolsToInstall();
    void InstallTools(bool slackpkg, bool sbopkg, bool slaptGet, bool slaptSrc);
    // First run (no silk.conf yet): offers to install slackpkg and sbopkg when
    // they are missing.
    void OfferMissingTools();
    // Help > Using Silk (F1): shows the help window, created on first use.
    void ShowHelp();
    // True when the tool is enabled in the Preferences (installed or not).
    bool ToolEnabled(ToolId id) const;
    // The tool's place in the order of Preferences (0 = first; after all
    // others when it is not listed).
    size_t ToolRank(ToolId id) const;
    // The colour of a tool in the lists and the log (wxNullColour if none).
    wxColour ColourFor(ToolId id) const;
    // Opens the package information window for an installed package (or
    // raises the one already open). Several can be open at once, and they do
    // not block the main window. owner: a modal dialog it is opened from (the
    // dependency tree); above it only a modal window takes input, so the
    // window is then shown modal, on top of owner. Without owner it belongs to
    // the main window and is not modal.
    void ShowPackageInfo(const PkgRow& row, wxWindow* owner = nullptr);
    // Opens the window for the package name, with the data in source. With
    // from (the window where the package was clicked), the new one is placed
    // a little below and right of it, the same size and on the same tab (and
    // modal on top of it when it is modal); without it, centred on the main
    // window, on tab (if given), modal on top of owner when given.
    void OpenPackageInfo(const std::string& name, const PkgRow* row, PkgInfoSourcePtr source,
                         PkgInfoDialog* from, const wxString& tab = wxString(), const wxRect& where = wxRect(),
                         wxWindow* owner = nullptr);
    std::vector<wxWeakRef<PkgInfoDialog>> m_infoWindows;   // the ones open (null once closed)
    // File > Missing libraries: opens the window (not modal), or raises it.
    void ShowMissingLibs();
    wxWeakRef<wxDialog> m_libsWindow;   // null when not open

private:
    // ---- configuration
    // Reads silk.conf into m_tools, m_refreshDefault and the log font size.
    void LoadConfig();
    // Writes the current settings back to silk.conf.
    void SaveConfig();
    // The enabled tools that are installed, in order. An enabled tool that
    // is missing is mentioned in the log once per session.
    std::vector<ToolId> ActiveTools();
    std::set<ToolId> m_missingNoted;   // enabled tools found missing, already mentioned
    bool m_firstRun = false;           // silk.conf did not exist when Silk started

    // ---- tray icon and automatic update checks (Preferences)
    SilkTray* m_tray = nullptr;        // the tray icon, while it is shown
    bool m_trayOn = false;             // Preferences: show the tray icon
    bool m_autoCheck = false;          // Preferences: check for updates automatically
    int m_autoHours = 24;              // ... every so many hours
    int m_makeJobs = 0;                // MAKEFLAGS=-jN for builds; 0 = not set by Silk
    long long m_lastAutoCheck = 0;     // when updates were last checked (seconds since 1970)
    time_t m_startTime = 0;            // when Silk started
    time_t m_lastAutoAttempt = 0;      // when an automatic check last could not start
    int m_autoTicks = 0;               // timer ticks since the last look at the interval
    bool m_quitting = false;           // File > Quit or tray Quit: closing ends Silk
    bool m_checkRunning = false;       // the running batch checks for updates
    bool m_checkBackground = false;    // ... in the background (tray or automatic)
    bool m_checkError = false;         // ... and something in it failed
    bool m_checked = false;            // updates were checked in this session
    bool m_checkFailed = false;        // the last check failed
    bool m_helperCheckOnly = false;    // the running helper is the check-only one
    bool m_checkerNoted = false;       // "the checker cannot run" was logged
    bool m_otherToolsNoted = false;    // "another package tool is at work" was logged (background checks)
    // Shows, updates or removes the tray icon: red when the Updates list has
    // rows, with a tooltip saying how many or what is going on.
    void UpdateTray();
    // The tray library falls back to an old-style (XEmbed) icon when Silk
    // starts before the desktop's tray (at login) and does not notice the
    // tray appearing later; it shows both icons once Silk changes the icon.
    // So Silk watches for the tray ("StatusNotifierHostRegistered") and then
    // makes its icon again, which removes the fallback icon.
    unsigned m_trayHostWatch = 0;      // the D-Bus signal subscription, 0 when none
    GDBusConnection* m_sessionBus = nullptr;
    void WatchTrayHost();
    void RecreateTray();
    // Removes the tray icon now (see the definition for why not later).
    void DropTray();
    // Checks for updates: refreshes (always in the background, else as the
    // Updates tab says) and lists upgrades and new packages of every active
    // tool into the Updates list. In the background it does not switch tabs,
    // shows no message boxes, and uses the check-only helper (no password)
    // unless the full helper already runs. Returns false when it did not start.
    bool StartUpdateCheck(bool background);
    // Before a batch: whether another package tool is at work outside Silk
    // (or slackpkg left a lock). Asks Cancel / Run anyway; a background
    // check is skipped with a log line instead. Returns whether to go on.
    bool OtherToolsAllowed(bool background);
    // Called every minute: starts an automatic check when it is due.
    void AutoCheckTick();
    // True when a background check can get root without a password: the
    // full helper already runs, Silk runs as root, or polkit has Silk's
    // check action for this program. Otherwise why says what is missing.
    bool CanCheckInBackground(wxString& why);
    wxDialog* m_help = nullptr;        // Help > Using Silk, created on first use
    // Status bar: the enabled tools with their numbers, "(not installed)"
    // for missing ones.
    void UpdateStatusBar();

    // ---- UI: each Make...Page builds one tab and returns it
    wxPanel* MakeUpdatesPage(wxWindow* parent);
    wxPanel* MakeSearchPage(wxWindow* parent);
    wxPanel* MakeInstalledPage(wxWindow* parent);
    wxPanel* MakeDistroPage(wxWindow* parent);
    // Fills the Slackware tab from the release data and the installed packages.
    void BuildDistroRows();
    // The tool that installs Slackware's own packages: slackpkg or
    // slapt-get, whichever comes first among the enabled and installed
    // tools; Pkgtools when neither.
    ToolId DistroInstaller() const;
    // A row of "Select all" / "Select none" buttons for list, with the tab's
    // action button on the right (disabled while busy).
    wxSizer* MakeSelectButtons(wxWindow* parent, PkgList* list, wxButton* action);
    // Enables or disables the actions and the Cancel button while jobs run.
    void SetBusy(bool busy);
    // Refreshes the "N packages, M selected" labels of every tab.
    void UpdateCounts();

    // ---- actions
    // Updates tab: (optionally refreshes and) asks every active tool for
    // upgrades and new packages, filling the list.
    void OnCheckUpdates();
    // Search tab: searches the term with every active tool.
    void OnSearch();
    // The action button of a tab (Install/Upgrade/Remove): collects the
    // ticked rows, works out the dependencies, asks for confirmation and
    // queues the jobs. verb names the action in the dialogs.
    void OnApply(PkgList* list, const wxString& verb);
    // Simulations run as the user (no root needed) before the confirmation:
    // what slapt-src would also build, and what slapt-get would also
    // install, upgrade or remove. problem receives the tool's message when
    // it cannot resolve the request.
    std::vector<std::string> SlaptSrcDependencies(const std::vector<std::string>& names, std::string& problem);
    silk::SlaptGetSimulation SlaptGetSimulate(const std::vector<std::string>& names, std::string& problem);
    // Rereads the installed packages and the series; refills the Installed
    // and Slackware tabs.
    void ReloadInstalled();
    // The Cancel button: clears the queue and interrupts the running job
    // (asking first when it is changing the system).
    void OnCancel();
    // Edit > Preferences: shows the dialog and applies and saves the result.
    void OnPreferences();
    // Sets the font size (6-24 points) of the log and the other monospace
    // text, restyling what is already shown.
    void SetLogFontSize(int points);
    // Warns in the log about enabled tools whose installed version is not
    // one Silk was tested with.
    void WarnToolVersions();
    // Writes the system, the enabled tools and their versions to the
    // activity log at the start of the session.
    void LogSession();
    // Closing the window: asks first if a job runs, saves the settings and
    // stops the helper.
    void OnClose(wxCloseEvent& e);

    // ---- jobs / helper
    // Adds a job to the queue and starts it if nothing runs.
    void Enqueue(Job job);
    // Starts the next queued job, starting the helper first when needed;
    // ends the batch when the queue is empty.
    void RunNext();
    // One line from the helper (see helper.h): ready, command, output,
    // progress, data or exit code.
    void OnHelperLine(const std::string& line);
    // The helper has ended: before "ready" means authentication failed;
    // otherwise the running job is finished as failed.
    void OnHelperExit();
    // The running job has ended with the exit code: calls its onDone and
    // runs the next one.
    void FinishJob(int code);
    // The queue is empty: rereads what is installed, verifies the batch
    // (VerifyApplied), updates the lists and shows the notes.
    void BatchFinished();
    // After an install or upgrade: notes about a kernel update (initrd,
    // boot loader) and new .new configuration files.
    void PostInstallChecks(const Job& job);

    // ---- log
    // Adds text to the log panel in the style of its kind (and the tool's
    // colour for commands), and writes it to the activity log. The text is
    // shown at the next timer tick (FlushLog).
    void Log(const wxString& text, int kind, ToolId tool = ToolId::Pkgtools);
    // Appends the pending log text to the panel and scrolls to the end;
    // keeps the panel below about 2 million characters.
    void FlushLog();
    void AppendLogInPlace(const wxString& text);
    // Every 100 milliseconds: moves the progress bar while busy and
    // flushes the log.
    void OnTimer(wxTimerEvent&);

    enum LogKind { LogOutput, LogCommand, LogInfo, LogError, LogWarning };

    bool m_refreshDefault = true;   // "refresh first" from the settings
    bool m_darkMode = false;        // Preferences > Dark mode
    std::vector<ToolCfg> m_tools;   // the four managers, in execution order

    // the tabs and their controls
    wxNotebook* m_book = nullptr;
    wxWindow* m_updatesPage = nullptr;
    PkgList* m_updates = nullptr;
    PkgList* m_search = nullptr;
    PkgList* m_installed = nullptr;
    PkgList* m_distro = nullptr;
    wxChoice* m_seriesChoice = nullptr;
    // The Installed tab's filters: a Slackware series, or a SlackBuilds.org
    // category (choosing one sets the other back to All).
    wxChoice* m_installedSeries = nullptr;
    wxChoice* m_installedCategory = nullptr;
    wxCheckBox* m_onlyMissing = nullptr;
    wxSearchCtrl* m_distroFilter = nullptr;
    wxStaticText* m_distroInfo = nullptr;
    wxStaticText* m_distroNote = nullptr;
    wxCheckBox* m_refreshFirst = nullptr;
    wxSearchCtrl* m_searchBox = nullptr;
    wxSearchCtrl* m_filterBox = nullptr;
    wxStaticText* m_updatesInfo = nullptr;
    wxStaticText* m_searchInfo = nullptr;
    wxStaticText* m_installedInfo = nullptr;
    std::vector<wxWindow*> m_actionWidgets;   // disabled while busy
    // the log and the progress line below it
    wxTextCtrl* m_log = nullptr;
    wxGauge* m_gauge = nullptr;
    wxStaticText* m_jobText = nullptr;
    wxButton* m_cancel = nullptr;
    wxTimer m_timer;

    // Log text waiting for FlushLog. Consecutive pieces with the same kind
    // and tool (the same style) are joined into one segment.
    struct LogSeg {
        int kind;
        ToolId tool;
        wxString text;
    };
    std::vector<LogSeg> m_pendingLog;
    // The text in the log panel, by style: where each run starts and ends.
    // Kept to restyle it when the colours change (RestyleLog).
    struct LogSpan {
        long start, end;
        int kind;
        ToolId tool;
    };
    std::vector<LogSpan> m_logSpans;
    // The style of log text of a kind (and tool, for commands).
    wxTextAttr LogAttr(int kind, ToolId tool) const;
    // Gives the text already in the log the current colours (after dark
    // mode or a tool colour changed).
    void RestyleLog();

    silk::InstalledMap m_installedMap;   // what is installed now
    silk::ChangeLogCache m_changeLogs;   // read again at each update check (the refresh downloads them)
    silk::SeriesMap m_series;   // Slackware series of the official packages
    // Short descriptions of the Slackware packages (from the package list of
    // the Slackware tab), for slackpkg's search, which gives none.
    std::map<std::string, std::string> m_slackDescriptions;
    // The series of a row, only for Slackware's own packages.
    std::string SeriesOf(const PkgRow& r) const;
    // The SlackBuilds.org category of a row ("games", "system"), only for
    // SlackBuilds: rows of sbopkg and slapt-src, and packages built by an
    // SBo script (build tag _SBo).
    std::string CategoryOf(const PkgRow& r) const;
    // What the "Series / Category" column shows: the series, or else the
    // category.
    std::string GroupOf(const PkgRow& r) const;
    // Fill r.description as the Slackware tab shows it, from the package
    // lists when the tool gave none (sbopkg, slackpkg, upgrade lists).
    void FillDescription(PkgRow& r) const;
    // The origin shown in the Installed tab: originOf(build), except that a
    // plain numeric build of a package Slackware does not ship is unknown
    // (empty), as is a build without a number.
    std::string OriginOf(const std::string& name, const std::string& build) const;
    std::deque<Job> m_queue;               // jobs waiting to run
    std::unique_ptr<Job> m_current;        // the running job
    std::unique_ptr<HelperClient> m_helper;
    bool m_helperReady = false;            // the helper said "R ready"
    bool m_busy = false;                   // a batch is running
    bool m_newConfigsPending = false;   // an install left new .new files
    bool m_installedDirty = false;      // a job changed the installed packages
    bool m_cancelRequested = false;
    std::vector<wxString> m_batchNotes;   // shown when the batch ends
    std::vector<PkgRow> m_applied;   // rows acted on in this batch, verified at the end
    time_t m_batchStart = 0;          // when the current batch was confirmed
    // Checks against the package database that every operation of the batch
    // really happened, and reports the ones that did not.
    void VerifyApplied();
    // Rescans the installed programs and libraries in the background (at
    // startup and after every batch that changed packages) and keeps the
    // result for the "Needed by" tab and the removal warning. With warn,
    // programs and libraries (not plugins) that need a missing library are
    // reported in the log.
    void RefreshLibIndex(bool warn);
    // The library index, up to date: the kept one, or (while a rescan is
    // still running) a new scan done now, with a busy cursor.
    LibIndexPtr LibIndexNow();
    LibIndexPtr m_libIndex;
    bool m_libIndexFresh = false;   // m_libIndex matches the installed packages
    int m_libIndexGen = 0;          // counts rescans; only the latest one counts
    std::shared_ptr<AsyncTarget> m_async;   // background results for this window
};

// ============================================================== .new files

enum { ID_NEWCONFIGS = wxID_HIGHEST + 1, ID_CLEANCACHES, ID_TOOLCONFIG, ID_LIBCHECK, ID_INSTALLTOOLS, ID_TAB1 };   // ID_TAB1..+3: Alt+1..4

// Unified diff in a window, with added/removed lines coloured.
// A read-only text control showing a unified diff, added lines green,
// removed lines red.
wxTextCtrl* DiffText(wxWindow* parent, const std::vector<std::string>& lines) {
    auto* text = new wxTextCtrl(parent, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                                wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxTE_DONTWRAP);
    text->SetFont(MonoFont());
    const wxColour normal = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
    text->Freeze();
    if (lines.empty()) text->AppendText("The files are identical.\n");
    for (const auto& l : lines) {
        wxColour c = normal;
        if (l.rfind("+++", 0) == 0 || l.rfind("---", 0) == 0) c = GreyText(text->GetBackgroundColour());
        else if (!l.empty() && l[0] == '+') c = HueColour(Hue::Added);
        else if (!l.empty() && l[0] == '-') c = HueColour(Hue::Removed);
        else if (l.rfind("@@", 0) == 0) c = HueColour(Hue::Hunk);
        text->SetDefaultStyle(wxTextAttr(c, wxNullColour, MonoFont()));
        text->AppendText(U(l) + "\n");
    }
    text->Thaw();
    text->ShowPosition(0);
    return text;
}

// Shows a diff. With ask, the dialog asks a question (problems shown in
// orange above the buttons) and returns true for Yes; otherwise it only
// shows the diff and returns false.
bool ShowDiff(wxWindow* parent, const wxString& title, const std::vector<std::string>& lines,
              const wxString& ask = "", const wxString& problems = "") {
    wxDialog dlg(parent, wxID_ANY, title, wxDefaultPosition, parent->FromDIP(wxSize(860, 600)),
                 wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    auto* s = new wxBoxSizer(wxVERTICAL);
    s->Add(new wxStaticText(&dlg, wxID_ANY, "Lines starting with - are only in your current file, "
                                            "lines starting with + only in the new one."),
           0, wxALL, dlg.FromDIP(8));
    s->Add(DiffText(&dlg, lines), 1, wxEXPAND | wxLEFT | wxRIGHT, dlg.FromDIP(8));
    if (!problems.empty()) {
        auto* p = PlainText(&dlg, problems);
        p->SetForegroundColour(HueColour(Hue::Warning));
        p->SetFont(p->GetFont().Bold());
        s->Add(p, 0, wxLEFT | wxRIGHT | wxTOP, dlg.FromDIP(8));
    }
    if (!ask.empty()) {
        s->Add(PlainText(&dlg, ask), 0, wxLEFT | wxRIGHT | wxTOP, dlg.FromDIP(8));
        s->Add(dlg.CreateStdDialogButtonSizer(wxYES | wxNO | wxNO_DEFAULT), 0, wxEXPAND | wxALL, dlg.FromDIP(8));
        dlg.Bind(wxEVT_BUTTON, [&dlg](wxCommandEvent&) { dlg.EndModal(wxID_YES); }, wxID_YES);
        dlg.Bind(wxEVT_BUTTON, [&dlg](wxCommandEvent&) { dlg.EndModal(wxID_NO); }, wxID_NO);
        dlg.SetEscapeId(wxID_NO);
    } else {
        s->Add(dlg.CreateStdDialogButtonSizer(wxOK), 0, wxEXPAND | wxALL, dlg.FromDIP(8));
    }
    dlg.SetSizer(s);
    return dlg.ShowModal() == wxID_YES;
}

// Merges a configuration file with its .new version change by change: for
// each change, keep my lines, take the new ones, or keep both. The Result tab
// shows the merged file and can still be edited. Saving (through the root
// helper) keeps the current file as <file>.orig, writes the result with the
// file's owner and mode, and removes the .new file. ShowModal() returns
// wxID_OK when the merged file was saved.
class MergeDialog : public wxDialog {
public:
    MergeDialog(SilkFrame* frame, const silk::NewConfig& file, std::vector<silk::MergeBlock> blocks,
                std::string mineText)
        : wxDialog(frame, wxID_ANY, "Merge " + U(file.current), wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_frame(frame), m_file(file), m_blocks(std::move(blocks)), m_mine(std::move(mineText)) {
        for (const auto& b : m_blocks)
            if (b.change) m_picks.push_back(silk::defaultPick(b));
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* intro = new wxStaticText(
            this, wxID_ANY,
            "For each change choose what goes into " + U(file.current) + ": your lines (red), the new "
            "ones from the package (green), or both. Lines that only the new file has are usually new "
            "options, so they are taken by default; changes to your own lines keep yours.");
        intro->Wrap(FromDIP(760));
        s->Add(intro, 0, wxALL, FromDIP(12));

        m_book = new wxNotebook(this, wxID_ANY);
        // Changes
        auto* scroll = new wxScrolledWindow(m_book, wxID_ANY);
        scroll->SetScrollRate(FromDIP(12), FromDIP(12));   // long lines scroll sideways
        auto* cs = new wxBoxSizer(wxVERTICAL);
        const wxColour grey = wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT);
        auto lines = [&](wxWindow* parent, const std::vector<std::string>& v, const wxColour& c,
                         const wxString& prefix) {
            wxString t;
            for (const auto& l : v) t += prefix + U(l) + "\n";
            t.RemoveLast();
            auto* st = PlainText(parent, t);
            st->SetFont(MonoFont());
            st->SetForegroundColour(c);
            return st;
        };
        size_t change = 0, total = m_picks.size();
        const silk::MergeBlock* prev = nullptr;
        for (const auto& b : m_blocks) {
            if (!b.change) {
                prev = &b;
                continue;
            }
            auto* box = new wxStaticBoxSizer(wxVERTICAL, scroll,
                                             wxString::Format("Change %zu of %zu", change + 1, total));
            wxWindow* bp = box->GetStaticBox();
            if (prev && !prev->same.empty()) {   // two lines of context before the change
                std::vector<std::string> ctx(prev->same.end() - std::min<size_t>(2, prev->same.size()),
                                             prev->same.end());
                box->Add(lines(bp, ctx, grey, "  "), 0, wxLEFT | wxTOP, FromDIP(6));
            }
            // a change can be only in one file: show just the lines that are there
            if (!b.mine.empty())
                box->Add(lines(bp, b.mine, HueColour(Hue::Removed), "- "), 0, wxLEFT | wxTOP, FromDIP(6));
            if (!b.theirs.empty())
                box->Add(lines(bp, b.theirs, HueColour(Hue::Added), "+ "), 0, wxLEFT | wxTOP, FromDIP(6));
            wxString choices[] = {"Keep mine", "Take new", "Keep both"};
            auto* radio = new wxRadioBox(bp, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, 3, choices, 3,
                                         wxRA_SPECIFY_COLS);
            radio->SetSelection(static_cast<int>(m_picks[change]));
            size_t index = change;
            radio->Bind(wxEVT_RADIOBOX, [this, index](wxCommandEvent& e) {
                m_picks[index] = static_cast<silk::Pick>(e.GetSelection());
                m_choicesChanged = true;
            });
            box->Add(radio, 0, wxALL, FromDIP(6));
            cs->Add(box, 0, wxEXPAND | wxALL, FromDIP(6));
            ++change;
            prev = nullptr;
        }
        scroll->SetSizer(cs);
        m_book->AddPage(scroll, wxString::Format("Changes (%zu)", total));

        // Result
        auto* rp = new wxPanel(m_book);
        auto* rs = new wxBoxSizer(wxVERTICAL);
        m_result = new wxTextCtrl(rp, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_DONTWRAP);
        m_result->SetFont(MonoFont());
        m_result->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { m_resultEdited = true; });
        auto* rebuild = new wxButton(rp, wxID_ANY, "Rebuild from the choices");
        rebuild->SetToolTip("Replace the text below by the merge of the choices (your manual edits are lost)");
        rebuild->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Rebuild(); });
        rs->Add(new wxStaticText(rp, wxID_ANY, "The merged file; you can still edit it."), 0, wxALL, FromDIP(6));
        rs->Add(m_result, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));
        rs->Add(rebuild, 0, wxALL, FromDIP(6));
        rp->SetSizer(rs);
        m_book->AddPage(rp, "Result");
        m_book->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED, [this](wxBookCtrlEvent& e) {
            if (e.GetSelection() == 1 && m_choicesChanged && !m_resultEdited) Rebuild();
            else if (e.GetSelection() == 1 && m_choicesChanged)
                wxMessageBox("You edited the result by hand, so it was not rebuilt from your new choices. "
                             "Press \"Rebuild from the choices\" to start again from them.",
                             "Merge", wxOK | wxICON_INFORMATION, this);
            e.Skip();
        });
        s->Add(m_book, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(12));

        auto* row = new wxBoxSizer(wxHORIZONTAL);
        row->AddStretchSpacer();
        m_save = new wxButton(this, wxID_ANY, "Save merged file...");
        m_cancel = new wxButton(this, wxID_CANCEL, "Cancel");
        row->Add(m_save, 0, wxRIGHT, FromDIP(6));
        row->Add(m_cancel, 0);
        s->Add(row, 0, wxEXPAND | wxALL, FromDIP(12));
        m_save->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Save(); });
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& e) {
            if (m_pending && e.CanVeto()) {
                wxMessageBox("Please wait until the merged file is saved.", "Silk", wxOK, this);
                e.Veto();
                return;
            }
            EndModal(wxID_CANCEL);
        });
        Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); }, wxID_CANCEL);
        SetSizer(s);
        SetSize(FromDIP(wxSize(820, 680)));
        CentreOnParent();
        Rebuild();
    }

private:
    // Recomputes the merged text from the blocks and the current picks,
    // replacing whatever is in the result editor.
    void Rebuild() {
        m_result->ChangeValue(U(silk::mergeText(m_blocks, m_picks)));
        m_resultEdited = false;
        m_choicesChanged = false;
    }

    // Shows what the merged text changes in the current file and, when the
    // user agrees, saves it through the helper (config-merge: current file
    // kept as .orig, owner and mode kept, .new removed); closes the dialog
    // when it worked.
    void Save() {
        if (m_frame->IsBusyNow()) {
            wxMessageBox("A package manager is still running; try again when it has finished.", "Silk", wxOK, this);
            return;
        }
        if (m_choicesChanged && !m_resultEdited) Rebuild();
        std::string content = S(m_result->GetValue());
        if (!content.empty() && content.back() != '\n') content += '\n';
        if (content.size() > silk::kMaxConfigSize) {
            wxMessageBox("The merged file is too large.", "Merge", wxOK | wxICON_ERROR, this);
            return;
        }
        // what changes in the current file (from its contents: it may be
        // readable only by root); private temporary files, removed at once
        std::string files[2];
        const std::string* texts[2] = {&m_mine, &content};
        for (int i = 0; i < 2; ++i) {
            char tmpl[] = "/tmp/silk-merged-XXXXXX";
            int fd = mkstemp(tmpl);
            if (fd < 0) {
                if (i) unlink(files[0].c_str());
                return;
            }
            ssize_t ignored = write(fd, texts[i]->data(), texts[i]->size());
            (void)ignored;
            close(fd);
            files[i] = tmpl;
        }
        std::vector<std::string> diff;
        silk::runAndCapture({"/usr/bin/diff", "-u", files[0], files[1]}, diff);
        unlink(files[0].c_str());
        unlink(files[1].c_str());
        for (auto& l : diff)
            if (l.rfind("--- ", 0) == 0) l = "--- " + m_file.current;
        for (auto& l : diff)
            if (l.rfind("+++ ", 0) == 0) l = "+++ " + m_file.current + " (merged)";
        if (!ShowDiff(this, "Save " + U(m_file.current), diff,
                      "Save the merged file? Your current file is kept as " + U(m_file.current) +
                          ".orig and " + U(m_file.path) + " is removed."))
            return;
        silk::activity::write("ACTION", "Merge " + m_file.path + " into " + m_file.current);
        m_pending = true;
        m_save->Disable();
        m_cancel->Disable();
        m_frame->RunConfigJob("config-merge", {m_file.path, silk::toHex(content)},
                              [this](int code, const std::vector<std::string>& out) {
                                  m_pending = false;
                                  if (code != 0) {
                                      wxString msg = "The merged file was not saved.";
                                      for (const auto& l : out) msg += "\n" + U(l);
                                      wxMessageBox(msg, "Merge", wxOK | wxICON_ERROR, this);
                                      m_save->Enable();
                                      m_cancel->Enable();
                                      return;
                                  }
                                  EndModal(wxID_OK);
                              });
    }

    SilkFrame* m_frame;
    silk::NewConfig m_file;
    std::vector<silk::MergeBlock> m_blocks;
    std::string m_mine;   // the current file's contents
    std::vector<silk::Pick> m_picks;
    bool m_choicesChanged = false;
    bool m_resultEdited = false;
    bool m_pending = false;
    wxNotebook* m_book = nullptr;
    wxTextCtrl* m_result = nullptr;
    wxButton* m_save = nullptr;
    wxButton* m_cancel = nullptr;
};

// Lists pending .new configuration files and lets the user compare them,
// use the new version (current one kept as .orig) or delete the .new file.
// Files left alone stay pending, like slackpkg's "Keep".
class NewConfigDialog : public wxDialog {
public:
    explicit NewConfigDialog(SilkFrame* frame)
        : wxDialog(frame, wxID_ANY, "Configuration files", wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_frame(frame) {
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* intro = new wxStaticText(
            this, wxID_ANY,
            "When a package brings a new version of a configuration file that you have changed, "
            "your file is kept and the new one is installed next to it with the extension .new.\n"
            "Compare them and choose what to do: merge them change by change, use the new file, or delete it. "
            "Files you leave here stay pending.");
        intro->Wrap(FromDIP(640));
        s->Add(intro, 0, wxALL, FromDIP(10));

        m_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(680, 240)),
                                wxLC_REPORT | wxLC_HRULES);
        m_list->AppendColumn("New file", wxLIST_FORMAT_LEFT, FromDIP(330));
        m_list->AppendColumn("Current file", wxLIST_FORMAT_LEFT, FromDIP(160));
        m_list->AppendColumn("Installed", wxLIST_FORMAT_LEFT, FromDIP(160));
        s->Add(m_list, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(10));
        m_info = new wxStaticText(this, wxID_ANY, "");
        s->Add(m_info, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(10));

        auto* row = new wxBoxSizer(wxHORIZONTAL);
        auto* diff = new wxButton(this, wxID_ANY, "Show differences");
        auto* merge = new wxButton(this, wxID_ANY, "Merge...");
        auto* use = new wxButton(this, wxID_ANY, "Use new file");
        auto* del = new wxButton(this, wxID_ANY, "Delete new file");
        merge->SetToolTip("Combine both, change by change; the current file is kept as .orig");
        use->SetToolTip("Replace the current file with the new one; the current file is kept as .orig");
        del->SetToolTip("Delete the .new file and keep the current file unchanged");
        m_buttons = {diff, merge, use, del};
        row->Add(diff, 0, wxRIGHT, FromDIP(6));
        row->Add(merge, 0, wxRIGHT, FromDIP(6));
        row->Add(use, 0, wxRIGHT, FromDIP(6));
        row->Add(del, 0);
        row->AddStretchSpacer();
        m_close = new wxButton(this, wxID_CLOSE, "Close");
        row->Add(m_close, 0);
        s->Add(row, 0, wxEXPAND | wxALL, FromDIP(10));
        SetSizerAndFit(s);

        diff->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnDiff(); });
        merge->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnMerge(); });
        use->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnApply("config-overwrite"); });
        del->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnApply("config-remove"); });
        m_close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
        SetEscapeId(wxID_CLOSE);   // Escape presses Close
        m_list->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent&) { OnDiff(); });
        m_list->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent&) { UpdateButtons(); });
        m_list->Bind(wxEVT_LIST_ITEM_DESELECTED, [this](wxListEvent&) { UpdateButtons(); });
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& e) {
            if (m_pending && e.CanVeto()) {   // a callback still refers to this dialog
                wxMessageBox("Please wait until the current operation finishes.", "Silk", wxOK, this);
                e.Veto();
                return;
            }
            EndModal(wxID_CLOSE);
        });
        Rescan();
    }

private:
    // Looks for .new files again and refills the list (first one selected).
    void Rescan() {
        m_items = silk::findNewConfigs();
        m_list->DeleteAllItems();
        for (size_t i = 0; i < m_items.size(); ++i) {
            const auto& n = m_items[i];
            long item = m_list->InsertItem(static_cast<long>(i), U(n.path));
            m_list->SetItem(item, 1, n.currentExists ? "present" : "missing (new file)");
            m_list->SetItem(item, 2, wxDateTime(n.installed).Format("%Y-%m-%d %H:%M"));
        }
        if (!m_items.empty()) m_list->SetItemState(0, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
        m_info->SetLabel(m_items.empty() ? wxString("No pending .new configuration files.")
                                         : wxString::Format("%zu pending file(s).", m_items.size()));
        UpdateButtons();
    }

    // The .new files selected in the list.
    std::vector<silk::NewConfig> Selected() const {
        std::vector<silk::NewConfig> v;
        for (long i = m_list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED); i != -1;
             i = m_list->GetNextItem(i, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED))
            if (static_cast<size_t>(i) < m_items.size()) v.push_back(m_items[static_cast<size_t>(i)]);
        return v;
    }

    // Enables the action buttons when something is selected and no request is
    // waiting for the helper; Close only when nothing is waiting.
    void UpdateButtons() {
        bool any = m_list->GetSelectedItemCount() > 0;
        for (auto* b : m_buttons) b->Enable(any && !m_pending);
        m_close->Enable(!m_pending);
    }

    // Marks that a request is (or is no longer) waiting for the helper.
    void SetPending(bool on) {
        m_pending = on;
        UpdateButtons();
    }

    // True when the main window runs no jobs; otherwise says so and returns
    // false.
    bool CanRun() {
        if (!m_frame->IsBusyNow()) return true;
        wxMessageBox("A package manager is still running; try again when it has finished.", "Silk", wxOK, this);
        return false;
    }

    // Shows the differences between the selected file and its .new version
    // (read through the helper, as some files are readable only by root).
    void OnDiff() {
        auto sel = Selected();
        if (sel.empty() || m_pending || !CanRun()) return;
        std::string path = sel.front().path;
        SetPending(true);
        m_frame->RunConfigJob("config-diff", {path}, [this, path](int code, const std::vector<std::string>& out) {
            SetPending(false);
            if (code > 1) {   // diff: 0 identical, 1 different, 2 trouble
                wxMessageBox("The files could not be compared; see the log.", "Silk", wxOK | wxICON_ERROR, this);
                return;
            }
            ShowDiff(this, "Differences: " + U(path), out);
        });
    }

    // Opens the merge for the first selected file.
    void OnMerge() {
        auto sel = Selected();
        if (sel.empty() || m_pending || !CanRun()) return;
        const auto& f = sel.front();
        if (!f.currentExists) {
            wxMessageBox(U(f.current) + " does not exist yet: there is nothing to merge. Use the new file.",
                         "Merge", wxOK | wxICON_INFORMATION, this);
            return;
        }
        std::string mine, theirs;
        if (silk::readFile(f.current, mine) && silk::readFile(f.path, theirs)) {
            OpenMerge(f, mine, theirs);
            return;
        }
        // Readable only by root: the helper reads both files and sends them
        // back on its data channel (never logged).
        if (wxMessageBox(U(f.current) + " can only be read as root.\nRead it with administrator privileges "
                                        "to merge it?",
                         "Merge", wxYES_NO | wxICON_QUESTION, this) != wxYES)
            return;
        SetPending(true);
        silk::NewConfig file = f;
        m_frame->RunConfigJob("config-read", {f.path}, [this, file](int code, const std::vector<std::string>& out) {
            SetPending(false);
            std::string current, fresh;
            bool gotNew = false;
            for (const auto& l : out) {
                const std::string tag = std::string("\x01") + "DATA ";
                if (l.rfind(tag, 0) != 0) continue;
                std::string rest = l.substr(tag.size());
                size_t sp = rest.find(' ');
                std::string name = rest.substr(0, sp), data;
                if (sp == std::string::npos || !silk::fromHex(rest.substr(sp + 1), data)) continue;
                if (name == "current") current = data;
                if (name == "new") {
                    fresh = data;
                    gotNew = true;
                }
            }
            if (code != 0 || !gotNew) {
                wxMessageBox("The files could not be read; see the log.", "Merge", wxOK | wxICON_ERROR, this);
                return;
            }
            OpenMerge(file, current, fresh);
        });
    }

    // Opens the merge window for the contents of the current and .new file.
    void OpenMerge(const silk::NewConfig& f, const std::string& mine, const std::string& theirs) {
        std::vector<silk::MergeBlock> blocks;
        std::string err;
        if (!silk::diffTextsForMerge(mine, theirs, blocks, err)) {
            wxMessageBox("Cannot merge: " + U(err) + ".", "Merge", wxOK | wxICON_WARNING, this);
            return;
        }
        bool anyChange = false;
        for (const auto& b : blocks) anyChange = anyChange || b.change;
        if (!anyChange) {
            wxMessageBox("The two files are identical: the .new file can simply be deleted.", "Merge",
                         wxOK | wxICON_INFORMATION, this);
            return;
        }
        MergeDialog dlg(m_frame, f, std::move(blocks), mine);
        if (dlg.ShowModal() == wxID_OK) Rescan();
    }

    // Applies action to the selected files after confirmation:
    // "config-overwrite" (use the new version, current kept as .orig) or
    // "config-remove" (delete the .new file); then rescans.
    void OnApply(const std::string& action) {
        auto sel = Selected();
        if (sel.empty() || m_pending || !CanRun()) return;
        bool use = action == "config-overwrite";
        wxString msg = use ? "Replace these files with their new versions?\nEach current file is kept with "
                             "the extension .orig.\n\n"
                           : "Delete these .new files?\nYour current files stay as they are; the new "
                             "versions from the packages are lost.\n\n";
        std::vector<std::string> paths;
        for (const auto& n : sel) {
            paths.push_back(n.path);
            msg += U(use ? n.current : n.path) + "\n";
        }
        if (wxMessageBox(msg, use ? "Use new files" : "Delete new files",
                         wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES)
            return;
        SetPending(true);
        m_frame->RunConfigJob(action, paths, [this](int code, const std::vector<std::string>&) {
            SetPending(false);
            if (code != 0)
                wxMessageBox("Not every file could be handled; see the log.", "Silk", wxOK | wxICON_ERROR, this);
            Rescan();
        });
    }

    SilkFrame* m_frame;
    wxListCtrl* m_list = nullptr;
    wxStaticText* m_info = nullptr;
    std::vector<wxButton*> m_buttons;
    wxButton* m_close = nullptr;
    std::vector<silk::NewConfig> m_items;
    bool m_pending = false;
};

// ============================================================== tray icon

#include "tray_png.h"

// The icon in the system tray (Preferences): the logo, with a red tuxedo
// when updates are available. Its menu says how many updates there are
// (StatusNotifier trays show no tooltip) and opens Silk, checks for updates
// in the background, or quits. Where the tray reports a left click, it
// opens Silk.
class SilkTray : public wxTaskBarIcon {
public:
    explicit SilkTray(SilkFrame* frame) : m_frame(frame) {
        Bind(wxEVT_TASKBAR_LEFT_DOWN, [this](wxTaskBarIconEvent&) { m_frame->ShowFromTray(); });
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { m_frame->ShowFromTray(); }, ID_OPEN);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { m_frame->TrayCheck(); }, ID_CHECK);
        Bind(wxEVT_MENU, [this](wxCommandEvent&) { m_frame->QuitFromTray(); }, ID_QUIT);
    }

    // Shows the icon with updates (red tuxedo) or without, and the status
    // (tooltip and first menu line). The menu is made again with it.
    void Set(bool updates, const wxString& status, bool busy) {
        if (updates == m_updates && IsIconInstalled() && status == m_status && busy == m_busy) return;
        m_updates = updates;
        m_status = status;
        m_busy = busy;
        SetIcon(Icons(updates), "Silk: " + status);
    }

protected:
    wxMenu* CreatePopupMenu() override {
        auto* m = new wxMenu;
        m->Append(ID_STATUS, m_status);
        m->Enable(ID_STATUS, false);
        m->AppendSeparator();
        m->Append(ID_OPEN, "Open Silk");
        m->Append(ID_CHECK, "Check for updates");
        m->Enable(ID_CHECK, !m_busy);
        m->AppendSeparator();
        m->Append(ID_QUIT, "Quit");
        return m;
    }

private:
    enum { ID_STATUS = wxID_HIGHEST + 100, ID_OPEN, ID_CHECK, ID_QUIT };
    // The icon in all its sizes (16 to 64 px), compiled into the executable.
    static wxBitmapBundle Icons(bool updates) {
        wxVector<wxBitmap> v;
        for (const auto& p : kTrayPngs) {
            wxMemoryInputStream in(updates ? p.updates : p.plain, updates ? p.updatesSize : p.plainSize);
            wxImage img(in, wxBITMAP_TYPE_PNG);
            if (img.IsOk()) v.push_back(wxBitmap(img));
        }
        return wxBitmapBundle::FromBitmaps(v);
    }
    SilkFrame* m_frame;
    bool m_updates = false, m_busy = false;
    wxString m_status;
};

// ============================================================== about

#include "logo_png.h"

// The logo compiled into the executable, scaled to size x size pixels.
wxBitmap Logo(int size) {
    static wxImage image;
    if (!image.IsOk()) {
        wxMemoryInputStream in(silk_logo_png, sizeof silk_logo_png);
        image.LoadFile(in, wxBITMAP_TYPE_PNG);
    }
    if (!image.IsOk()) return wxBitmap(size, size);
    return wxBitmap(image.Scale(size, size, wxIMAGE_QUALITY_HIGH));
}

const char* kLicense =
    "Copyright 2025-2027 Antonio Leal, Porto Salvo, Portugal\n"
    "All rights reserved.\n\n"
    "Redistribution and use of this script, with or without modification, is\n"
    "permitted provided that the following conditions are met:\n\n"
    "1. Redistributions of this script must retain the above copyright\n"
    "   notice, this list of conditions and the following disclaimer.\n\n"
    " THIS SOFTWARE IS PROVIDED BY THE AUTHOR \"AS IS\" AND ANY EXPRESS OR IMPLIED\n"
    " WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF\n"
    " MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO\n"
    " EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,\n"
    " SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,\n"
    " PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;\n"
    " OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,\n"
    " WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR\n"
    " OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF\n"
    " ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.\n";

// Logo at the top left; the text runs to its right and then continues
// below it across the whole width.
class AboutDialog : public wxDialog {
public:
    AboutDialog(wxWindow* parent, const silk::InstalledMap& inst)
        : wxDialog(parent, wxID_ANY, "About Silk", wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {
        const int textWidth = FromDIP(400);
        auto* s = new wxBoxSizer(wxVERTICAL);

        // beside the logo
        auto* top = new wxBoxSizer(wxHORIZONTAL);
        top->Add(new wxStaticBitmap(this, wxID_ANY, Logo(FromDIP(128))), 0, wxALIGN_TOP | wxRIGHT, FromDIP(16));
        auto* side = new wxBoxSizer(wxVERTICAL);
        auto* title = new wxStaticText(this, wxID_ANY, "Silk");
        title->SetFont(title->GetFont().Scaled(2.0f).Bold());
        side->Add(title);
        auto* version = new wxStaticText(this, wxID_ANY, "Version " SILK_VERSION_STRING);
        version->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        side->Add(version, 0, wxBOTTOM, FromDIP(10));
        const wxString whatText =
            "A practical front end to the Slackware package managers slackpkg, sbopkg, slapt-get and "
            "slapt-src. It unifies their syntax and execution, so binary packages and SlackBuilds are "
            "handled alike, all just as packages.";
        auto* what = new wxStaticText(this, wxID_ANY, whatText);
        what->Wrap(textWidth);   // wrapped again below, to the width of the license
        side->Add(what, 0, wxBOTTOM, FromDIP(10));
        side->Add(new wxStaticText(this, wxID_ANY, "Copyright 2025-2027 Antonio Leal, Porto Salvo, Portugal"), 0,
                  wxBOTTOM, FromDIP(4));
        side->Add(new wxHyperlinkCtrl(this, wxID_ANY, "github.com/antonioleal/silk",
                                      "https://github.com/antonioleal/silk"));
        top->Add(side, 1);
        s->Add(top, 0, wxEXPAND | wxALL, FromDIP(16));

        // continuing below, full width
        auto heading = [this](const wxString& text) {
            auto* h = new wxStaticText(this, wxID_ANY, text);
            h->SetFont(h->GetFont().Bold());
            return h;
        };
        s->Add(heading("Package managers"), 0, wxLEFT | wxRIGHT, FromDIP(16));
        auto* grid = new wxFlexGridSizer(4, FromDIP(4), FromDIP(18));
        for (const char* h : {"Tool", "Installed", "Tested with", ""}) {
            auto* l = new wxStaticText(this, wxID_ANY, h);
            l->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
            grid->Add(l);
        }
        for (const auto& v : silk::toolVersions(inst)) {
            grid->Add(new wxStaticText(this, wxID_ANY, silk::toolName(v.tool)));
            grid->Add(new wxStaticText(this, wxID_ANY, v.installed.empty() ? wxString("not installed")
                                                                           : U(v.installed)));
            grid->Add(new wxStaticText(this, wxID_ANY, U(v.testedText())));
            auto* state = new wxStaticText(this, wxID_ANY, v.installed.empty() ? "" : v.differs() ? "differs" : "ok");
            if (v.differs()) state->SetForegroundColour(HueColour(Hue::Warning));
            grid->Add(state);
            // slackpkg+ is part of slackpkg when it is there
            if (v.tool == ToolId::Slackpkg) {
                silk::ToolVersion plus{ToolId::Slackpkg, silk::slackpkgPlusVersion(inst), silk::slackpkgPlusTested()};
                if (plus.installed.empty()) continue;
                grid->Add(new wxStaticText(this, wxID_ANY, "  with slackpkg+"));
                grid->Add(new wxStaticText(this, wxID_ANY, U(plus.installed)));
                grid->Add(new wxStaticText(this, wxID_ANY, U(plus.testedText())));
                auto* ps = new wxStaticText(this, wxID_ANY, plus.differs() ? "differs" : "ok");
                if (plus.differs()) ps->SetForegroundColour(HueColour(Hue::Warning));
                grid->Add(ps);
            }
        }
        s->Add(grid, 0, wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, FromDIP(16));

        s->Add(heading("Credits"), 0, wxLEFT | wxRIGHT, FromDIP(16));
        auto* credits = new wxStaticText(
            this, wxID_ANY,
            "slackpkg by Roberto F. Batista and Evaldo Gardenali\n"
            "slackpkg+ by Matteo Rossini and Eric Hameleers\n"
            "sbopkg by Chess Griffin, Mauro Giachero, slakmagik and Willy Sudiarto Raharjo\n"
            "slapt-get and slapt-src by Jason Woodward\n"
            "Built with " + wxString(wxVERSION_STRING) + ".");
        s->Add(credits, 0, wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, FromDIP(16));

        s->Add(heading("License"), 0, wxLEFT | wxRIGHT, FromDIP(16));
        auto* license = new wxTextCtrl(this, wxID_ANY, kLicense, wxDefaultPosition, FromDIP(wxSize(-1, 140)),
                                       wxTE_MULTILINE | wxTE_READONLY | wxTE_DONTWRAP);
        license->SetFont(MonoFont());
        license->SetInsertionPoint(0);   // start at the top
        // wide enough for the longest line of the license, without wrapping
        int widest = 0;
        wxStringTokenizer lines(kLicense, "\n");
        while (lines.HasMoreTokens()) widest = std::max(widest, license->GetTextExtent(lines.GetNextToken()).x);
        license->SetMinSize(wxSize(widest + FromDIP(40), FromDIP(220)));   // + margins and scroll bar
        // The text beside the logo runs to the same right edge as the license:
        // license width minus the logo and the space after it.
        int besideLogo = widest + FromDIP(40) - FromDIP(128) - FromDIP(16);
        if (besideLogo > textWidth) {
            what->SetLabel(whatText);
            what->Wrap(besideLogo);
        }
        s->Add(license, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(16));

        s->Add(CreateStdDialogButtonSizer(wxCLOSE), 0, wxEXPAND | wxALL, FromDIP(12));
        Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { EndModal(wxID_CLOSE); }, wxID_CLOSE);
        SetSizerAndFit(s);
        CentreOnParent();
    }
};

// ============================================================== package information

// Virtual list: the file list of e.g. kernel-source has 85,000 entries.
class FileList : public wxListCtrl {
public:
    explicit FileList(wxWindow* parent)
        : wxListCtrl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                     wxLC_REPORT | wxLC_VIRTUAL | wxLC_NO_HEADER | wxLC_SINGLE_SEL) {
        AppendColumn("File", wxLIST_FORMAT_LEFT, FromDIP(640));
    }
    // Shows the entries of *all (not copied; must outlive the list) containing
    // filter, ignoring case.
    void SetFiles(const std::vector<std::string>* all, const wxString& filter) {
        m_all = all;
        m_shown.clear();
        wxString f = filter.Lower();
        for (size_t i = 0; i < all->size(); ++i)
            if (f.empty() || U((*all)[i]).Lower().Contains(f)) m_shown.push_back(i);
        SetItemCount(static_cast<long>(m_shown.size()));
        Refresh();
    }
    size_t Shown() const { return m_shown.size(); }

private:
    // Called by wx for the text of shown row item.
    wxString OnGetItemText(long item, long) const override {
        if (!m_all || item < 0 || static_cast<size_t>(item) >= m_shown.size()) return {};
        return U((*m_all)[m_shown[static_cast<size_t>(item)]]);
    }
    const std::vector<std::string>* m_all = nullptr;
    std::vector<size_t> m_shown;
};

// Natural order for list cells: runs of digits compare as numbers ("2.10"
// after "2.9", "libfoo.so.10" after "libfoo.so.9"), the rest character by
// character, ignoring case. Returns <0, 0 or >0.
int NaturalCompare(const wxString& a, const wxString& b) {
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (wxIsdigit(a[i]) && wxIsdigit(b[j])) {
            size_t i2 = i, j2 = j;
            while (i2 < a.size() && a[i2] == '0') ++i2;   // leading zeros do not count
            while (j2 < b.size() && b[j2] == '0') ++j2;
            size_t i3 = i2, j3 = j2;
            while (i3 < a.size() && wxIsdigit(a[i3])) ++i3;
            while (j3 < b.size() && wxIsdigit(b[j3])) ++j3;
            if (i3 - i2 != j3 - j2) return i3 - i2 < j3 - j2 ? -1 : 1;   // more digits: bigger
            int c = a.Mid(i2, i3 - i2).Cmp(b.Mid(j2, j3 - j2));
            if (c) return c;
            i = i3;
            j = j3;
            continue;
        }
        wxUniChar ca = wxTolower(a[i]), cb = wxTolower(b[j]);
        if (ca != cb) return ca < cb ? -1 : 1;
        ++i;
        ++j;
    }
    return (i < a.size()) - (j < b.size());
}

// Sorts a report list by a column when its heading is clicked; a second
// click reverses the order. The heading shows an arrow. Rows keep their
// colours. Returns a function that sorts again, for a list that was
// refilled.
std::function<void()> MakeSortable(wxListCtrl* list) {
    struct State {
        int col = -1;   // not sorted yet: the order it was filled in
        bool ascending = true;
        std::vector<wxString> keys;   // the sort column's text, by item data
    };
    auto state = std::make_shared<State>();
    auto sort = [list, state] {
        if (state->col < 0 || list->GetItemCount() < 2) return;
        state->keys.clear();
        for (long i = 0; i < list->GetItemCount(); ++i) {
            list->SetItemData(i, i);
            state->keys.push_back(list->GetItemText(i, state->col));
        }
        list->SortItems(
            [](wxIntPtr a, wxIntPtr b, wxIntPtr data) {
                auto* st = reinterpret_cast<State*>(data);
                int c = NaturalCompare(st->keys[static_cast<size_t>(a)], st->keys[static_cast<size_t>(b)]);
                if (c == 0) c = a < b ? -1 : (a > b ? 1 : 0);   // stable: ties keep their order
                return st->ascending ? c : -c;
            },
            reinterpret_cast<wxIntPtr>(state.get()));
        list->ShowSortIndicator(state->col, state->ascending);
    };
    list->Bind(wxEVT_LIST_COL_CLICK, [state, sort](wxListEvent& e) {
        int col = e.GetColumn();
        if (col < 0) return;
        state->ascending = col == state->col ? !state->ascending : true;
        state->col = col;
        sort();
    });
    return sort;
}

// Package information: opens another package, named, from one of its lists.
using OpenPackageFn = std::function<void(const std::string& name)>;

// Makes the rows of list open the package named in their first column when
// it is installed (see LinkRows).
void LinkPackages(wxListCtrl* list, const silk::InstalledMap& installed, OpenPackageFn open) {
    LinkRows(list, [list, &installed, open](long item) {
        std::string name = S(list->GetItemText(item, 0));
        if (installed.count(name)) open(name);   // others have no information to show
    });
}

// "Needed by" tab of the package information dialog: the packages that need
// a given package. Two sources: the declared dependencies of SlackBuilds and
// slapt-get packages ("reverse dependencies", directly or through others),
// and the installed packages whose programs or libraries use the package's
// shared libraries (libs; this also covers Slackware's own packages, which
// declare nothing). By default only installed packages: those are affected
// by removing it. InstalledUsers() gives the count shown in the tab title.
class RevDepsPanel : public wxPanel {
public:
    RevDepsPanel(wxWindow* parent, const std::string& target, const silk::InstalledMap& installed,
                 const silk::ReverseIndex& index, const silk::LibIndex& libs, OpenPackageFn open)
        : wxPanel(parent), m_target(target), m_installed(installed), m_index(index) {
        // the shared-library users, one entry per package
        auto id = installed.find(target);
        if (id != installed.end())
            for (const auto& u : silk::libraryUsers(libs, id->second)) {
                silk::PkgId p;
                silk::splitPackage(u.package, p);
                LibUse& use = m_libUsers[p.name];
                use.version = silk::versionOf(u.package);
                use.libraries.insert(u.library);
                if (!u.plugin) use.pluginOnly = false;
            }
        auto* s = new wxBoxSizer(wxVERTICAL);
        m_summary = new wxStaticText(this, wxID_ANY, "");
        m_summary->SetFont(m_summary->GetFont().Bold());
        s->Add(m_summary, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(6));
        m_only = new wxCheckBox(this, wxID_ANY, "Only installed packages");
        m_only->SetValue(true);
        m_only->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Fill(); });
        s->Add(m_only, 0, wxALL, FromDIP(6));
        m_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                wxLC_REPORT | wxLC_HRULES | wxLC_SINGLE_SEL);
        m_list->AppendColumn("Package", wxLIST_FORMAT_LEFT, FromDIP(190));
        m_list->AppendColumn("Needs it", wxLIST_FORMAT_LEFT, FromDIP(190));
        m_list->AppendColumn("Installed", wxLIST_FORMAT_LEFT, FromDIP(170));
        m_list->AppendColumn("Source", wxLIST_FORMAT_LEFT, FromDIP(110));
        LinkPackages(m_list, installed, open);
        m_resort = MakeSortable(m_list);
        s->Add(m_list, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));
        auto* note = new wxStaticText(this, wxID_ANY,
                                      "\"shared library\": installed packages whose programs or libraries use this "
                                      "package's shared libraries (found from the programs themselves, so Slackware's "
                                      "own packages are covered too). The others are declared by SlackBuilds and "
                                      "third-party packages. Right-click an installed package (or double-click it) to see its "
                                      "information.");
        note->Wrap(FromDIP(640));
        note->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        s->Add(note, 0, wxALL, FromDIP(6));
        SetSizer(s);
        Fill();
        std::set<std::string> users;
        for (const auto& d : silk::reverseDependencies(m_index, m_target, m_installed, true)) users.insert(d.name);
        for (const auto& kv : m_libUsers) users.insert(kv.first);
        m_installedUsers = users.size();
    }

    size_t InstalledUsers() const { return m_installedUsers; }

private:
    // Fills the list with what needs the package (only installed packages when
    // that box is ticked) and the counts above it.
    void Fill() {
        bool only = m_only->GetValue();
        auto deps = silk::reverseDependencies(m_index, m_target, m_installed, only);
        size_t inRepo = only ? silk::reverseDependencies(m_index, m_target, m_installed, false).size() : deps.size();
        m_list->DeleteAllItems();
        size_t installedCount = 0;
        for (size_t i = 0; i < deps.size(); ++i) {
            const auto& d = deps[i];
            long item = m_list->InsertItem(static_cast<long>(i), U(d.name));
            m_list->SetItem(item, 1, d.depth == 1 ? wxString("directly")
                                                  : wxString::Format("through %s", U(d.via)));
            m_list->SetItem(item, 2, d.installed.empty() ? wxString("no") : U(d.installed));
            m_list->SetItem(item, 3, U(d.source));
            if (!d.installed.empty()) ++installedCount;
            else m_list->SetItemTextColour(item, wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        }
        // shared-library users not already listed; plugin-only ones last
        std::set<std::string> listed;
        for (const auto& d : deps)
            if (!d.installed.empty()) listed.insert(d.name);
        size_t libCount = 0;
        long row = static_cast<long>(deps.size());
        for (int pass = 0; pass < 2; ++pass)
            for (const auto& kv : m_libUsers) {
                const LibUse& use = kv.second;
                if (use.pluginOnly != (pass == 1) || listed.count(kv.first)) continue;
                wxString libsText;
                size_t k = 0;
                for (const auto& l : use.libraries) {
                    if (k == 2) break;
                    libsText += (k++ ? ", " : "") + U(l);
                }
                if (use.libraries.size() > 2) libsText += wxString::Format(" +%zu", use.libraries.size() - 2);
                long item = m_list->InsertItem(row++, U(kv.first));
                m_list->SetItem(item, 1, (use.pluginOnly ? "a plugin uses " : "uses ") + libsText);
                m_list->SetItem(item, 2, U(use.version));
                m_list->SetItem(item, 3, "shared library");
                ++libCount;
            }
        if (only)
            m_summary->SetLabel(wxString::Format("%zu installed package(s) need %s: %zu declared (%zu in the "
                                                 "repositories), %zu through its shared libraries",
                                                 installedCount + libCount, U(m_target), installedCount, inRepo,
                                                 libCount));
        else
            m_summary->SetLabel(wxString::Format("%zu package(s) in the repositories declare that they need %s, "
                                                 "%zu installed; %zu more installed use its shared libraries",
                                                 deps.size(), U(m_target), installedCount, libCount));
        if (row == 0) m_list->InsertItem(0, "(nothing)");
        m_resort();   // in the order the user chose, if any
        Layout();
    }

    // How one package uses the target's shared libraries.
    struct LibUse {
        std::string version;                 // its installed version-arch-build
        std::set<std::string> libraries;     // the libraries it uses
        bool pluginOnly = true;              // only plugins or modules use them
    };
    std::map<std::string, LibUse> m_libUsers;   // package name -> its use

    std::string m_target;
    silk::InstalledMap m_installed;
    const silk::ReverseIndex& m_index;   // the dialog's
    wxStaticText* m_summary = nullptr;
    wxCheckBox* m_only = nullptr;
    wxListCtrl* m_list = nullptr;
    std::function<void()> m_resort;   // sorts the list again after Fill
    size_t m_installedUsers = 0;
};

// "Needs" tab of the package information dialog: what a package needs, in
// two parts. Declared: the dependencies its SlackBuild or slapt-get package
// declares, directly or through others. Shared libraries: the installed
// packages that provide the libraries its programs and libraries use (this
// also covers Slackware's own packages, which declare nothing), and the
// libraries nothing provides. Packages() gives the count for the tab title.
class NeedsPanel : public wxPanel {
public:
    NeedsPanel(wxWindow* parent, const std::string& name, const std::string& id, const silk::InstalledMap& installed,
               const silk::ReverseIndex& index, const silk::LibIndex& libs, OpenPackageFn open)
        : wxPanel(parent) {
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto heading = [&](const wxString& text) {
            auto* h = new wxStaticText(this, wxID_ANY, text);
            h->SetFont(h->GetFont().Bold());
            s->Add(h, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(6));
        };
        auto list = [&](std::initializer_list<std::pair<wxString, int>> cols) {
            auto* l = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                     wxLC_REPORT | wxLC_HRULES | wxLC_SINGLE_SEL);
            for (const auto& c : cols) l->AppendColumn(c.first, wxLIST_FORMAT_LEFT, FromDIP(c.second));
            l->SetMinSize(FromDIP(wxSize(-1, 80)));   // not its contents': the two lists share the height
            LinkPackages(l, installed, open);
            MakeSortable(l);
            s->Add(l, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(6));
            return l;
        };
        std::set<std::string> packages;   // everything it needs, for the count
        const wxColour grey = wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT);

        // declared dependencies
        auto deps = silk::dependencies(index, name, installed);
        size_t missing = 0;
        for (const auto& d : deps) {
            packages.insert(d.name);
            if (d.installed.empty()) ++missing;
        }
        heading(deps.empty() ? wxString("Declared dependencies: none")
                             : wxString::Format("Declared dependencies: %zu, %zu not installed", deps.size(), missing));
        auto* declared = list({{"Package", 190}, {"Needed", 190}, {"Installed", 170}, {"Source", 110}});
        for (size_t i = 0; i < deps.size(); ++i) {
            const auto& d = deps[i];
            long item = declared->InsertItem(static_cast<long>(i), U(d.name));
            declared->SetItem(item, 1, d.depth == 1 ? wxString("directly") : "through " + U(d.via));
            declared->SetItem(item, 2, d.installed.empty() ? wxString("no") : U(d.installed));
            declared->SetItem(item, 3, U(d.source));
            if (d.installed.empty()) declared->SetItemTextColour(item, grey);
        }
        if (deps.empty()) declared->Hide();   // the heading says it

        // shared libraries, one row per providing package; the missing ones first
        struct Use {
            std::string version;
            std::set<std::string> libraries;
            bool pluginOnly = true;
        };
        std::map<std::string, Use> providers;   // package name -> what it provides
        for (const auto& u : silk::librariesUsed(libs, id)) {
            silk::PkgId p;
            silk::splitPackage(u.provider, p);
            Use& use = providers[p.name];
            use.version = silk::versionOf(u.provider);
            use.libraries.insert(u.library);
            if (!u.plugin) use.pluginOnly = false;
            packages.insert(p.name);
        }
        std::vector<const silk::MissingLib*> lost;
        std::set<std::string> lostLibs;
        for (const auto& m : libs.check.missing)
            if (m.package == id && lostLibs.insert(m.library).second) lost.push_back(&m);
        heading(lost.empty() ? wxString::Format("Shared libraries: from %zu package(s)", providers.size())
                             : wxString::Format("Shared libraries: from %zu package(s); %zu missing", providers.size(),
                                                lost.size()));
        auto* shared = list({{"Package", 190}, {"Libraries", 300}, {"Installed", 170}});
        long row = 0;
        for (const auto* m : lost) {
            long item = shared->InsertItem(row++, m->fixName.empty() ? wxString("(not found)") : U(m->fixName));
            shared->SetItem(item, 1, "missing: " + U(m->library));
            shared->SetItem(item, 2, U(silk::fixText(*m)));
            shared->SetItemTextColour(item, HueColour(Hue::Warning));
        }
        for (int pass = 0; pass < 2; ++pass)   // plugin-only ones last
            for (const auto& [pkg, use] : providers) {
                if (use.pluginOnly != (pass == 1)) continue;
                wxString text;
                size_t k = 0;
                for (const auto& l : use.libraries) {
                    if (k == 3) break;
                    text += (k++ ? ", " : "") + U(l);
                }
                if (use.libraries.size() > 3) text += wxString::Format(" +%zu", use.libraries.size() - 3);
                long item = shared->InsertItem(row++, U(pkg));
                shared->SetItem(item, 1, (use.pluginOnly ? "for plugins: " : "") + text);
                shared->SetItem(item, 2, U(use.version));
            }
        if (row == 0) shared->InsertItem(0, id.empty() ? "(not installed)" : "(no shared libraries from other packages)");

        auto* note = new wxStaticText(this, wxID_ANY,
                                      "Declared: what its SlackBuild (REQUIRES) or slapt-get package says it needs; "
                                      "slapt-get's alternatives (a | b) are all listed. Shared libraries: found "
                                      "from its programs and libraries themselves, so Slackware's own packages are "
                                      "covered too. Right-click an installed package (or double-click it) to see its information.");
        note->Wrap(FromDIP(640));
        note->SetForegroundColour(grey);
        s->Add(note, 0, wxALL, FromDIP(6));
        SetSizer(s);
        m_packages = packages.size();
    }

    size_t Packages() const { return m_packages; }

private:
    size_t m_packages = 0;
};

// What 0pkginfo shows, laid out: details, description, files, install
// script, the earlier versions of the package, what needs it and what it
// needs.
class PkgInfoDialog : public wxDialog {
public:
    // open is called with a package clicked in Needed by or Needs. changes:
    // the ChangeLog entries newer than the installed version, for the
    // Changelog tab (no tab when not set).
    PkgInfoDialog(wxWindow* parent, silk::PkgInfo info, const wxString& origin, const wxString& series,
                  PkgInfoSourcePtr source, std::function<void(const std::string&, PkgInfoDialog*)> open,
                  std::optional<std::vector<silk::PackageChange>> changes = std::nullopt)
        : wxDialog(parent, wxID_ANY, "Package information - " + U(info.name), wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_info(std::move(info)), m_source(std::move(source)) {
        const silk::InstalledMap& installed = m_source->installed;
        const silk::ReverseIndex& index = m_source->index;
        const silk::LibIndex& libs = *m_source->libs;
        const silk::PkgInfo& i = m_info;
        auto* s = new wxBoxSizer(wxVERTICAL);

        auto* title = PlainText(this, U(i.name));
        title->SetFont(title->GetFont().Scaled(1.5f).Bold());
        s->Add(title, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));
        if (!i.summary.empty()) s->Add(PlainText(this, U(i.summary)), 0, wxLEFT | wxRIGHT, FromDIP(12));

        auto* grid = new wxFlexGridSizer(4, FromDIP(4), FromDIP(12));
        auto add = [&](const wxString& label, const wxString& value) {
            auto* l = new wxStaticText(this, wxID_ANY, label);
            l->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
            grid->Add(l);
            grid->Add(PlainText(this, value.empty() ? wxString("-") : value));
        };
        add("Version", U(i.version));
        add("Installed", i.installed ? wxDateTime(i.installed).Format("%Y-%m-%d %H:%M") : wxString());
        add("Architecture", U(i.arch));
        add("Size", U(i.uncompressedSize) + " (package " + U(i.compressedSize) + ")");
        add("Build", origin.empty() ? U(i.build) : U(i.build) + "  (" + origin + ")");
        add("Series / Category", series);
        grid->AddGrowableCol(1);
        grid->AddGrowableCol(3);
        s->Add(grid, 0, wxEXPAND | wxALL, FromDIP(12));
        auto* from = PlainText(this, "Installed from: " + U(i.location), wxST_ELLIPSIZE_MIDDLE);
        from->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        from->SetToolTip(U(i.location));
        s->Add(from, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(12));

        auto* book = new wxNotebook(this, wxID_ANY);

        // Description, links clickable
        // Column layouts and ASCII art (aalib) only line up in a monospace font.
        auto* desc = new wxTextCtrl(book, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                                    wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxTE_AUTO_URL |
                                        (i.preformatted ? wxTE_DONTWRAP : wxTE_WORDWRAP));
        if (i.preformatted) {
            wxFont mono(wxFontInfo(desc->GetFont().GetPointSize()).Family(wxFONTFAMILY_TELETYPE));
            desc->SetFont(mono);
            desc->SetDefaultStyle(wxTextAttr(wxNullColour, wxNullColour, mono));
        }
        desc->ChangeValue(U(i.description));
        desc->SetInsertionPoint(0);
        desc->Bind(wxEVT_TEXT_URL, [desc](wxTextUrlEvent& e) {
            if (e.GetMouseEvent().LeftUp())
                wxLaunchDefaultBrowser(desc->GetRange(e.GetURLStart(), e.GetURLEnd()));
        });
        book->AddPage(desc, "Description");

        // Files, with a filter
        auto* fp = new wxPanel(book);
        auto* fs = new wxBoxSizer(wxVERTICAL);
        auto* filter = new wxSearchCtrl(fp, wxID_ANY);
        filter->SetDescriptiveText("Filter");
        filter->ShowCancelButton(true);
        auto* count = new wxStaticText(fp, wxID_ANY, "");
        auto* frow = new wxBoxSizer(wxHORIZONTAL);
        frow->Add(filter, 1, wxRIGHT, FromDIP(8));
        frow->Add(count, 0, wxALIGN_CENTER_VERTICAL);
        auto* files = new FileList(fp);
        fs->Add(frow, 0, wxEXPAND | wxALL, FromDIP(6));
        fs->Add(files, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(6));
        fp->SetSizer(fs);
        auto refill = [this, files, count](const wxString& f) {
            files->SetFiles(&m_info.files, f);
            count->SetLabel(wxString::Format("%zu of %zu", files->Shown(), m_info.files.size()));
        };
        refill("");
        filter->Bind(wxEVT_TEXT, [filter, refill](wxCommandEvent&) { refill(filter->GetValue()); });
        filter->Bind(wxEVT_SEARCHCTRL_CANCEL_BTN, [filter](wxCommandEvent&) { filter->Clear(); });
        book->AddPage(fp, wxString::Format("Files (%zu)", i.files.size()));

        // Install script
        if (!i.installScript.empty()) {
            auto* script = new wxTextCtrl(book, wxID_ANY, U(i.installScript), wxDefaultPosition, wxDefaultSize,
                                          wxTE_MULTILINE | wxTE_READONLY | wxTE_DONTWRAP);
            script->SetFont(MonoFont());
            book->AddPage(script, "Install script");
        }

        // Earlier versions
        if (!i.history.empty()) {
            auto* hist = new wxListCtrl(book, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_HRULES);
            hist->AppendColumn("Version", wxLIST_FORMAT_LEFT, FromDIP(220));
            hist->AppendColumn("Installed", wxLIST_FORMAT_LEFT, FromDIP(150));
            hist->AppendColumn("Replaced", wxLIST_FORMAT_LEFT, FromDIP(200));
            long n = 0;
            for (auto it = i.history.rbegin(); it != i.history.rend(); ++it, ++n) {   // newest first
                long item = hist->InsertItem(n, U(it->version));
                hist->SetItem(item, 1, it->installed ? wxDateTime(it->installed).Format("%Y-%m-%d %H:%M") : wxString());
                hist->SetItem(item, 2, it->replaced.empty() ? wxString("removed")
                                                            : "upgraded " + U(it->replaced.substr(0, 16)));
            }
            book->AddPage(hist, wxString::Format("History (%zu)", i.history.size()));
        }

        // What the pending update changes, from the tool's ChangeLog
        if (changes) {
            wxString text;
            for (const auto& c : *changes) {
                if (!text.empty()) text += "\n\n";
                text += U(c.date) + (c.security ? "  (security)" : "") + "\n" + U(c.text);
            }
            if (changes->empty()) text = "No changelog available for this update.";
            auto* log = new wxTextCtrl(book, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                                       wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxTE_AUTO_URL | wxTE_DONTWRAP);
            log->SetFont(MonoFont());   // the ChangeLog's indentation
            log->ChangeValue(text);
            log->SetInsertionPoint(0);
            log->Bind(wxEVT_TEXT_URL, [log](wxTextUrlEvent& e) {
                if (e.GetMouseEvent().LeftUp()) wxLaunchDefaultBrowser(log->GetRange(e.GetURLStart(), e.GetURLEnd()));
            });
            book->AddPage(log, wxString::Format("Changelog (%zu)", changes->size()));
        }

        // Packages that need this one, and what it needs; a click on one opens
        // it in a new window (after the click has been handled)
        OpenPackageFn openOne = [this, open](const std::string& name) {
            wxWeakRef<PkgInfoDialog> self(this);
            CallAfter([self, open, name] {
                if (self) open(name, self.get());
            });
        };
        auto* needed = new RevDepsPanel(book, i.name, installed, index, libs, openOne);
        book->AddPage(needed, wxString::Format("Needed by (%zu)", needed->InstalledUsers()));
        auto inst = installed.find(i.name);
        auto* needs = new NeedsPanel(book, i.name, inst == installed.end() ? "" : inst->second, installed, index,
                                     libs, openOne);
        book->AddPage(needs, wxString::Format("Needs (%zu)", needs->Packages()));
        m_book = book;

        s->Add(book, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(12));
        s->Add(CreateStdDialogButtonSizer(wxCLOSE), 0, wxEXPAND | wxALL, FromDIP(12));
        SetSizer(s);
        SetSize(FromDIP(wxSize(760, 640)));
        CentreOnParent();
        // Usually not modal: Close, Escape and the title bar's close destroy
        // it. Shown modal (above the dependency tree) they end it instead.
        SetEscapeId(wxID_CLOSE);
        auto close = [this] {
            if (IsModal()) EndModal(wxID_CLOSE);
            else Destroy();
        };
        Bind(wxEVT_BUTTON, [close](wxCommandEvent&) { close(); }, wxID_CLOSE);
        Bind(wxEVT_CLOSE_WINDOW, [close](wxCloseEvent&) { close(); });
    }

    const std::string& Package() const { return m_info.name; }
    const PkgInfoSourcePtr& Source() const { return m_source; }
    // The tab shown, by its name without the count ("Needs"), and showing
    // the tab of that name. Packages have different tabs (not all have an
    // install script or a history), so the number would not do.
    wxString Tab() const {
        int sel = m_book->GetSelection();
        return sel < 0 ? wxString() : m_book->GetPageText(static_cast<size_t>(sel)).BeforeFirst('(').Trim();
    }
    void SetTab(const wxString& tab) {
        for (size_t p = 0; p < m_book->GetPageCount(); ++p)
            if (m_book->GetPageText(p).BeforeFirst('(').Trim() == tab) m_book->SetSelection(p);
    }

private:
    silk::PkgInfo m_info;
    PkgInfoSourcePtr m_source;   // what the tabs show, kept while the window is open
    wxNotebook* m_book = nullptr;
};

void SilkFrame::ShowPackageInfo(const PkgRow& row, wxWindow* owner) {
    if (!owner) owner = this;
    if (!m_installedMap.count(row.name)) {
        wxMessageBox(U(row.name) + " is not installed.", "Package information", wxOK | wxICON_INFORMATION, owner);
        return;
    }
    for (const auto& w : m_infoWindows)   // already open: bring it forward
        if (owner == this && w && w->Package() == row.name) {
            w->Raise();
            w->SetFocus();
            return;
        }
    auto source = std::make_shared<PkgInfoSource>();
    {
        wxBusyCursor busy;
        source->installed = m_installedMap;
        source->index = silk::readReverseIndex();
    }
    source->libs = LibIndexNow();
    OpenPackageInfo(row.name, &row, source, nullptr, wxString(), wxRect(), owner);
}

void SilkFrame::OpenPackageInfo(const std::string& name, const PkgRow* row, PkgInfoSourcePtr source,
                                PkgInfoDialog* from, const wxString& tab, const wxRect& where, wxWindow* owner) {
    // Above a modal dialog (the dependency tree) only a modal window takes
    // input: the window is then shown modal, on top of the one it came from.
    if (from) owner = from->IsModal() ? static_cast<wxWindow*>(from) : from->GetParent();
    if (!owner) owner = this;
    const bool modal = owner != this;
    m_infoWindows.erase(std::remove_if(m_infoWindows.begin(), m_infoWindows.end(),
                                       [](const wxWeakRef<PkgInfoDialog>& w) { return !w; }),
                        m_infoWindows.end());
    if (!modal)   // (above a modal one a window already open cannot be used: a new one)
        for (const auto& w : m_infoWindows)   // already open: bring it forward
            if (w && w->Package() == name) {
                w->Raise();
                w->SetFocus();
                return;
            }
    auto it = source->installed.find(name);
    silk::PkgInfo info;
    if (it == source->installed.end() || !silk::readPackageInfo(it->second, info)) {
        wxMessageBox("No information found for " + U(it == source->installed.end() ? name : it->second) +
                         ". It may have been removed.",
                     "Package information", wxOK | wxICON_WARNING, from ? static_cast<wxWindow*>(from) : this);
        return;
    }
    PkgRow shown;   // the series is judged from the row: the one clicked, or one made for the package
    if (row && row->name == name) shown = *row;
    shown.name = name;
    shown.installed = silk::versionOf(it->second);
    wxString origin = U(OriginOf(name, info.build));   // before info is moved
    wxString series = U(GroupOf(shown));
    wxBusyCursor busy;
    // The ChangeLog entries newer than the installed version: from the
    // ChangeLog of the row's tool, or else the one its build tag points to.
    // The tab shows when there are some, and always for an update (slapt-src
    // keeps no ChangeLog: it then says there is none).
    std::optional<std::vector<silk::PackageChange>> changes;
    {
        const bool hasRow = row && row->name == name;
        const ToolId tool = hasRow ? row->tool : ToolId::Pkgtools;
        std::vector<silk::PackageChange> found = silk::pendingChanges(
            tool == ToolId::Pkgtools ? silk::changelogFiles(ToolId::Pkgtools, info.build) : m_changeLogs.files(tool),
            name, hasRow ? row->available : "", shown.installed, m_changeLogs);
        const bool update = hasRow && tool != ToolId::Pkgtools && !row->available.empty() &&
                            silk::supersedes(row->available, shown.installed);
        if (!found.empty() || update) changes = std::move(found);
    }
    auto* dlg = new PkgInfoDialog(
        owner, std::move(info), origin, series, source,
        [this, source](const std::string& next, PkgInfoDialog* clickedIn) {
            OpenPackageInfo(next, nullptr, source, clickedIn);
        },
        std::move(changes));
    if (from) {   // the size and tab of the window it was opened from
        dlg->SetSize(from->GetRect());
        dlg->SetTab(from->Tab());
    } else {
        if (where.width > 0) dlg->SetSize(where);
        if (!tab.empty()) dlg->SetTab(tab);
    }
    // A new window does not cover another exactly: below and right of the
    // one it was opened from, and further while that place is taken
    // (starting again at the top left of the screen at its edge).
    if (where.width == 0) {
        wxRect r = dlg->GetRect();
        int d = wxDisplay::GetFromWindow(from ? static_cast<wxWindow*>(from) : this);
        wxRect area = wxDisplay(d == wxNOT_FOUND ? 0u : static_cast<unsigned>(d)).GetClientArea();
        auto taken = [this](const wxPoint& p) {
            for (const auto& w : m_infoWindows)
                if (w && w->GetPosition() == p) return true;
            return false;
        };
        bool step = from != nullptr;
        for (int tries = 0; tries < 30 && (step || taken(r.GetPosition())); ++tries) {
            step = false;
            r.Offset(FromDIP(wxPoint(32, 32)));
            if (r.GetRight() > area.GetRight()) r.x = area.x;
            if (r.GetBottom() > area.GetBottom()) r.y = area.y;
        }
        dlg->SetSize(r);
    }
    m_infoWindows.emplace_back(dlg);
    if (modal) {
        dlg->ShowModal();
        dlg->Destroy();
    } else {
        dlg->Show();
    }
}

void SilkFrame::RunConfigJob(const std::string& action, const std::vector<std::string>& paths, ConfigDone done) {
    Job j(ToolId::Pkgtools, action, paths);
    j.keepOutput = true;
    j.onDone = [done](Job& j) {
        if (done) done(j.code, j.output);
    };
    Enqueue(std::move(j));
}

// Edits the package managers' configuration files in /etc (a fixed list).
// Saving shows the changes as a diff, with any problems found (e.g. several
// slackpkg mirrors enabled), and the root helper writes the file: backup as
// <file>.silk.bak, owner root:root, no group/other write. Files that are not
// root-owned or are writable by others are flagged; "Fix ownership" rewrites
// them unchanged to correct that.
class ToolConfigDialog : public wxDialog {
public:
    explicit ToolConfigDialog(SilkFrame* frame)
        : wxDialog(frame, wxID_ANY, "Tool configuration", wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_frame(frame), m_files(silk::toolConfigFiles()) {
        // in the order of the tools in Preferences; each tool's files as listed
        std::stable_sort(m_files.begin(), m_files.end(), [frame](const auto& a, const auto& b) {
            return frame->ToolRank(a.tool) < frame->ToolRank(b.tool);
        });
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* main = new wxBoxSizer(wxHORIZONTAL);
        // The files, each in its tool's colour (as in the lists and the log)
        m_choice = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(230, -1)),
                                  wxLC_REPORT | wxLC_NO_HEADER | wxLC_SINGLE_SEL);
        m_choice->AppendColumn("");
        for (size_t i = 0; i < m_files.size(); ++i) {
            const auto& f = m_files[i];
            long item = m_choice->InsertItem(static_cast<long>(i),
                                             wxString::Format("%s: %s", silk::toolName(f.tool),
                                                              U(f.path.substr(f.path.rfind('/') + 1))));
            wxColour c = frame->ColourFor(f.tool);
            if (c.IsOk()) m_choice->SetItemTextColour(item, c);
        }
        m_choice->Bind(wxEVT_SIZE, [this](wxSizeEvent& e) {   // the one column fills the width
            m_choice->SetColumnWidth(0, m_choice->GetClientSize().x);
            e.Skip();
        });
        main->Add(m_choice, 0, wxEXPAND | wxRIGHT, FromDIP(10));

        auto* right = new wxBoxSizer(wxVERTICAL);
        m_title = new wxStaticText(this, wxID_ANY, "");
        m_title->SetFont(m_title->GetFont().Bold());
        right->Add(m_title);
        m_desc = new wxStaticText(this, wxID_ANY, "");
        right->Add(m_desc, 0, wxBOTTOM, FromDIP(4));
        m_owner = new wxStaticText(this, wxID_ANY, "");
        m_owner->SetForegroundColour(HueColour(Hue::Warning));
        right->Add(m_owner, 0, wxBOTTOM, FromDIP(4));
        m_editor = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, FromDIP(wxSize(640, 420)),
                                  wxTE_MULTILINE | wxTE_DONTWRAP);
        m_editor->SetFont(MonoFont());
        right->Add(m_editor, 1, wxEXPAND);
        main->Add(right, 1, wxEXPAND);
        s->Add(main, 1, wxEXPAND | wxALL, FromDIP(12));

        auto* row = new wxBoxSizer(wxHORIZONTAL);
        m_revert = new wxButton(this, wxID_ANY, "Revert");
        m_fix = new wxButton(this, wxID_ANY, "Fix ownership");
        m_fix->SetToolTip("Rewrite the file unchanged, owned by root and not writable by others");
        m_save = new wxButton(this, wxID_ANY, "Save...");
        m_close = new wxButton(this, wxID_CLOSE, "Close");
        row->Add(m_revert, 0, wxRIGHT, FromDIP(6));
        row->Add(m_fix, 0);
        row->AddStretchSpacer();
        row->Add(m_save, 0, wxRIGHT, FromDIP(6));
        row->Add(m_close, 0);
        s->Add(row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(12));
        SetSizerAndFit(s);
        CentreOnParent();

        m_choice->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent& e) {
            int sel = static_cast<int>(e.GetIndex());
            if (sel == m_current) return;
            if (!ConfirmDiscard()) {
                CallAfter([this] { Select(m_current); });   // back to the file being edited
                return;
            }
            Load(sel);
        });
        m_editor->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { UpdateButtons(); });
        m_revert->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Load(m_current); });
        m_save->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Save(false); });
        m_fix->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Save(true); });
        m_close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
        SetEscapeId(wxID_CLOSE);   // Escape presses Close
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& e) {
            if (m_pending && e.CanVeto()) {
                wxMessageBox("Please wait until the file is saved.", "Silk", wxOK, this);
                e.Veto();
                return;
            }
            if (e.CanVeto() && !ConfirmDiscard()) {
                e.Veto();
                return;
            }
            EndModal(wxID_CLOSE);
        });

        if (m_files.empty()) {
            m_title->SetLabel("No configuration files of the installed package managers were found.");
            m_editor->Disable();
            UpdateButtons();
        } else {
            Load(0);     // sets m_current first, so the selection below loads nothing again
            Select(0);
        }
    }

private:
    bool Modified() const { return m_editable && S(m_editor->GetValue()) != m_original; }

    // True when there are no unsaved changes, or the user agrees to lose them.
    bool ConfirmDiscard() {
        if (!Modified()) return true;
        return wxMessageBox("Discard your changes to " + U(m_files[static_cast<size_t>(m_current)].path) + "?",
                            "Tool configuration", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES;
    }

    // Shows file number index in the editor, with its description and any
    // warning (not owned by root, writable by others, shown read-only because
    // unreadable, not UTF-8 or too large).
    void Load(int index) {
        m_current = index;
        const auto& f = m_files[static_cast<size_t>(index)];
        m_title->SetLabelText(U(f.path));
        m_desc->SetLabelText(U(f.description));
        std::ifstream in(f.path, std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        m_original = ss.str();
        wxString text = wxString::FromUTF8(m_original.c_str(), m_original.size());
        m_editable = in.good() || in.eof();
        if (!m_editable) {
            text = "(cannot read this file as your user)";
        } else if (text.empty() && !m_original.empty()) {
            m_editable = false;   // not UTF-8: saving could change characters Silk cannot show
            text = wxString(m_original.c_str(), wxConvISO8859_1);
        } else if (m_original.size() > silk::kMaxConfigSize) {
            m_editable = false;
        }
        m_editor->ChangeValue(text);
        m_editor->SetEditable(m_editable);
        m_editor->SetInsertionPoint(0);

        // owner and permissions
        struct stat st;
        m_needsFix = false;
        wxString owner;
        if (stat(f.path.c_str(), &st) == 0) {
            if (st.st_uid != 0 || st.st_gid != 0) {
                m_needsFix = true;
                owner = "This file is not owned by root: programs running as its owner could change what the "
                        "package manager does as root. Saving makes it root:root.";
            } else if (st.st_mode & 022) {
                m_needsFix = true;
                owner = "This file can be written by other users. Saving removes that permission.";
            }
        }
        if (!m_editable) owner += (owner.empty() ? "" : "\n") + wxString("Shown read-only: not readable, not UTF-8 text, or too large.");
        m_owner->SetLabelText(owner);
        m_owner->Wrap(FromDIP(640));
        Layout();
        UpdateButtons();
    }

    // Enables Save/Revert when the text was changed, Fix ownership when the file
    // needs it; nothing while a request waits for the helper.
    void UpdateButtons() {
        bool modified = Modified();
        m_save->Enable(modified && !m_pending);
        m_revert->Enable(modified && !m_pending);
        m_fix->Enable(m_needsFix && m_editable && !modified && !m_pending);
        m_close->Enable(!m_pending);
        m_choice->Enable(!m_pending);
    }

    // Saves the editor's text (or the unchanged file, to fix its ownership)
    // after showing the diff and any problems.
    void Save(bool fixOnly) {
        if (m_current < 0 || !m_editable) return;
        if (m_frame->IsBusyNow()) {
            wxMessageBox("A package manager is still running; try again when it has finished.", "Silk", wxOK, this);
            return;
        }
        const auto& f = m_files[static_cast<size_t>(m_current)];
        std::string content = fixOnly ? m_original : S(m_editor->GetValue());
        if (!content.empty() && content.back() != '\n') content += '\n';

        wxString problems;
        for (const auto& p : silk::checkConfig(f.path, content)) problems += "Warning: " + U(p) + "\n";
        problems.Trim();
        if (!fixOnly) {
            // diff between the file on disk and the new text, as the user
            char tmpl[] = "/tmp/silk-edit-XXXXXX";
            int fd = mkstemp(tmpl);
            if (fd < 0) return;
            ssize_t ignored = write(fd, content.data(), content.size());
            (void)ignored;
            close(fd);
            std::vector<std::string> diff;
            silk::runAndCapture({"/usr/bin/diff", "-u", f.path, tmpl}, diff);
            unlink(tmpl);
            for (auto& l : diff)   // show the real file name instead of the temporary one
                if (l.rfind("+++ ", 0) == 0) l = "+++ " + f.path + " (new)";
            bool yes = ShowDiff(this, "Save " + U(f.path), diff,
                                "Save these changes? (the old file is kept as " + U(f.path) + ".silk.bak)", problems);
            silk::activity::write("ACTION", "Save " + f.path + (problems.empty() ? "" : " - shown: " + S(problems)) +
                                                " - " + (yes ? "confirmed" : "not saved"));
            if (!yes) return;
        } else if (wxMessageBox("Rewrite " + U(f.path) + " unchanged, owned by root:root and not writable by "
                                "other users?", "Fix ownership", wxYES_NO | wxICON_QUESTION, this) != wxYES) {
            return;
        }
        m_pending = true;
        UpdateButtons();
        int index = m_current;
        m_frame->RunConfigJob("write-config", {f.path, silk::toHex(content)},
                              [this, index](int code, const std::vector<std::string>& out) {
                                  m_pending = false;
                                  if (code != 0) {
                                      wxString msg = "The file was not saved.";
                                      for (const auto& l : out) msg += "\n" + U(l);
                                      wxMessageBox(msg, "Tool configuration", wxOK | wxICON_ERROR, this);
                                      UpdateButtons();
                                      return;
                                  }
                                  Load(index);   // shows the saved file and its new ownership
                              });
    }

    SilkFrame* m_frame;
    std::vector<silk::ToolConfigFile> m_files;
    int m_current = -1;
    std::string m_original;
    bool m_editable = false;
    bool m_needsFix = false;
    bool m_pending = false;
    wxListCtrl* m_choice = nullptr;
    // Selects the file number i in the list on the left.
    void Select(int i) {
        if (i < 0) return;
        m_choice->SetItemState(i, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED,
                               wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
        m_choice->EnsureVisible(i);
    }
    wxStaticText* m_title = nullptr;
    wxStaticText* m_desc = nullptr;
    wxStaticText* m_owner = nullptr;
    wxTextCtrl* m_editor = nullptr;
    wxButton* m_revert = nullptr;
    wxButton* m_fix = nullptr;
    wxButton* m_save = nullptr;
    wxButton* m_close = nullptr;
};

// The package managers' caches (downloads, build directories) with their
// size; the ticked ones are cleaned by the root helper, which reads the
// directories from the tools' configuration itself. Enabled tools' caches
// that contain something are ticked by default.
class CleanCachesDialog : public wxDialog {
public:
    explicit CleanCachesDialog(SilkFrame* frame, std::function<bool(ToolId)> enabled)
        : wxDialog(frame, wxID_ANY, "Clean caches", wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_frame(frame), m_enabled(std::move(enabled)) {
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* intro = new wxStaticText(
            this, wxID_ANY,
            "Downloaded packages and sources, and build directories, are only needed again to reinstall "
            "or rebuild; the package managers download them again when needed. Tick what to delete.");
        intro->Wrap(FromDIP(700));
        s->Add(intro, 0, wxALL, FromDIP(12));
        m_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(720, 200)),
                                wxLC_REPORT | wxLC_HRULES | wxLC_SINGLE_SEL);
        m_list->EnableCheckBoxes(true);
        m_list->AppendColumn("Tool", wxLIST_FORMAT_LEFT, FromDIP(110));
        m_list->AppendColumn("What", wxLIST_FORMAT_LEFT, FromDIP(180));
        m_list->AppendColumn("Location", wxLIST_FORMAT_LEFT, FromDIP(260));
        m_list->AppendColumn("Size", wxLIST_FORMAT_RIGHT, FromDIP(150));
        m_list->Bind(wxEVT_LIST_ITEM_CHECKED, [this](wxListEvent& e) { Tick(e.GetIndex(), true); });
        m_list->Bind(wxEVT_LIST_ITEM_UNCHECKED, [this](wxListEvent& e) { Tick(e.GetIndex(), false); });
        s->Add(m_list, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(12));
        m_total = new wxStaticText(this, wxID_ANY, "");
        s->Add(m_total, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));

        auto* row = new wxBoxSizer(wxHORIZONTAL);
        auto* refresh = new wxButton(this, wxID_ANY, "Refresh sizes");
        m_clean = new wxButton(this, wxID_ANY, "Clean selected");
        m_close = new wxButton(this, wxID_CLOSE, "Close");
        row->Add(refresh, 0);
        row->AddStretchSpacer();
        row->Add(m_clean, 0, wxRIGHT, FromDIP(6));
        row->Add(m_close, 0);
        s->Add(row, 0, wxEXPAND | wxALL, FromDIP(12));
        SetSizerAndFit(s);
        CentreOnParent();

        refresh->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Scan(false); });
        m_clean->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnClean(); });
        m_close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
        SetEscapeId(wxID_CLOSE);   // Escape presses Close
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& e) {
            if (m_pending && e.CanVeto()) {   // a callback still refers to this dialog
                wxMessageBox("Please wait until the cleaning finishes.", "Silk", wxOK, this);
                e.Veto();
                return;
            }
            EndModal(wxID_CLOSE);
        });
        Scan(true);
    }

private:
    // Re-measures the caches; on the first scan, ticks the default ones.
    void Scan(bool first) {
        wxBusyCursor busy;
        std::set<std::string> ticked;
        for (size_t i = 0; i < m_caches.size(); ++i)
            if (m_checked[i]) ticked.insert(silk::cacheKindName(m_caches[i].kind));
        m_caches = silk::findCaches();
        m_checked.assign(m_caches.size(), false);
        m_list->DeleteAllItems();
        for (size_t i = 0; i < m_caches.size(); ++i) {
            const auto& c = m_caches[i];
            long item = m_list->InsertItem(static_cast<long>(i), silk::toolName(c.tool));
            m_list->SetItem(item, 1, U(c.what));
            m_list->SetItem(item, 2, U(c.dir));
            wxString size = c.bytes ? U(silk::humanSize(c.bytes)) + wxString::Format(" (%zu files)", c.files)
                                    : wxString("empty");
            if (!c.complete) size = "at least " + size;
            m_list->SetItem(item, 3, size);
            bool on = first ? (c.bytes > 0 && m_enabled(c.tool)) : ticked.count(silk::cacheKindName(c.kind)) > 0;
            m_checked[i] = on;
            if (on) m_list->CheckItem(item, true);
        }
        UpdateTotal();
    }
    // Records the tick of cache number item and updates the total.
    void Tick(long item, bool on) {
        if (item >= 0 && static_cast<size_t>(item) < m_checked.size()) m_checked[static_cast<size_t>(item)] = on;
        UpdateTotal();
    }
    // The total size of the ticked caches, in bytes.
    std::uint64_t SelectedBytes() const {
        std::uint64_t total = 0;
        for (size_t i = 0; i < m_caches.size(); ++i)
            if (m_checked[i]) total += m_caches[i].bytes;
        return total;
    }
    // Shows the selected total; Clean is enabled when something is ticked.
    void UpdateTotal() {
        m_total->SetLabel("Selected: " + U(silk::humanSize(SelectedBytes())));
        bool any = std::find(m_checked.begin(), m_checked.end(), true) != m_checked.end();
        m_clean->Enable(any && !m_pending);
        m_close->Enable(!m_pending);
    }
    // Asks for confirmation, then empties the ticked caches through the helper
    // (one clean-cache request each) and rescans their sizes.
    void OnClean() {
        if (m_frame->IsBusyNow()) {
            wxMessageBox("A package manager is still running; try again when it has finished.", "Silk", wxOK, this);
            return;
        }
        std::vector<std::string> kinds;
        wxString msg = "Delete the contents of these caches?\n\n";
        for (size_t i = 0; i < m_caches.size(); ++i) {
            if (!m_checked[i]) continue;
            const auto& c = m_caches[i];
            kinds.push_back(silk::cacheKindName(c.kind));
            msg += wxString::Format("%s: %s in %s (%s)\n", silk::toolName(c.tool), U(c.what), U(c.dir),
                                    U(silk::humanSize(c.bytes)));
        }
        if (kinds.empty()) return;
        if (wxMessageBox(msg, "Clean caches", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;
        std::uint64_t before = SelectedBytes();
        m_pending = true;
        UpdateTotal();
        m_frame->RunConfigJob("clean-cache", kinds, [this, before](int code, const std::vector<std::string>&) {
            m_pending = false;
            Scan(false);
            std::uint64_t after = SelectedBytes();
            wxString done = "Freed " + U(silk::humanSize(before > after ? before - after : 0)) + ".";
            if (code != 0) done += "\nNot everything could be cleaned; see the log.";
            wxMessageBox(done, "Clean caches", wxOK | (code ? wxICON_WARNING : wxICON_INFORMATION), this);
        });
    }

    SilkFrame* m_frame;
    std::function<bool(ToolId)> m_enabled;
    std::vector<silk::CacheInfo> m_caches;
    std::vector<bool> m_checked;
    wxListCtrl* m_list = nullptr;
    wxStaticText* m_total = nullptr;
    wxButton* m_clean = nullptr;
    wxButton* m_close = nullptr;
    bool m_pending = false;
};

// ============================================================== missing libraries

// File > Missing libraries: the installed programs and libraries that need a
// shared library nothing on the system provides, with what would fix each
// one. Plugins and modules (which fail only when used, and in bundled
// programs often need things that are optional) are hidden unless asked for.
class MissingLibsDialog : public wxDialog {
public:
    // open is called with the name of a package clicked in the list.
    MissingLibsDialog(wxWindow* parent, OpenPackageFn open)
        : wxDialog(parent, wxID_ANY, "Missing libraries", wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_target(std::make_shared<AsyncTarget>(this)) {
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* intro = new wxStaticText(
            this, wxID_ANY,
            "Installed programs and libraries that need a shared library nothing on the system provides: "
            "they fail to start or to load. This happens when a library is upgraded to a new version "
            "(rebuild what needs it) or removed. Only shared libraries are checked.");
        intro->Wrap(FromDIP(960));
        s->Add(intro, 0, wxALL, FromDIP(12));
        m_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(980, 300)),
                                wxLC_REPORT | wxLC_HRULES | wxLC_SINGLE_SEL);
        m_list->AppendColumn("Package", wxLIST_FORMAT_LEFT, FromDIP(190));
        m_list->AppendColumn("File", wxLIST_FORMAT_LEFT, FromDIP(210));
        m_list->AppendColumn("Needs", wxLIST_FORMAT_LEFT, FromDIP(130));
        m_list->AppendColumn("What to do", wxLIST_FORMAT_LEFT, FromDIP(440));
        m_resort = MakeSortable(m_list);   // click a heading
        LinkRows(m_list, [this, open](long item) {   // click a package: its information
            silk::PkgId p;
            if (!silk::splitPackage(S(m_list->GetItemText(item, 0)), p)) return;
            CallAfter([open, name = p.name] { open(name); });   // after the click is handled
        });
        s->Add(m_list, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(12));
        m_plugins = new wxCheckBox(this, wxID_ANY, "Show plugins and modules");
        s->Add(m_plugins, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));
        m_info = new wxStaticText(this, wxID_ANY, "");
        s->Add(m_info, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(12));

        auto* row = new wxBoxSizer(wxHORIZONTAL);
        m_again = new wxButton(this, wxID_ANY, "Check again");
        auto* close = new wxButton(this, wxID_CLOSE, "Close");
        row->Add(m_again, 0);
        row->AddStretchSpacer();
        row->Add(close, 0);
        s->Add(row, 0, wxEXPAND | wxALL, FromDIP(12));
        SetSizerAndFit(s);
        CentreOnParent();

        m_plugins->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Fill(); });
        m_again->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Start(); });
        // Not modal (package information windows opened from it can be used):
        // Close, Escape and the title bar's close destroy it
        close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Destroy(); });
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Destroy(); });
        SetEscapeId(wxID_CLOSE);
        Start();
    }
    ~MissingLibsDialog() override { m_target->Detach(); }

private:
    // Starts a check in the background; Fill shows its result.
    void Start() {
        m_again->Disable();
        m_list->DeleteAllItems();
        m_info->SetLabel("Checking the installed programs and libraries...");
        silk::activity::write("ACTION", "Check for missing libraries");
        BuildLibIndexInBackground(m_target, [this](LibIndexPtr index) {
            m_result = index->check;
            m_again->Enable();
            Fill();
        });
    }

    // Shows the result: the problems (plugins only when ticked) and a summary.
    void Fill() {
        m_list->DeleteAllItems();
        size_t plugins = 0, shown = 0;
        std::set<std::string> packages;
        for (const auto& m : m_result.missing) {
            if (m.plugin) ++plugins;
            if (m.plugin && !m_plugins->GetValue()) continue;
            if (!m.plugin) packages.insert(m.package);
            long item = m_list->InsertItem(static_cast<long>(shown++), U(m.package));
            m_list->SetItem(item, 1, U(m.file));
            m_list->SetItem(item, 2, U(m.library));
            m_list->SetItem(item, 3, U(silk::fixText(m)));
        }
        m_resort();   // in the order the user chose, if any
        m_plugins->SetLabel(wxString::Format("Show plugins and modules (%zu)", plugins));
        wxString info = wxString::Format("%zu files checked. ", m_result.filesChecked);
        size_t main = m_result.missing.size() - plugins;
        if (main == 0) info += "No program or library is missing anything.";
        else info += wxString::Format("%zu package(s) with missing libraries.", packages.size());
        if (plugins) info += wxString::Format(" %zu plugin(s) or module(s) need libraries that are not installed; "
                                              "they only fail when they are used.", plugins);
        if (!m_result.haveFileLists)
            info += "\nslackpkg's file lists are not there, so Silk cannot tell which Slackware package has a "
                    "library: they are downloaded by \"slackpkg update\".";
        m_info->SetLabelText(info);
        m_info->Wrap(FromDIP(960));
        Layout();
    }

    std::shared_ptr<AsyncTarget> m_target;
    silk::LibCheckResult m_result;
    wxListCtrl* m_list = nullptr;
    std::function<void()> m_resort;   // sorts the list again after Fill
    wxCheckBox* m_plugins = nullptr;
    wxStaticText* m_info = nullptr;
    wxButton* m_again = nullptr;
};

void SilkFrame::ShowMissingLibs() {
    if (m_libsWindow) {
        m_libsWindow->Raise();
        return;
    }
    auto* dlg = new MissingLibsDialog(this, [this](const std::string& name) {
        PkgRow r;
        r.name = name;
        ShowPackageInfo(r);
    });
    m_libsWindow = dlg;
    dlg->Show();
}

bool SilkFrame::ToolEnabled(ToolId id) const {
    for (const auto& t : m_tools)
        if (t.id == id) return t.enabled;
    return false;
}

size_t SilkFrame::ToolRank(ToolId id) const {
    for (size_t i = 0; i < m_tools.size(); ++i)
        if (m_tools[i].id == id) return i;
    return m_tools.size();
}

// ------------------------------------------------------------ tray icon

void SilkFrame::ShowFromTray() {
    // Shown first, then restored: a window that is not shown cannot be
    // restored, and Silk's idea of "minimized" can be out of date (the
    // window manager minimizes it), so it is always restored. GTK's
    // "present" restores it too and brings it to the front; it is given
    // the current time, as a tray menu click has no GTK event, and window
    // managers that prevent focus stealing (KWin) ignore a request
    // without one.
    Show();
    Iconize(false);
    GtkWindow* win = GTK_WINDOW(GetHandle());
    guint32 when = GDK_CURRENT_TIME;
#ifdef GDK_WINDOWING_X11
    GdkWindow* gw = gtk_widget_get_window(GTK_WIDGET(win));
    GType x11 = g_type_from_name("GdkX11Window");
    if (gw && x11 && G_TYPE_CHECK_INSTANCE_TYPE(gw, x11)) when = gdk_x11_get_server_time(gw);
#endif
    gtk_window_present_with_time(win, when);
    Raise();
}

void SilkFrame::TrayCheck() { StartUpdateCheck(true); }

void SilkFrame::QuitFromTray() {
    // after the tray's menu handler returns: closing deletes the tray icon
    CallAfter([this] {
        m_quitting = true;
        if (!Close()) m_quitting = false;   // the user chose not to interrupt a running job
    });
}

void SilkFrame::DropTray() {
    if (!m_tray) return;
    m_tray->RemoveIcon();
    // Deleted now, not later (Destroy): a new icon takes the same D-Bus
    // path, which the old one gives up only when it is gone. wxWidgets then
    // also removes the icon's file and tries to remove ~/.cache/silk; when
    // that folder is not empty (another Silk runs, or a crash left a file)
    // it would show an error dialog, which here means nothing.
    {
        wxLogNull quiet;
        delete m_tray;
    }
    m_tray = nullptr;
}

void SilkFrame::UpdateTray() {
    if (!m_trayOn || !wxTaskBarIcon::IsAvailable()) {
        if (m_tray) {
            DropTray();
            if (!IsShown()) Show();   // never left without a window or an icon
        }
        return;
    }
    if (!m_tray) m_tray = new SilkTray(this);
    size_t n = m_updates ? m_updates->RowCount() : 0;
    wxString tip;
    if (m_checkRunning) tip = "Checking for updates...";
    else if (m_checkFailed) tip = "The last update check failed (see the log)";
    else if (!m_checked) tip = "Updates not checked yet";
    else if (n == 0) tip = "No updates";
    else {
        tip = wxString::Format("%zu update%s available", n, n == 1 ? "" : "s");
        size_t sec = m_updates->SecurityCount(false);
        if (sec) tip += wxString::Format(", %zu security fix%s", sec, sec == 1 ? "" : "es");
    }
    m_tray->Set(n > 0, tip, m_busy);
}

void SilkFrame::WatchTrayHost() {
    m_sessionBus = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr);
    if (!m_sessionBus) return;
    m_trayHostWatch = g_dbus_connection_signal_subscribe(
        m_sessionBus, nullptr, "org.kde.StatusNotifierWatcher", "StatusNotifierHostRegistered",
        "/StatusNotifierWatcher", nullptr, G_DBUS_SIGNAL_FLAGS_NONE,
        [](GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar*, GVariant*, gpointer self) {
            auto* frame = static_cast<SilkFrame*>(self);
            frame->CallAfter([frame] { frame->RecreateTray(); });
        },
        this, nullptr);
}

void SilkFrame::RecreateTray() {
    if (!m_tray) return;
    DropTray();
    UpdateTray();
}

bool SilkFrame::CanCheckInBackground(wxString& why) {
    if ((m_helper && m_helperReady && !m_helperCheckOnly) || geteuid() == 0) return true;
    // pkexec starts "silk --helper-check" without a password only with
    // Silk's polkit action for exactly this program
    char self[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0) {
        why = "the path of this program is unknown";
        return false;
    }
    self[n] = '\0';
    std::ifstream f("/usr/share/polkit-1/actions/io.github.antonioleal.silk.policy");
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string policy = ss.str();
    size_t check = policy.find("io.github.antonioleal.silk.check");
    if (check == std::string::npos || policy.find(">" + std::string(self) + "</annotate>", check) == std::string::npos) {
        why = wxString::Format("Silk's polkit policy for %s, with its update check action, is not installed "
                               "(install Silk to /usr)", self);
        return false;
    }
    return true;
}

void SilkFrame::AutoCheckTick() {
    if (!m_tray || !m_autoCheck || m_busy) return;
    time_t now = time(nullptr);
    if (now - m_startTime < 120) return;                // let the network come up after login
    if (now - m_lastAutoCheck < m_autoHours * 3600LL) return;
    if (now - m_lastAutoAttempt < 3600) return;         // could not start: try again in an hour
    if (m_updates->CheckedCount() > 0) return;          // the user is choosing updates: not now
    if (!StartUpdateCheck(true)) m_lastAutoAttempt = now;
}

// Help > Using Silk: an index of topics on the left, the selected topic on
// the right. The text is in helptext.cpp. Not modal, so it can stay open
// next to the main window.
class HelpDialog : public wxDialog {
public:
    explicit HelpDialog(wxWindow* parent)
        : wxDialog(parent, wxID_ANY, "Using Silk", wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX) {
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* main = new wxBoxSizer(wxHORIZONTAL);
        m_index = new wxListBox(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(230, -1)));
        for (const auto& t : silk::helpTopics()) m_index->Append(t.title);
        m_page = new wxHtmlWindow(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(640, 520)));
        // links open in the browser
        m_page->Bind(wxEVT_HTML_LINK_CLICKED,
                     [](wxHtmlLinkEvent& e) { wxLaunchDefaultBrowser(e.GetLinkInfo().GetHref()); });
        main->Add(m_index, 0, wxEXPAND | wxRIGHT, FromDIP(8));
        main->Add(m_page, 1, wxEXPAND);
        s->Add(main, 1, wxEXPAND | wxALL, FromDIP(12));
        s->Add(CreateStdDialogButtonSizer(wxCLOSE), 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(12));
        Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Hide(); }, wxID_CLOSE);
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Hide(); });
        m_index->Bind(wxEVT_LISTBOX, [this](wxCommandEvent&) { ShowTopic(m_index->GetSelection()); });
        SetSizerAndFit(s);
        CentreOnParent();
        m_index->SetSelection(0);
        ShowTopic(0);
    }

    // The topic shown.
    int Topic() const { return m_index->GetSelection(); }

    // Shows help topic number topic (index into helpTopics()).
    void ShowTopic(int topic) {
        const auto& topics = silk::helpTopics();
        if (topic < 0 || static_cast<size_t>(topic) >= topics.size()) return;
        m_index->SetSelection(topic);
        // wxHtmlWindow draws black on white unless told otherwise
        auto html = [](wxSystemColour c) { return wxSystemSettings::GetColour(c).GetAsString(wxC2S_HTML_SYNTAX); };
        m_page->SetHTMLBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW));
        m_page->SetPage("<body bgcolor=\"" + html(wxSYS_COLOUR_WINDOW) + "\" text=\"" + html(wxSYS_COLOUR_WINDOWTEXT) +
                        "\" link=\"" + HueColour(Hue::Hunk).GetAsString(wxC2S_HTML_SYNTAX) + "\">" +
                        wxString::FromUTF8(topics[static_cast<size_t>(topic)].html) + "</body>");
    }

private:
    wxListBox* m_index = nullptr;
    wxHtmlWindow* m_page = nullptr;
};

void SilkFrame::ShowHelp() {
    if (!m_help) m_help = new HelpDialog(this);
    else static_cast<HelpDialog*>(m_help)->ShowTopic(static_cast<HelpDialog*>(m_help)->Topic());   // colours may have changed
    m_help->Show();
    m_help->Raise();
}

// ------------------------------------------------------------ installing package managers

void SilkFrame::OfferMissingTools() {
    // slackpkg and sbopkg are installed from a package file; only those this
    // system lacks and Silk has a package for are offered
    bool slackpkg = !silk::toolAvailable(ToolId::Slackpkg) && silk::toolPackage("slackpkg");
    bool sbopkg = !silk::toolAvailable(ToolId::Sbopkg);
    if (!slackpkg && !sbopkg) return;
    wxString text, label;
    if (slackpkg && sbopkg) {
        text = "slackpkg and sbopkg are not installed. With slackpkg, Silk can install and upgrade "
               "Slackware's own packages; with sbopkg, it can build and install the SlackBuilds of "
               "SlackBuilds.org.\n\nDownload and install them now? slackpkg comes from "
               "mirrors.slackware.com and sbopkg from github.com/sbopkg; each is checked before it "
               "is installed.";
        label = "Install both";
    } else if (slackpkg) {
        text = "slackpkg is not installed. With it, Silk can install and upgrade Slackware's own "
               "packages.\n\nDownload and install slackpkg now? Its package comes from "
               "mirrors.slackware.com and is checked before it is installed.";
        label = "Install slackpkg";
    } else {
        text = "sbopkg is not installed. With it, Silk can build and install the SlackBuilds of "
               "SlackBuilds.org.\n\nDownload and install sbopkg now? Its release package is "
               "downloaded from github.com/sbopkg and checked before it is installed.";
        label = "Install sbopkg";
    }
    wxMessageDialog ask(this, text + "\n\nYou can also do this later with File > Install package managers.",
                        "Welcome to Silk", wxYES_NO | wxYES_DEFAULT | wxICON_QUESTION);
    ask.SetYesNoLabels(label, "Not now");
    if (ask.ShowModal() == wxID_YES) InstallTools(slackpkg, sbopkg, false, false);
}

void SilkFrame::ChooseToolsToInstall() {
    if (m_busy) {
        wxMessageBox("Please wait until the running task ends.", "Silk", wxOK | wxICON_INFORMATION, this);
        return;
    }
    enum { kSlackpkg, kSbopkg, kSlaptGet, kSlaptSrc, kCount };
    const ToolId ids[kCount] = {ToolId::Slackpkg, ToolId::Sbopkg, ToolId::SlaptGet, ToolId::SlaptSrc};
    const bool haveSlackpkg = silk::toolPackage("slackpkg") != nullptr;
    const wxString what[kCount] = {haveSlackpkg ? "Slackware's package from mirrors.slackware.com, checked before it is installed"
                                                : "Silk has no slackpkg package for this Slackware release",
                                   "release package from github.com/sbopkg, checked before it is installed",
                                   "built from SlackBuilds.org with sbopkg",
                                   "built from SlackBuilds.org with sbopkg; needs slapt-get"};
    wxDialog dlg(this, wxID_ANY, "Install package managers");
    auto* s = new wxBoxSizer(wxVERTICAL);
    s->Add(new wxStaticText(&dlg, wxID_ANY, "Choose the package managers to install:"), 0, wxALL, FromDIP(12));
    wxCheckBox* box[kCount];
    bool installed[kCount];
    for (int i = 0; i < kCount; ++i) {
        std::string ver = silk::installedToolVersion(ids[i], m_installedMap);
        installed[i] = !ver.empty();
        box[i] = new wxCheckBox(&dlg, wxID_ANY, silk::toolName(ids[i]));
        auto* note = PlainText(&dlg, installed[i] ? "installed (" + U(ver) + ")" : what[i]);
        note->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        s->Add(box[i], 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));
        s->Add(note, 0, wxLEFT | wxRIGHT, FromDIP(36));
        if (installed[i]) {
            box[i]->SetValue(true);
            box[i]->Disable();
        }
    }
    if (!installed[kSlackpkg] && !haveSlackpkg) box[kSlackpkg]->Disable();
    // What a choice needs: slapt-src needs slapt-get, and both are built with
    // sbopkg; what is needed is ticked and cannot be unticked.
    auto update = [&] {
        bool src = box[kSlaptSrc]->GetValue() && !installed[kSlaptSrc];
        bool get = (box[kSlaptGet]->GetValue() || src) && !installed[kSlaptGet];
        if (!installed[kSlaptGet]) {
            if (src) box[kSlaptGet]->SetValue(true);
            box[kSlaptGet]->Enable(!src);
        }
        if (!installed[kSbopkg]) {
            bool needed = get || src;
            if (needed) box[kSbopkg]->SetValue(true);
            box[kSbopkg]->Enable(!needed);
        }
    };
    for (auto* b : box) b->Bind(wxEVT_CHECKBOX, [&](wxCommandEvent&) { update(); });
    auto* buttons = dlg.CreateStdDialogButtonSizer(wxOK | wxCANCEL);
    auto* ok = static_cast<wxButton*>(dlg.FindWindow(wxID_OK));
    ok->SetLabel("Install");
    s->Add(buttons, 0, wxEXPAND | wxALL, FromDIP(12));
    dlg.SetSizerAndFit(s);
    dlg.CentreOnParent();
    bool any = false;
    for (int i = 0; i < kCount; ++i) any |= box[i]->IsEnabled();
    if (!any) ok->Disable();
    if (dlg.ShowModal() != wxID_OK) return;
    bool want[kCount];
    for (int i = 0; i < kCount; ++i) want[i] = box[i]->GetValue() && !installed[i];
    if (want[kSlackpkg] || want[kSbopkg] || want[kSlaptGet] || want[kSlaptSrc])
        InstallTools(want[kSlackpkg], want[kSbopkg], want[kSlaptGet], want[kSlaptSrc]);
}

void SilkFrame::InstallTools(bool slackpkg, bool sbopkg, bool slaptGet, bool slaptSrc) {
    // slapt-src needs slapt-get; both are built with sbopkg
    if (slaptSrc && !silk::toolAvailable(ToolId::SlaptGet)) slaptGet = true;
    if ((slaptGet || slaptSrc) && !silk::toolAvailable(ToolId::Sbopkg)) sbopkg = true;
    const bool sync = (slaptGet || slaptSrc) && (sbopkg || silk::readSbopkgRepo().empty());
    const silk::ToolPackage* slackpkgPackage = slackpkg ? silk::toolPackage("slackpkg") : nullptr;
    if (slackpkg && !slackpkgPackage) {
        wxMessageBox("Silk has no slackpkg package for this Slackware release.", "Install package managers",
                     wxOK | wxICON_INFORMATION, this);
        return;
    }

    wxString steps;
    if (slackpkg) steps += "- download " + U(slackpkgPackage->url) + ", check its SHA-256 and install it\n";
    if (sbopkg) steps += "- download " + U(silk::toolPackage("sbopkg")->url) + ", check its SHA-256 and install it\n";
    if (sync) steps += "- download sbopkg's copy of SlackBuilds.org (sbopkg -r)\n";
    if (slaptGet) steps += "- build and install slapt-get with sbopkg\n";
    if (slaptSrc) steps += "- build and install slapt-src with sbopkg\n";
    if (wxMessageBox("Silk will:\n\n" + steps + "\nContinue?", "Install package managers",
                     wxYES_NO | wxICON_QUESTION, this) != wxYES)
        return;
    if (!OtherToolsAllowed(false)) return;
    silk::activity::write("ACTION", "Install package managers:" + std::string(slackpkg ? " slackpkg" : "") +
                                        (sbopkg ? " sbopkg" : "") + (slaptGet ? " slapt-get" : "") +
                                        (slaptSrc ? " slapt-src" : ""));

    // Each step must have worked before the next runs: the tool is checked to
    // be there (whatever the exit code), and the rest is dropped if it is not.
    auto checked = [this](ToolId tool) {
        return [this, tool](Job& j) {
            bool ok = j.action == "refresh" ? j.code == 0 && !silk::readSbopkgRepo().empty()
                                            : silk::toolAvailable(tool);
            if (!ok) {
                m_queue.clear();
                m_batchNotes.push_back(wxString::Format("Installing %s did not work: see the log.",
                                                        j.action == "refresh" ? "sbopkg's SlackBuild list"
                                                                              : wxString(silk::toolName(tool))));
                return;
            }
            m_missingNoted.erase(tool);
            for (auto& t : m_tools)
                if (t.id == tool) t.enabled = true;   // an installed manager is used
            SaveConfig();
            UpdateStatusBar();
            if (tool == ToolId::Slackpkg)
                Log("slackpkg installed. Enable one mirror in /etc/slackpkg/mirrors (File > Tool "
                    "configuration), then run 'slackpkg update gpg' as root once and refresh.\n",
                    LogInfo);
            if (tool == ToolId::SlaptGet && j.action == "install")
                Log("slapt-get installed. Check the package source (SOURCE=) in /etc/slapt-get/slapt-getrc: "
                    "File > Tool configuration.\n",
                    LogInfo);
        };
    };
    if (slackpkg) {
        Job j(ToolId::Pkgtools, "install-tool", {"slackpkg"});
        j.modifiesSystem = true;
        j.onDone = checked(ToolId::Slackpkg);
        Enqueue(std::move(j));
    }
    if (sbopkg) {
        Job j(ToolId::Pkgtools, "install-tool", {"sbopkg"});
        j.modifiesSystem = true;
        j.onDone = checked(ToolId::Sbopkg);
        Enqueue(std::move(j));
    }
    if (sync) {
        Job j(ToolId::Sbopkg, "refresh");
        j.onDone = checked(ToolId::Sbopkg);
        Enqueue(std::move(j));
    }
    for (ToolId t : {ToolId::SlaptGet, ToolId::SlaptSrc}) {
        if (!(t == ToolId::SlaptGet ? slaptGet : slaptSrc)) continue;
        Job j(ToolId::Sbopkg, "install", {silk::toolName(t)});
        j.modifiesSystem = true;
        j.onDone = checked(t);
        Enqueue(std::move(j));
    }
}

void SilkFrame::EditToolConfig() {
    ToolConfigDialog dlg(this);
    dlg.ShowModal();
}

void SilkFrame::CleanCaches() {
    CleanCachesDialog dlg(this, [this](ToolId id) { return ToolEnabled(id); });
    dlg.ShowModal();
}

void SilkFrame::ReviewNewConfigs() {
    NewConfigDialog dlg(this);
    dlg.ShowModal();
}

#ifdef __WXGTK__
// GTK "event" signal of the log's text view: for a wheel turn with Ctrl
// held, change the font size and stop GTK from scrolling; everything else
// goes on as usual. Touchpads send
// many small "smooth" steps: they are added up, one point per whole step.
gboolean OnLogScroll(GtkWidget*, GdkEvent* event, gpointer data) {
    if (event->type != GDK_SCROLL) return FALSE;
    auto* frame = static_cast<SilkFrame*>(data);
    GtkWidget* target = gtk_get_event_widget(event);   // only wheel turns over the log
    if (!target || !frame->IsLogWidget(target)) return FALSE;
    GdkEventScroll* ev = &event->scroll;
    if (!(ev->state & GDK_CONTROL_MASK)) return FALSE;
    static double pending = 0;
    int step = 0;
    if (ev->direction == GDK_SCROLL_UP) step = 1;
    else if (ev->direction == GDK_SCROLL_DOWN) step = -1;
    else if (ev->direction == GDK_SCROLL_SMOOTH) {
        pending -= ev->delta_y;   // negative delta_y = away from the user = larger
        if (pending >= 1) step = 1;
        else if (pending <= -1) step = -1;
        if (step) pending = 0;
    }
    if (step) frame->ZoomLog(step);
    return TRUE;
}

// GTK "value-changed" signal of the log's vertical scroll position.
void OnLogValueChanged(GtkAdjustment* a, gpointer data) { static_cast<SilkFrame*>(data)->OnLogMoved(a); }
#endif

SilkFrame::SilkFrame()
    : wxFrame(nullptr, wxID_ANY, "Silk", wxDefaultPosition, wxDefaultSize), m_timer(this),
      m_async(std::make_shared<AsyncTarget>(this)) {
    m_firstRun = !wxFileExists(U(silk::configPath()));
    LoadConfig();

    wxIconBundle icons;
    for (int size : {16, 32, 48, 64, 128, 256}) {
        wxIcon icon;
        icon.CopyFromBitmap(Logo(size));
        icons.AddIcon(icon);
    }
    SetIcons(icons);

    // menu
    auto* file = new wxMenu;
    file->Append(wxID_PREFERENCES, "&Preferences...\tF2");
    file->Append(ID_TOOLCONFIG, "&Tool configuration...\tF3");
    file->Append(ID_INSTALLTOOLS, "&Install package managers...\tF4");
    file->Append(ID_CLEANCACHES, "C&lean caches...\tF5");
    file->Append(ID_NEWCONFIGS, "&Configuration files (.new)...\tF6");
    file->Append(ID_LIBCHECK, "&Missing libraries...\tF7");
    file->AppendSeparator();
    file->Append(wxID_EXIT, "&Quit\tCtrl+Q");
    auto* help = new wxMenu;
    help->Append(wxID_HELP, "&Using Silk\tF1");
    help->AppendSeparator();
    help->Append(wxID_ABOUT, "&About Silk");
    auto* bar = new wxMenuBar;
    bar->Append(file, "&File");
    bar->Append(help, "&Help");
    SetMenuBar(bar);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { OnPreferences(); }, wxID_PREFERENCES);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { ReviewNewConfigs(); }, ID_NEWCONFIGS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { CleanCaches(); }, ID_CLEANCACHES);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { EditToolConfig(); }, ID_TOOLCONFIG);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { ChooseToolsToInstall(); }, ID_INSTALLTOOLS);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { ShowMissingLibs(); }, ID_LIBCHECK);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { ShowHelp(); }, wxID_HELP);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) {
        m_quitting = true;   // with the tray icon, closing the window only hides it
        if (!Close()) m_quitting = false;
    }, wxID_EXIT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) {
        AboutDialog dlg(this, m_installedMap);
        dlg.ShowModal();
    }, wxID_ABOUT);

    // layout: notebook on top, log below
    auto* split = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                       wxSP_LIVE_UPDATE | wxSP_3D);
    split->SetMinimumPaneSize(FromDIP(80));

    m_book = new wxNotebook(split, wxID_ANY);
    m_book->AddPage(MakeDistroPage(m_book), "Slackware");
    m_updatesPage = MakeUpdatesPage(m_book);
    m_book->AddPage(m_updatesPage, "Updates");
    m_book->AddPage(MakeSearchPage(m_book), "Search && Install");
    m_book->AddPage(MakeInstalledPage(m_book), "Installed");
    m_book->SetSelection(static_cast<size_t>(m_book->FindPage(m_updatesPage)));   // start on Updates
    // Alt+1 ... Alt+4 show the tabs, from Slackware to Installed
    {
        wxAcceleratorEntry keys[4];
        for (int i = 0; i < 4; ++i) {
            keys[i].Set(wxACCEL_ALT, '1' + i, ID_TAB1 + i);
            Bind(wxEVT_MENU, [this, i](wxCommandEvent&) {
                if (static_cast<size_t>(i) < m_book->GetPageCount()) m_book->SetSelection(static_cast<size_t>(i));
            }, ID_TAB1 + i);
        }
        SetAcceleratorTable(wxAcceleratorTable(4, keys));
    }

    auto* logPanel = new wxPanel(split);
    auto* ls = new wxBoxSizer(wxVERTICAL);
    auto* row = new wxBoxSizer(wxHORIZONTAL);
    m_gauge = new wxGauge(logPanel, wxID_ANY, 100, wxDefaultPosition, FromDIP(wxSize(140, -1)));
#ifdef __WXGTK__
    {
        // The theme draws the bar thin (Breeze 6 px, Adwaita less): make the
        // block that moves while a job runs easier to see. Above the dark
        // theme that dark mode adds (USER + 1, see ApplyDarkMode), which
        // brings the theme's own height back.
        GtkCssProvider* css = gtk_css_provider_new();
        gtk_css_provider_load_from_data(
            css, "progressbar.horizontal trough, progressbar.horizontal progress { min-height: 12px; }", -1, nullptr);
        GtkWidget* bar = GTK_WIDGET(m_gauge->GetHandle());
        gtk_style_context_add_provider(gtk_widget_get_style_context(bar), GTK_STYLE_PROVIDER(css),
                                       GTK_STYLE_PROVIDER_PRIORITY_USER + 2);   // also reaches its trough and progress
        g_object_unref(css);
        m_gauge->InvalidateBestSize();   // its height was measured with the theme's size
        m_gauge->SetInitialSize(FromDIP(wxSize(140, -1)));
    }
#endif
    m_jobText = new wxStaticText(logPanel, wxID_ANY, "Ready");
    m_cancel = new wxButton(logPanel, wxID_ANY, "Cancel");
    m_cancel->Disable();
    auto* clear = new wxButton(logPanel, wxID_ANY, "Clear log");
    row->Add(m_gauge, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(8));
    row->Add(m_jobText, 1, wxALIGN_CENTER_VERTICAL);
    row->Add(m_cancel, 0, wxLEFT, FromDIP(6));
    row->Add(clear, 0, wxLEFT, FromDIP(6));
    m_log = new wxTextCtrl(logPanel, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                           wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxTE_DONTWRAP);
    m_log->SetFont(MonoFont());
#ifdef __WXGTK__
    // GTK's multi-line text view handles the wheel itself (it scrolls), so
    // wxWidgets reports no wheel events for it: catch Ctrl + wheel on the GTK
    // widget, before it scrolls.
    // GTK's multi-line text view handles the wheel itself, so wxWidgets
    // reports no wheel events for it: catch Ctrl + wheel on the GTK widget.
    m_logGtk = GTK_WIDGET(m_log->GetHandle());
    // The wheel events reach the text view inside the control's scrolled
    // window, where an earlier "scroll-event" handler consumes them; the
    // generic "event" signal is emitted before it.
    if (GTK_IS_BIN(m_logGtk) && gtk_bin_get_child(GTK_BIN(m_logGtk)))
        g_signal_connect(gtk_bin_get_child(GTK_BIN(m_logGtk)), "event", G_CALLBACK(OnLogScroll), this);
    // Without a visible cursor, the arrow keys scroll the log by one line
    // (with one, they move the cursor and the view only follows it at the
    // edges); the mouse still selects text to copy.
    if (GTK_IS_BIN(m_logGtk) && GTK_IS_TEXT_VIEW(gtk_bin_get_child(GTK_BIN(m_logGtk))))
        gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(gtk_bin_get_child(GTK_BIN(m_logGtk))), FALSE);
    if (GTK_IS_SCROLLED_WINDOW(m_logGtk))
        g_signal_connect(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(m_logGtk)), "value-changed",
                         G_CALLBACK(OnLogValueChanged), this);
#else
    m_log->Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent& e) {
        if (!e.ControlDown()) {
            e.Skip();
            return;
        }
        ZoomLog(e.GetWheelRotation() > 0 ? 1 : -1);
    });
#endif
    ls->Add(row, 0, wxEXPAND | wxALL, FromDIP(4));
    ls->Add(m_log, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(4));
    logPanel->SetSizer(ls);
    m_cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnCancel(); });
    clear->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        m_pendingLog.clear();
        m_logSpans.clear();
        m_log->Clear();
        m_logFollow = true;
    });

    split->SplitHorizontally(m_book, logPanel, -FromDIP(230));
    split->SetSashGravity(0.65);

    CreateStatusBar();
    UpdateStatusBar();
    // Default size, kept within the screen's work area
    wxSize size = FromDIP(wxSize(1200, 860));
    wxRect work = wxGetClientDisplayRect();
    size.x = std::min(size.x, work.width - 40);
    size.y = std::min(size.y, work.height - 40);
    SetSize(size);
    Centre();

    Bind(wxEVT_CLOSE_WINDOW, &SilkFrame::OnClose, this);
    Bind(wxEVT_TIMER, &SilkFrame::OnTimer, this);
    m_timer.Start(100);

    ReloadInstalled();
    LogSession();
    WarnToolVersions();
    RefreshLibIndex(false);
    Log("Silk ready. Administrator privileges are requested (once) when the first "
        "package manager runs.\n", LogInfo);
    m_startTime = time(nullptr);
    WatchTrayHost();
    UpdateTray();
    if (m_firstRun) {
        SaveConfig();   // the question below is asked only once, whatever the answer
        CallAfter([this] { OfferMissingTools(); });
    }
}

// ------------------------------------------------------------ configuration

void SilkFrame::LoadConfig() {
    silk::Settings s = silk::loadSettings();
    m_refreshDefault = s.refreshFirst;
    g_monoSize = s.logFontSize;
    m_darkMode = s.darkMode;
    m_trayOn = s.tray;
    m_autoCheck = s.autoCheck;
    m_autoHours = s.autoCheckHours;
    m_lastAutoCheck = s.lastAutoCheck;
    m_makeJobs = s.makeJobs;
    ApplyDarkMode(m_darkMode);   // before any window is made
    for (const auto& t : s.tools) {
        wxColour c(U(t.colour));
        m_tools.push_back({t.id, t.enabled, c.IsOk() ? AdaptColour(t.id, c, g_dark) : DefaultColour(t.id)});
    }
}

void SilkFrame::SaveConfig() {
    silk::Settings s;
    for (const auto& t : m_tools)
        s.tools.push_back({t.id, t.enabled, S(t.colour.GetAsString(wxC2S_HTML_SYNTAX))});
    s.refreshFirst = m_refreshFirst ? m_refreshFirst->GetValue() : m_refreshDefault;
    s.logFontSize = g_monoSize;
    s.darkMode = m_darkMode;
    s.tray = m_trayOn;
    s.autoCheck = m_autoCheck;
    s.autoCheckHours = m_autoHours;
    s.lastAutoCheck = m_lastAutoCheck;
    s.makeJobs = m_makeJobs;
    if (!silk::saveSettings(s)) Log("Could not save settings to " + U(silk::configPath()) + "\n", LogError);
}

wxColour SilkFrame::ColourFor(ToolId id) const {
    for (const auto& t : m_tools)
        if (t.id == id) return t.colour;
    return wxNullColour;
}

std::vector<ToolId> SilkFrame::ActiveTools() {
    std::vector<ToolId> v;
    for (const auto& t : m_tools)
        if (t.enabled) {
            if (silk::toolAvailable(t.id)) v.push_back(t.id);
            else if (m_missingNoted.insert(t.id).second)   // say it once per session
                Log(wxString::Format("%s is enabled but not installed; it is skipped.\n", silk::toolName(t.id)),
                    LogInfo);
        }
    return v;
}

void SilkFrame::UpdateStatusBar() {
    wxString s = "Tools: ";
    int n = 0;
    for (const auto& t : m_tools)
        if (t.enabled) {
            ++n;
            s += wxString::Format("%s%d %s%s", n > 1 ? ",  " : "", n, silk::toolName(t.id),
                                  !silk::toolAvailable(t.id) ? " (not installed)"
                                  : t.id == ToolId::Slackpkg && !silk::slackpkgPlusVersion(m_installedMap).empty()
                                      ? " (with slackpkg+)"
                                      : "");
        }
    if (!n) s += "none enabled (see File > Preferences)";
    SetStatusText(s);
}

// ------------------------------------------------------------ pages

wxSizer* SilkFrame::MakeSelectButtons(wxWindow* parent, PkgList* list, wxButton* action) {
    auto* s = new wxBoxSizer(wxHORIZONTAL);
    auto* all = new wxButton(parent, wxID_ANY, "Select all");
    auto* none = new wxButton(parent, wxID_ANY, "Select none");
    all->Bind(wxEVT_BUTTON, [list](wxCommandEvent&) { list->CheckAll(true); });
    none->Bind(wxEVT_BUTTON, [list](wxCommandEvent&) { list->CheckAll(false); });
    s->Add(all, 0, wxRIGHT, FromDIP(6));
    s->Add(none, 0);
    s->AddStretchSpacer();
    s->Add(action, 0);
    m_actionWidgets.push_back(action);
    return s;
}

wxPanel* SilkFrame::MakeUpdatesPage(wxWindow* parent) {
    auto* p = new wxPanel(parent);
    auto* s = new wxBoxSizer(wxVERTICAL);
    auto* top = new wxBoxSizer(wxHORIZONTAL);
    auto* check = new wxButton(p, wxID_ANY, "Check for updates");
    m_refreshFirst = new wxCheckBox(p, wxID_ANY, "Refresh repository data first");
    m_refreshFirst->SetValue(m_refreshDefault);
    m_updatesInfo = new wxStaticText(p, wxID_ANY, "");
    top->Add(check, 0, wxRIGHT, FromDIP(10));
    top->Add(m_refreshFirst, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(10));
    top->AddStretchSpacer();
    top->Add(m_updatesInfo, 0, wxALIGN_CENTER_VERTICAL);
    m_actionWidgets.push_back(check);

    m_updates = new PkgList(p,
                            {{"Package", Field::Name, 220},
                             {"Tool", Field::Tool, 90},
                             {"Series / Category", Field::Series, 130},
                             {"Installed", Field::Installed, 210},
                             {"Available", Field::Available, 210},
                             {"Description", Field::Description, 300}},
                            [this](ToolId id) { return ColourFor(id); });
    m_updates->onChanged = [this] { UpdateCounts(); };
    m_updates->annotate = [this](PkgRow& r) {
        r.series = GroupOf(r);
        // the upgrade lists give no description, only "new package" from
        // slackpkg (an empty Installed column shows that)
        r.description.clear();
        FillDescription(r);
        r.security = silk::hasSecurityFix(r, m_installedMap, m_changeLogs);
    };
    m_updates->onInfo = [this](const PkgRow& r) { ShowPackageInfo(r); };
    auto* apply = new wxButton(p, wxID_ANY, "Upgrade selected");

    s->Add(top, 0, wxEXPAND | wxALL, FromDIP(6));
    s->Add(m_updates, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));
    s->Add(MakeSelectButtons(p, m_updates, apply), 0, wxEXPAND | wxALL, FromDIP(6));
    p->SetSizer(s);

    check->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnCheckUpdates(); });
    apply->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnApply(m_updates, "Upgrade"); });
    return p;
}

wxPanel* SilkFrame::MakeSearchPage(wxWindow* parent) {
    auto* p = new wxPanel(parent);
    auto* s = new wxBoxSizer(wxVERTICAL);
    auto* top = new wxBoxSizer(wxHORIZONTAL);
    m_searchBox = new wxSearchCtrl(p, wxID_ANY, "", wxDefaultPosition, FromDIP(wxSize(260, -1)),
                                   wxTE_PROCESS_ENTER);
    m_searchBox->SetDescriptiveText("Package name");
    auto* go = new wxButton(p, wxID_ANY, "Search");
    m_searchInfo = new wxStaticText(p, wxID_ANY, "");
    top->Add(m_searchBox, 0, wxRIGHT, FromDIP(6));
    top->Add(go, 0);
    top->AddStretchSpacer();
    top->Add(m_searchInfo, 0, wxALIGN_CENTER_VERTICAL);
    m_actionWidgets.push_back(go);
    m_actionWidgets.push_back(m_searchBox);

    m_search = new PkgList(p,
                           {{"Package", Field::Name, 200},
                            {"Tool", Field::Tool, 90},
                            {"Series / Category", Field::Series, 130},
                            {"Available", Field::Available, 190},
                            {"Installed", Field::Installed, 190},
                            {"Description", Field::Description, 330}},
                           [this](ToolId id) { return ColourFor(id); });
    m_search->onChanged = [this] { UpdateCounts(); };
    m_search->annotate = [this](PkgRow& r) {
        // The SlackBuild tools give only the version: complete it with the
        // arch and build the script makes, as the binary tools give them.
        if ((r.tool == ToolId::Sbopkg || r.tool == ToolId::SlaptSrc) && r.available.find('-') == std::string::npos) {
            std::string full = silk::sbopkgPackageVersion(r.name, r.available);
            if (!full.empty()) r.available = full;
        }
        r.series = GroupOf(r);
        FillDescription(r);
    };
    m_search->onInfo = [this](const PkgRow& r) { ShowPackageInfo(r); };
    auto* apply = new wxButton(p, wxID_ANY, "Install selected");

    s->Add(top, 0, wxEXPAND | wxALL, FromDIP(6));
    s->Add(m_search, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));
    s->Add(MakeSelectButtons(p, m_search, apply), 0, wxEXPAND | wxALL, FromDIP(6));
    p->SetSizer(s);

    go->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnSearch(); });
    m_searchBox->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent&) { OnSearch(); });
    m_searchBox->Bind(wxEVT_SEARCHCTRL_SEARCH_BTN, [this](wxCommandEvent&) { OnSearch(); });
    apply->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnApply(m_search, "Install"); });
    return p;
}

// Fills a series choice: all, then the series (the core ones first, then
// extra, pasture, testing and patches), then the SlackBuilds.org categories,
// then the entry last, if given. The entry chosen before stays chosen when
// it is still there.
void FillSeriesChoice(wxChoice* choice, const wxString& all, const std::set<std::string>& series,
                      const std::set<std::string>& categories = {}, const wxString& last = wxString()) {
    auto rank = [](const std::string& s) {
        if (s == "extra") return 1;
        if (s == "pasture") return 2;
        if (s == "testing") return 3;
        if (s == "patches") return 4;
        return 0;
    };
    std::vector<std::string> ordered(series.begin(), series.end());
    std::stable_sort(ordered.begin(), ordered.end(),
                     [&](const std::string& a, const std::string& b) { return rank(a) < rank(b); });
    wxString current = choice->GetStringSelection();
    choice->Clear();
    choice->Append(all);
    for (const auto& s : ordered) choice->Append(U(s));
    for (const auto& c : categories) choice->Append(U(c));
    if (!last.empty()) choice->Append(last);
    int sel = choice->FindString(current, true);
    choice->SetSelection(sel == wxNOT_FOUND ? 0 : sel);
}

// The last entry of the Installed tab's category choice: the packages that
// have neither a series nor a category (third-party packages, own builds).
const char* const kNoGroup = "(other)";

wxPanel* SilkFrame::MakeInstalledPage(wxWindow* parent) {
    auto* p = new wxPanel(parent);
    auto* s = new wxBoxSizer(wxVERTICAL);
    auto* top = new wxBoxSizer(wxHORIZONTAL);
    m_filterBox = new wxSearchCtrl(p, wxID_ANY, "", wxDefaultPosition, FromDIP(wxSize(260, -1)));
    m_filterBox->SetDescriptiveText("Filter");
    m_filterBox->ShowCancelButton(true);
    auto* reload = new wxButton(p, wxID_ANY, "Reload");
    m_installedInfo = new wxStaticText(p, wxID_ANY, "");
    m_installedSeries = new wxChoice(p, wxID_ANY);   // both filled by ReloadInstalled
    m_installedSeries->Append("All");
    m_installedSeries->SetSelection(0);
    m_installedCategory = new wxChoice(p, wxID_ANY);
    m_installedCategory->Append("All");
    m_installedCategory->SetSelection(0);
    top->Add(new wxStaticText(p, wxID_ANY, "Series:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
    top->Add(m_installedSeries, 0, wxRIGHT, FromDIP(10));
    top->Add(new wxStaticText(p, wxID_ANY, "Category:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
    top->Add(m_installedCategory, 0, wxRIGHT, FromDIP(10));
    top->Add(m_filterBox, 0, wxRIGHT, FromDIP(6));
    top->Add(reload, 0);
    top->AddStretchSpacer();
    top->Add(m_installedInfo, 0, wxALIGN_CENTER_VERTICAL);

    m_installed = new PkgList(p,
                              {{"Package", Field::Name, 260},
                               {"Version", Field::Installed, 260},
                               {"Origin", Field::Origin, 140},
                               {"Series / Category", Field::Series, 140},
                               {"Description", Field::Description, 330}},
                              [](ToolId) { return wxNullColour; });
    m_installed->onChanged = [this] { UpdateCounts(); };
    m_installed->annotate = [this](PkgRow& r) { r.series = GroupOf(r); };
    m_installed->extraFilter = [this](const PkgRow& r) {   // the series or the category chosen
        // r.series is the series or the category; their names differ
        for (wxChoice* c : {m_installedSeries, m_installedCategory}) {
            int sel = c->GetSelection();
            if (sel <= 0) continue;
            wxString chosen = c->GetString(static_cast<unsigned>(sel));
            return chosen == kNoGroup ? r.series.empty() : U(r.series) == chosen;
        }
        return true;
    };
    m_installed->onInfo = [this](const PkgRow& r) { ShowPackageInfo(r); };
    auto* apply = new wxButton(p, wxID_ANY, "Remove selected");

    s->Add(top, 0, wxEXPAND | wxALL, FromDIP(6));
    s->Add(m_installed, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));
    s->Add(MakeSelectButtons(p, m_installed, apply), 0, wxEXPAND | wxALL, FromDIP(6));
    p->SetSizer(s);

    m_installedSeries->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        m_installedCategory->SetSelection(0);   // one filter at a time
        m_installed->Rebuild();
    });
    m_installedCategory->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        m_installedSeries->SetSelection(0);
        m_installed->Rebuild();
    });
    m_filterBox->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { m_installed->SetFilter(m_filterBox->GetValue()); });
    m_filterBox->Bind(wxEVT_SEARCHCTRL_CANCEL_BTN, [this](wxCommandEvent&) { m_filterBox->Clear(); });
    reload->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ReloadInstalled(); });
    apply->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnApply(m_installed, "Remove"); });
    return p;
}

// The whole Slackware release with the installed state of each package.
wxPanel* SilkFrame::MakeDistroPage(wxWindow* parent) {
    auto* p = new wxPanel(parent);
    auto* s = new wxBoxSizer(wxVERTICAL);
    auto* top = new wxBoxSizer(wxHORIZONTAL);
    m_seriesChoice = new wxChoice(p, wxID_ANY);
    m_seriesChoice->Append("All series");
    m_seriesChoice->SetSelection(0);
    m_onlyMissing = new wxCheckBox(p, wxID_ANY, "Only packages not installed");
    m_onlyMissing->SetValue(true);
    m_distroFilter = new wxSearchCtrl(p, wxID_ANY, "", wxDefaultPosition, FromDIP(wxSize(200, -1)));
    m_distroFilter->SetDescriptiveText("Filter");
    m_distroFilter->ShowCancelButton(true);
    m_distroInfo = new wxStaticText(p, wxID_ANY, "");
    top->Add(new wxStaticText(p, wxID_ANY, "Series:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
    top->Add(m_seriesChoice, 0, wxRIGHT, FromDIP(10));
    top->Add(m_onlyMissing, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(10));
    top->Add(m_distroFilter, 0);
    top->AddStretchSpacer();
    top->Add(m_distroInfo, 0, wxALIGN_CENTER_VERTICAL);

    m_distroNote = new wxStaticText(p, wxID_ANY, "");
    m_distro = new PkgList(p,
                           {{"Package", Field::Name, 200},
                            {"Series", Field::Series, 70},
                            {"Status", Field::Status, 150},
                            {"Installed", Field::Installed, 170},
                            {"Available", Field::Available, 170},
                            {"Description", Field::Description, 300}},
                           [this](ToolId id) { return ColourFor(id); });
    m_distro->onChanged = [this] { UpdateCounts(); };
    m_distro->onInfo = [this](const PkgRow& r) { ShowPackageInfo(r); };
    m_distro->extraFilter = [this](const PkgRow& r) {
        if (m_onlyMissing->GetValue() && !r.installed.empty() && !silk::supersedes(r.available, r.installed))
            return false;   // installed and up to date
        int sel = m_seriesChoice->GetSelection();
        return sel <= 0 || U(r.series) == m_seriesChoice->GetString(sel);
    };
    auto* apply = new wxButton(p, wxID_ANY, "Install selected");

    s->Add(top, 0, wxEXPAND | wxALL, FromDIP(6));
    s->Add(m_distroNote, 0, wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(6));
    s->Add(m_distro, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));
    s->Add(MakeSelectButtons(p, m_distro, apply), 0, wxEXPAND | wxALL, FromDIP(6));
    p->SetSizer(s);

    m_seriesChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { m_distro->Rebuild(); });
    m_onlyMissing->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { m_distro->Rebuild(); });
    m_distroFilter->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { m_distro->SetFilter(m_distroFilter->GetValue()); });
    m_distroFilter->Bind(wxEVT_SEARCHCTRL_CANCEL_BTN, [this](wxCommandEvent&) { m_distroFilter->Clear(); });
    apply->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (DistroInstaller() == ToolId::Pkgtools) {
            wxMessageBox("Enable slackpkg or slapt-get in File > Preferences to install Slackware packages.",
                         "Silk", wxICON_INFORMATION, this);
            return;
        }
        OnApply(m_distro, "Install");
    });
    return p;
}

// slackpkg or slapt-get, whichever comes first among the enabled tools.
ToolId SilkFrame::DistroInstaller() const {
    for (const auto& t : m_tools)
        if (t.enabled && (t.id == ToolId::Slackpkg || t.id == ToolId::SlaptGet) && silk::toolAvailable(t.id))
            return t.id;
    return ToolId::Pkgtools;
}

void SilkFrame::BuildDistroRows() {
    if (!m_distro) return;
    auto pkgs = silk::readDistribution();
    ToolId installer = DistroInstaller();
    std::vector<PkgRow> rows;
    std::set<std::string> series;
    for (const auto& d : pkgs) {
        PkgRow r;
        r.tool = installer;
        r.id = r.name = d.name;
        r.series = d.series;
        r.available = d.version;
        r.description = d.description;
        auto it = m_installedMap.find(d.name);
        if (it != m_installedMap.end()) r.installed = silk::versionOf(it->second);
        r.op = r.installed.empty() ? "install" : "upgrade";
        rows.push_back(r);
        series.insert(d.series);
        if (!d.description.empty()) m_slackDescriptions[d.name] = d.description;
    }
    FillSeriesChoice(m_seriesChoice, "All series", series);

    if (pkgs.empty())
        m_distroNote->SetLabel("The Slackware package list was not found. Check for updates once with slackpkg "
                               "or slapt-get enabled to download it.");
    else if (installer == ToolId::Pkgtools)
        m_distroNote->SetLabel("Enable slackpkg or slapt-get in File > Preferences to install packages from here.");
    else
        m_distroNote->SetLabel(wxString::Format("Packages are installed with %s.", silk::toolName(installer)));
    m_distro->SetRows(std::move(rows));
    m_distro->GetParent()->Layout();
}

void SilkFrame::UpdateCounts() {
    auto fmt = [](PkgList* l) {
        return wxString::Format("%zu packages, %zu selected", l->VisibleCount(), l->CheckedCount());
    };
    // The label sits at the right of its row, placed for its old text: a
    // longer one would run past the window's edge until the row is laid out.
    auto set = [](wxStaticText* label, const wxString& text) {
        if (label->GetLabel() == text) return;
        label->SetLabel(text);
        label->GetParent()->Layout();
    };
    if (m_updatesInfo) {
        size_t sec = m_updates->SecurityCount(true);
        wxString text = fmt(m_updates);
        if (sec)   // "12 packages (3 security fixes), 0 selected"
            text.Replace(" packages,", wxString::Format(" packages (%zu security fix%s),", sec, sec == 1 ? "" : "es"));
        set(m_updatesInfo, text);
    }
    if (m_searchInfo && m_search) set(m_searchInfo, fmt(m_search));
    if (m_installedInfo && m_installed) set(m_installedInfo, fmt(m_installed));
    if (m_distroInfo && m_distro) set(m_distroInfo, fmt(m_distro));
}

void SilkFrame::SetBusy(bool busy) {
    m_busy = busy;
    UpdateTray();   // its "Check for updates" follows
    for (auto* w : m_actionWidgets) w->Enable(!busy);
    m_cancel->Enable(busy);
    if (!busy) {
        m_gauge->SetValue(0);
        m_jobText->SetLabel("Ready");
    }
}

// ------------------------------------------------------------ actions

void SilkFrame::OnCheckUpdates() { StartUpdateCheck(false); }

bool SilkFrame::OtherToolsAllowed(bool background) {
    silk::OtherTools other = silk::findOtherTools(getpid());
    if (other.empty()) {
        m_otherToolsNoted = false;
        return true;
    }
    std::string what;
    for (const auto& t : other.running) what += (what.empty() ? "" : ", ") + t.command;
    for (const auto& l : other.staleLocks) what += (what.empty() ? "" : ", ") + l;
    if (background) {
        if (!m_otherToolsNoted) {
            m_otherToolsNoted = true;
            Log("The update check waits: another package tool is at work (" + U(what) +
                    "). Silk tries again in an hour.\n",
                LogWarning);
        }
        return false;
    }
    wxString text = "Another package tool is at work:\n\n";
    for (const auto& t : other.running) text += "    " + U(silk::describe(t)) + "\n";
    for (const auto& l : other.staleLocks)
        text += "    " + U(l) + ": a lock slackpkg left behind\n";
    text += "\nRunning two package tools at once can leave the package database inconsistent. "
            "Wait for it to finish.";
    if (!other.staleLocks.empty())
        text += "\n\nslackpkg will not run while its lock file exists. If no slackpkg is running, "
                "remove the file as root (rm " + U(other.staleLocks.front()) +
                (other.staleLocks.size() > 1 ? " ..." : "") + ").";
    wxMessageDialog dlg(this, text, "Another package tool is running", wxYES_NO | wxNO_DEFAULT | wxICON_WARNING);
    dlg.SetYesNoLabels("Run anyway", "Cancel");
    bool go = dlg.ShowModal() == wxID_YES;
    silk::activity::write(go ? "WARN" : "RESULT", "another package tool at work (" + what + "); " +
                                                      (go ? "run anyway" : "cancelled"));
    return go;
}

bool SilkFrame::StartUpdateCheck(bool background) {
    if (background) {
        if (m_busy) return false;
        wxString why;
        if (!CanCheckInBackground(why)) {
            if (!m_checkerNoted) {
                m_checkerNoted = true;
                Log("Silk cannot check for updates in the background: " + why + ".\n", LogWarning);
            }
            m_checkFailed = true;
            UpdateTray();
            return false;
        }
    }
    bool refresh = background || m_refreshFirst->GetValue();
    silk::activity::write("ACTION", std::string(background ? "Check for updates in the background" : "Check for updates") +
                                        " (refresh first: " + (refresh ? "yes" : "no") + ")");
    auto tools = ActiveTools();
    if (tools.empty()) {
        if (!background)
            wxMessageBox("No package manager is enabled. See File > Preferences.", "Silk", wxICON_INFORMATION, this);
        return false;
    }
    if (!m_busy && !OtherToolsAllowed(background)) return false;
    m_installedMap = silk::readInstalled();
    m_changeLogs = silk::ChangeLogCache();
    m_updates->SetRows({});
    m_checkRunning = true;   // before the first job: it decides which helper starts
    m_checkBackground = background;
    m_checkError = false;
    for (ToolId t : tools) {
        if (refresh) {
            Job r(t, "refresh");
            r.keepOutput = (t == ToolId::Slackpkg);
            Enqueue(std::move(r));
        }
        Job j(t);
        j.keepOutput = true;
        switch (t) {
        case ToolId::SlaptGet:
            j.action = "upgrades";
            j.onDone = [this](Job& j) { m_updates->AddRows(silk::parseSlaptGetUpgrades(j.output)); };
            break;
        case ToolId::SlaptSrc:
            j.action = "list";
            j.quiet = true;   // the whole SlackBuild catalogue: about 10,000 lines
            j.onDone = [this](Job& j) { m_updates->AddRows(silk::slaptSrcUpgrades(j.output, m_installedMap)); };
            break;
        case ToolId::Sbopkg:
            j.action = "upgrades";
            j.onDone = [this](Job& j) { m_updates->AddRows(silk::parseSbopkgUpdates(j.output)); };
            break;
        case ToolId::Slackpkg: {
            j.action = "upgrades";
            j.onDone = [this](Job& j) {
                m_updates->AddRows(silk::parseSlackpkgList(j.output, m_installedMap, "upgrade"));
            };
            Enqueue(j);
            j = Job(t, "newpkgs");
            j.keepOutput = true;
            j.onDone = [this](Job& j) {
                m_updates->AddRows(silk::parseSlackpkgList(j.output, m_installedMap, "install"));
            };
            break;
        }
        case ToolId::Pkgtools: continue;
        }
        Enqueue(j);
    }
    if (!background) m_book->SetSelection(static_cast<size_t>(m_book->FindPage(m_updatesPage)));
    UpdateTray();
    return true;
}

void SilkFrame::OnSearch() {
    std::string term = silk::trim(S(m_searchBox->GetValue()));
    if (term.empty()) return;
    silk::activity::write("ACTION", "Search '" + term + "'");
    if (!silk::isValidPackageName(term)) {
        wxMessageBox("Search terms may contain only letters, digits and . _ + - characters.", "Silk",
                     wxICON_WARNING, this);
        return;
    }
    auto tools = ActiveTools();
    if (tools.empty()) {
        wxMessageBox("No package manager is enabled. See File > Preferences.", "Silk", wxICON_INFORMATION, this);
        return;
    }
    m_installedMap = silk::readInstalled();
    m_search->SetRows({});
    for (ToolId t : tools) {
        Job j(t, "search", {term});
        j.keepOutput = true;
        j.onDone = [this, t](Job& j) {
            switch (t) {
            case ToolId::SlaptGet: m_search->AddRows(silk::parseSlaptGetSearch(j.output, m_installedMap)); break;
            case ToolId::SlaptSrc: m_search->AddRows(silk::parseSlaptSrcList(j.output, m_installedMap)); break;
            case ToolId::Sbopkg: m_search->AddRows(silk::parseSbopkgSearch(j.output, m_installedMap)); break;
            case ToolId::Slackpkg: m_search->AddRows(silk::parseSlackpkgSearch(j.output)); break;
            case ToolId::Pkgtools: break;
            }
        };
        Enqueue(j);
    }
}

void SilkFrame::OnApply(PkgList* list, const wxString& verb) {
    auto rows = list->CheckedRows();
    if (rows.empty()) {
        wxMessageBox("No packages are selected.", "Silk", wxICON_INFORMATION, this);
        return;
    }
    if (!OtherToolsAllowed(false)) return;
    if (!m_busy) m_batchStart = time(nullptr);

    // Packages being installed or upgraded, per tool that resolves dependencies
    std::vector<std::string> srcNames, sboNames, getNames;
    for (const auto& r : rows) {
        if (r.op == "remove") continue;
        if (r.tool == ToolId::SlaptSrc) srcNames.push_back(r.id);
        if (r.tool == ToolId::Sbopkg) sboNames.push_back(r.id);
        if (r.tool == ToolId::SlaptGet) getNames.push_back(r.id);
    }
    wxString warning;

    // slapt-get adds dependencies, may upgrade other packages and may remove
    // conflicting ones: ask it, by simulating the install (works without root).
    silk::SlaptGetSimulation getSim;
    if (!getNames.empty()) {
        wxBusyCursor busy;
        std::string problem;
        getSim = SlaptGetSimulate(getNames, problem);
        if (!problem.empty()) warning += "slapt-get: " + U(problem) + "\n";
        if (!getSim.remove.empty()) {
            wxString list;
            for (const auto& id : getSim.remove) list += " " + U(id);
            warning += "slapt-get will REMOVE these installed packages (conflicts):" + list + "\n";
        }
    }

    // slapt-src builds missing dependencies by itself: ask it which, by
    // simulating the install (works without root).
    std::vector<std::string> srcMissing;
    if (!srcNames.empty()) {
        wxBusyCursor busy;
        std::string problem;
        srcMissing = SlaptSrcDependencies(srcNames, problem);
        if (!problem.empty()) warning += "slapt-src: " + U(problem) + "\n";
    }
    // sbopkg does not resolve dependencies: Silk walks them in sbopkg's
    // repository and builds the missing ones first.
    std::vector<silk::DepNode> sboTree;
    std::vector<std::string> sboProblems;
    if (!sboNames.empty()) {
        wxBusyCursor busy;
        sboTree = silk::walkDependencies(silk::readSbopkgRepo(), sboNames, m_installedMap, sboProblems);
        for (const auto& pr : sboProblems) warning += "sbopkg: " + U(pr) + "\n";
    }
    if (verb == "Remove") {
        // installed packages that need what is being removed (and stay installed)
        wxBusyCursor busy;
        silk::ReverseIndex index = silk::readReverseIndex();
        std::set<std::string> removing;
        for (const auto& r : rows) removing.insert(r.name);
        for (const auto& r : rows) {
            std::vector<std::string> users;
            for (const auto& d : silk::reverseDependencies(index, r.name, m_installedMap, true))
                if (!removing.count(d.name)) users.push_back(d.name);
            if (users.empty()) continue;
            wxString list;
            for (size_t k = 0; k < users.size() && k < 8; ++k) list += (k ? ", " : "") + U(users[k]);
            if (users.size() > 8) list += wxString::Format(" and %zu more", users.size() - 8);
            warning += wxString::Format("%s is needed by installed package(s): %s\n", U(r.name), list);
        }
        // installed packages that use the shared libraries being removed
        // (found from the programs themselves; Slackware's own packages
        // declare no dependencies)
        std::vector<std::string> ids;
        for (const auto& r : rows) {
            auto it = m_installedMap.find(r.name);
            if (it != m_installedMap.end()) ids.push_back(it->second);
        }
        LibIndexPtr libs = LibIndexNow();
        std::map<std::string, std::set<std::string>> users, pluginUsers;   // removed package -> user names
        for (const auto& u : silk::brokenByRemoval(*libs, ids)) {
            silk::PkgId prov, user;
            silk::splitPackage(u.provider, prov);
            silk::splitPackage(u.package, user);
            (u.plugin ? pluginUsers : users)[prov.name].insert(user.name);
        }
        for (const auto& id : ids) {
            silk::PkgId p;
            silk::splitPackage(id, p);
            auto& names = users[p.name];
            for (const auto& n : names) pluginUsers[p.name].erase(n);
            size_t plugins = pluginUsers[p.name].size();
            if (names.empty() && !plugins) continue;
            wxString list;
            size_t k = 0;
            for (const auto& n : names) {
                if (k == 8) break;
                list += (k++ ? ", " : "") + U(n);
            }
            if (names.size() > 8) list += wxString::Format(" and %zu more", names.size() - 8);
            if (!names.empty())
                warning += wxString::Format("%s: its shared libraries are used by installed package(s): %s", U(p.name), list);
            else
                warning += U(p.name) + ": its shared libraries are used";
            if (plugins)
                warning += wxString::Format("%s plugins of %zu other package(s)", names.empty() ? " by" : "; also by",
                                            plugins);
            warning += "; they will no longer start or load.\n";
        }
        warning += "Removing system packages can leave the system unusable.\n";
    }
    warning.Trim();

    // Installed dependencies the user chose to rebuild (Dependency tree...)
    std::vector<silk::DepNode> srcTree;   // loaded when the tree is opened
    std::vector<std::string> srcProblems;
    bool srcTreeLoaded = false;
    std::set<std::string> srcRebuild, sboRebuild;
    // Missing dependencies the user unticked: not built
    std::set<std::string> srcSkip, sboSkip;
    auto readSkips = [&](const std::vector<ConfirmItem>& items) {
        srcSkip.clear();
        sboSkip.clear();
        for (const auto& it : items)
            if (it.optional && !it.checked) (it.tool == ToolId::SlaptSrc ? srcSkip : sboSkip).insert(it.name);
    };
    auto missingItem = [&](ToolId tool, const std::string& name) {
        const auto& skip = tool == ToolId::SlaptSrc ? srcSkip : sboSkip;
        ConfirmItem it{wxString::Format("%s  (%s, dependency)", U(name), silk::toolName(tool)), true};
        it.optional = true;
        it.checked = !skip.count(name);
        it.tool = tool;
        it.name = name;
        return it;
    };

    auto makeItems = [&]() {
        std::vector<ConfirmItem> items;
        auto add = [&](ToolId tool) {
            const char* name = silk::toolName(tool);
            const auto& tree = tool == ToolId::SlaptSrc ? srcTree : sboTree;
            const auto& rebuild = tool == ToolId::SlaptSrc ? srcRebuild : sboRebuild;
            for (const auto& n : tree)
                if (rebuild.count(n.name))
                    items.push_back({wxString::Format("%s  (%s, rebuild)", U(n.name), name), true, n.name});
            if (tool == ToolId::SlaptGet) {
                auto nameOf = [](const std::string& id) {
                    silk::PkgId p;
                    return silk::splitPackage(id, p) ? p.name : id;
                };
                for (const auto& id : getSim.install)
                    items.push_back({wxString::Format("%s  (slapt-get, dependency)", U(id)), true, nameOf(id)});
                for (const auto& id : getSim.upgrade)
                    items.push_back({wxString::Format("%s  (slapt-get, upgraded too)", U(id)), true, nameOf(id)});
            } else if (tool == ToolId::SlaptSrc)
                for (const auto& d : srcMissing) items.push_back(missingItem(ToolId::SlaptSrc, d));
            else
                for (const auto& n : sboTree)
                    if (n.installed.empty()) items.push_back(missingItem(ToolId::Sbopkg, n.name));
        };
        bool srcDone = false, sboDone = false, getDone = false;
        for (size_t k = 0; k < rows.size(); ++k) {
            const auto& r = rows[k];
            items.push_back({r.tool == ToolId::Pkgtools ? U(r.id)
                                                        : wxString::Format("%s  (%s)", U(r.name), silk::toolName(r.tool)),
                             false, r.name});
            bool lastOfTool = true;
            for (size_t m = k + 1; m < rows.size(); ++m)
                if (rows[m].tool == r.tool && rows[m].op != "remove") lastOfTool = false;
            if (r.op == "remove" || !lastOfTool) continue;
            if (r.tool == ToolId::SlaptSrc && !srcDone) add(ToolId::SlaptSrc), srcDone = true;
            if (r.tool == ToolId::Sbopkg && !sboDone) add(ToolId::Sbopkg), sboDone = true;
            if (r.tool == ToolId::SlaptGet && !getDone) add(ToolId::SlaptGet), getDone = true;
        }
        return items;
    };

    ConfirmDialog::TreeFn onTree;
    if (!srcNames.empty() || !sboNames.empty())
        onTree = [&](std::vector<ConfirmItem>& items, wxString&) {
            readSkips(items);   // what was unticked in the confirmation so far
            if (!srcNames.empty() && !srcTreeLoaded) {
                wxBusyCursor busy;   // only while reading: not while the tree is open
                srcTree = silk::walkDependencies(silk::readSlaptSrcRepo(), srcNames, m_installedMap, srcProblems);
                srcTreeLoaded = true;
            }
            std::vector<TreeEntry> entries;
            // ticked: installed ones to rebuild, missing ones not skipped
            for (const auto& n : srcTree)
                entries.push_back({ToolId::SlaptSrc, n,
                                   n.installed.empty() ? !srcSkip.count(n.name) : srcRebuild.count(n.name) > 0});
            for (const auto& n : sboTree)
                entries.push_back({ToolId::Sbopkg, n,
                                   n.installed.empty() ? !sboSkip.count(n.name) : sboRebuild.count(n.name) > 0});
            if (entries.empty()) {
                wxMessageBox("These packages have no SlackBuild dependencies.", "Dependency tree",
                             wxOK | wxICON_INFORMATION, this);
                return false;
            }
            wxString problems;
            for (const auto& pr : srcProblems) problems += "slapt-src: " + U(pr) + "\n";
            for (const auto& pr : sboProblems) problems += "sbopkg: " + U(pr) + "\n";
            problems.Trim();
            DepTreeDialog* tree = nullptr;
            DepTreeDialog dlg(this, entries, problems, [this, &tree](const std::string& name) {
                PkgRow r;
                r.name = name;
                ShowPackageInfo(r, tree);   // installed ones; others say they are not installed
            });
            tree = &dlg;
            if (dlg.ShowModal() != wxID_OK) return false;
            srcRebuild.clear();
            sboRebuild.clear();
            srcSkip.clear();
            sboSkip.clear();
            for (const auto& e : entries) {
                bool src = e.tool == ToolId::SlaptSrc;
                if (e.node.installed.empty()) {
                    if (!e.checked) (src ? srcSkip : sboSkip).insert(e.node.name);
                } else if (e.checked) {
                    (src ? srcRebuild : sboRebuild).insert(e.node.name);
                }
            }
            items = makeItems();
            return true;
        };

    ConfirmDialog confirm(this, verb + " packages",
                          wxString::Format("%s the following %zu package(s)?", verb, rows.size()), makeItems(),
                          warning, onTree, [this](const std::string& name, wxWindow* owner) {
                              PkgRow r;
                              r.name = name;
                              ShowPackageInfo(r, owner);   // modal on top: the confirmation is modal
                          });
    {   // what was asked and what the user answered
        std::string what = S(verb) + ":";
        for (const auto& r : rows)
            what += " " + r.name + (r.tool == ToolId::Pkgtools ? "" : std::string(" (") + silk::toolName(r.tool) + ", " + r.op + ")");
        silk::activity::write("ACTION", what);
        if (!warning.empty()) silk::activity::write("WARN", S(warning));
    }
    int answer = confirm.ShowModal();
    readSkips(confirm.Items());
    {
        std::string extra;
        for (const auto& d : srcMissing)
            extra += " " + d + (srcSkip.count(d) ? " (slapt-src dependency, skipped)" : " (slapt-src dependency)");
        for (const auto& id : getSim.install) extra += " " + id + " (slapt-get dependency)";
        for (const auto& id : getSim.upgrade) extra += " " + id + " (slapt-get upgrade)";
        for (const auto& id : getSim.remove) extra += " " + id + " (slapt-get REMOVES)";
        for (const auto& n : sboTree)
            if (n.installed.empty())
                extra += " " + n.name + (sboSkip.count(n.name) ? " (sbopkg dependency, skipped)" : " (sbopkg dependency)");
        for (const auto& n : srcRebuild) extra += " " + n + " (slapt-src rebuild)";
        for (const auto& n : sboRebuild) extra += " " + n + " (sbopkg rebuild)";
        if (!extra.empty()) silk::activity::write("ACTION", "Also:" + extra);
        silk::activity::write("ACTION", answer == wxID_YES ? "Confirmed" : "Not confirmed");
    }
    if (answer != wxID_YES) return;

    // What each SlackBuild tool builds before the requested packages, in tree
    // (bottom-up) order, and the rows checked afterwards. slapt-src adds its
    // missing dependencies itself; sbopkg gets them from Silk.
    std::map<ToolId, std::vector<std::string>> extraIds;
    std::map<ToolId, std::vector<PkgRow>> extraRows;
    auto extraRow = [](ToolId tool, const std::string& name, const std::string& op) {
        PkgRow r;
        r.tool = tool;
        r.id = r.name = name;
        r.op = op;   // "install" (was missing) or "rebuild"
        return r;
    };
    // With a skipped dependency slapt-src must not look for dependencies
    // itself (-n): Silk gives it the missing ones still ticked, in build order.
    const bool srcNoDep = !srcSkip.empty();
    if (srcNoDep && !srcTreeLoaded)
        for (const auto& d : srcMissing)   // slapt-src's own (build) order
            if (!srcSkip.count(d)) extraIds[ToolId::SlaptSrc].push_back(d);
    for (const auto& n : srcTree) {
        bool missing = n.installed.empty();
        if (srcNoDep && missing && !srcSkip.count(n.name)) extraIds[ToolId::SlaptSrc].push_back(n.name);
        if (!missing && srcRebuild.count(n.name)) {
            extraIds[ToolId::SlaptSrc].push_back(n.name);
            extraRows[ToolId::SlaptSrc].push_back(extraRow(ToolId::SlaptSrc, n.name, "rebuild"));
        }
    }
    for (const auto& d : srcMissing)
        if (!srcSkip.count(d)) extraRows[ToolId::SlaptSrc].push_back(extraRow(ToolId::SlaptSrc, d, "install"));
    // slapt-get's additions are checked afterwards too (it installs them itself)
    for (const auto& list : {&getSim.install, &getSim.upgrade, &getSim.remove})
        for (const auto& id : *list) {
            silk::PkgId p;
            if (!silk::splitPackage(id, p)) continue;
            PkgRow r = extraRow(ToolId::SlaptGet, p.name, list == &getSim.remove ? "remove" : "install");
            if (list == &getSim.remove) r.id = id;   // must be gone afterwards
            else r.available = silk::versionOf(id);  // at least this version afterwards
            extraRows[ToolId::SlaptGet].push_back(r);
        }
    for (const auto& n : sboTree)
        if ((n.installed.empty() && !sboSkip.count(n.name)) || sboRebuild.count(n.name)) {
            extraIds[ToolId::Sbopkg].push_back(n.name);
            extraRows[ToolId::Sbopkg].push_back(
                extraRow(ToolId::Sbopkg, n.name, n.installed.empty() ? "install" : "rebuild"));
        }

    std::vector<ToolId> order;
    for (const auto& t : m_tools) order.push_back(t.id);
    order.push_back(ToolId::Pkgtools);

    for (ToolId tool : order) {
        std::map<std::string, std::vector<PkgRow>> byOp;
        for (const auto& r : rows)
            if (r.tool == tool) byOp[r.op].push_back(r);
        for (auto& kv : byOp) {
            std::vector<std::string> ids;
            // dependencies first, once per tool, in build order
            if (kv.first != "remove" && extraIds.count(tool)) {
                ids = extraIds[tool];
                extraIds.erase(tool);
            }
            for (const auto& r : kv.second) ids.push_back(r.id);
            // slapt-src without its own dependency lookup when one is skipped
            std::string action = kv.first;
            if (tool == ToolId::SlaptSrc && srcNoDep && action != "remove") action += "-nodep";
            Job j(tool, action, ids);
            j.keepOutput = true;
            j.modifiesSystem = true;
            j.rows = kv.second;
            // the dependencies are checked afterwards like the requested packages
            if (kv.first != "remove" && extraRows.count(tool)) {
                j.rows.insert(j.rows.end(), extraRows[tool].begin(), extraRows[tool].end());
                extraRows.erase(tool);
            }
            // Success is judged afterwards from the installed packages
            // (VerifyApplied): exit codes alone are not reliable.
            j.onDone = [this, tool](Job& j) {
                m_applied.insert(m_applied.end(), j.rows.begin(), j.rows.end());
                if (j.code == 0) return;
                if (tool == ToolId::Slackpkg && j.code == 20)
                    Log("slackpkg had nothing to do (already up to date, or not found).\n", LogInfo);
                else
                    Log(wxString::Format("%s %s finished with exit code %d; check the log above.\n",
                                         silk::toolName(tool), U(j.action), j.code),
                        LogError);
            };
            Enqueue(std::move(j));
        }
    }
}

// Runs "slapt-get --install --simulate <names>" as the user (a simulation
// needs no root) and returns the other packages the transaction would
// install, upgrade or remove. problem receives slapt-get's message when it
// cannot resolve the request (e.g. "No such package").
silk::SlaptGetSimulation SilkFrame::SlaptGetSimulate(const std::vector<std::string>& names, std::string& problem) {
    std::vector<std::string> args = {silk::toolBinary(ToolId::SlaptGet), "--install", "--simulate"};
    args.insert(args.end(), names.begin(), names.end());
    std::vector<std::string> lines;
    int code = silk::runAndCapture(args, lines);
    if (code != 0) {
        for (const auto& l : lines)
            if (l.rfind("Reading Package Lists", 0) != 0) problem += (problem.empty() ? "" : " ") + silk::trim(l);
        if (problem.empty()) problem = "could not check the dependencies (exit code " + std::to_string(code) + ")";
        Log("slapt-get simulation: " + U(problem) + "\n", LogWarning);
    }
    auto sim = silk::parseSlaptGetSimulation(lines, names);
    auto logList = [this](const char* what, const std::vector<std::string>& ids) {
        if (ids.empty()) return;
        wxString list;
        for (const auto& id : ids) list += " " + U(id);
        Log(wxString("slapt-get will also ") + what + ":" + list + "\n", LogInfo);
    };
    logList("install", sim.install);
    logList("upgrade", sim.upgrade);
    logList("remove", sim.remove);
    return sim;
}

// Runs "slapt-src -t --install <names>" as the user (a simulation needs no
// root) and returns the SlackBuilds it would build that were not asked for.
// problem receives slapt-src's message when it cannot resolve the request.
std::vector<std::string> SilkFrame::SlaptSrcDependencies(const std::vector<std::string>& names,
                                                         std::string& problem) {
    std::vector<std::string> args = {silk::toolBinary(ToolId::SlaptSrc), "-t", "--install"};
    args.insert(args.end(), names.begin(), names.end());
    std::vector<std::string> lines;
    int code = silk::runAndCapture(args, lines);
    if (code != 0) {
        for (const auto& l : lines) problem += (problem.empty() ? "" : " ") + silk::trim(l);
        if (problem.empty()) problem = "could not check the dependencies (exit code " + std::to_string(code) + ")";
        Log("slapt-src simulation: " + U(problem) + "\n", LogWarning);
    }
    auto deps = silk::parseSlaptSrcDependencies(lines, names);
    if (!deps.empty()) {
        wxString list;
        for (const auto& d : deps) list += " " + U(d);
        Log("slapt-src will also build and install:" + list + "\n", LogInfo);
    }
    return deps;
}

// Series only for Slackware's own packages (build tag "1" or "1_slack15.0"),
// judged from the installed or offered version.
std::string SilkFrame::SeriesOf(const PkgRow& r) const {
    silk::PkgId p;
    const std::string& ver = r.installed.empty() ? r.available : r.installed;
    if (!silk::splitPackage("x-" + ver, p) || silk::originOf(p.build) != "Slackware") return "";
    auto it = m_series.find(r.name);
    return it == m_series.end() ? "" : it->second;
}

void SilkFrame::FillDescription(PkgRow& r) const {
    if (r.description.empty()) {
        if (r.tool == ToolId::Sbopkg || r.tool == ToolId::SlaptSrc) {
            const auto& index = silk::slackBuildIndex();
            auto it = index.find(r.name);
            if (it != index.end()) r.description = it->second.description;
        } else {   // slackpkg, slapt-get: the Slackware package list
            auto it = m_slackDescriptions.find(r.name);
            if (it != m_slackDescriptions.end()) r.description = it->second;
        }
    }
    // as the Slackware tab: the description without the name in front
    r.description = silk::descriptionText(r.description);
}

std::string SilkFrame::CategoryOf(const PkgRow& r) const {
    bool sbo = r.tool == ToolId::Sbopkg || r.tool == ToolId::SlaptSrc;
    for (const std::string* ver : {&r.installed, &r.available}) {
        silk::PkgId p;
        if (!sbo && !ver->empty() && silk::splitPackage("x-" + *ver, p) && silk::originOf(p.build) == "SlackBuilds.org")
            sbo = true;
    }
    if (!sbo) return "";
    const auto& index = silk::slackBuildIndex();
    auto it = index.find(r.name);   // the exact name: a package of another name is another program
    return it == index.end() ? "" : it->second.category;
}

std::string SilkFrame::GroupOf(const PkgRow& r) const {
    std::string g = SeriesOf(r);
    return g.empty() ? CategoryOf(r) : g;
}

// A plain numeric build tag is not proof: only packages Slackware ships are
// Slackware's (brave-browser-...-1 is not).
std::string SilkFrame::OriginOf(const std::string& name, const std::string& build) const {
    std::string o = silk::originOf(build);
    if (o == "Slackware" && !m_series.empty() && !m_series.count(name)) o.clear();   // unknown: blank
    return o;
}

void SilkFrame::ReloadInstalled() {
    m_series = silk::readSeries();
    m_installedMap = silk::readInstalled();
    std::vector<PkgRow> rows;
    rows.reserve(m_installedMap.size());
    for (const auto& kv : m_installedMap) {
        silk::PkgId p;
        silk::splitPackage(kv.second, p);
        PkgRow r;
        r.tool = ToolId::Pkgtools;
        r.name = kv.first;
        r.id = kv.second;
        r.installed = silk::versionOf(kv.second);
        r.origin = OriginOf(r.name, p.build);
        // from the package's own record (own builds too); kept by id, as
        // the list is read again after every change
        static std::map<std::string, std::string> summaries;
        auto known = summaries.find(kv.second);
        if (known == summaries.end()) known = summaries.emplace(kv.second, silk::readPackageSummary(kv.second)).first;
        r.description = known->second;
        r.op = "remove";
        rows.push_back(r);
    }
    // the series and categories of the installed packages, for the choice
    std::set<std::string> series, categories;
    bool others = false;
    for (const auto& r : rows) {
        if (std::string sr = SeriesOf(r); !sr.empty()) series.insert(sr);
        else if (std::string c = CategoryOf(r); !c.empty()) categories.insert(c);
        else others = true;
    }
    FillSeriesChoice(m_installedSeries, "All", series);
    FillSeriesChoice(m_installedCategory, "All", {}, categories, others ? wxString(kNoGroup) : wxString());
    m_installed->SetRows(std::move(rows));
    BuildDistroRows();
    UpdateStatusBar();   // slackpkg+ may have been installed or removed
}

void SilkFrame::OnCancel() {
    if (!m_busy) return;
    silk::activity::write("ACTION", "Cancel pressed");
    if (m_current && m_current->modifiesSystem &&
        wxMessageBox("Interrupting an installation may leave a package half installed.\n"
                     "Interrupt anyway?",
                     "Cancel", wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES)
        return;
    m_cancelRequested = true;
    m_queue.clear();
    if (m_current && m_helper) {
        m_helper->Send({"KILL"});
        Log("Interrupting...\n", LogInfo);
    } else {
        // still waiting for authentication
        m_helper.reset();
        m_helperReady = false;
        BatchFinished();
    }
}

// Session details at the top of each run of the activity log: what the
// system and the configuration were, so a later problem can be understood.
void SilkFrame::LogSession() {
    std::ifstream sv("/etc/slackware-version");
    std::string slack;
    std::getline(sv, slack);
    silk::activity::write("SESSION", "System: " + (slack.empty() ? std::string("unknown") : slack) +
                                         ", wxWidgets " + S(wxVERSION_NUM_DOT_STRING));
    std::string tools;
    int n = 0;
    for (const auto& t : m_tools)
        if (t.enabled) tools += " " + std::to_string(++n) + "=" + silk::toolName(t.id);
    silk::activity::write("SESSION", "Enabled tools:" + (tools.empty() ? std::string(" none") : tools));
    for (const auto& v : silk::toolVersions(m_installedMap))
        silk::activity::write("SESSION", std::string(silk::toolName(v.tool)) + " " +
                                             (v.installed.empty() ? "not installed" : v.installed) +
                                             " (tested with " + v.testedText() + ")");
    if (std::string plus = silk::slackpkgPlusVersion(m_installedMap); !plus.empty())
        silk::activity::write("SESSION", "slackpkg+ " + plus + " (tested with " +
                                             silk::ToolVersion{ToolId::Slackpkg, plus, silk::slackpkgPlusTested()}.testedText() + ")");
    silk::activity::write("SESSION", "Settings: " + silk::configPath() + "; installed packages: " +
                                         std::to_string(m_installedMap.size()));
    Log("Activity log: " + U(silk::activity::path()) + "\n", LogInfo);
}

// Silk reads the tools' output; a different version may print it
// differently. Only the version numbers are compared.
void SilkFrame::WarnToolVersions() {
    if (std::string plus = silk::slackpkgPlusVersion(m_installedMap); !plus.empty() && ToolEnabled(ToolId::Slackpkg)) {
        silk::ToolVersion v{ToolId::Slackpkg, plus, silk::slackpkgPlusTested()};
        Log("slackpkg+ " + U(plus) + " is installed: slackpkg also uses the repositories set in "
            "/etc/slackpkg/slackpkgplus.conf, which you can edit in File > Tool configuration.\n",
            LogInfo);
        if (v.differs())
            Log(wxString::Format("slackpkg+ %s is installed, but Silk was tested with %s. If slackpkg's results "
                                 "look wrong, its output may have changed.\n",
                                 U(plus), U(v.testedText())),
                LogWarning);
    }
    for (const auto& v : silk::toolVersions(m_installedMap)) {
        bool enabled = false;
        for (const auto& t : m_tools)
            if (t.id == v.tool) enabled = t.enabled;
        if (!enabled || !v.differs()) continue;
        Log(wxString::Format("%s %s is installed, but Silk was tested with %s. If its results look wrong, "
                             "its output may have changed.\n",
                             silk::toolName(v.tool), U(v.installed), U(v.testedText())),
            LogWarning);
    }
}

void SilkFrame::SetLogFontSize(int points) {
    g_monoSize = std::max(6, std::min(24, points));
    m_log->SetFont(MonoFont());
    // Resize the text already in the log, keeping its colours and weights.
    // The face must be given too: a size alone makes GTK fall back to the
    // default proportional font.
    wxFont mono = MonoFont();
    wxTextAttr size;
    size.SetFontSize(g_monoSize);
    size.SetFontFamily(wxFONTFAMILY_TELETYPE);
    size.SetFontFaceName(mono.GetFaceName());
    m_log->SetStyle(0, m_log->GetLastPosition(), size);
    m_log->Refresh();   // text not shown yet gets its style when it is (FlushLog)
}

void SilkFrame::OnPreferences() {
    PrefsDialog dlg(this, m_tools, g_monoSize, m_darkMode,
                    {m_trayOn, m_autoCheck, m_autoHours, silk::autostartEnabled()}, m_makeJobs);
    if (dlg.ShowModal() != wxID_OK) return;
    if (dlg.MakeJobs() != m_makeJobs) {
        m_makeJobs = dlg.MakeJobs();
        silk::activity::write("ACTION", "Preferences: parallel build jobs " +
                                            (m_makeJobs ? "MAKEFLAGS=" + silk::makeflagsFor(m_makeJobs) : std::string("not set")));
        // a running helper gets it for its next commands (empty: unset)
        if (m_helper && m_helperReady) m_helper->Send({"ENV", "MAKEFLAGS", silk::makeflagsFor(m_makeJobs)});
    }
    m_tools = dlg.Result();
    {
        auto t = dlg.Tray();
        m_trayOn = t.tray;
        m_autoCheck = t.autoCheck;
        m_autoHours = t.hours;
        if (t.atLogin != silk::autostartEnabled()) {
            char self[PATH_MAX];
            ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
            std::string err;
            if (n <= 0 || !silk::setAutostart(t.atLogin, std::string(self, static_cast<size_t>(std::max<ssize_t>(n, 0))), err))
                Log("Could not change starting Silk at login: " + U(err.empty() ? "the path of this program is unknown" : err) + "\n",
                    LogError);
        }
        silk::activity::write("ACTION", std::string("Preferences: tray icon ") + (m_trayOn ? "on" : "off") +
                                            ", automatic checks " +
                                            (m_autoCheck ? "every " + std::to_string(m_autoHours) + " hours" : "off") +
                                            ", start at login " + (silk::autostartEnabled() ? "on" : "off"));
        UpdateTray();
    }
    if (dlg.DarkMode() != m_darkMode) {
        m_darkMode = dlg.DarkMode();
        ApplyDarkMode(m_darkMode);
        for (PkgList* list : {m_updates, m_search, m_installed, m_distro}) list->Recolour();
        Refresh();
        // Package information windows: made again in the new colours, in
        // the same place and on the same tab
        struct Reopen {
            std::string name;
            PkgInfoSourcePtr source;
            wxString tab;
            wxRect where;
        };
        std::vector<Reopen> reopen;
        for (const auto& w : m_infoWindows)
            if (w) {
                reopen.push_back({w->Package(), w->Source(), w->Tab(), w->GetRect()});
                w->Destroy();
            }
        m_infoWindows.clear();
        for (const auto& r : reopen) OpenPackageInfo(r.name, nullptr, r.source, nullptr, r.tab, r.where);
        if (m_libsWindow) {   // and the missing libraries (it checks again)
            wxRect where = m_libsWindow->GetRect();
            m_libsWindow->Destroy();
            m_libsWindow = nullptr;
            ShowMissingLibs();
            if (m_libsWindow) m_libsWindow->SetSize(where);
        }
    }
    RestyleLog();   // dark mode or the tool colours may have changed
    {
        std::string order;
        for (const auto& t : m_tools)
            order += std::string(" ") + silk::toolName(t.id) + (t.enabled ? "" : "(off)");
        silk::activity::write("ACTION", "Preferences changed: tools" + order + ", log font " +
                                            std::to_string(dlg.FontSize()) +
                                            (m_darkMode ? ", dark mode" : ", light mode"));
    }
    SetLogFontSize(dlg.FontSize());
    SaveConfig();
    UpdateStatusBar();
    m_updates->Rebuild();
    m_search->Rebuild();
    BuildDistroRows();   // the installing tool may have changed
}

void SilkFrame::OnClose(wxCloseEvent& e) {
    if (m_tray && !m_quitting && e.CanVeto()) {   // with the tray icon, the window only hides
        Hide();
        e.Veto();
        return;
    }
    if (m_busy && e.CanVeto() &&
        wxMessageBox("A package manager is still running. Quit and interrupt it?", "Quit",
                     wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES) {
        e.Veto();
        return;
    }
    SaveConfig();
    m_async->Detach();
    silk::activity::write("SESSION", "---- Silk closed ----");
    m_timer.Stop();
    m_helper.reset();   // closing the pipe makes the helper stop its child and exit
    if (m_trayHostWatch) g_dbus_connection_signal_unsubscribe(m_sessionBus, m_trayHostWatch);
    m_trayHostWatch = 0;
    if (m_sessionBus) g_object_unref(m_sessionBus);
    m_sessionBus = nullptr;
    DropTray();
    Destroy();
}

// ------------------------------------------------------------ jobs

void SilkFrame::Enqueue(Job job) {
    m_queue.push_back(std::move(job));
    RunNext();
}

void SilkFrame::RunNext() {
    if (m_current) return;
    if (m_queue.empty()) {
        if (m_busy) BatchFinished();
        return;
    }
    SetBusy(true);
    const Job& next = m_queue.front();
    const bool checkJob = silk::isCheckAction(silk::toolName(next.tool), next.action, next.args);
    if (m_helper && m_helperCheckOnly && !checkJob) {   // the check-only helper cannot do this one
        m_helper.reset();
        m_helperReady = false;
        m_helperCheckOnly = false;
    }
    if (!m_helper) {
        const bool checkOnly = checkJob && m_checkRunning && m_checkBackground && geteuid() != 0;
        m_helper = std::make_unique<HelperClient>(
            this, [this](const std::string& l) { OnHelperLine(l); }, [this] { OnHelperExit(); });
        std::string err;
        if (!m_helper->Start(err, checkOnly)) {
            Log(U(err) + "\n", LogError);
            m_helper.reset();
            m_queue.clear();
            if (m_checkRunning) m_checkError = true;
            BatchFinished();
            return;
        }
        m_helperCheckOnly = checkOnly;
        if (checkOnly) {
            m_jobText->SetLabel("Starting the update check...");
            Log("Starting the update checker (it only refreshes and lists updates; no password needed)...\n",
                LogInfo);
        } else {
            m_jobText->SetLabel("Waiting for authentication...");
            Log("Requesting administrator privileges...\n", LogInfo);
        }
        return;
    }
    if (!m_helperReady) return;

    m_current = std::make_unique<Job>(std::move(m_queue.front()));
    m_queue.pop_front();
    m_current->started = time(nullptr);
    std::vector<std::string> fields = {"RUN", silk::toolName(m_current->tool), m_current->action};
    fields.insert(fields.end(), m_current->args.begin(), m_current->args.end());
    {
        std::string req = std::string(silk::toolName(m_current->tool)) + " " + m_current->action;
        if (m_current->action == "write-config" && m_current->args.size() == 2)
            req += " " + m_current->args[0] + " (" + std::to_string(m_current->args[1].size() / 2) + " bytes)";
        else
            for (const auto& a : m_current->args) req += " " + a;
        silk::activity::write("REQUEST", req);
    }
    m_jobText->SetLabel(wxString::Format("Running %s %s...", silk::toolName(m_current->tool),
                                         U(m_current->action)));
    if (!m_helper->Send(fields)) {
        Log("Lost connection to the helper.\n", LogError);
        m_helper.reset();
        m_helperReady = false;
        m_current.reset();
        m_queue.clear();
        BatchFinished();
    }
}

void SilkFrame::OnHelperLine(const std::string& line) {
    if (line.size() < 2 || line[1] != '\t') {   // e.g. a pkexec error message
        Log(U(silk::stripAnsi(line)) + "\n", LogInfo);
        return;
    }
    char tag = line[0];
    std::string text = line.substr(2);
    switch (tag) {
    case 'R': {
        m_helperReady = true;
        Log(m_helperCheckOnly ? "Update checker ready.\n" : "Administrator privileges granted.\n", LogInfo);
        static const char* proxies[] = {"http_proxy", "https_proxy", "ftp_proxy", "no_proxy",
                                        "HTTP_PROXY", "HTTPS_PROXY", "FTP_PROXY", "NO_PROXY"};
        for (const char* p : proxies) {
            wxString v;
            if (wxGetEnv(p, &v) && !v.empty()) m_helper->Send({"ENV", p, S(v)});
        }
        if (m_makeJobs > 0) {   // Preferences > Building (a tool's own .conf still wins)
            m_helper->Send({"ENV", "MAKEFLAGS", silk::makeflagsFor(m_makeJobs)});
        }
        RunNext();
        break;
    }
    case 'C':
        Log("Silk> " + U(text) + "\n", LogCommand, m_current ? m_current->tool : ToolId::Pkgtools);
        break;
    case 'O': {
        std::string clean = silk::stripAnsi(text);
        if (m_current && m_current->keepOutput) m_current->output.push_back(clean);
        if (m_current && m_current->quiet) {   // summarized when the job ends
            // "name:version - description": keep the lines of installed packages
            size_t colon = clean.find(':');
            if (colon != std::string::npos && m_installedMap.count(clean.substr(0, colon)))
                silk::activity::write("OUT", clean);
            break;
        }
        Log(U(clean) + "\n", LogOutput);
        break;
    }
    case 'P': {
        wxString p = U(silk::trim(silk::stripAnsi(text)));
        if (p.length() > 90) p = p.Left(90) + "...";
        if (m_current) m_jobText->SetLabel(wxString::Format("%s: %s", silk::toolName(m_current->tool), p));
        break;
    }
    case 'D':   // file contents for the GUI only: kept with the job, never logged
        if (m_current) m_current->output.push_back(std::string("\x01") + "DATA " + text);
        break;
    case 'X':
        FinishJob(atoi(text.c_str()));
        break;
    default:
        break;
    }
}

void SilkFrame::FinishJob(int code) {
    if (!m_current) return;
    std::unique_ptr<Job> job = std::move(m_current);
    job->code = code;
    silk::activity::write("EXIT", std::string(silk::toolName(job->tool)) + " " + job->action + " -> exit code " +
                                      std::to_string(code));
    if (job->quiet)
        Log(wxString::Format("(%zu lines of output; only those about installed packages are kept in the "
                             "activity log)\n",
                             job->output.size()),
            LogInfo);
    // slackpkg exits with 20 when there is nothing to upgrade/install
    bool nothingToDo = (job->tool == ToolId::Slackpkg && code == 20) || (job->action == "config-diff" && code == 1);
    if (m_checkRunning && code != 0 && !nothingToDo) m_checkError = true;
    if (code != 0 && !job->modifiesSystem && !nothingToDo)
        Log(wxString::Format("(%s %s exited with code %d)\n", silk::toolName(job->tool), U(job->action), code),
            LogInfo);
    if (job->onDone) job->onDone(*job);
    if (job->tool == ToolId::Slackpkg)
        for (const auto& l : job->output)
            if (l.find("You need the GPG key") != std::string::npos) {
                m_batchNotes.push_back("slackpkg cannot check package signatures because the Slackware GPG "
                                       "key is not installed. Run 'slackpkg update gpg' as root once.");
                break;
            }
    if (job->modifiesSystem) {
        m_installedDirty = true;
        PostInstallChecks(*job);
    }
    if (m_cancelRequested) m_queue.clear();
    RunNext();
}

void SilkFrame::OnHelperExit() {
    bool wasReady = m_helperReady, checker = m_helperCheckOnly;
    m_helper.reset();
    m_helperReady = false;
    m_helperCheckOnly = false;
    if (m_checkRunning) m_checkError = true;
    if (!wasReady && checker)
        Log("The update checker could not start: polkit refused it (is Silk's polkit policy installed?).\n",
            LogError);
    else if (!wasReady)
        Log("Could not obtain administrator privileges (authentication cancelled or failed).\n", LogError);
    else if (m_current)
        Log("The helper process terminated unexpectedly.\n", LogError);
    m_current.reset();
    m_queue.clear();
    BatchFinished();
}

void SilkFrame::BatchFinished() {
    SetBusy(false);
    m_cancelRequested = false;
    if (m_installedDirty) {
        m_installedDirty = false;
        ReloadInstalled();
        VerifyApplied();
        RefreshLibIndex(true);
        // Drop updates that are now installed, whichever tool offered them.
        m_updates->Transform([this](PkgRow& r) {
            auto it = m_installedMap.find(r.name);
            r.installed = it == m_installedMap.end() ? "" : silk::versionOf(it->second);
            return !silk::isSatisfied(r, m_installedMap);
        });
        m_search->Transform([this](PkgRow& r) {
            auto it = m_installedMap.find(r.name);
            r.installed = it == m_installedMap.end() ? "" : silk::versionOf(it->second);
            if (silk::isSatisfied(r, m_installedMap)) r.checked = false;
            return true;
        });
    }
    if (!m_batchNotes.empty()) {
        wxString all;
        for (const auto& n : m_batchNotes) all += n + "\n\n";
        m_batchNotes.clear();
        Log(all, LogError);
        if (IsShown()) wxMessageBox(all, "Silk - attention needed", wxOK | wxICON_WARNING, this);
    }
    if (m_newConfigsPending) {
        m_newConfigsPending = false;
        Log("New configuration files (.new) were installed.\n", LogInfo);
        if (wxMessageBox("The packages installed new versions of configuration files you have changed "
                         "(.new files).\nReview them now?",
                         "Configuration files", wxYES_NO | wxICON_QUESTION, this) == wxYES)
            CallAfter([this] { ReviewNewConfigs(); });
    }
    if (m_checkRunning) {
        m_checkRunning = false;
        m_checkBackground = false;
        m_checked = true;
        m_checkFailed = m_checkError;
        m_lastAutoCheck = time(nullptr);   // the next automatic check counts from here
        SaveConfig();
    }
    if (m_helperCheckOnly) {   // the check-only helper is not kept between checks
        m_helper.reset();
        m_helperReady = false;
        m_helperCheckOnly = false;
    }
    UpdateTray();
}

void SilkFrame::RefreshLibIndex(bool warn) {
    m_libIndexFresh = false;
    int gen = ++m_libIndexGen;
    BuildLibIndexInBackground(m_async, [this, warn, gen](LibIndexPtr index) {
        if (gen == m_libIndexGen) {
            m_libIndex = index;
            m_libIndexFresh = true;
        }
        if (!warn) return;
        std::map<std::string, std::vector<const silk::MissingLib*>> byPackage;
        for (const auto& m : index->check.missing)
            if (!m.plugin) byPackage[m.package].push_back(&m);
        if (byPackage.empty()) return;
        wxString text = "Missing libraries: these programs or libraries will not start or load:\n";
        for (const auto& kv : byPackage) {
            std::set<std::string> fixes;
            for (const auto* m : kv.second) fixes.insert(silk::fixText(*m));
            wxString libs;
            for (const auto* m : kv.second) libs += (libs.empty() ? "" : ", ") + U(m->file) + " needs " + U(m->library);
            text += "  " + U(kv.first) + ": " + libs + "\n";
            for (const auto& f : fixes) text += "    -> " + U(f) + "\n";
        }
        text += "See File > Missing libraries.\n";
        Log(text, LogWarning);
    });
}

LibIndexPtr SilkFrame::LibIndexNow() {
    if (!m_libIndexFresh || !m_libIndex) {
        wxBusyCursor busy;
        m_libIndex = std::make_shared<silk::LibIndex>(silk::buildLibIndex());
        m_libIndexFresh = true;
        ++m_libIndexGen;   // a rescan still running is no newer than this
    }
    return m_libIndex;
}

// Check against /var/lib/pkgtools/packages that every requested operation
// really happened (tools may exit 0 after a failed build, or non-zero when
// there was nothing to do).
void SilkFrame::VerifyApplied() {
    if (m_applied.empty()) return;
    wxString failed;
    int nFailed = 0;
    for (const auto& r : m_applied) {
        bool ok;
        if (r.op == "remove") {
            ok = !wxFileExists("/var/lib/pkgtools/packages/" + U(r.id));
        } else if (r.op == "rebuild") {   // its package record must be newer than the batch start
            auto it = m_installedMap.find(r.name);
            struct stat st;
            ok = it != m_installedMap.end() &&
                 stat(("/var/lib/pkgtools/packages/" + it->second).c_str(), &st) == 0 &&
                 st.st_mtime >= m_batchStart - 1;
        } else {
            ok = silk::isSatisfied(r, m_installedMap);
        }
        if (!ok) {
            ++nFailed;
            failed += wxString::Format("\n  %s %s (%s)", U(r.op), U(r.name),
                                       r.tool == ToolId::Pkgtools ? "removepkg" : silk::toolName(r.tool));
        }
    }
    if (nFailed)
        m_batchNotes.push_back(wxString::Format("%d operation(s) did not complete:", nFailed) + failed +
                               "\nSee the log for the tool's messages.");
    else
        Log(wxString::Format("Verified: all %zu operation(s) completed.\n", m_applied.size()), LogInfo);
    m_applied.clear();
}

void SilkFrame::PostInstallChecks(const Job& job) {
    if (job.action == "remove") return;
    bool kernel = false;
    for (const auto& l : job.output)
        if (l.find("kernel image was updated") != std::string::npos) kernel = true;
    for (const auto& a : job.args)
        if (a.rfind("kernel-", 0) == 0) kernel = true;
    if (kernel)
        m_batchNotes.push_back("A kernel package was upgraded. Update your initrd and boot loader "
                               "(e.g. geninitrd, lilo/eliloconfig or grub-mkconfig) before rebooting.");

    // .new configuration files installed by this job (reviewed when the batch ends)
    if (!silk::findNewConfigs(job.started - 1).empty()) m_newConfigsPending = true;
}

// ------------------------------------------------------------ log

void SilkFrame::Log(const wxString& text, int kind, ToolId tool) {
    // Everything shown in the log panel is also kept in the activity log.
    static const char* kinds[] = {"OUT", "CMD", "INFO", "ERROR", "WARN"};
    std::string entry = S(text);
    while (!entry.empty() && entry.back() == '\n') entry.pop_back();
    if (kind == LogCommand && tool != ToolId::Pkgtools) entry = std::string(silk::toolName(tool)) + ": " + entry;
    silk::activity::write(kinds[kind], entry);

    if (kind != LogCommand) tool = ToolId::Pkgtools;   // only commands have the tool's colour
    if (!m_pendingLog.empty() && m_pendingLog.back().kind == kind && m_pendingLog.back().tool == tool)
        m_pendingLog.back().text += text;
    else m_pendingLog.push_back({kind, tool, text});
}

wxTextAttr SilkFrame::LogAttr(int kind, ToolId tool) const {
    // The font must be part of every style: a style without one makes GTK
    // fall back to the default proportional font.
    wxTextAttr attr;
    attr.SetFont(MonoFont());
    switch (kind) {
    case LogCommand: {
        attr.SetFontWeight(wxFONTWEIGHT_BOLD);
        wxColour c = ColourFor(tool);
        attr.SetTextColour(c.IsOk() ? c : m_log->GetForegroundColour());
        break;
    }
    case LogInfo: attr.SetTextColour(GreyText(m_log->GetBackgroundColour())); break;
    case LogError:
        attr.SetTextColour(HueColour(Hue::Error));
        attr.SetFontWeight(wxFONTWEIGHT_BOLD);
        break;
    case LogWarning: attr.SetTextColour(HueColour(Hue::Warning)); break;
    default: attr.SetTextColour(m_log->GetForegroundColour()); break;
    }
    // GTK keeps a background with the text: it must be the current one
    attr.SetBackgroundColour(m_log->GetBackgroundColour());
    if (kind != LogCommand && kind != LogError) attr.SetFontWeight(wxFONTWEIGHT_NORMAL);
    return attr;
}

void SilkFrame::RestyleLog() {
    m_logUpdating = true;
    m_log->Freeze();
    for (const auto& span : m_logSpans) m_log->SetStyle(span.start, span.end, LogAttr(span.kind, span.tool));
    m_log->Thaw();
    m_logUpdating = false;
}

// Adds text at the end of the log without scrolling it: wxTextCtrl's
// AppendText moves the insertion point there, and on GTK that scrolls the
// view to it (when frozen, at Thaw).
void SilkFrame::AppendLogInPlace(const wxString& text) {
#ifdef __WXGTK__
    if (m_logGtk && GTK_IS_BIN(m_logGtk) && GTK_IS_TEXT_VIEW(gtk_bin_get_child(GTK_BIN(m_logGtk)))) {
        GtkTextBuffer* buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(gtk_bin_get_child(GTK_BIN(m_logGtk))));
        GtkTextIter end;
        gtk_text_buffer_get_end_iter(buffer, &end);
        gtk_text_buffer_insert(buffer, &end, text.utf8_str(), -1);
        return;
    }
#endif
    m_log->AppendText(text);
}

void SilkFrame::FlushLog() {
    if (m_pendingLog.empty()) return;
    // Freezing (faster for many pieces) and AppendText both scroll to the end
    // on GTK, so they are only used while following it; otherwise the text
    // goes in without moving the part the user is reading.
    m_logUpdating = true;
    const bool freeze = m_logFollow;
    if (freeze) m_log->Freeze();
    // The oldest text is cut at 2,000,000 characters; not while the user is
    // reading further up (it would move under them), unless it doubles.
    const long length = m_log->GetLastPosition();
    if (length > (m_logFollow ? 2000000 : 4000000)) {
        const long cut = 500000;
        m_log->Remove(0, cut);
        std::vector<LogSpan> kept;
        for (auto span : m_logSpans)
            if (span.end > cut) kept.push_back({std::max(0L, span.start - cut), span.end - cut, span.kind, span.tool});
        m_logSpans = std::move(kept);
    }
    for (const auto& seg : m_pendingLog) {
        long start = m_log->GetLastPosition();
        if (freeze) {
            m_log->SetDefaultStyle(LogAttr(seg.kind, seg.tool));
            m_log->AppendText(seg.text);
        } else {
            AppendLogInPlace(seg.text);
            m_log->SetStyle(start, m_log->GetLastPosition(), LogAttr(seg.kind, seg.tool));
        }
        m_logSpans.push_back({start, m_log->GetLastPosition(), seg.kind, seg.tool});
    }
    m_pendingLog.clear();
    if (freeze) m_log->Thaw();
    m_logUpdating = false;
    if (m_logFollow) m_log->ShowPosition(m_log->GetLastPosition());
}

void SilkFrame::OnTimer(wxTimerEvent&) {
    if (m_busy) m_gauge->Pulse();
    FlushLog();
    if (++m_autoTicks >= 600) {   // every minute (the timer runs every 100 ms)
        m_autoTicks = 0;
        AutoCheckTick();
    }
}

// ============================================================== app

// The wx application: opens the activity log and shows the main window.
class SilkApp : public wxApp {
public:
    // Program start (GUI mode): ignore SIGPIPE (a closed helper pipe must not
    // kill Silk), open the activity log, show the main window.
    bool OnInit() override {
        signal(SIGPIPE, SIG_IGN);
        silk::activity::open("gui");
        SetAppName("silk");
        SetAppDisplayName("Silk");
        wxInitAllImageHandlers();
        // One Silk window per user: a second one (from the menu while the
        // tray one runs, say) would run its own jobs and helper alongside.
        std::string logPath = silk::activity::path();
        std::string lockPath = logPath.substr(0, logPath.rfind('/') + 1) + "silk.lock";
        pid_t other = 0;
        if (!silk::lockSingleInstance(lockPath, &other)) {
            std::string who = other ? " (pid " + std::to_string(other) + ")" : "";
            silk::activity::write("RESULT", "another Silk is already running" + who + "; quit");
            if (!silk::g_autostart) {   // at login: quietly
                ApplyDarkMode(silk::loadSettings().darkMode);   // no main window has done it yet
                wxMessageBox("Silk is already running" + U(who) +
                                 ".\n\nOnly one Silk can run at a time. Look for its window, or for its "
                                 "icon in the system tray.",
                             "Silk", wxOK | wxICON_WARNING);
            }
            return false;
        }
        auto* frame = new SilkFrame;
        // at login with the tray icon, Silk starts in the tray
        if (!(silk::g_autostart && frame->TrayActive())) frame->Show();
        return true;
    }
};

} // namespace silk::gui

wxIMPLEMENT_APP_NO_MAIN(silk::gui::SilkApp);
