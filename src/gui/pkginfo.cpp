// Silk - the package information window and its tabs (files, needed by,
// needs), opened from the lists. Several can be open at once.
#include "frame.h"

#include "changelog.h"
#include "config.h"
#include "libcheck.h"
#include "pkginfo.h"
#include "revdeps.h"
#include "slackbuilds.h"

#include <wx/hyperlink.h>
#include <wx/notebook.h>
#include <wx/display.h>

#include <algorithm>
#include <map>
#include <optional>
#include <set>

namespace silk::gui {

namespace {

// Virtual list: the file list of e.g. kernel-source has 85,000 entries.
class FileList : public wxListCtrl {
public:
    explicit FileList(wxWindow* parent)
        : wxListCtrl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                     wxLC_REPORT | wxLC_VIRTUAL | wxLC_NO_HEADER | wxLC_SINGLE_SEL) {
        AppendColumn(_("File"), wxLIST_FORMAT_LEFT, FromDIP(640));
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
        m_only = new wxCheckBox(this, wxID_ANY, _("Only installed packages"));
        m_only->SetValue(true);
        m_only->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Fill(); });
        s->Add(m_only, 0, wxALL, FromDIP(6));
        m_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                wxLC_REPORT | wxLC_HRULES | wxLC_SINGLE_SEL);
        m_list->AppendColumn(_("Package"), wxLIST_FORMAT_LEFT, FromDIP(190));
        m_list->AppendColumn(_("Needs it"), wxLIST_FORMAT_LEFT, FromDIP(190));
        m_list->AppendColumn(_("Installed"), wxLIST_FORMAT_LEFT, FromDIP(170));
        m_list->AppendColumn(_("Source"), wxLIST_FORMAT_LEFT, FromDIP(110));
        LinkPackages(m_list, installed, open);
        m_resort = MakeSortable(m_list);
        s->Add(m_list, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));
        auto* note = new wxStaticText(this, wxID_ANY,
                                      wxString::Format(_("\"%s\": installed packages whose programs or libraries use this "
                                        "package's shared libraries (found from the programs themselves, so Slackware's "
                                        "own packages are covered too). The others are declared by SlackBuilds and "
                                        "third-party packages. Right-click an installed package (or double-click it) to see "
                                        "its information."),
                                                       _("shared library")));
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
            m_list->SetItem(item, 1, d.depth == 1 ? _("directly")
                                                  : wxString::Format(_("through %s"), U(d.via)));
            m_list->SetItem(item, 2, d.installed.empty() ? _("no") : U(d.installed));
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
                m_list->SetItem(item, 1, wxString::Format(use.pluginOnly ? _("a plugin uses %s") : _("uses %s"), libsText));
                m_list->SetItem(item, 2, U(use.version));
                m_list->SetItem(item, 3, _("shared library"));
                ++libCount;
            }
        if (only)
            m_summary->SetLabel(wxString::Format(wxPLURAL("%zu installed package needs %s: %zu declared (%zu in the "
                                                          "repositories), %zu through its shared libraries",
                                                          "%zu installed packages need %s: %zu declared (%zu in the "
                                                          "repositories), %zu through its shared libraries",
                                                          installedCount + libCount),
                                                 installedCount + libCount, U(m_target), installedCount, inRepo,
                                                 libCount));
        else
            m_summary->SetLabel(wxString::Format(wxPLURAL("%zu package in the repositories declares that it needs %s, "
                                                          "%zu installed; %zu more installed use its shared libraries",
                                                          "%zu packages in the repositories declare that they need %s, "
                                                          "%zu installed; %zu more installed use its shared libraries",
                                                          deps.size()),
                                                 deps.size(), U(m_target), installedCount, libCount));
        if (row == 0) m_list->InsertItem(0, _("(nothing)"));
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
        heading(deps.empty() ? _("Declared dependencies: none")
                             : wxString::Format(_("Declared dependencies: %zu, %zu not installed"), deps.size(), missing));
        auto* declared = list({{_("Package"), 190}, {_("Needed"), 190}, {_("Installed"), 170}, {_("Source"), 110}});
        for (size_t i = 0; i < deps.size(); ++i) {
            const auto& d = deps[i];
            long item = declared->InsertItem(static_cast<long>(i), U(d.name));
            declared->SetItem(item, 1, d.depth == 1 ? _("directly") : wxString::Format(_("through %s"), U(d.via)));
            declared->SetItem(item, 2, d.installed.empty() ? _("no") : U(d.installed));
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
        heading(lost.empty() ? wxString::Format(wxPLURAL("Shared libraries: from %zu package",
                                                         "Shared libraries: from %zu packages", providers.size()),
                                                providers.size())
                             : wxString::Format(wxPLURAL("Shared libraries: from %zu package; %zu missing",
                                                         "Shared libraries: from %zu packages; %zu missing",
                                                         providers.size()),
                                                providers.size(), lost.size()));
        auto* shared = list({{_("Package"), 190}, {_("Libraries"), 300}, {_("Installed"), 170}});
        long row = 0;
        for (const auto* m : lost) {
            long item = shared->InsertItem(row++, m->fixName.empty() ? _("(not found)") : U(m->fixName));
            shared->SetItem(item, 1, wxString::Format(_("missing: %s"), U(m->library)));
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
                shared->SetItem(item, 1, use.pluginOnly ? wxString::Format(_("for plugins: %s"), text) : text);
                shared->SetItem(item, 2, U(use.version));
            }
        if (row == 0)
            shared->InsertItem(0, id.empty() ? _("(not installed)") : _("(no shared libraries from other packages)"));

        auto* note = new wxStaticText(this, wxID_ANY,
                                      _("Declared: what its SlackBuild (REQUIRES) or slapt-get package says it needs; "
                                        "slapt-get's alternatives (a | b) are all listed. Shared libraries: found "
                                        "from its programs and libraries themselves, so Slackware's own packages are "
                                        "covered too. Right-click an installed package (or double-click it) to see its "
                                        "information."));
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

} // namespace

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
        : wxDialog(parent, wxID_ANY, wxString::Format(_("Package information - %s"), U(info.name)), wxDefaultPosition, wxDefaultSize,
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
        add(_("Version"), U(i.version));
        add(_("Installed"), i.installed ? wxDateTime(i.installed).Format("%Y-%m-%d %H:%M") : wxString());
        add(_("Architecture"), U(i.arch));
        // TRANSLATORS: the installed size, then the size of the package file
        add(_("Size"), wxString::Format(_("%s (package %s)"), U(i.uncompressedSize), U(i.compressedSize)));
        add(_("Build"), origin.empty() ? U(i.build) : U(i.build) + "  (" + origin + ")");
        add(_("Series / Category"), series);
        grid->AddGrowableCol(1);
        grid->AddGrowableCol(3);
        s->Add(grid, 0, wxEXPAND | wxALL, FromDIP(12));
        auto* from = PlainText(this, wxString::Format(_("Installed from: %s"), U(i.location)), wxST_ELLIPSIZE_MIDDLE);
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
        book->AddPage(desc, _("Description"));

        // Files, with a filter
        auto* fp = new wxPanel(book);
        auto* fs = new wxBoxSizer(wxVERTICAL);
        auto* filter = new wxSearchCtrl(fp, wxID_ANY);
        filter->SetDescriptiveText(_("Filter"));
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
            count->SetLabel(wxString::Format(_("%zu of %zu"), files->Shown(), m_info.files.size()));
        };
        refill("");
        filter->Bind(wxEVT_TEXT, [filter, refill](wxCommandEvent&) { refill(filter->GetValue()); });
        filter->Bind(wxEVT_SEARCHCTRL_CANCEL_BTN, [filter](wxCommandEvent&) { filter->Clear(); });
        // TRANSLATORS: the tabs of the package information keep the form "Name (count)"
        book->AddPage(fp, wxString::Format(_("Files (%zu)"), i.files.size()));

        // Install script
        if (!i.installScript.empty()) {
            auto* script = new wxTextCtrl(book, wxID_ANY, U(i.installScript), wxDefaultPosition, wxDefaultSize,
                                          wxTE_MULTILINE | wxTE_READONLY | wxTE_DONTWRAP);
            script->SetFont(MonoFont());
            book->AddPage(script, _("Install script"));
        }

        // Earlier versions
        if (!i.history.empty()) {
            auto* hist = new wxListCtrl(book, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_HRULES);
            hist->AppendColumn(_("Version"), wxLIST_FORMAT_LEFT, FromDIP(220));
            hist->AppendColumn(_("Installed"), wxLIST_FORMAT_LEFT, FromDIP(150));
            hist->AppendColumn(_("Replaced"), wxLIST_FORMAT_LEFT, FromDIP(200));
            long n = 0;
            for (auto it = i.history.rbegin(); it != i.history.rend(); ++it, ++n) {   // newest first
                long item = hist->InsertItem(n, U(it->version));
                hist->SetItem(item, 1, it->installed ? wxDateTime(it->installed).Format("%Y-%m-%d %H:%M") : wxString());
                hist->SetItem(item, 2, it->replaced.empty() ? _("removed")
                                                            : wxString::Format(_("upgraded %s"), U(it->replaced.substr(0, 16))));
            }
            book->AddPage(hist, wxString::Format(_("History (%zu)"), i.history.size()));
        }

        // What the pending update changes, from the tool's ChangeLog
        if (changes) {
            wxString text;
            for (const auto& c : *changes) {
                if (!text.empty()) text += "\n\n";
                text += U(c.date) + (c.security ? "  " + _("(security)") : wxString()) + "\n" + U(c.text);
            }
            if (changes->empty()) text = _("No changelog available for this update.");
            auto* log = new wxTextCtrl(book, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                                       wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxTE_AUTO_URL | wxTE_DONTWRAP);
            log->SetFont(MonoFont());   // the ChangeLog's indentation
            log->ChangeValue(text);
            log->SetInsertionPoint(0);
            log->Bind(wxEVT_TEXT_URL, [log](wxTextUrlEvent& e) {
                if (e.GetMouseEvent().LeftUp()) wxLaunchDefaultBrowser(log->GetRange(e.GetURLStart(), e.GetURLEnd()));
            });
            book->AddPage(log, wxString::Format(_("Changelog (%zu)"), changes->size()));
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
        book->AddPage(needed, wxString::Format(_("Needed by (%zu)"), needed->InstalledUsers()));
        auto inst = installed.find(i.name);
        auto* needs = new NeedsPanel(book, i.name, inst == installed.end() ? "" : inst->second, installed, index,
                                     libs, openOne);
        book->AddPage(needs, wxString::Format(_("Needs (%zu)"), needs->Packages()));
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
        wxMessageBox(wxString::Format(_("%s is not installed."), U(row.name)), _("Package information"),
                     wxOK | wxICON_INFORMATION, owner);
        return;
    }
    for (const auto& w : m_infoWindows)   // already open: bring it forward
        if (owner == this && w && static_cast<PkgInfoDialog*>(w.get())->Package() == row.name) {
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
                                       [](const wxWeakRef<wxDialog>& w) { return !w; }),
                        m_infoWindows.end());
    if (!modal)   // (above a modal one a window already open cannot be used: a new one)
        for (const auto& w : m_infoWindows)   // already open: bring it forward
            if (w && static_cast<PkgInfoDialog*>(w.get())->Package() == name) {
                w->Raise();
                w->SetFocus();
                return;
            }
    auto it = source->installed.find(name);
    silk::PkgInfo info;
    if (it == source->installed.end() || !silk::readPackageInfo(it->second, info)) {
        wxMessageBox(wxString::Format(_("No information found for %s. It may have been removed."),
                                      U(it == source->installed.end() ? name : it->second)),
                     _("Package information"), wxOK | wxICON_WARNING, from ? static_cast<wxWindow*>(from) : this);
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

// Package information windows: made again in the new colours (after dark
// mode changed), in the same place and on the same tab.
void SilkFrame::ReopenInfoWindows() {
    struct Reopen {
        std::string name;
        PkgInfoSourcePtr source;
        wxString tab;
        wxRect where;
    };
    std::vector<Reopen> reopen;
    for (const auto& w : m_infoWindows)
        if (w) {
            auto* info = static_cast<PkgInfoDialog*>(w.get());
            reopen.push_back({info->Package(), info->Source(), info->Tab(), w->GetRect()});
            w->Destroy();
        }
    m_infoWindows.clear();
    for (const auto& r : reopen) OpenPackageInfo(r.name, nullptr, r.source, nullptr, r.tab, r.where);
}

} // namespace silk::gui
