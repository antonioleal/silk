// Silk - the main window's tabs (Updates, Search & Install, Installed,
// Slackware): building them, filling their lists, the update check and the
// search, and what is shown for each package (series, category, origin).
#include "frame.h"

#include "activitylog.h"
#include "mirrorstatus.h"
#include "pkginfo.h"

#include <algorithm>
#include <ctime>
#include <set>

namespace silk::gui {

// ------------------------------------------------------------ pages

wxSizer* SilkFrame::MakeSelectButtons(wxWindow* parent, PkgList* list, wxButton* action) {
    auto* s = new wxBoxSizer(wxHORIZONTAL);
    auto* all = new wxButton(parent, wxID_ANY, _("Select all"));
    auto* none = new wxButton(parent, wxID_ANY, _("Select none"));
    all->Bind(wxEVT_BUTTON, [list](wxCommandEvent&) { list->CheckAll(true); });
    none->Bind(wxEVT_BUTTON, [list](wxCommandEvent&) { list->CheckAll(false); });
    s->Add(all, 0, wxRIGHT, FromDIP(6));
    s->Add(none, 0);
    s->AddStretchSpacer();
    s->Add(action, 0);
    m_actionWidgets.push_back(action);
    return s;
}

void SilkFrame::AddHoldButtons(wxWindow* parent, wxSizer* buttons, PkgList* list) {
    auto* held = new wxButton(parent, wxID_ANY, _("Held..."));
    held->SetToolTip(_("The packages the tools keep back, and releasing them"));
    auto* hold = new wxButton(parent, wxID_ANY, _("Hold selected"));
    hold->SetToolTip(_("Keep the ticked packages back: their tools will not upgrade them, in Silk and in the terminal"));
    // the row is: Select all, Select none, (space), the action button
    buttons->Insert(3, held, 0, wxRIGHT, FromDIP(6));
    buttons->Insert(4, hold, 0, wxRIGHT, FromDIP(6));
    m_actionWidgets.push_back(held);
    m_actionWidgets.push_back(hold);
    held->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnShowHeld(); });
    hold->Bind(wxEVT_BUTTON, [this, list](wxCommandEvent&) { OnHoldSelected(list); });
}

