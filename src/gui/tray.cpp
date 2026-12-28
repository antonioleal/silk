// Silk - the icon in the system tray and the automatic update checks it
// makes in the background.
#include "frame.h"

#include "activitylog.h"
#include "config.h"

#include <wx/mstream.h>
#include <wx/taskbar.h>
#ifdef __WXGTK__
#include <gtk/gtk.h>
#ifdef GDK_WINDOWING_X11
// From <gdk/gdkx.h>, which is not included: its X11 macros (None, Status...)
// clash with names used here.
extern "C" guint32 gdk_x11_get_server_time(GdkWindow* window);
#endif
#endif

#include <fstream>
#include <sstream>

#include "tray_png.h"

namespace silk::gui {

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
        m->Append(ID_OPEN, _("Open Silk"));
        m->Append(ID_CHECK, _("Check for updates"));
        m->Enable(ID_CHECK, !m_busy);
        m->AppendSeparator();
        m->Append(ID_QUIT, _("Quit"));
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
    if (m_checkRunning) tip = _("Checking for updates...");
    else if (m_checkFailed) tip = _("The last update check failed (see the log)");
    else if (!m_checked) tip = _("Updates not checked yet");
    else if (n == 0) tip = _("No updates");
    else {
        tip = wxString::Format(wxPLURAL("%zu update available", "%zu updates available", n), n);
        size_t sec = m_updates->SecurityCount(false);
        if (sec) tip += ", " + wxString::Format(wxPLURAL("%zu security fix", "%zu security fixes", sec), sec);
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
        why = _("the path of this program is unknown");
        return false;
    }
    self[n] = '\0';
    std::ifstream f("/usr/share/polkit-1/actions/io.github.antonioleal.silk.policy");
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string policy = ss.str();
    size_t check = policy.find("io.github.antonioleal.silk.check");
    if (check == std::string::npos || policy.find(">" + std::string(self) + "</annotate>", check) == std::string::npos) {
        why = wxString::Format(_("Silk's polkit policy for %s, with its update check action, is not installed "
                                 "(install Silk to /usr)"),
                               self);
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

} // namespace silk::gui
