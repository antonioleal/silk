// Silk - File > Preferences (F2): the package managers, their order and
// colours, the log font, dark mode, the tray, parallel builds.
#include "frame.h"

#include "config.h"
#include "activitylog.h"
#include "i18n.h"
#include <wx/clrpicker.h>
#include <wx/rearrangectrl.h>
#include <wx/spinctrl.h>
#include <wx/taskbar.h>
#include <climits>
#include <unistd.h>

namespace silk::gui {

namespace {

// Edit > Preferences: which package managers are used and in what order,
// their colours, the font size of the log, dark mode and the language.
// Result(), FontSize(), DarkMode() and Language() give the edited values
// after ShowModal() returned wxID_OK.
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
                const TraySettings& tray, int makeJobs, const std::string& language)
        : wxDialog(parent, wxID_ANY, _("Preferences"), wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_tools(tools) {
        auto* top = new wxBoxSizer(wxVERTICAL);

        top->Add(new wxStaticText(this, wxID_ANY,
                                  _("Package managers, in order of execution (untick to disable):")),
                 0, wxALL, 10);
        wxArrayString items;
        wxArrayInt order;
        for (size_t i = 0; i < m_tools.size(); ++i) {
            wxString label = silk::toolName(m_tools[i].id);
            if (!silk::toolAvailable(m_tools[i].id)) label += "  " + _("(not installed)");
            items.Add(label);
            order.Add(m_tools[i].enabled ? static_cast<int>(i) : ~static_cast<int>(i));
        }
        m_rearrange = new wxRearrangeCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(380, 140)),
                                          order, items);
        top->Add(m_rearrange, 1, wxEXPAND | wxLEFT | wxRIGHT, 10);

