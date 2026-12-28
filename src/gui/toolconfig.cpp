// Silk - File > Tool configuration (F3), editing the package managers'
// configuration files, and File > Clean caches (F5).
#include "frame.h"

#include "configfiles.h"
#include "caches.h"
#include "config.h"
#include "activitylog.h"
#include <wx/splitter.h>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <sstream>

namespace silk::gui {

namespace {

// Edits the package managers' configuration files in /etc (a fixed list).
// Saving shows the changes as a diff, with any problems found (e.g. several
// slackpkg mirrors enabled), and the root helper writes the file: backup as
// <file>.silk.bak, owner root:root, no group/other write. Files that are not
// root-owned or are writable by others are flagged; "Fix ownership" rewrites
// them unchanged to correct that.
class ToolConfigDialog : public wxDialog {
public:
    explicit ToolConfigDialog(SilkFrame* frame)
        : wxDialog(frame, wxID_ANY, _("Tool configuration"), wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_frame(frame), m_files(silk::toolConfigFiles()) {
        // only the tools enabled in Preferences, in their order there; each
        // tool's files as listed
        m_files.erase(std::remove_if(m_files.begin(), m_files.end(),
                                     [frame](const auto& f) { return !frame->ToolEnabled(f.tool); }),
                      m_files.end());
        std::stable_sort(m_files.begin(), m_files.end(), [frame](const auto& a, const auto& b) {
            return frame->ToolRank(a.tool) < frame->ToolRank(b.tool);
        });
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* main = new wxBoxSizer(wxHORIZONTAL);
        // The files, each in its tool's colour (as in the lists and the log)
        m_choice = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(230, -1)),
                                  wxLC_REPORT | wxLC_NO_HEADER | wxLC_SINGLE_SEL);
        m_choice->AppendColumn("");
        for (size_t i = 0; i < m_files.size(); ++i) {
            const auto& f = m_files[i];
            long item = m_choice->InsertItem(static_cast<long>(i),
                                             wxString::Format("%s: %s", silk::toolName(f.tool),
                                                              U(f.path.substr(f.path.rfind('/') + 1))));
            wxColour c = frame->ColourFor(f.tool);
            if (c.IsOk()) m_choice->SetItemTextColour(item, c);
        }
        m_choice->Bind(wxEVT_SIZE, [this](wxSizeEvent& e) {   // the one column fills the width
            m_choice->SetColumnWidth(0, m_choice->GetClientSize().x);
            e.Skip();
        });
        main->Add(m_choice, 0, wxEXPAND | wxRIGHT, FromDIP(10));

        auto* right = new wxBoxSizer(wxVERTICAL);
        m_title = new wxStaticText(this, wxID_ANY, "");
        m_title->SetFont(m_title->GetFont().Bold());
        right->Add(m_title);
        m_desc = new wxStaticText(this, wxID_ANY, "");
        right->Add(m_desc, 0, wxBOTTOM, FromDIP(4));
        m_owner = new wxStaticText(this, wxID_ANY, "");
        m_owner->SetForegroundColour(HueColour(Hue::Warning));
        right->Add(m_owner, 0, wxBOTTOM, FromDIP(4));
        m_editor = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition, FromDIP(wxSize(640, 420)),
                                  wxTE_MULTILINE | wxTE_DONTWRAP);
        m_editor->SetFont(MonoFont());
        right->Add(m_editor, 1, wxEXPAND);
        main->Add(right, 1, wxEXPAND);
        s->Add(main, 1, wxEXPAND | wxALL, FromDIP(12));

