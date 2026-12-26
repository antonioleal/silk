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
#include "guiutil.h"
#include "pkglist.h"
#include "frame.h"

#include <wx/wx.h>
#ifdef __WXGTK__
#include <gtk/gtk.h>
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
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { ShowAbout(); }, wxID_ABOUT);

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
