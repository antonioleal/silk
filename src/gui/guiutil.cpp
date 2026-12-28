// Silk - helpers shared by the windows of the graphical interface: text
// conversion, fonts, light and dark mode, colours, list rows, the diff view,
// the logo, background scans. See guiutil.h.
#include "guiutil.h"

#include "config.h"
#include "libcheck.h"

#include <wx/filename.h>
#include <wx/mstream.h>
#ifdef __WXGTK__
#include <gtk/gtk.h>
#endif

#include <sstream>
#include <thread>

#include "logo_png.h"

namespace silk::gui {

namespace {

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

} // namespace

wxString U(const std::string& s) { return wxString::FromUTF8(s.c_str()); }
std::string S(const wxString& s) { return std::string(s.utf8_str()); }

// Monospace font for the log, diffs and scripts; size set in Preferences.
int g_monoSize = 10;
wxFont MonoFont() { return wxFontInfo(g_monoSize).Family(wxFONTFAMILY_TELETYPE); }

// ---- light and dark mode

bool g_themeDark = false;   // the GTK theme is dark by itself (found at startup)
bool g_dark = false;        // the windows are dark: Preferences > Dark mode, or a dark theme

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
wxStaticText* PlainText(wxWindow* parent, const wxString& text, long style) {
    auto* st = new wxStaticText(parent, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, style);
    st->SetLabelText(text);
    return st;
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

// A tool's default colour (wxNullColour for Pkgtools, which has none), for
// a dark background or a light one.
wxColour DefaultColour(ToolId id, bool dark) {
    std::string c = silk::defaultColour(id, dark);
    return c.empty() ? wxNullColour : wxColour(U(c));
}

// A tool colour still at the default for the other background becomes the
// default for this one (dark true: a dark background); chosen colours stay.
wxColour AdaptColour(ToolId id, const wxColour& c, bool dark) {
    return c == DefaultColour(id, !dark) ? DefaultColour(id, dark) : c;
}

void BuildLibIndexInBackground(std::shared_ptr<AsyncTarget> target, std::function<void(LibIndexPtr)> done) {
    std::thread([target, done] {
        LibIndexPtr index = std::make_shared<silk::LibIndex>(silk::buildLibIndex());
        std::lock_guard<std::mutex> lock(target->mtx);
        if (target->handler) target->handler->CallAfter([done, index] { done(index); });
    }).detach();
}

// Unified diff in a window, with added/removed lines coloured.
// A read-only text control showing a unified diff, added lines green,
// removed lines red.
wxTextCtrl* DiffText(wxWindow* parent, const std::vector<std::string>& lines) {
    auto* text = new wxTextCtrl(parent, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                                wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxTE_DONTWRAP);
    text->SetFont(MonoFont());
    const wxColour normal = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
    text->Freeze();
    if (lines.empty()) text->AppendText(_("The files are identical.") + "\n");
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
              const wxString& ask, const wxString& problems) {
    wxDialog dlg(parent, wxID_ANY, title, wxDefaultPosition, parent->FromDIP(wxSize(860, 600)),
                 wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    auto* s = new wxBoxSizer(wxVERTICAL);
    s->Add(new wxStaticText(&dlg, wxID_ANY, _("Lines starting with - are only in your current file, "
                                              "lines starting with + only in the new one.")),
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

// Makes the rows of list open the package named in their first column when
// it is installed (see LinkRows).
void LinkPackages(wxListCtrl* list, const silk::InstalledMap& installed, OpenPackageFn open) {
    LinkRows(list, [list, &installed, open](long item) {
        std::string name = S(list->GetItemText(item, 0));
        if (installed.count(name)) open(name);   // others have no information to show
    });
}

int MessageBox(const wxString& message, const wxString& caption, long style, wxWindow* parent) {
    if (!(style & (wxOK | wxYES_NO | wxCANCEL))) style |= wxOK;
    if (!(style & wxICON_MASK)) style |= (style & wxYES) ? wxICON_QUESTION : wxICON_INFORMATION;
    wxMessageDialog dialog(parent, message, caption, style);
    // every label: one left unset would still be GTK's
    dialog.SetYesNoCancelLabels(wxGetStockLabel(wxID_YES), wxGetStockLabel(wxID_NO), wxGetStockLabel(wxID_CANCEL));
    dialog.SetOKLabel(wxGetStockLabel(wxID_OK));
    switch (dialog.ShowModal()) {
    case wxID_OK: return wxOK;
    case wxID_YES: return wxYES;
    case wxID_NO: return wxNO;
    default: return wxCANCEL;
    }
}

} // namespace silk::gui