        auto* colours = new wxStaticBoxSizer(wxVERTICAL, this, _("Colours"));
        auto* grid = new wxFlexGridSizer(2, FromDIP(8), FromDIP(12));
        for (auto& t : m_tools) {
            grid->Add(new wxStaticText(colours->GetStaticBox(), wxID_ANY, silk::toolName(t.id)), 0,
                      wxALIGN_CENTER_VERTICAL);
            auto* picker = new wxColourPickerCtrl(colours->GetStaticBox(), wxID_ANY, t.colour);
            m_pickers[t.id] = picker;
            grid->Add(picker);
        }
        colours->Add(grid, 0, wxALL, 8);
        auto* reset = new wxButton(colours->GetStaticBox(), wxID_ANY, _("Default colours"));
        reset->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            for (auto& p : m_pickers) p.second->SetColour(DefaultColour(p.first, WillBeDark()));
        });
        colours->Add(reset, 0, wxLEFT | wxBOTTOM, 8);
        top->Add(colours, 0, wxEXPAND | wxALL, 10);

        auto* log = new wxStaticBoxSizer(wxHORIZONTAL, this, _("Log"));
        log->Add(new wxStaticText(log->GetStaticBox(), wxID_ANY, _("Font size (points):")), 0,
                 wxALIGN_CENTER_VERTICAL | wxALL, 8);
        m_fontSize = new wxSpinCtrl(log->GetStaticBox(), wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                                    wxSP_ARROW_KEYS, 6, 24, fontSize);
        log->Add(m_fontSize, 0, wxALIGN_CENTER_VERTICAL | wxTOP | wxBOTTOM, 8);
        log->Add(new wxStaticText(log->GetStaticBox(), wxID_ANY, _("(also Ctrl + mouse wheel over the log)")), 0,
                 wxALIGN_CENTER_VERTICAL | wxALL, 8);
        top->Add(log, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

        auto* look = new wxStaticBoxSizer(wxVERTICAL, this, _("Appearance"));
        m_dark = new wxCheckBox(look->GetStaticBox(), wxID_ANY, _("Dark mode"));
        m_dark->SetValue(darkMode);
        // the default tool colours follow the background
        m_dark->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
            for (auto& p : m_pickers) p.second->SetColour(AdaptColour(p.first, p.second->GetColour(), WillBeDark()));
        });
        look->Add(m_dark, 0, wxALL, 8);
        if (g_themeDark)
            look->Add(new wxStaticText(look->GetStaticBox(), wxID_ANY, _("(the desktop theme is already dark)")), 0,
                      wxLEFT | wxRIGHT | wxBOTTOM, 8);
        {   // the language: the system's, then those with a catalog, by their own names
            auto* row = new wxBoxSizer(wxHORIZONTAL);
            row->Add(new wxStaticText(look->GetStaticBox(), wxID_ANY, _("Language:")), 0, wxALIGN_CENTER_VERTICAL);
            m_language = new wxChoice(look->GetStaticBox(), wxID_ANY);
            m_language->Append(_("System default"));
            m_codes.push_back("");
            std::vector<std::string> codes = {"en"};
            wxArrayString found = wxTranslations::Get() ? wxTranslations::Get()->GetAvailableTranslations("silk")
                                                        : wxArrayString();
            for (const char* c : silk::translatedLanguages())
                for (const auto& f : found)
                    if (f == c || f.StartsWith(wxString(c) + "_")) {
                        codes.push_back(c);
                        break;
                    }
            if (!language.empty() && std::find(codes.begin(), codes.end(), language) == codes.end())
                codes.push_back(language);   // chosen before, its catalog gone: still shown
            std::sort(codes.begin(), codes.end(), [](const std::string& a, const std::string& b) {
                return wxString::FromUTF8(silk::nativeLanguageName(a)).CmpNoCase(
                           wxString::FromUTF8(silk::nativeLanguageName(b))) < 0;
            });
            for (const auto& c : codes) {
                m_language->Append(wxString::FromUTF8(silk::nativeLanguageName(c)));
                m_codes.push_back(c);
            }
            auto at = std::find(m_codes.begin(), m_codes.end(), language);
            m_language->SetSelection(at == m_codes.end() ? 0 : static_cast<int>(at - m_codes.begin()));
            row->Add(m_language, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
            auto* when = new wxStaticText(look->GetStaticBox(), wxID_ANY, _("(when Silk starts again)"));
            when->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
            row->Add(when, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
            look->Add(row, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);
        }
        top->Add(look, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

        auto* traySizer = new wxStaticBoxSizer(wxVERTICAL, this, _("System tray and login"));
        wxWindow* tb = traySizer->GetStaticBox();
        const bool available = wxTaskBarIcon::IsAvailable();
        m_tray = new wxCheckBox(tb, wxID_ANY, _("Show an icon in the system tray"));
        m_tray->SetValue(tray.tray && available);
        traySizer->Add(m_tray, 0, wxLEFT | wxRIGHT | wxTOP, 8);
        if (!available) {
            m_tray->Disable();
            auto* note = new wxStaticText(tb, wxID_ANY, _("No system tray is available on this desktop."));
            note->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
            traySizer->Add(note, 0, wxLEFT | wxRIGHT | wxTOP, 8);
        }
        auto* every = new wxBoxSizer(wxHORIZONTAL);
        m_autoCheck = new wxCheckBox(tb, wxID_ANY, _("Check for updates automatically, every"));
        m_autoCheck->SetValue(tray.autoCheck);
        m_hours = new wxSpinCtrl(tb, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS,
                                 silk::kMinAutoCheckHours, silk::kMaxAutoCheckHours, tray.hours);
        m_hoursLabel = new wxStaticText(tb, wxID_ANY, _("hours"));
        every->Add(m_autoCheck, 0, wxALIGN_CENTER_VERTICAL);
        every->Add(m_hours, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
        every->Add(m_hoursLabel, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
        auto* indent = new wxBoxSizer(wxHORIZONTAL);   // under the tray check box: part of it
        indent->AddSpacer(FromDIP(24));
        indent->Add(every);
        traySizer->Add(indent, 0, wxLEFT | wxRIGHT | wxTOP, 8);
        m_atLogin = new wxCheckBox(tb, wxID_ANY, _("Start Silk at login (in the tray when the icon is shown)"));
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
        auto* build = new wxStaticBoxSizer(wxVERTICAL, this, _("Building (sbopkg, slapt-src)"));
        wxWindow* bb = build->GetStaticBox();
        auto* jobsRow = new wxBoxSizer(wxHORIZONTAL);
        m_makeOn = new wxCheckBox(bb, wxID_ANY, _("Parallel build jobs (MAKEFLAGS=-jN):"));
        m_makeOn->SetValue(makeJobs > 0);
        const int cpus = std::max(1, static_cast<int>(sysconf(_SC_NPROCESSORS_ONLN)));
        m_makeJobs = new wxSpinCtrl(bb, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 1,
                                    silk::kMaxMakeJobs, makeJobs > 0 ? makeJobs : cpus);
        jobsRow->Add(m_makeOn, 0, wxALIGN_CENTER_VERTICAL);
        jobsRow->Add(m_makeJobs, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
        jobsRow->Add(new wxStaticText(bb, wxID_ANY, wxString::Format(wxPLURAL("(this computer has %d processor)", "(this computer has %d processors)", cpus), cpus)), 0,
                     wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
        build->Add(jobsRow, 0, wxLEFT | wxRIGHT | wxTOP, 8);
        auto* noteText = new wxStaticText(bb, wxID_ANY, _("Unticked, Silk leaves MAKEFLAGS alone."));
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
    // The language chosen: "pt", ...; empty for the system's.
    std::string Language() const {
        int sel = m_language->GetSelection();
        return sel > 0 && static_cast<size_t>(sel) < m_codes.size() ? m_codes[static_cast<size_t>(sel)] : "";
    }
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
    wxChoice* m_language = nullptr;
    std::vector<std::string> m_codes;   // per entry of m_language
    // The background will be dark with the dialog's settings.
    bool WillBeDark() const { return m_dark->GetValue() || g_themeDark; }
};

} // namespace

void SilkFrame::OnPreferences() {
    PrefsDialog dlg(this, m_tools, g_monoSize, m_darkMode,
                    {m_trayOn, m_autoCheck, m_autoHours, silk::autostartEnabled()}, m_makeJobs, m_language);
    if (dlg.ShowModal() != wxID_OK) return;
    if (dlg.Language() != m_language) {
        m_language = dlg.Language();
        silk::activity::write("ACTION", "Preferences: language " + (m_language.empty() ? "system default" : m_language));
        Log(_("The new language is used when Silk starts again.") + "\n", LogInfo);
    }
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
                Log(wxString::Format(_("Could not change starting Silk at login: %s"),
                                     err.empty() ? _("the path of this program is unknown") : U(err)) +
                        "\n",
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
        ReopenInfoWindows();   // in the new colours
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

} // namespace silk::gui