        auto* row = new wxBoxSizer(wxHORIZONTAL);
        m_revert = new wxButton(this, wxID_ANY, _("Revert"));
        m_fix = new wxButton(this, wxID_ANY, _("Fix ownership"));
        m_fix->SetToolTip(_("Rewrite the file unchanged, owned by root and not writable by others"));
        m_save = new wxButton(this, wxID_ANY, _("Save..."));
        m_close = new wxButton(this, wxID_CLOSE, _("Close"));
        row->Add(m_revert, 0, wxRIGHT, FromDIP(6));
        row->Add(m_fix, 0);
        row->AddStretchSpacer();
        row->Add(m_save, 0, wxRIGHT, FromDIP(6));
        row->Add(m_close, 0);
        s->Add(row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, FromDIP(12));
        SetSizerAndFit(s);
        CentreOnParent();

        m_choice->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent& e) {
            int sel = static_cast<int>(e.GetIndex());
            if (sel == m_current) return;
            if (!ConfirmDiscard()) {
                CallAfter([this] { Select(m_current); });   // back to the file being edited
                return;
            }
            Load(sel);
        });
        m_editor->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { UpdateButtons(); });
        m_revert->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Load(m_current); });
        m_save->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Save(false); });
        m_fix->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Save(true); });
        m_close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
        SetEscapeId(wxID_CLOSE);   // Escape presses Close
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& e) {
            if (m_pending && e.CanVeto()) {
                wxMessageBox(_("Please wait until the file is saved."), "Silk", wxOK, this);
                e.Veto();
                return;
            }
            if (e.CanVeto() && !ConfirmDiscard()) {
                e.Veto();
                return;
            }
            EndModal(wxID_CLOSE);
        });

        if (m_files.empty()) {
            m_title->SetLabel(_("No configuration files of the enabled package managers were found."));
            m_editor->Disable();
            UpdateButtons();
        } else {
            Load(0);     // sets m_current first, so the selection below loads nothing again
            Select(0);
        }
    }

