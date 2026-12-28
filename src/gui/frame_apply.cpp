// Silk - installing, upgrading and removing what is ticked in a list: the
// confirmation window, the dependency tree, the simulations that find what
// else a change needs, and the warning when another package tool runs.
#include "frame.h"

#include "activitylog.h"
#include "libcheck.h"
#include "runningtools.h"
#include "holds.h"
#include "caches.h"
#include "configfiles.h"
#include "mirrorstatus.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <map>
#include <set>

namespace silk::gui {

namespace {

// One line of the confirmation list; dependencies are shown in italics.
// name is the package's (for its information). An optional line (a missing
// SlackBuild dependency) has a tick box: the user may untick it to skip
// building it; tool says which tool builds it. An unused line (a SlackBuild
// package that only what is removed needed) starts unticked: the user may
// tick it to remove it too; neededBy says which removed packages and other
// unused ones need it.
struct ConfirmItem {
    ConfirmItem(const wxString& t = wxString(), bool dep = false, const std::string& n = std::string())
        : text(t), dependency(dep), name(n) {}
    wxString text;
    bool dependency = false;
    bool optional = false;
    bool unused = false;
    bool checked = true;
    ToolId tool = ToolId::Pkgtools;
    std::string name;
    std::vector<std::string> neededBy;
};

// The unused lines that are ticked and can go (silk::unusedToRemove), and
// the ticked ones that stay because an unused one that stays needs them.
void unusedChoice(const std::vector<ConfirmItem>& items, std::vector<std::string>& remove,
                  std::vector<std::string>& kept) {
    std::vector<silk::UnusedDep> cands;
    std::set<std::string> ticked;
    for (const auto& it : items)
        if (it.unused) {
            cands.push_back({it.name, it.neededBy});
            if (it.checked) ticked.insert(it.name);
        }
    remove = silk::unusedToRemove(cands, ticked);
    kept.clear();
    for (const auto& c : cands)
        if (ticked.count(c.name) && std::find(remove.begin(), remove.end(), c.name) == remove.end())
            kept.push_back(c.name);
}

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
            if (it.optional || it.unused) m_checkable = true;
        if (m_checkable) {
            m_list->EnableCheckBoxes(true);
            auto toggled = [this](wxListEvent& e, bool on) {
                if (m_filling) return;
                size_t i = static_cast<size_t>(e.GetIndex());
                if (i >= m_items.size()) return;
                if (!m_items[i].optional && !m_items[i].unused) {   // only these can change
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
                                    _("Packages in italics are dependencies: they will also be installed, "
                                      "upgraded or rebuilt."));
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
            auto* tree = new wxButton(this, wxID_ANY, _("Dependency tree..."));
            tree->SetToolTip(_("See all dependencies, bottom-up, and choose installed ones to rebuild"));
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
        bool anyDependency = false, anyOptional = false, anyUnused = false;
        for (size_t i = 0; i < m_items.size(); ++i) {
            long item = m_list->InsertItem(static_cast<long>(i), m_items[i].text);
            if (m_items[i].dependency) {
                m_list->SetItemFont(item, italic);
                anyDependency = true;
            }
            if (m_items[i].optional) anyOptional = true;
            if (m_items[i].unused) {
                m_list->SetItemFont(item, italic);
                anyUnused = true;
            }
            if (m_checkable)
                m_list->CheckItem(item, (!m_items[i].optional && !m_items[i].unused) || m_items[i].checked);
        }
        m_filling = false;
        m_legend->SetLabelText(anyUnused ? _("Packages in italics are SlackBuild packages that only what you "
                                             "remove needs. They stay unless you tick them; tick one to "
                                             "remove it too (you may still use it yourself).")
                                         : _("Packages in italics are dependencies: they will also be "
                                             "installed, upgraded or rebuilt.") +
                                               (anyOptional ? " " + _("Untick a missing one to skip building it.")
                                                            : wxString()));
        m_legend->Wrap(FromDIP(480));
        m_legend->Show(anyDependency || anyUnused);
        ShowSkipped();
        m_warning->SetLabelText(m_warningText);
        m_warning->Wrap(FromDIP(480));
        m_warning->Show(!m_warningText.empty());
        Layout();
    }

    // In orange: the dependencies the user unticked (not built), and the
    // ticked unused packages that stay because an unused one that stays
    // needs them.
    void ShowSkipped() {
        wxString names, text;
        size_t n = 0;
        for (const auto& it : m_items)
            if (it.optional && !it.checked) names += (n++ ? ", " : "") + U(it.name);
        if (n)
            text = wxString::Format(wxPLURAL("Not built (unticked): %s. The build may fail without it.",
                                             "Not built (unticked): %s. The build may fail without them.", n),
                                    names);
        std::vector<std::string> remove, kept;
        unusedChoice(m_items, remove, kept);
        for (const auto& k : kept) {
            wxString by;
            for (const auto& it : m_items)
                if (it.unused && it.name == k)
                    for (const auto& b : it.neededBy)
                        for (const auto& o : m_items)   // the unused ones that stay and need it
                            if (o.unused && o.name == b && std::find(remove.begin(), remove.end(), b) == remove.end())
                                by += (by.empty() ? "" : ", ") + U(b);
            text += (text.empty() ? "" : "\n") +
                    wxString::Format(_("Kept: %s, needed by %s, which stays."), U(k), by);
        }
        m_skipped->SetLabelText(text);
        m_skipped->Wrap(FromDIP(480));
        m_skipped->Show(!text.empty());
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
        : wxDialog(parent, wxID_ANY, _("Dependency tree"), wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_entries(entries), m_work(entries) {
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* intro = new wxStaticText(
            this, wxID_ANY,
            _("All dependencies, bottom-up: each package comes after the ones it needs, and ticked packages "
              "are built in this order, before the packages you chose. Missing dependencies are ticked: untick "
              "one to skip it (the build may then fail without it). Tick installed ones to rebuild them too."));
        intro->Wrap(FromDIP(820));
        s->Add(intro, 0, wxALL, FromDIP(12));

        m_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(840, 380)),
                                wxLC_REPORT | wxLC_HRULES | wxLC_SINGLE_SEL);
        m_list->EnableCheckBoxes(true);
        m_list->AppendColumn(_("Package"), wxLIST_FORMAT_LEFT, FromDIP(230));
        m_list->AppendColumn(_("Version"), wxLIST_FORMAT_LEFT, FromDIP(100));
        m_list->AppendColumn(_("Status"), wxLIST_FORMAT_LEFT, FromDIP(290));
        m_list->AppendColumn(_("Needed by"), wxLIST_FORMAT_LEFT, FromDIP(140));
        m_list->AppendColumn(_("Tool"), wxLIST_FORMAT_LEFT, FromDIP(70));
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
        auto* all = new wxButton(this, wxID_ANY, _("Rebuild all installed"));
        auto* none = new wxButton(this, wxID_ANY, _("Rebuild none"));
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
        // TRANSLATORS: "installed" and a version
        if (!e.node.installed.empty()) return wxString::Format(_("installed %s"), U(e.node.installed));
        return e.checked ? _("missing - will be built") : _("missing - skipped (unticked)");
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
        wxString skip = skipped ? " " + wxString::Format(_("(%zu skipped)"), skipped) : wxString();
        // TRANSLATORS: e.g. "12 dependencies: 3 missing (1 skipped), 9 installed; 2 to rebuild."
        m_count->SetLabel(wxString::Format(wxPLURAL("%zu dependency: %zu missing%s, %zu installed; %zu to rebuild.",
                                                    "%zu dependencies: %zu missing%s, %zu installed; %zu to rebuild.",
                                                    m_work.size()),
                                           m_work.size(), missing, skip, m_work.size() - missing, rebuild));
    }

    std::vector<TreeEntry>& m_entries;
    std::vector<TreeEntry> m_work;
    wxListCtrl* m_list = nullptr;
    wxStaticText* m_count = nullptr;
};

} // namespace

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
            Log(wxString::Format(_("The update check waits: another package tool is at work (%s). Silk tries "
                                   "again in an hour."),
                                 U(what)) +
                    "\n",
                LogWarning);
        }
        return false;
    }
    wxString text = _("Another package tool is at work:") + "\n\n";
    for (const auto& t : other.running) text += "    " + U(silk::describe(t)) + "\n";
    for (const auto& l : other.staleLocks)
        text += "    " + wxString::Format(_("%s: a lock slackpkg left behind"), U(l)) + "\n";
    text += "\n" + _("Running two package tools at once can leave the package database inconsistent. "
                     "Wait for it to finish.");
    if (!other.staleLocks.empty())
        text += "\n\n" + wxString::Format(_("slackpkg will not run while its lock file exists. If no slackpkg is "
                                             "running, remove the file as root (%s)."),
                                           "rm " + U(other.staleLocks.front()) +
                                               (other.staleLocks.size() > 1 ? " ..." : ""));
    wxMessageDialog dlg(this, text, _("Another package tool is running"), wxYES_NO | wxNO_DEFAULT | wxICON_WARNING);
    dlg.SetYesNoLabels(_("Run anyway"), _("Cancel"));
    bool go = dlg.ShowModal() == wxID_YES;
    silk::activity::write(go ? "WARN" : "RESULT", "another package tool at work (" + what + "); " +
                                                      (go ? "run anyway" : "cancelled"));
    return go;
}

