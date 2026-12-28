// Silk - File > Install package managers (F4), and the offer at the first
// run to install slackpkg and sbopkg when they are missing.
#include "frame.h"

#include "activitylog.h"
#include "helper.h"

namespace silk::gui {

// ------------------------------------------------------------ installing package managers

void SilkFrame::OfferMissingTools() {
    // slackpkg and sbopkg are installed from a package file; only those this
    // system lacks and Silk has a package for are offered
    bool slackpkg = !silk::toolAvailable(ToolId::Slackpkg) && silk::toolPackage("slackpkg");
    bool sbopkg = !silk::toolAvailable(ToolId::Sbopkg);
    if (!slackpkg && !sbopkg) return;
    wxString text, label;
    if (slackpkg && sbopkg) {
        text = _("slackpkg and sbopkg are not installed. With slackpkg, Silk can install and upgrade "
                 "Slackware's own packages; with sbopkg, it can build and install the SlackBuilds of "
                 "SlackBuilds.org.\n\nDownload and install them now? slackpkg comes from "
                 "mirrors.slackware.com and sbopkg from github.com/sbopkg; each is checked before it "
                 "is installed.");
        label = _("Install both");
    } else if (slackpkg) {
        text = _("slackpkg is not installed. With it, Silk can install and upgrade Slackware's own "
                 "packages.\n\nDownload and install slackpkg now? Its package comes from "
                 "mirrors.slackware.com and is checked before it is installed.");
        label = wxString::Format(_("Install %s"), "slackpkg");
    } else {
        text = _("sbopkg is not installed. With it, Silk can build and install the SlackBuilds of "
                 "SlackBuilds.org.\n\nDownload and install sbopkg now? Its release package is "
                 "downloaded from github.com/sbopkg and checked before it is installed.");
        label = wxString::Format(_("Install %s"), "sbopkg");
    }
    wxMessageDialog ask(this, text + "\n\n" + _("You can also do this later with File > Install package managers."),
                        _("Welcome to Silk"), wxYES_NO | wxYES_DEFAULT | wxICON_QUESTION);
    ask.SetYesNoLabels(label, _("Not now"));
    if (ask.ShowModal() == wxID_YES) InstallTools(slackpkg, sbopkg, false, false);
}

void SilkFrame::ChooseToolsToInstall() {
    if (m_busy) {
        wxMessageBox(_("Please wait until the running task ends."), "Silk", wxOK | wxICON_INFORMATION, this);
        return;
    }
    enum { kSlackpkg, kSbopkg, kSlaptGet, kSlaptSrc, kCount };
    const ToolId ids[kCount] = {ToolId::Slackpkg, ToolId::Sbopkg, ToolId::SlaptGet, ToolId::SlaptSrc};
    const bool haveSlackpkg = silk::toolPackage("slackpkg") != nullptr;
    const wxString what[kCount] = {haveSlackpkg ? _("Slackware's package from mirrors.slackware.com, checked before it is installed")
                                                : _("Silk has no slackpkg package for this Slackware release"),
                                   _("release package from github.com/sbopkg, checked before it is installed"),
                                   _("built from SlackBuilds.org with sbopkg"),
                                   _("built from SlackBuilds.org with sbopkg; needs slapt-get")};
    wxDialog dlg(this, wxID_ANY, _("Install package managers"));
    auto* s = new wxBoxSizer(wxVERTICAL);
    s->Add(new wxStaticText(&dlg, wxID_ANY, _("Choose the package managers to install:")), 0, wxALL, FromDIP(12));
    wxCheckBox* box[kCount];
    bool installed[kCount];
    for (int i = 0; i < kCount; ++i) {
        std::string ver = silk::installedToolVersion(ids[i], m_installedMap);
        installed[i] = !ver.empty();
        box[i] = new wxCheckBox(&dlg, wxID_ANY, silk::toolName(ids[i]));
        auto* note = PlainText(&dlg, installed[i] ? wxString::Format(_("installed (%s)"), U(ver)) : what[i]);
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
    ok->SetLabel(_("Install"));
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
        wxMessageBox(_("Silk has no slackpkg package for this Slackware release."), _("Install package managers"),
                     wxOK | wxICON_INFORMATION, this);
        return;
    }

    wxString steps;
    auto download = [](const std::string& url) {
        return "- " + wxString::Format(_("download %s, check its SHA-256 and install it"), U(url)) + "\n";
    };
    if (slackpkg) steps += download(slackpkgPackage->url);
    if (sbopkg) steps += download(silk::toolPackage("sbopkg")->url);
    if (sync) steps += "- " + _("download sbopkg's copy of SlackBuilds.org (sbopkg -r)") + "\n";
    if (slaptGet) steps += "- " + wxString::Format(_("build and install %s with sbopkg"), "slapt-get") + "\n";
    if (slaptSrc) steps += "- " + wxString::Format(_("build and install %s with sbopkg"), "slapt-src") + "\n";
    if (wxMessageBox(_("Silk will:") + "\n\n" + steps + "\n" + _("Continue?"), _("Install package managers"),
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
                DropJobs(false);
                m_batchNotes.push_back(wxString::Format(_("Installing %s did not work: see the log."),
                                                        j.action == "refresh" ? _("sbopkg's SlackBuild list")
                                                                              : wxString(silk::toolName(tool))));
                return;
            }
            m_missingNoted.erase(tool);
            for (auto& t : m_tools)
                if (t.id == tool) t.enabled = true;   // an installed manager is used
            SaveConfig();
            UpdateStatusBar();
            if (tool == ToolId::Slackpkg)
                Log(_("slackpkg installed. Enable one mirror in /etc/slackpkg/mirrors (File > Tool "
                      "configuration), then run 'slackpkg update gpg' as root once and refresh.") +
                        "\n",
                    LogInfo);
            if (tool == ToolId::SlaptGet && j.action == "install")
                Log(_("slapt-get installed. Check the package source (SOURCE=) in /etc/slapt-get/slapt-getrc: "
                      "File > Tool configuration.") +
                        "\n",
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

} // namespace silk::gui