wxPanel* SilkFrame::MakeUpdatesPage(wxWindow* parent) {
    auto* p = new wxPanel(parent);
    auto* s = new wxBoxSizer(wxVERTICAL);
    auto* top = new wxBoxSizer(wxHORIZONTAL);
    auto* check = new wxButton(p, wxID_ANY, _("Check for updates"));
    m_refreshFirst = new wxCheckBox(p, wxID_ANY, _("Refresh repository data first"));
    m_refreshFirst->SetValue(m_refreshDefault);
    m_updatesInfo = new wxStaticText(p, wxID_ANY, "");
    top->Add(check, 0, wxRIGHT, FromDIP(10));
    top->Add(m_refreshFirst, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(10));
    top->AddStretchSpacer();
    top->Add(m_updatesInfo, 0, wxALIGN_CENTER_VERTICAL);
    m_actionWidgets.push_back(check);

    m_updates = new PkgList(p,
                            {{_("Package"), Field::Name, 220},
                             {_("Tool"), Field::Tool, 90},
                             {_("Series / Category"), Field::Series, 130},
                             {_("Installed"), Field::Installed, 210},
                             {_("Available"), Field::Available, 210},
                             {_("Description"), Field::Description, 300}},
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
    auto* apply = new wxButton(p, wxID_ANY, _("Upgrade selected"));

    s->Add(top, 0, wxEXPAND | wxALL, FromDIP(6));
    s->Add(m_updates, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));
    wxSizer* buttons = MakeSelectButtons(p, m_updates, apply);
    AddHoldButtons(p, buttons, m_updates);
    s->Add(buttons, 0, wxEXPAND | wxALL, FromDIP(6));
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
    m_searchBox->SetDescriptiveText(_("Package name"));
    auto* go = new wxButton(p, wxID_ANY, _("Search"));
    m_searchInfo = new wxStaticText(p, wxID_ANY, "");
    top->Add(m_searchBox, 0, wxRIGHT, FromDIP(6));
    top->Add(go, 0);
    top->AddStretchSpacer();
    top->Add(m_searchInfo, 0, wxALIGN_CENTER_VERTICAL);
    m_actionWidgets.push_back(go);
    m_actionWidgets.push_back(m_searchBox);

    m_search = new PkgList(p,
                           {{_("Package"), Field::Name, 200},
                            {_("Tool"), Field::Tool, 90},
                            {_("Series / Category"), Field::Series, 130},
                            {_("Available"), Field::Available, 190},
                            {_("Installed"), Field::Installed, 190},
                            {_("Description"), Field::Description, 330}},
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
    auto* apply = new wxButton(p, wxID_ANY, _("Install selected"));

    s->Add(top, 0, wxEXPAND | wxALL, FromDIP(6));
    s->Add(m_search, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));
    wxSizer* searchButtons = MakeSelectButtons(p, m_search, apply);
    AddHoldButtons(p, searchButtons, m_search);
    s->Add(searchButtons, 0, wxEXPAND | wxALL, FromDIP(6));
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
const char* const kNoGroup = wxTRANSLATE("(other)");

wxPanel* SilkFrame::MakeInstalledPage(wxWindow* parent) {
    auto* p = new wxPanel(parent);
    auto* s = new wxBoxSizer(wxVERTICAL);
    auto* top = new wxBoxSizer(wxHORIZONTAL);
    m_filterBox = new wxSearchCtrl(p, wxID_ANY, "", wxDefaultPosition, FromDIP(wxSize(260, -1)));
    m_filterBox->SetDescriptiveText(_("Filter"));
    m_filterBox->ShowCancelButton(true);
    auto* reload = new wxButton(p, wxID_ANY, _("Reload"));
    m_installedInfo = new wxStaticText(p, wxID_ANY, "");
    m_installedSeries = new wxChoice(p, wxID_ANY);   // both filled by ReloadInstalled
    m_installedSeries->Append(_("All"));
    m_installedSeries->SetSelection(0);
    m_installedCategory = new wxChoice(p, wxID_ANY);
    m_installedCategory->Append(_("All"));
    m_installedCategory->SetSelection(0);
    top->Add(new wxStaticText(p, wxID_ANY, _("Series:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
    top->Add(m_installedSeries, 0, wxRIGHT, FromDIP(10));
    top->Add(new wxStaticText(p, wxID_ANY, _("Category:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
    top->Add(m_installedCategory, 0, wxRIGHT, FromDIP(10));
    top->Add(m_filterBox, 0, wxRIGHT, FromDIP(6));
    top->Add(reload, 0);
    top->AddStretchSpacer();
    top->Add(m_installedInfo, 0, wxALIGN_CENTER_VERTICAL);

    m_installed = new PkgList(p,
                              {{_("Package"), Field::Name, 260},
                               {_("Version"), Field::Installed, 260},
                               {_("Origin"), Field::Origin, 140},
                               {_("Series / Category"), Field::Series, 140},
                               {_("Description"), Field::Description, 330}},
                              [](ToolId) { return wxNullColour; });
    m_installed->onChanged = [this] { UpdateCounts(); };
    m_installed->annotate = [this](PkgRow& r) { r.series = GroupOf(r); };
    m_installed->extraFilter = [this](const PkgRow& r) {   // the series or the category chosen
        // r.series is the series or the category; their names differ
        for (wxChoice* c : {m_installedSeries, m_installedCategory}) {
            int sel = c->GetSelection();
            if (sel <= 0) continue;
            wxString chosen = c->GetString(static_cast<unsigned>(sel));
            return chosen == wxGetTranslation(kNoGroup) ? r.series.empty() : U(r.series) == chosen;
        }
        return true;
    };
    m_installed->onInfo = [this](const PkgRow& r) { ShowPackageInfo(r); };
    auto* apply = new wxButton(p, wxID_ANY, _("Remove selected"));

    s->Add(top, 0, wxEXPAND | wxALL, FromDIP(6));
    s->Add(m_installed, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));
    wxSizer* installedButtons = MakeSelectButtons(p, m_installed, apply);
    AddHoldButtons(p, installedButtons, m_installed);
    s->Add(installedButtons, 0, wxEXPAND | wxALL, FromDIP(6));
    p->SetSizer(s);

    m_installedSeries->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        m_installedCategory->SetSelection(0);   // one filter at a time
        m_installed->FilterChanged();
    });
    m_installedCategory->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) {
        m_installedSeries->SetSelection(0);
        m_installed->FilterChanged();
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
    m_seriesChoice->Append(_("All series"));
    m_seriesChoice->SetSelection(0);
    m_onlyMissing = new wxCheckBox(p, wxID_ANY, _("Only packages not installed"));
    m_onlyMissing->SetValue(true);
    m_distroFilter = new wxSearchCtrl(p, wxID_ANY, "", wxDefaultPosition, FromDIP(wxSize(200, -1)));
    m_distroFilter->SetDescriptiveText(_("Filter"));
    m_distroFilter->ShowCancelButton(true);
    m_distroInfo = new wxStaticText(p, wxID_ANY, "");
    top->Add(new wxStaticText(p, wxID_ANY, _("Series:")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
    top->Add(m_seriesChoice, 0, wxRIGHT, FromDIP(10));
    top->Add(m_onlyMissing, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(10));
    top->Add(m_distroFilter, 0);
    top->AddStretchSpacer();
    top->Add(m_distroInfo, 0, wxALIGN_CENTER_VERTICAL);

    m_distroNote = new wxStaticText(p, wxID_ANY, "");
    m_distro = new PkgList(p,
                           {{_("Package"), Field::Name, 200},
                            {_("Series"), Field::Series, 70},
                            {_("Status"), Field::Status, 150},
                            {_("Installed"), Field::Installed, 170},
                            {_("Available"), Field::Available, 170},
                            {_("Description"), Field::Description, 300}},
                           [this](ToolId id) { return ColourFor(id); });
    m_distro->onChanged = [this] { UpdateCounts(); };
    m_distro->onInfo = [this](const PkgRow& r) { ShowPackageInfo(r); };
    m_distro->extraFilter = [this](const PkgRow& r) {
        if (m_onlyMissing->GetValue() && !r.installed.empty() && !silk::supersedes(r.available, r.installed))
            return false;   // installed and up to date
        int sel = m_seriesChoice->GetSelection();
        return sel <= 0 || U(r.series) == m_seriesChoice->GetString(sel);
    };
    auto* apply = new wxButton(p, wxID_ANY, _("Install selected"));

    s->Add(top, 0, wxEXPAND | wxALL, FromDIP(6));
    s->Add(m_distroNote, 0, wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(6));
    s->Add(m_distro, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));
    wxSizer* distroButtons = MakeSelectButtons(p, m_distro, apply);
    AddHoldButtons(p, distroButtons, m_distro);
    s->Add(distroButtons, 0, wxEXPAND | wxALL, FromDIP(6));
    p->SetSizer(s);

    m_seriesChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { m_distro->FilterChanged(); });
    m_onlyMissing->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { m_distro->FilterChanged(); });
    m_distroFilter->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { m_distro->SetFilter(m_distroFilter->GetValue()); });
    m_distroFilter->Bind(wxEVT_SEARCHCTRL_CANCEL_BTN, [this](wxCommandEvent&) { m_distroFilter->Clear(); });
    apply->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (DistroInstaller() == ToolId::Pkgtools) {
            MessageBox(_("Enable slackpkg or slapt-get in File > Preferences to install Slackware packages."),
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
        r.op = r.installed.empty()                                 ? "install"
               : silk::compareFullVersions(r.available, r.installed) == 0 ? "reinstall"
                                                                         : "upgrade";
        rows.push_back(r);
        series.insert(d.series);
        if (!d.description.empty()) m_slackDescriptions[d.name] = d.description;
    }
    FillSeriesChoice(m_seriesChoice, _("All series"), series);

    if (pkgs.empty())
        m_distroNote->SetLabel(_("The Slackware package list was not found. Check for updates once with slackpkg "
                                 "or slapt-get enabled to download it."));
    else if (installer == ToolId::Pkgtools)
        m_distroNote->SetLabel(_("Enable slackpkg or slapt-get in File > Preferences to install packages from here."));
    else
        m_distroNote->SetLabel(wxString::Format(_("Packages are installed with %s."), silk::toolName(installer)));
    m_distro->SetRows(std::move(rows), true);   // keep the ticks
    m_distro->GetParent()->Layout();
}

void SilkFrame::UpdateCounts() {
    // "12 packages (3 security fixes), 0 selected"
    auto fmt = [](PkgList* l, size_t security = 0) {
        size_t n = l->VisibleCount();
        wxString text = wxString::Format(wxPLURAL("%zu package", "%zu packages", n), n);
        if (security)
            text += " " + wxString::Format(wxPLURAL("(%zu security fix)", "(%zu security fixes)", security), security);
        return text + ", " + wxString::Format(_("%zu selected"), l->CheckedCount());
    };
    // The label sits at the right of its row, placed for its old text: a
    // longer one would run past the window's edge until the row is laid out.
    auto set = [](wxStaticText* label, const wxString& text) {
        if (label->GetLabel() == text) return;
        label->SetLabel(text);
        label->GetParent()->Layout();
    };
    if (m_updatesInfo) {
        wxString text = fmt(m_updates, m_updates->SecurityCount(true));
        // an empty or short list must not look complete when a tool could not check
        if (!m_checkRunning && !m_checkFailedTools.empty()) {
            wxString names;
            for (ToolId t : m_checkFailedTools) names += wxString(names.empty() ? "" : ", ") + silk::toolName(t);
            text += " - " + wxString::Format(_("not checked: %s (see the log)"), names);
        }
        set(m_updatesInfo, text);
    }
    if (m_searchInfo && m_search) set(m_searchInfo, fmt(m_search));
    if (m_installedInfo && m_installed) set(m_installedInfo, fmt(m_installed));
    if (m_distroInfo && m_distro) set(m_distroInfo, fmt(m_distro));
}

void SilkFrame::UpdateMirrorStatus() {
    if (!m_mirrorInfo) return;
    const time_t now = time(nullptr);
    std::vector<silk::MirrorInfo> mirrors;
    for (ToolId t : ActiveTools())
        for (auto& m : silk::readMirrors(t)) mirrors.push_back(std::move(m));
    std::vector<std::string> warnings = m_refreshProblems;
    for (auto& w : silk::mirrorWarnings(mirrors, now)) warnings.push_back(std::move(w));

    // the label: the warnings, or the oldest refresh that is known
    wxString text;
    time_t oldest = 0;
    for (const auto& m : mirrors)
        if (m.refreshed && (!oldest || m.refreshed < oldest)) oldest = m.refreshed;
    if (!warnings.empty())
        text = wxString::Format(wxPLURAL("Mirror status: %zu warning", "Mirror status: %zu warnings", warnings.size()),
                                warnings.size());
    else if (oldest)
        // TRANSLATORS: e.g. "Data refreshed 2 hours ago"
        text = wxString::Format(_("Data refreshed %s"), U(silk::timeAgo(oldest, now)));
    m_mirrorInfo->SetForegroundColour(warnings.empty() ? GreyText(GetStatusBar()->GetBackgroundColour())
                                                       : HueColour(Hue::Warning));

    // the tooltip: each mirror, then the warnings
    wxString tip;
    for (const auto& m : mirrors) {
        tip += wxString::Format("%s: %s\n    ", silk::toolName(m.tool),
                                m.source.empty() ? _("no mirror enabled") : U(m.source));
        tip += m.refreshed ? wxString::Format(_("refreshed %s"), U(silk::timeAgo(m.refreshed, now)))
                           : _("refresh time not known");
        if (m.changeLog) {
            char day[32];
            struct tm tm;
            gmtime_r(&m.changeLog, &tm);
            strftime(day, sizeof day, "%e %b %Y", &tm);
            tip += ", " + wxString::Format(_("newest ChangeLog entry %s"), wxString(day).Trim(false));
        }
        tip += "\n";
    }
    m_mirrorDetails = tip;
    m_mirrorDetails.Trim();
    m_mirrorWarnings.clear();
    if (!warnings.empty()) {
        tip += "\n";
        for (const auto& w : warnings) {
            tip += "- " + U(w) + "\n";
            m_mirrorWarnings.push_back(U(w));
        }
    }
    if (!text.empty()) tip += "\n" + _("Click to write this to the log.");
    tip.Trim();
    if (m_mirrorInfo->GetLabel() != text) {
        m_mirrorInfo->SetLabel(text);
        // the right-hand field takes the label's width
        int w = text.empty() ? 1 : m_mirrorInfo->GetBestSize().x + FromDIP(24);
        int widths[2] = {-1, w};
        GetStatusBar()->SetStatusWidths(2, widths);
        PlaceMirrorStatus();
    }
    m_mirrorInfo->SetToolTip(tip);
}

void SilkFrame::LogMirrorStatus() {
    if (m_mirrorInfo->GetLabel().empty()) return;
    Log(m_mirrorInfo->GetLabel() + "\n" + m_mirrorDetails + "\n", LogInfo);
    for (const auto& w : m_mirrorWarnings) Log(w + "\n", LogWarning);
}

void SilkFrame::PlaceMirrorStatus() {
    wxStatusBar* bar = GetStatusBar();
    if (!m_mirrorInfo || !bar) return;
    wxRect r;
    if (!bar->GetFieldRect(1, r)) return;
    wxSize sz = m_mirrorInfo->GetBestSize();
    m_mirrorInfo->SetSize(r.x + (r.width - sz.x) / 2, r.y + (r.height - sz.y) / 2, sz.x, sz.y);
}

void SilkFrame::OnCheckUpdates() { StartUpdateCheck(false); }

bool SilkFrame::StartUpdateCheck(bool background) {
    if (background) {
        if (m_busy) return false;
        wxString why;
        if (!CanCheckInBackground(why)) {
            if (!m_checkerNoted) {
                m_checkerNoted = true;
                Log(wxString::Format(_("Silk cannot check for updates in the background: %s."), why) + "\n", LogWarning);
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
            MessageBox(_("No package manager is enabled. See File > Preferences."), "Silk", wxICON_INFORMATION, this);
        return false;
    }
    if (!m_busy && !OtherToolsAllowed(background)) return false;
    m_installedMap = silk::readInstalled();
    m_changeLogs = silk::ChangeLogCache();
    m_updates->SetRows({});
    m_checkRunning = true;   // before the first job: it decides which helper starts
    m_checkBackground = background;
    m_checkError = false;
    m_checkFailedTools.clear();
    m_refreshProblems.clear();
    for (ToolId t : tools) {
        if (refresh) {
            Job r(t, "refresh");
            r.keepOutput = true;   // to find unreachable or outdated mirrors
            r.onDone = [this](Job& j) {
                auto problems = silk::refreshProblems(j.tool, j.output, j.code);
                if (problems.empty()) silk::recordRefresh(j.tool, time(nullptr));
                for (const auto& p : problems) {
                    Log(U(p) + "\n", LogWarning, j.tool);
                    m_refreshProblems.push_back(p);
                }
            };
            Enqueue(std::move(r));
        }
        Job j(t);
        j.keepOutput = true;
        switch (t) {
        case ToolId::SlaptGet:
            j.action = "upgrades";
            j.onDone = [this](Job& j) { m_updates->AddRows(WithoutHeld(silk::parseSlaptGetUpgrades(j.output), j.tool)); };
            break;
        case ToolId::SlaptSrc:
            j.action = "list";
            j.quiet = true;   // the whole SlackBuild catalogue: about 10,000 lines
            j.onDone = [this](Job& j) { m_updates->AddRows(WithoutHeld(silk::slaptSrcUpgrades(j.output, m_installedMap), j.tool)); };
            break;
        case ToolId::Sbopkg:
            j.action = "upgrades";
            j.onDone = [this](Job& j) { m_updates->AddRows(WithoutHeld(silk::parseSbopkgUpdates(j.output), j.tool)); };
            break;
        case ToolId::Slackpkg: {
            j.action = "upgrades";
            j.onDone = [this](Job& j) {
                m_updates->AddRows(WithoutHeld(silk::parseSlackpkgList(j.output, m_installedMap, "upgrade"), j.tool));
            };
            Enqueue(j);
            j = Job(t, "newpkgs");
            j.keepOutput = true;
            j.onDone = [this](Job& j) {
                m_updates->AddRows(WithoutHeld(silk::parseSlackpkgList(j.output, m_installedMap, "install"), j.tool));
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
        MessageBox(_("Search terms may contain only letters, digits and . _ + - characters."), "Silk",
                     wxICON_WARNING, this);
        return;
    }
    auto tools = ActiveTools();
    if (tools.empty()) {
        MessageBox(_("No package manager is enabled. See File > Preferences."), "Silk", wxICON_INFORMATION, this);
        return;
    }
    m_installedMap = silk::readInstalled();
    m_search->KeepTickedOnly();   // the packages ticked in earlier searches stay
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
    FillSeriesChoice(m_installedSeries, _("All"), series);
    FillSeriesChoice(m_installedCategory, _("All"), {}, categories, others ? wxGetTranslation(kNoGroup) : wxString());
    m_installed->SetRows(std::move(rows), true);   // keep the ticks
    BuildDistroRows();
    UpdateStatusBar();   // slackpkg+ may have been installed or removed
}

} // namespace silk::gui
