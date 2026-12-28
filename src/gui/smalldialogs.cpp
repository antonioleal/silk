// Silk - the smaller windows: Help > About Silk, Help > Using Silk (F1) and
// File > Missing libraries (F7).
#include "frame.h"

#include "activitylog.h"
#include "config.h"
#include "helptext.h"
#include "libcheck.h"
#include <wx/html/htmlwin.h>
#include <wx/hyperlink.h>
#include <wx/tokenzr.h>
#include <algorithm>

namespace silk::gui {

namespace {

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
        : wxDialog(parent, wxID_ANY, _("About Silk"), wxDefaultPosition, wxDefaultSize,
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
        auto* version = new wxStaticText(this, wxID_ANY, wxString::Format(_("Version %s"), SILK_VERSION_STRING));
        version->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        side->Add(version, 0, wxBOTTOM, FromDIP(10));
        const wxString whatText =
            _("A practical front end to the Slackware package managers slackpkg, sbopkg, slapt-get and "
              "slapt-src. It unifies their syntax and execution, so binary packages and SlackBuilds are "
              "handled alike, all just as packages.");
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
        s->Add(heading(_("Package managers")), 0, wxLEFT | wxRIGHT, FromDIP(16));
        auto* grid = new wxFlexGridSizer(4, FromDIP(4), FromDIP(18));
        for (const wxString& h : {_("Tool"), _("Installed"), _("Tested with"), wxString()}) {
            auto* l = new wxStaticText(this, wxID_ANY, h);
            l->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
            grid->Add(l);
        }
        for (const auto& v : silk::toolVersions(inst)) {
            grid->Add(new wxStaticText(this, wxID_ANY, silk::toolName(v.tool)));
            grid->Add(new wxStaticText(this, wxID_ANY, v.installed.empty() ? _("not installed")
                                                                           : U(v.installed)));
            grid->Add(new wxStaticText(this, wxID_ANY, U(v.testedText())));
            auto* state = new wxStaticText(this, wxID_ANY, v.installed.empty() ? wxString()
                                                           : v.differs()          ? _("differs")
                                                                                  : _("ok"));
            if (v.differs()) state->SetForegroundColour(HueColour(Hue::Warning));
            grid->Add(state);
            // slackpkg+ is part of slackpkg when it is there
            if (v.tool == ToolId::Slackpkg) {
                silk::ToolVersion plus{ToolId::Slackpkg, silk::slackpkgPlusVersion(inst), silk::slackpkgPlusTested()};
                if (plus.installed.empty()) continue;
                grid->Add(new wxStaticText(this, wxID_ANY, "  " + _("with slackpkg+")));
                grid->Add(new wxStaticText(this, wxID_ANY, U(plus.installed)));
                grid->Add(new wxStaticText(this, wxID_ANY, U(plus.testedText())));
                auto* ps = new wxStaticText(this, wxID_ANY, plus.differs() ? _("differs") : _("ok"));
                if (plus.differs()) ps->SetForegroundColour(HueColour(Hue::Warning));
                grid->Add(ps);
            }
        }
        s->Add(grid, 0, wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, FromDIP(16));

        s->Add(heading(_("Credits")), 0, wxLEFT | wxRIGHT, FromDIP(16));
        auto* credits = new wxStaticText(
            this, wxID_ANY,
            _("slackpkg by Roberto F. Batista and Evaldo Gardenali\n"
              "slackpkg+ by Matteo Rossini and Eric Hameleers\n"
              "sbopkg by Chess Griffin, Mauro Giachero, slakmagik and Willy Sudiarto Raharjo\n"
              "slapt-get and slapt-src by Jason Woodward") +
                "\n" + wxString::Format(_("Built with %s."), wxString(wxVERSION_STRING)));
        s->Add(credits, 0, wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, FromDIP(16));

        s->Add(heading(_("License")), 0, wxLEFT | wxRIGHT, FromDIP(16));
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

// File > Missing libraries: the installed programs and libraries that need a
// shared library nothing on the system provides, with what would fix each
// one. Plugins and modules (which fail only when used, and in bundled
// programs often need things that are optional) are hidden unless asked for.
class MissingLibsDialog : public wxDialog {
public:
    // open is called with the name of a package clicked in the list.
    MissingLibsDialog(wxWindow* parent, OpenPackageFn open)
        : wxDialog(parent, wxID_ANY, _("Missing libraries"), wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_target(std::make_shared<AsyncTarget>(this)) {
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* intro = new wxStaticText(
            this, wxID_ANY,
            _("Installed programs and libraries that need a shared library nothing on the system provides: "
              "they fail to start or to load. This happens when a library is upgraded to a new version "
              "(rebuild what needs it) or removed. Only shared libraries are checked."));
        intro->Wrap(FromDIP(960));
        s->Add(intro, 0, wxALL, FromDIP(12));
        m_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(980, 300)),
                                wxLC_REPORT | wxLC_HRULES | wxLC_SINGLE_SEL);
        m_list->AppendColumn(_("Package"), wxLIST_FORMAT_LEFT, FromDIP(190));
        m_list->AppendColumn(_("File"), wxLIST_FORMAT_LEFT, FromDIP(210));
        m_list->AppendColumn(_("Needs"), wxLIST_FORMAT_LEFT, FromDIP(130));
        m_list->AppendColumn(_("What to do"), wxLIST_FORMAT_LEFT, FromDIP(440));
        m_resort = MakeSortable(m_list);   // click a heading
        LinkRows(m_list, [this, open](long item) {   // click a package: its information
            silk::PkgId p;
            if (!silk::splitPackage(S(m_list->GetItemText(item, 0)), p)) return;
            CallAfter([open, name = p.name] { open(name); });   // after the click is handled
        });
        s->Add(m_list, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(12));
        m_plugins = new wxCheckBox(this, wxID_ANY, _("Show plugins and modules"));
        s->Add(m_plugins, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));
        m_info = new wxStaticText(this, wxID_ANY, "");
        s->Add(m_info, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, FromDIP(12));

        auto* row = new wxBoxSizer(wxHORIZONTAL);
        m_again = new wxButton(this, wxID_ANY, _("Check again"));
        auto* close = new wxButton(this, wxID_CLOSE, _("Close"));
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
        m_info->SetLabel(_("Checking the installed programs and libraries..."));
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
        m_plugins->SetLabel(wxString::Format(_("Show plugins and modules (%zu)"), plugins));
        wxString info = wxString::Format(wxPLURAL("%zu file checked.", "%zu files checked.", m_result.filesChecked),
                                         m_result.filesChecked) +
                        " ";
        size_t main = m_result.missing.size() - plugins;
        if (main == 0) info += _("No program or library is missing anything.");
        else
            info += wxString::Format(wxPLURAL("%zu package with missing libraries.",
                                              "%zu packages with missing libraries.", packages.size()),
                                     packages.size());
        if (plugins)
            info += " " + wxString::Format(wxPLURAL("%zu plugin or module needs libraries that are not installed; "
                                                    "it only fails when it is used.",
                                                    "%zu plugins or modules need libraries that are not installed; "
                                                    "they only fail when they are used.",
                                                    plugins),
                                           plugins);
        if (!m_result.haveFileLists)
            info += "\n" + _("slackpkg's file lists are not there, so Silk cannot tell which Slackware package has a "
                             "library: they are downloaded by \"slackpkg update\".");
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

// Help > Using Silk: an index of topics on the left, the selected topic on
// the right. The text is in helptext.cpp. Not modal, so it can stay open
// next to the main window.
class HelpDialog : public wxDialog {
public:
    explicit HelpDialog(wxWindow* parent)
        : wxDialog(parent, wxID_ANY, _("Using Silk"), wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX) {
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* main = new wxBoxSizer(wxHORIZONTAL);
        // the pages in the language of the interface (English without one)
        m_topics = &silk::helpTopics(S(wxTranslations::Get() ? wxTranslations::Get()->GetBestTranslation("silk", wxLANGUAGE_ENGLISH_US)
                                                            : wxString()));
        m_index = new wxListBox(this, wxID_ANY);
        int width = FromDIP(230);   // at least; wide enough for the longest title
        for (const auto& t : *m_topics) {
            m_index->Append(wxString::FromUTF8(t.title));
            width = std::max(width, m_index->GetTextExtent(wxString::FromUTF8(t.title)).x + FromDIP(24));
        }
        m_index->SetMinSize(wxSize(width, -1));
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

    // Shows help topic number topic (index into the topics).
    void ShowTopic(int topic) {
        const auto& topics = *m_topics;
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
    const std::vector<silk::HelpTopic>* m_topics = nullptr;
    wxListBox* m_index = nullptr;
    wxHtmlWindow* m_page = nullptr;
};

} // namespace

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

void SilkFrame::ShowHelp() {
    if (!m_help) m_help = new HelpDialog(this);
    else static_cast<HelpDialog*>(m_help)->ShowTopic(static_cast<HelpDialog*>(m_help)->Topic());   // colours may have changed
    m_help->Show();
    m_help->Raise();
}

// Help > About Silk.
void SilkFrame::ShowAbout() {
    AboutDialog dlg(this, m_installedMap);
    dlg.ShowModal();
}

} // namespace silk::gui