private:
    bool Modified() const { return m_editable && S(m_editor->GetValue()) != m_original; }

    // True when there are no unsaved changes, or the user agrees to lose them.
    bool ConfirmDiscard() {
        if (!Modified()) return true;
        return wxMessageBox(wxString::Format(_("Discard your changes to %s?"),
                                             U(m_files[static_cast<size_t>(m_current)].path)),
                            _("Tool configuration"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES;
    }

    // Shows file number index in the editor, with its description and any
    // warning (not owned by root, writable by others, shown read-only because
    // unreadable, not UTF-8 or too large).
    void Load(int index) {
        m_current = index;
        const auto& f = m_files[static_cast<size_t>(index)];
        m_title->SetLabelText(U(f.path));
        m_desc->SetLabelText(U(f.description));
        std::ifstream in(f.path, std::ios::binary);
        std::stringstream ss;
        ss << in.rdbuf();
        m_original = ss.str();
        wxString text = wxString::FromUTF8(m_original.c_str(), m_original.size());
        m_editable = in.good() || in.eof();
        if (!m_editable) {
            text = _("(cannot read this file as your user)");
        } else if (text.empty() && !m_original.empty()) {
            m_editable = false;   // not UTF-8: saving could change characters Silk cannot show
            text = wxString(m_original.c_str(), wxConvISO8859_1);
        } else if (m_original.size() > silk::kMaxConfigSize) {
            m_editable = false;
        }
        m_editor->ChangeValue(text);
        m_editor->SetEditable(m_editable);
        m_editor->SetInsertionPoint(0);

        // owner and permissions
        struct stat st;
        m_needsFix = false;
        wxString owner;
        if (stat(f.path.c_str(), &st) == 0) {
            if (st.st_uid != 0 || st.st_gid != 0) {
                m_needsFix = true;
                owner = _("This file is not owned by root: programs running as its owner could change what the "
                          "package manager does as root. Saving makes it root:root.");
            } else if (st.st_mode & 022) {
                m_needsFix = true;
                owner = _("This file can be written by other users. Saving removes that permission.");
            }
        }
        if (!m_editable) owner += (owner.empty() ? "" : "\n") + _("Shown read-only: not readable, not UTF-8 text, or too large.");
        m_owner->SetLabelText(owner);
        m_owner->Wrap(FromDIP(640));
        Layout();
        UpdateButtons();
    }

    // Enables Save/Revert when the text was changed, Fix ownership when the file
    // needs it; nothing while a request waits for the helper.
    void UpdateButtons() {
        bool modified = Modified();
        m_save->Enable(modified && !m_pending);
        m_revert->Enable(modified && !m_pending);
        m_fix->Enable(m_needsFix && m_editable && !modified && !m_pending);
        m_close->Enable(!m_pending);
        m_choice->Enable(!m_pending);
    }

    // Saves the editor's text (or the unchanged file, to fix its ownership)
    // after showing the diff and any problems.
    void Save(bool fixOnly) {
        if (m_current < 0 || !m_editable) return;
        if (m_frame->IsBusyNow()) {
            wxMessageBox(_("A package manager is still running; try again when it has finished."), "Silk", wxOK, this);
            return;
        }
        const auto& f = m_files[static_cast<size_t>(m_current)];
        std::string content = fixOnly ? m_original : S(m_editor->GetValue());
        if (!content.empty() && content.back() != '\n') content += '\n';

        wxString problems;
        for (const auto& p : silk::checkConfig(f.path, content)) problems += wxString::Format(_("Warning: %s"), U(p)) + "\n";
        problems.Trim();
        if (!fixOnly) {
            // diff between the file on disk and the new text, as the user
            std::vector<std::string> diff;
            {
                silk::TempFile tmp("silk-edit", content);
                if (!tmp.ok()) return;
                silk::runAndCapture({"/usr/bin/diff", "-u", f.path, tmp.path()}, diff);
            }
            for (auto& l : diff)   // show the real file name instead of the temporary one
                if (l.rfind("+++ ", 0) == 0) l = "+++ " + f.path + " (new)";
            bool yes = ShowDiff(this, wxString::Format(_("Save %s"), U(f.path)), diff,
                                wxString::Format(_("Save these changes? (the old file is kept as %s)"),
                                                 U(f.path) + ".silk.bak"),
                                problems);
            silk::activity::write("ACTION", "Save " + f.path + (problems.empty() ? "" : " - shown: " + S(problems)) +
                                                " - " + (yes ? "confirmed" : "not saved"));
            if (!yes) return;
        } else if (wxMessageBox(wxString::Format(_("Rewrite %s unchanged, owned by root:root and not writable by "
                                                   "other users?"),
                                                 U(f.path)),
                                _("Fix ownership"), wxYES_NO | wxICON_QUESTION, this) != wxYES) {
            return;
        }
        m_pending = true;
        UpdateButtons();
        int index = m_current;
        m_frame->RunConfigJob("write-config", {f.path, silk::toHex(content)},
                              [this, index](int code, const std::vector<std::string>& out) {
                                  m_pending = false;
                                  if (code != 0) {
                                      wxString msg = _("The file was not saved.");
                                      for (const auto& l : out) msg += "\n" + U(l);
                                      wxMessageBox(msg, _("Tool configuration"), wxOK | wxICON_ERROR, this);
                                      UpdateButtons();
                                      return;
                                  }
                                  Load(index);   // shows the saved file and its new ownership
                              });
    }

    SilkFrame* m_frame;
    std::vector<silk::ToolConfigFile> m_files;
    int m_current = -1;
    std::string m_original;
    bool m_editable = false;
    bool m_needsFix = false;
    bool m_pending = false;
    wxListCtrl* m_choice = nullptr;
    // Selects the file number i in the list on the left.
    void Select(int i) {
        if (i < 0) return;
        m_choice->SetItemState(i, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED,
                               wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
        m_choice->EnsureVisible(i);
    }
    wxStaticText* m_title = nullptr;
    wxStaticText* m_desc = nullptr;
    wxStaticText* m_owner = nullptr;
    wxTextCtrl* m_editor = nullptr;
    wxButton* m_revert = nullptr;
    wxButton* m_fix = nullptr;
    wxButton* m_save = nullptr;
    wxButton* m_close = nullptr;
};

// The package managers' caches (downloads, build directories) with their
// size; the ticked ones are cleaned by the root helper, which reads the
// directories from the tools' configuration itself. Enabled tools' caches
// that contain something are ticked by default.
class CleanCachesDialog : public wxDialog {
public:
    explicit CleanCachesDialog(SilkFrame* frame, std::function<bool(ToolId)> enabled)
        : wxDialog(frame, wxID_ANY, _("Clean caches"), wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_frame(frame), m_enabled(std::move(enabled)) {
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* intro = new wxStaticText(
            this, wxID_ANY,
            _("Downloaded packages and sources, and build directories, are only needed again to reinstall "
              "or rebuild; the package managers download them again when needed. Tick what to delete."));
        intro->Wrap(FromDIP(700));
        s->Add(intro, 0, wxALL, FromDIP(12));
        m_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(720, 200)),
                                wxLC_REPORT | wxLC_HRULES | wxLC_SINGLE_SEL);
        m_list->EnableCheckBoxes(true);
        m_list->AppendColumn(_("Tool"), wxLIST_FORMAT_LEFT, FromDIP(110));
        m_list->AppendColumn(_("What"), wxLIST_FORMAT_LEFT, FromDIP(180));
        m_list->AppendColumn(_("Location"), wxLIST_FORMAT_LEFT, FromDIP(260));
        m_list->AppendColumn(_("Size"), wxLIST_FORMAT_RIGHT, FromDIP(150));
        m_list->Bind(wxEVT_LIST_ITEM_CHECKED, [this](wxListEvent& e) { Tick(e.GetIndex(), true); });
        m_list->Bind(wxEVT_LIST_ITEM_UNCHECKED, [this](wxListEvent& e) { Tick(e.GetIndex(), false); });
        s->Add(m_list, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(12));
        m_total = new wxStaticText(this, wxID_ANY, "");
        s->Add(m_total, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));

        auto* row = new wxBoxSizer(wxHORIZONTAL);
        auto* refresh = new wxButton(this, wxID_ANY, _("Refresh sizes"));
        m_clean = new wxButton(this, wxID_ANY, _("Clean selected"));
        m_close = new wxButton(this, wxID_CLOSE, _("Close"));
        row->Add(refresh, 0);
        row->AddStretchSpacer();
        row->Add(m_clean, 0, wxRIGHT, FromDIP(6));
        row->Add(m_close, 0);
        s->Add(row, 0, wxEXPAND | wxALL, FromDIP(12));
        SetSizerAndFit(s);
        CentreOnParent();

        refresh->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Scan(false); });
        m_clean->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnClean(); });
        m_close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
        SetEscapeId(wxID_CLOSE);   // Escape presses Close
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& e) {
            if (m_pending && e.CanVeto()) {   // a callback still refers to this dialog
                wxMessageBox(_("Please wait until the cleaning finishes."), "Silk", wxOK, this);
                e.Veto();
                return;
            }
            EndModal(wxID_CLOSE);
        });
        Scan(true);
    }