bool SilkFrame::SpaceAllowed(const std::vector<ToolId>& tools) {
    auto low = silk::lowSpace(silk::batchDirs(tools));
    if (low.empty()) return true;
    wxString text = _("Little free disk space where this batch writes:") + "\n";
    std::string what;
    for (const auto& l : low) {
        text += "\n    " + U(silk::describe(l));
        what += (what.empty() ? "" : "; ") + silk::describe(l);
    }
    text += "\n\n" + _("A build or download that fills the disk fails part way, possibly after a long time. "
                        "Free some space first (File > Clean caches), or start anyway if the packages are small.");
    wxMessageDialog dlg(this, text, _("Low disk space"), wxYES_NO | wxNO_DEFAULT | wxICON_WARNING);
    dlg.SetYesNoLabels(_("Start anyway"), _("Cancel"));
    bool go = dlg.ShowModal() == wxID_YES;
    silk::activity::write(go ? "WARN" : "RESULT", "low disk space (" + what + "); " + (go ? "started anyway" : "cancelled"));
    return go;
}

void SilkFrame::OnApply(PkgList* list, const wxString& verb) {
    auto rows = list->CheckedRows();
    if (rows.empty()) {
        MessageBox(_("No packages are selected."), "Silk", wxICON_INFORMATION, this);
        return;
    }
    {   // packages held in Silk's list are not upgraded
        const auto held = silk::readSilkHeld();
        wxString names;
        for (const auto& r : rows)
            if (r.op == "upgrade" && std::binary_search(held.begin(), held.end(), r.name))
                names += "\n    " + U(r.name);
        if (!names.empty()) {
            MessageBox(_("These packages are held, so Silk does not upgrade them:") + names + "\n\n" +
                             _("Release them with Held... first."),
                         "Silk", wxOK | wxICON_INFORMATION, this);
            return;
        }
    }
    if (!OtherToolsAllowed(false)) return;
    {   // free space where the tools download, build and install
        std::vector<ToolId> tools;
        for (const auto& r : rows)
            if (r.op != "remove" && std::find(tools.begin(), tools.end(), r.tool) == tools.end())
                tools.push_back(r.tool);
        if (!SpaceAllowed(tools)) return;
    }
    if (!m_busy) m_batchStart = time(nullptr);

    // SlackBuilds are built in dependency order: each after the selected
    // packages it depends on (directly or through other SlackBuilds), the
    // others in the list's order. The repositories are read once here.
    silk::SlackBuildRepo srcRepo, sboRepo;
    auto repoOf = [&](ToolId tool) -> const silk::SlackBuildRepo& {
        return tool == ToolId::SlaptSrc ? srcRepo : sboRepo;
    };
    {
        bool src = false, sbo = false;
        for (const auto& r : rows)
            if (r.op != "remove") {
                src |= r.tool == ToolId::SlaptSrc;
                sbo |= r.tool == ToolId::Sbopkg;
            }
        wxBusyCursor busy;
        if (src) srcRepo = silk::readSlaptSrcRepo();
        if (sbo) sboRepo = silk::readSbopkgRepo();
        for (ToolId tool : {ToolId::SlaptSrc, ToolId::Sbopkg}) {
            std::vector<size_t> slots;   // where this tool's rows are, kept for them
            std::vector<std::string> names;
            for (size_t k = 0; k < rows.size(); ++k)
                if (rows[k].tool == tool && rows[k].op != "remove") {
                    slots.push_back(k);
                    names.push_back(rows[k].id);
                }
            if (slots.size() < 2) continue;
            std::vector<PkgRow> mine;
            for (size_t k : slots) mine.push_back(rows[k]);
            size_t i = 0;
            for (const auto& n : silk::buildOrder(repoOf(tool), names))
                for (const auto& r : mine)
                    if (r.id == n) {
                        rows[slots[i++]] = r;
                        break;
                    }
        }
    }

    // Packages being installed or upgraded, per tool that resolves dependencies
    std::vector<std::string> srcNames, sboNames, getNames;
    for (const auto& r : rows) {
        if (r.op == "remove") continue;
        if (r.tool == ToolId::SlaptSrc) srcNames.push_back(r.id);
        if (r.tool == ToolId::Sbopkg) sboNames.push_back(r.id);
        if (r.tool == ToolId::SlaptGet && r.op != "reinstall") getNames.push_back(r.id);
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
            warning += _("slapt-get will REMOVE these installed packages (conflicts):") + list + "\n";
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
        sboTree = silk::walkDependencies(sboRepo, sboNames, m_installedMap, sboProblems);
        for (const auto& pr : sboProblems) warning += "sbopkg: " + U(pr) + "\n";
    }
    std::vector<silk::UnusedDep> unused;   // SlackBuild packages only what is removed needs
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
            if (users.size() > 8) list += " " + wxString::Format(_("and %zu more"), users.size() - 8);
            warning += wxString::Format(wxPLURAL("%s is needed by an installed package: %s",
                                                 "%s is needed by installed packages: %s", users.size()),
                                        U(r.name), list) +
                       "\n";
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
            if (names.size() > 8) list += " " + wxString::Format(_("and %zu more"), names.size() - 8);
            // e.g. "libfoo: its shared libraries are used by installed packages: a, b; also by plugins of
            // 2 other packages; they will no longer start or load."
            if (!names.empty())
                warning += wxString::Format(wxPLURAL("%s: its shared libraries are used by an installed package: %s",
                                                     "%s: its shared libraries are used by installed packages: %s",
                                                     names.size()),
                                            U(p.name), list);
            else
                warning += wxString::Format(_("%s: its shared libraries are used"), U(p.name));
            if (plugins)
                warning += names.empty() ? " " + wxString::Format(wxPLURAL("by plugins of %zu other package",
                                                                         "by plugins of %zu other packages", plugins),
                                                                plugins)
                                         : "; " + wxString::Format(wxPLURAL("also by plugins of %zu other package",
                                                                          "also by plugins of %zu other packages",
                                                                          plugins),
                                                                 plugins);
            warning += "; " + _("they will no longer start or load.") + "\n";
        }
        warning += _("Removing system packages can leave the system unusable.") + "\n";
        // what the removed SlackBuild packages needed and nothing else does
        std::vector<std::string> removedNames;
        for (const auto& r : rows)
            if (r.op == "remove") removedNames.push_back(r.name);
        unused = silk::unusedDependencies(index, m_installedMap, removedNames, [&](const std::string& name) {
            std::vector<std::string> users;
            auto it = m_installedMap.find(name);
            if (it == m_installedMap.end()) return users;
            for (const auto& u : silk::libraryUsers(*libs, it->second)) {
                silk::PkgId p;
                if (silk::splitPackage(u.package, p) &&
                    std::find(users.begin(), users.end(), p.name) == users.end())
                    users.push_back(p.name);
            }
            return users;
        });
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
        // TRANSLATORS: a package and the tool that builds it, e.g. "libfoo  (sbopkg, dependency)"
        ConfirmItem it{wxString::Format(_("%s  (%s, dependency)"), U(name), silk::toolName(tool)), true};
        it.optional = true;
        it.checked = !skip.count(name);
        it.tool = tool;
        it.name = name;
        return it;
    };

    auto rowItem = [](const PkgRow& r) -> ConfirmItem {
        return {r.tool == ToolId::Pkgtools ? U(r.id)
                : r.op == "reinstall"      ? wxString::Format(_("%s  (%s, reinstall)"), U(r.name), silk::toolName(r.tool))
                                           : wxString::Format("%s  (%s)", U(r.name), silk::toolName(r.tool)),
                false, r.name};
    };
    auto makeItems = [&]() {
        std::vector<ConfirmItem> items;
        // a SlackBuild tool: the selected packages, the dependencies to build
        // and the ones to rebuild, together in the order they are built
        auto addBuild = [&](ToolId tool) {
            const char* name = silk::toolName(tool);
            const auto& tree = tool == ToolId::SlaptSrc ? srcTree : sboTree;
            const auto& rebuild = tool == ToolId::SlaptSrc ? srcRebuild : sboRebuild;
            std::map<std::string, ConfirmItem> byName;
            std::vector<std::string> names;
            auto put = [&](const std::string& n, ConfirmItem it) {
                if (byName.emplace(n, it).second) names.push_back(n);
            };
            for (const auto& n : tree)
                if (rebuild.count(n.name))
                    put(n.name, {wxString::Format(_("%s  (%s, rebuild)"), U(n.name), name), true, n.name});
            if (tool == ToolId::SlaptSrc)
                for (const auto& d : srcMissing) put(d, missingItem(ToolId::SlaptSrc, d));
            else
                for (const auto& n : sboTree)
                    if (n.installed.empty()) put(n.name, missingItem(ToolId::Sbopkg, n.name));
            for (const auto& r : rows)
                if (r.tool == tool && r.op != "remove") put(r.id, rowItem(r));
            for (const auto& n : silk::buildOrder(repoOf(tool), names)) items.push_back(byName.at(n));
        };
        auto add = [&](ToolId tool) {
            if (tool == ToolId::SlaptGet) {
                auto nameOf = [](const std::string& id) {
                    silk::PkgId p;
                    return silk::splitPackage(id, p) ? p.name : id;
                };
                for (const auto& id : getSim.install)
                    items.push_back({wxString::Format(_("%s  (%s, dependency)"), U(id), "slapt-get"), true, nameOf(id)});
                for (const auto& id : getSim.upgrade)
                    items.push_back({wxString::Format(_("%s  (%s, upgraded too)"), U(id), "slapt-get"), true, nameOf(id)});
            } else {
                addBuild(tool);
            }
        };
        bool srcDone = false, sboDone = false, getDone = false;
        for (size_t k = 0; k < rows.size(); ++k) {
            const auto& r = rows[k];
            const bool built = (r.tool == ToolId::SlaptSrc || r.tool == ToolId::Sbopkg) && r.op != "remove";
            if (!built) items.push_back(rowItem(r));   // SlackBuilds: in addBuild, in build order
            bool lastOfTool = true;
            for (size_t m = k + 1; m < rows.size(); ++m)
                if (rows[m].tool == r.tool && rows[m].op != "remove") lastOfTool = false;
            if (r.op == "remove" || !lastOfTool) continue;
            if (r.tool == ToolId::SlaptSrc && !srcDone) add(ToolId::SlaptSrc), srcDone = true;
            if (r.tool == ToolId::Sbopkg && !sboDone) add(ToolId::Sbopkg), sboDone = true;
            if (r.tool == ToolId::SlaptGet && !getDone) add(ToolId::SlaptGet), getDone = true;
        }
        for (const auto& u : unused) {   // unticked: removed only when the user ticks them
            wxString by;
            for (const auto& b : u.neededBy) by += (by.empty() ? "" : ", ") + U(b);
            ConfirmItem it{wxString::Format(_("%s  (no longer needed, needed by: %s)"), U(u.name), by), false, u.name};
            it.unused = true;
            it.checked = false;
            it.neededBy = u.neededBy;
            items.push_back(it);
        }
        return items;
    };

    ConfirmDialog::TreeFn onTree;
    if (!srcNames.empty() || !sboNames.empty())
        onTree = [&](std::vector<ConfirmItem>& items, wxString&) {
            readSkips(items);   // what was unticked in the confirmation so far
            if (!srcNames.empty() && !srcTreeLoaded) {
                wxBusyCursor busy;   // only while reading: not while the tree is open
                srcTree = silk::walkDependencies(srcRepo, srcNames, m_installedMap, srcProblems);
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
                MessageBox(_("These packages have no SlackBuild dependencies."), _("Dependency tree"),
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

    // verb is "Install", "Upgrade" or "Remove" (also in the activity log)
    wxString title = verb == "Remove" ? _("Remove packages") : verb == "Upgrade" ? _("Upgrade packages") : _("Install packages");
    wxString question =
        verb == "Remove"
            ? wxString::Format(wxPLURAL("Remove the following package?", "Remove the following %zu packages?", rows.size()),
                               rows.size())
        : verb == "Upgrade"
            ? wxString::Format(wxPLURAL("Upgrade the following package?", "Upgrade the following %zu packages?", rows.size()),
                               rows.size())
            : wxString::Format(wxPLURAL("Install the following package?", "Install the following %zu packages?", rows.size()),
                               rows.size());
    ConfirmDialog confirm(this, title, question, makeItems(),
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
    std::vector<std::string> unusedRemove, unusedKept;
    unusedChoice(confirm.Items(), unusedRemove, unusedKept);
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
        for (const auto& u : unused) {
            const bool going = std::find(unusedRemove.begin(), unusedRemove.end(), u.name) != unusedRemove.end();
            const bool kept = std::find(unusedKept.begin(), unusedKept.end(), u.name) != unusedKept.end();
            extra += " " + u.name + (going ? " (no longer needed, removed)" : kept ? " (no longer needed, kept: needed by one that stays)"
                                                                                  : " (no longer needed, kept)");
        }
        if (!extra.empty()) silk::activity::write("ACTION", "Also:" + extra);
        silk::activity::write("ACTION", answer == wxID_YES ? "Confirmed" : "Not confirmed");
    }
    if (answer != wxID_YES) return;
    // the unused SlackBuild packages the user ticked: removed with the others
    for (const auto& name : unusedRemove) {
        auto it = m_installedMap.find(name);
        if (it == m_installedMap.end()) continue;
        PkgRow r;
        r.tool = ToolId::Pkgtools;
        r.name = name;
        r.id = it->second;
        r.op = "remove";
        rows.push_back(r);
    }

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

    // One tool's job (or several: the helper takes at most 1000 arguments in
    // one request, so a long list runs as jobs of 500, one after the other in
    // the same order, so build order holds). Success is judged afterwards from
    // the installed packages (VerifyApplied): exit codes alone are not reliable.
    auto enqueue = [this](ToolId tool, const std::string& action, const std::vector<std::string>& ids,
                          const std::vector<PkgRow>& jobRows, std::function<void(Job&)> after) {
        const size_t perJob = 500;
        for (size_t from = 0; from < ids.size(); from += perJob) {
            std::vector<std::string> part(ids.begin() + static_cast<long>(from),
                                          ids.begin() + static_cast<long>(std::min(ids.size(), from + perJob)));
            Job j(tool, action, part);
            j.keepOutput = true;
            j.modifiesSystem = true;
            if (ids.size() <= perJob) {
                j.rows = jobRows;
            } else {
                std::set<std::string> inPart(part.begin(), part.end());
                for (const auto& r : jobRows)
                    if (inPart.count(r.id)) j.rows.push_back(r);
            }
            j.onDone = [this, tool, after](Job& j) {
                m_applied.insert(m_applied.end(), j.rows.begin(), j.rows.end());
                if (j.code == 20 && tool == ToolId::Slackpkg)
                    Log(_("slackpkg had nothing to do (already up to date, or not found).") + "\n", LogInfo);
                else if (j.code != 0)
                    Log(wxString::Format(_("%s %s finished with exit code %d; check the log above."),
                                         silk::toolName(tool), U(j.action), j.code) +
                            "\n",
                        LogError);
                if (after) after(j);
            };
            Enqueue(std::move(j));
        }
    };

    for (ToolId tool : order) {
        // slackpkg (or slackpkg+) upgraded in the middle of a run breaks the
        // rest of that run: a new slackpkg may keep its data differently, and
        // stops while its slackpkg.conf is outdated. So it goes first, alone;
        // then its data is refreshed and the batch goes on, unless it brought
        // a new configuration file to merge first: then its other packages
        // wait for the next check.
        std::vector<PkgRow> self;
        bool othersToo = false;
        if (tool == ToolId::Slackpkg) {
            for (const auto& r : rows) {
                if (r.tool != tool) continue;
                if (r.op != "remove" && (r.name == "slackpkg" || r.name == "slackpkg+")) self.push_back(r);
                else othersToo = true;
            }
        }
        if (!self.empty() && othersToo) {
            // decided when slackpkg's own job has ended, before the refresh runs
            std::function<void(Job&)> gate = [this](Job&) {
                for (const std::string c : {"/etc/slackpkg/slackpkg.conf", "/etc/slackpkg/slackpkgplus.conf"})
                    if (wxFileExists(c + ".new")) {
                        DropToolJobs(ToolId::Slackpkg);
                        m_batchNotes.push_back(wxString::Format(
                            _("slackpkg was upgraded and brought a new version of %s. Its other packages were not "
                              "upgraded: merge the new file first (File > Configuration files (.new)), then check "
                              "for updates again."),
                            U(c)));
                        return;
                    }
            };
            for (size_t k = 0; k < self.size(); ++k)
                enqueue(tool, self[k].op, {self[k].id}, {self[k]},
                        k + 1 == self.size() ? gate : std::function<void(Job&)>());
            Job refresh(tool, "refresh");
            refresh.keepOutput = true;
            refresh.onDone = [this](Job& j) {
                auto problems = silk::refreshProblems(j.tool, j.output, j.code);
                if (problems.empty()) silk::recordRefresh(j.tool, time(nullptr));
                for (const auto& p : problems) Log(U(p) + "\n", LogWarning, j.tool);
            };
            Enqueue(std::move(refresh));
        }
        // SlackBuild tools build new and upgraded packages in one job, so the
        // whole set is in dependency order ("install" and "upgrade" run the
        // same command for them)
        const bool builds = tool == ToolId::SlaptSrc || tool == ToolId::Sbopkg;
        std::map<std::string, std::vector<PkgRow>> byOp;
        for (const auto& r : rows) {
            if (r.tool != tool) continue;
            if (othersToo && std::any_of(self.begin(), self.end(), [&](const PkgRow& s) { return s.id == r.id; }))
                continue;   // already done first
            byOp[builds && r.op != "remove" ? "build" : r.op].push_back(r);
        }
        for (auto& kv : byOp) {
            std::vector<std::string> ids;
            // dependencies first, once per tool, in build order
            if (kv.first != "remove" && extraIds.count(tool)) {
                ids = extraIds[tool];
                extraIds.erase(tool);
            }
            for (const auto& r : kv.second) ids.push_back(r.id);
            std::string action = kv.first;
            if (action == "build") {
                ids = silk::buildOrder(repoOf(tool), ids);
                action = "install";
                for (const auto& r : kv.second)
                    if (r.op == "upgrade") action = "upgrade";   // as the log names it
            }
            // slapt-src without its own dependency lookup when one is skipped
            if (tool == ToolId::SlaptSrc && srcNoDep && action != "remove") action += "-nodep";
            std::vector<PkgRow> jobRows = kv.second;
            // the dependencies are checked afterwards like the requested packages
            if (kv.first != "remove" && extraRows.count(tool)) {
                jobRows.insert(jobRows.end(), extraRows[tool].begin(), extraRows[tool].end());
                extraRows.erase(tool);
            }
            enqueue(tool, action, ids, jobRows, nullptr);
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
        if (problem.empty()) problem = S(wxString::Format(_("could not check the dependencies (exit code %d)"), code));
        Log(wxString::Format(_("slapt-get simulation: %s"), U(problem)) + "\n", LogWarning);
    }
    auto sim = silk::parseSlaptGetSimulation(lines, names);
    auto logList = [this](const wxString& what, const std::vector<std::string>& ids) {
        if (ids.empty()) return;
        wxString list;
        for (const auto& id : ids) list += " " + U(id);
        Log(what + list + "\n", LogInfo);
    };
    logList(_("slapt-get will also install:"), sim.install);
    logList(_("slapt-get will also upgrade:"), sim.upgrade);
    logList(_("slapt-get will also remove:"), sim.remove);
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
        if (problem.empty()) problem = S(wxString::Format(_("could not check the dependencies (exit code %d)"), code));
        Log(wxString::Format(_("slapt-src simulation: %s"), U(problem)) + "\n", LogWarning);
    }
    auto deps = silk::parseSlaptSrcDependencies(lines, names);
    if (!deps.empty()) {
        wxString list;
        for (const auto& d : deps) list += " " + U(d);
        Log(_("slapt-src will also build and install:") + list + "\n", LogInfo);
    }
    return deps;
}


// ---------------------------------------------------------------- held packages

namespace {

// The contents of a tool's hold list; a list that does not exist yet is
// empty (sbopkg's blacklist). false when it exists but cannot be read.
bool readHoldFile(ToolId tool, std::string& content) {
    const std::string path = silk::holdFile(tool);
    content.clear();
    if (access(path.c_str(), F_OK) != 0) return true;
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::stringstream ss;
    ss << in.rdbuf();
    content = ss.str();
    return true;
}

} // namespace

void SilkFrame::WriteHolds(const std::map<ToolId, std::string>& contents, const wxString& what,
                           const std::map<ToolId, std::vector<std::string>>& names, std::function<void(ToolId)> done) {
    for (const auto& [tool, content] : contents) {
        std::string list;
        for (const auto& n : names.at(tool)) list += (list.empty() ? "" : ", ") + n;
        silk::activity::write("ACTION", S(what) + " (" + silk::toolName(tool) + ", " + silk::holdFile(tool) + "): " + list);
        RunConfigJob("write-config", {silk::holdFile(tool), silk::toHex(content)},
                     [this, tool, what, list, done](int code, const std::vector<std::string>& out) {
                         if (code != 0) {
                             wxString msg = wxString::Format(_("%s was not changed."), U(silk::holdFile(tool)));
                             for (const auto& l : out) msg += "\n" + U(l);
                             MessageBox(msg, _("Held packages"), wxOK | wxICON_ERROR, this);
                             return;
                         }
                         // TRANSLATORS: "Held" or "Released", a tool and package names
                         Log(wxString::Format(_("%s (%s): %s"), what, silk::toolName(tool), U(list)) + "\n", LogInfo);
                         if (done) done(tool);
                     });
    }
}

std::vector<PkgRow> SilkFrame::WithoutHeld(std::vector<PkgRow> rows, ToolId tool) {
    const auto held = silk::readSilkHeld();
    std::string hidden;
    rows.erase(std::remove_if(rows.begin(), rows.end(),
                              [&](const PkgRow& r) {
                                  if (!std::binary_search(held.begin(), held.end(), r.name)) return false;
                                  hidden += (hidden.empty() ? "" : ", ") + r.name;
                                  return true;
                              }),
               rows.end());
    if (!hidden.empty())
        Log(wxString::Format(_("Held in Silk, not shown: %s (Held... releases them)"), U(hidden)) + "\n", LogInfo, tool);
    return rows;
}

void SilkFrame::OnHoldSelected(PkgList* list) {
    auto rows = list->CheckedRows();
    if (rows.empty()) {
        MessageBox(_("No packages are selected."), "Silk", wxICON_INFORMATION, this);
        return;
    }
    // every package goes into Silk's list; a row of a tool that keeps a list
    // of its own also into that one, so the tool leaves it out in the terminal
    std::vector<std::string> silkNames = silk::readSilkHeld();
    const size_t before = silkNames.size();
    // Slackware tab: a Slackware package goes into both binary tools' lists
    // (those enabled), whichever of them installs it
    std::vector<ToolId> distroTools;
    if (list == m_distro)
        for (ToolId t : ActiveTools())
            if (t == ToolId::Slackpkg || t == ToolId::SlaptGet) distroTools.push_back(t);
    std::map<ToolId, std::vector<std::string>> names;
    wxString lines;
    for (const auto& r : rows) {
        silkNames.push_back(r.name);
        wxString where = "Silk";
        std::vector<ToolId> tools = list == m_distro ? distroTools : std::vector<ToolId>{r.tool};
        for (ToolId t : tools)
            if (!silk::holdFile(t).empty()) {
                names[t].push_back(r.name);
                where += wxString(", ") + silk::toolName(t);
            }
        lines += wxString::Format("\n    %s  (%s)", U(r.name), where);
    }
    std::map<ToolId, std::string> contents;
    for (auto& [tool, list] : names) {
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());   // a name ticked twice
        std::string content;
        if (!readHoldFile(tool, content)) {
            MessageBox(wxString::Format(_("%s cannot be read."), U(silk::holdFile(tool))), _("Hold selected"),
                         wxOK | wxICON_ERROR, this);
            return;
        }
        std::string updated = content;
        for (const auto& n : list) updated = silk::addHold(tool, updated, n);
        if (updated != content) contents[tool] = updated;
    }
    wxString msg = _("Hold these packages?") + lines + "\n\n" +
                   _("Silk will not offer or upgrade them until you release them (Held...).");
    if (!names.empty())
        msg += " " + _("Where a tool is named too, the package is also added to that tool's list (slackpkg's and "
                       "sbopkg's blacklist, slapt-get's EXCLUDE), so the tool leaves it out in the terminal too.");
    if (MessageBox(msg, _("Hold selected"), wxYES_NO | wxICON_QUESTION, this) != wxYES) return;

    silkNames = silk::parseSilkHeld(silk::formatSilkHeld(silkNames));
    if (silkNames.size() != before) {
        std::string list;
        std::vector<std::string> logged;   // a package ticked in two tools' rows: once
        for (const auto& r : rows)
            if (std::find(logged.begin(), logged.end(), r.name) == logged.end()) {
                logged.push_back(r.name);
                list += (list.empty() ? "" : ", ") + r.name;
            }
        if (!silk::writeSilkHeld(silkNames)) {
            MessageBox(wxString::Format(_("%s cannot be written."), U(silk::silkHeldPath())), _("Hold selected"), wxOK | wxICON_ERROR, this);
            return;
        }
        silk::activity::write("ACTION", "Held (Silk, " + silk::silkHeldPath() + "): " + list);
        Log(wxString::Format(_("Held (Silk): %s"), U(list)) + "\n", LogInfo);
    }
    // no longer offered: gone from the updates
    m_updates->Transform([&](PkgRow& r) {
        return !std::binary_search(silkNames.begin(), silkNames.end(), r.name);
    });
    UpdateCounts();
    UpdateTray();
    if (!contents.empty()) WriteHolds(contents, _("Held"), names, nullptr);
}

void SilkFrame::OnShowHeld() {
    // one entry per package: where it is held (Silk's list, tools' lists)
    std::map<std::string, std::vector<ToolId>> where;   // Pkgtools stands for Silk's list
    for (const auto& n : silk::readSilkHeld()) where[n].push_back(ToolId::Pkgtools);
    std::map<ToolId, std::string> files;
    wxString unreadable;
    for (ToolId t : ActiveTools()) {
        if (silk::holdFile(t).empty()) continue;
        std::string content;
        if (!readHoldFile(t, content)) {
            unreadable += "\n" + U(silk::holdFile(t));
            continue;
        }
        files[t] = content;
        for (const auto& n : silk::heldNames(t, content)) where[n].push_back(t);
    }
    std::vector<std::string> entries;
    wxArrayString items;
    for (const auto& [name, tools] : where) {
        wxString in;
        for (ToolId t : tools) in += (in.empty() ? "" : ", ") + wxString(t == ToolId::Pkgtools ? "Silk" : silk::toolName(t));
        entries.push_back(name);
        items.Add(wxString::Format("%s  (%s)", U(name), in));
    }

    wxDialog dlg(this, wxID_ANY, _("Held packages"), wxDefaultPosition, wxDefaultSize,
                 wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    auto* s = new wxBoxSizer(wxVERTICAL);
    wxString intro = entries.empty()
                         ? _("No packages are held.")
                         : _("These packages are kept back: Silk (and the tools named) do not offer or "
                             "upgrade them. Tick the ones to release.");
    auto* text = new wxStaticText(&dlg, wxID_ANY, intro);
    text->Wrap(dlg.FromDIP(460));
    s->Add(text, 0, wxALL, dlg.FromDIP(10));
    auto* list = new wxCheckListBox(&dlg, wxID_ANY, wxDefaultPosition, dlg.FromDIP(wxSize(460, 220)), items);
    s->Add(list, 1, wxEXPAND | wxLEFT | wxRIGHT, dlg.FromDIP(10));
    std::string shown = silk::silkHeldPath();
    const char* home = getenv("HOME");
    if (home && *home && shown.rfind(std::string(home) + "/", 0) == 0) shown = "~" + shown.substr(strlen(home));
    wxString note = wxString::Format(_("Silk's list is %s. Patterns in the tools' lists (e.g. kernel-.*) are not "
                                       "shown here: edit them in File > Tool configuration."),
                                     U(shown));
    if (!unreadable.empty()) note += "\n" + _("Cannot be read:") + unreadable;
    auto* noteText = new wxStaticText(&dlg, wxID_ANY, note);
    noteText->SetForegroundColour(GreyText(dlg.GetBackgroundColour()));
    noteText->Wrap(dlg.FromDIP(460));
    s->Add(noteText, 0, wxALL, dlg.FromDIP(10));
    auto* btns = new wxBoxSizer(wxHORIZONTAL);
    auto* release = new wxButton(&dlg, wxID_OK, _("Release selected"));
    release->Enable(false);
    btns->AddStretchSpacer();
    btns->Add(release, 0, wxRIGHT, dlg.FromDIP(6));
    btns->Add(new wxButton(&dlg, wxID_CANCEL, _("Close")), 0);
    s->Add(btns, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, dlg.FromDIP(10));
    list->Bind(wxEVT_CHECKLISTBOX, [list, release](wxCommandEvent&) {
        wxArrayInt checked;
        release->Enable(list->GetCheckedItems(checked) > 0);
    });
    dlg.SetSizerAndFit(s);
    dlg.CentreOnParent();
    if (dlg.ShowModal() != wxID_OK) return;

    std::vector<std::string> released;
    std::map<ToolId, std::vector<std::string>> names;
    std::map<ToolId, std::string> contents;
    for (unsigned i = 0; i < list->GetCount(); ++i) {
        if (!list->IsChecked(i)) continue;
        const std::string& name = entries[i];
        for (ToolId t : where[name]) {
            if (t == ToolId::Pkgtools) {
                released.push_back(name);
                continue;
            }
            names[t].push_back(name);
            std::string& c = contents.count(t) ? contents[t] : (contents[t] = files[t]);
            c = silk::removeHold(t, c, name);
        }
    }
    if (!released.empty()) {
        auto kept = silk::readSilkHeld();
        std::string list;
        for (const auto& n : released) {
            kept.erase(std::remove(kept.begin(), kept.end(), n), kept.end());
            list += (list.empty() ? "" : ", ") + n;
        }
        if (!silk::writeSilkHeld(kept)) {
            MessageBox(wxString::Format(_("%s cannot be written."), U(silk::silkHeldPath())), _("Held packages"), wxOK | wxICON_ERROR, this);
            return;
        }
        silk::activity::write("ACTION", "Released (Silk, " + silk::silkHeldPath() + "): " + list);
        Log(wxString::Format(_("Released (Silk): %s"), U(list)) + "\n", LogInfo);
    }
    if (!contents.empty()) WriteHolds(contents, _("Released"), names, nullptr);
    Log(_("Check for updates to see their updates again.") + "\n", LogInfo);
}

} // namespace silk::gui
