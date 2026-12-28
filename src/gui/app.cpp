// Silk - the wx application of the graphical interface: start-up, one Silk
// per user, the main window.
#include "frame.h"

#include "activitylog.h"
#include "config.h"
#include "i18n.h"
#include "runningtools.h"
#include <csignal>
#include <gtk/gtk.h>
#include <string>

namespace silk::gui {

namespace {

// The interface language: the one chosen in Preferences, or the system's.
// Silk's catalog and wxWidgets' own; the core's texts (silk::tr) go through
// the same translations.
void SetUpTranslations(const std::string& language) {
    wxFileTranslationsLoader::AddCatalogLookupPathPrefix(U(silk::localeDir()));
    auto* t = new wxTranslations;
    wxTranslations::Set(t);
    if (!language.empty()) t->SetLanguage(U(language));
    t->AddStdCatalog();
    t->AddCatalog("silk", wxLANGUAGE_ENGLISH_US);
    silk::setTranslator({[](const char* text) { return S(wxGetTranslation(wxString::FromUTF8(text))); },
                         [](const char* one, const char* many, unsigned long n) {
                             return S(wxGetTranslation(wxString::FromUTF8(one), wxString::FromUTF8(many), n));
                         }});
}

// GTK draws the stock buttons (OK, Cancel, Close, Up...) with its own words,
// in the system's language: give them wxWidgets' words instead, in the
// language chosen for Silk.
void UseOwnStockLabel(wxButton* b) {
    GtkButton* g = GTK_BUTTON(b->GetHandle());
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    if (!wxIsStockID(b->GetId()) || !gtk_button_get_use_stock(g)) return;
    gtk_button_set_use_stock(g, FALSE);
    G_GNUC_END_IGNORE_DEPRECATIONS
    wxString label = wxGetStockLabel(b->GetId());   // "&Close": GTK marks the mnemonic with _
    label.Replace("_", "__");
    label.Replace("&", "_");
    gtk_button_set_label(g, label.utf8_str());
    gtk_button_set_use_underline(g, TRUE);
}

} // namespace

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
        m_ownLanguage = !silk::loadSettings().language.empty();
        SetUpTranslations(silk::loadSettings().language);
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
                wxMessageBox((other ? wxString::Format(_("Silk is already running (pid %d)."), static_cast<int>(other))
                                    : _("Silk is already running.")) +
                                 "\n\n" +
                                 _("Only one Silk can run at a time. Look for its window, or for its icon in the "
                                   "system tray."),
                             "Silk", wxOK | wxICON_WARNING);
            }
            return false;
        }
        auto* frame = new SilkFrame;
        // at login with the tray icon, Silk starts in the tray
        if (!(silk::g_autostart && frame->TrayActive())) frame->Show();
        return true;
    }

    // Every new button passes here (wxEVT_CREATE, when GTK realizes it).
    int FilterEvent(wxEvent& event) override {
        if (m_ownLanguage && event.GetEventType() == wxEVT_CREATE)
            if (auto* b = wxDynamicCast(event.GetEventObject(), wxButton)) UseOwnStockLabel(b);
        return Event_Skip;
    }

private:
    bool m_ownLanguage = false;   // a language chosen in Preferences, not the system's
};

} // namespace silk::gui

wxIMPLEMENT_APP_NO_MAIN(silk::gui::SilkApp);