private:
    // Re-measures the caches; on the first scan, ticks the default ones.
    void Scan(bool first) {
        wxBusyCursor busy;
        std::set<std::string> ticked;
        for (size_t i = 0; i < m_caches.size(); ++i)
            if (m_checked[i]) ticked.insert(silk::cacheKindName(m_caches[i].kind));
        m_caches = silk::findCaches();
        m_checked.assign(m_caches.size(), false);
        m_list->DeleteAllItems();
        for (size_t i = 0; i < m_caches.size(); ++i) {
            const auto& c = m_caches[i];
            long item = m_list->InsertItem(static_cast<long>(i), silk::toolName(c.tool));
            m_list->SetItem(item, 1, U(c.what));
            m_list->SetItem(item, 2, U(c.dir));
            wxString size = c.bytes ? U(silk::humanSize(c.bytes)) + " " +
                                          wxString::Format(wxPLURAL("(%zu file)", "(%zu files)", c.files), c.files)
                                    : _("empty");
            if (!c.complete) size = wxString::Format(_("at least %s"), size);
            m_list->SetItem(item, 3, size);
            bool on = first ? (c.bytes > 0 && m_enabled(c.tool)) : ticked.count(silk::cacheKindName(c.kind)) > 0;
            m_checked[i] = on;
            if (on) m_list->CheckItem(item, true);
        }
        UpdateTotal();
    }
    // Records the tick of cache number item and updates the total.
    void Tick(long item, bool on) {
        if (item >= 0 && static_cast<size_t>(item) < m_checked.size()) m_checked[static_cast<size_t>(item)] = on;
        UpdateTotal();
    }
    // The total size of the ticked caches, in bytes.
    std::uint64_t SelectedBytes() const {
        std::uint64_t total = 0;
        for (size_t i = 0; i < m_caches.size(); ++i)
            if (m_checked[i]) total += m_caches[i].bytes;
        return total;
    }
    // Shows the selected total; Clean is enabled when something is ticked.
    void UpdateTotal() {
        m_total->SetLabel(wxString::Format(_("Selected: %s"), U(silk::humanSize(SelectedBytes()))));
        bool any = std::find(m_checked.begin(), m_checked.end(), true) != m_checked.end();
        m_clean->Enable(any && !m_pending);
        m_close->Enable(!m_pending);
    }
    // Asks for confirmation, then empties the ticked caches through the helper
    // (one clean-cache request each) and rescans their sizes.
    void OnClean() {
        if (m_frame->IsBusyNow()) {
            wxMessageBox(_("A package manager is still running; try again when it has finished."), "Silk", wxOK, this);
            return;
        }
        std::vector<std::string> kinds;
        wxString msg = _("Delete the contents of these caches?") + "\n\n";
        for (size_t i = 0; i < m_caches.size(); ++i) {
            if (!m_checked[i]) continue;
            const auto& c = m_caches[i];
            kinds.push_back(silk::cacheKindName(c.kind));
            // TRANSLATORS: a tool, what it keeps there, the directory and the size
            msg += wxString::Format(_("%s: %s in %s (%s)"), silk::toolName(c.tool), U(c.what), U(c.dir),
                                    U(silk::humanSize(c.bytes))) +
                   "\n";
        }
        if (kinds.empty()) return;
        if (wxMessageBox(msg, _("Clean caches"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;
        std::uint64_t before = SelectedBytes();
        m_pending = true;
        UpdateTotal();
        m_frame->RunConfigJob("clean-cache", kinds, [this, before](int code, const std::vector<std::string>&) {
            m_pending = false;
            if (code == kJobNotRun) {   // not run (authentication cancelled): the log says why
                UpdateTotal();
                return;
            }
            Scan(false);
            std::uint64_t after = SelectedBytes();
            wxString done = wxString::Format(_("Freed %s."), U(silk::humanSize(before > after ? before - after : 0)));
            if (code != 0) done += "\n" + _("Not everything could be cleaned; see the log.");
            wxMessageBox(done, _("Clean caches"), wxOK | (code ? wxICON_WARNING : wxICON_INFORMATION), this);
        });
    }

    SilkFrame* m_frame;
    std::function<bool(ToolId)> m_enabled;
    std::vector<silk::CacheInfo> m_caches;
    std::vector<bool> m_checked;
    wxListCtrl* m_list = nullptr;
    wxStaticText* m_total = nullptr;
    wxButton* m_clean = nullptr;
    wxButton* m_close = nullptr;
    bool m_pending = false;
};

} // namespace

void SilkFrame::EditToolConfig() {
    ToolConfigDialog dlg(this);
    dlg.ShowModal();
}

void SilkFrame::CleanCaches() {
    CleanCachesDialog dlg(this, [this](ToolId id) { return ToolEnabled(id); });
    dlg.ShowModal();
}

} // namespace silk::gui
