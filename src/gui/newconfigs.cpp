// Silk - File > Configuration files (.new): the list of .new files left by
// upgrades, their diffs, and merging one with the current file change by change.
#include "frame.h"

#include "configfiles.h"
#include "newconfig.h"
#include "merge.h"
#include "activitylog.h"
#include <wx/notebook.h>
#include <wx/splitter.h>
#include <algorithm>
#include <set>

namespace silk::gui {

namespace {

// Merges a configuration file with its .new version change by change: for
// each change, keep my lines, take the new ones, or keep both. The Result tab
// shows the merged file and can still be edited. Saving (through the root
// helper) keeps the current file as <file>.orig, writes the result with the
// file's owner and mode, and removes the .new file. ShowModal() returns
// wxID_OK when the merged file was saved.
class MergeDialog : public wxDialog {
public:
    MergeDialog(SilkFrame* frame, const silk::NewConfig& file, std::vector<silk::MergeBlock> blocks,
                std::string mineText)
        : wxDialog(frame, wxID_ANY, wxString::Format(_("Merge %s"), U(file.current)), wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_frame(frame), m_file(file), m_blocks(std::move(blocks)), m_mine(std::move(mineText)) {
        for (const auto& b : m_blocks)
            if (b.change) m_picks.push_back(silk::defaultPick(b));
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* intro = new wxStaticText(
            this, wxID_ANY,
            wxString::Format(_("For each change choose what goes into %s: your lines (red), the new "
                               "ones from the package (green), or both. Lines that only the new file has are usually "
                               "new options, so they are taken by default; changes to your own lines keep yours."),
                             U(file.current)));
        intro->Wrap(FromDIP(760));
        s->Add(intro, 0, wxALL, FromDIP(12));

        m_book = new wxNotebook(this, wxID_ANY);
        // Changes
        auto* scroll = new wxScrolledWindow(m_book, wxID_ANY);
        scroll->SetScrollRate(FromDIP(12), FromDIP(12));   // long lines scroll sideways
        auto* cs = new wxBoxSizer(wxVERTICAL);
        const wxColour grey = wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT);
        auto lines = [&](wxWindow* parent, const std::vector<std::string>& v, const wxColour& c,
                         const wxString& prefix) {
            wxString t;
            for (const auto& l : v) t += prefix + U(l) + "\n";
            t.RemoveLast();
            auto* st = PlainText(parent, t);
            st->SetFont(MonoFont());
            st->SetForegroundColour(c);
            return st;
        };
        size_t change = 0, total = m_picks.size();
        const silk::MergeBlock* prev = nullptr;
        for (const auto& b : m_blocks) {
            if (!b.change) {
                prev = &b;
                continue;
            }
            auto* box = new wxStaticBoxSizer(wxVERTICAL, scroll,
                                             wxString::Format(_("Change %zu of %zu"), change + 1, total));
            wxWindow* bp = box->GetStaticBox();
            if (prev && !prev->same.empty()) {   // two lines of context before the change
                std::vector<std::string> ctx(prev->same.end() - std::min<size_t>(2, prev->same.size()),
                                             prev->same.end());
                box->Add(lines(bp, ctx, grey, "  "), 0, wxLEFT | wxTOP, FromDIP(6));
            }
            // a change can be only in one file: show just the lines that are there
            if (!b.mine.empty())
                box->Add(lines(bp, b.mine, HueColour(Hue::Removed), "- "), 0, wxLEFT | wxTOP, FromDIP(6));
            if (!b.theirs.empty())
                box->Add(lines(bp, b.theirs, HueColour(Hue::Added), "+ "), 0, wxLEFT | wxTOP, FromDIP(6));
            wxString choices[] = {_("Keep mine"), _("Take new"), _("Keep both")};
            auto* radio = new wxRadioBox(bp, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, 3, choices, 3,
                                         wxRA_SPECIFY_COLS);
            radio->SetSelection(static_cast<int>(m_picks[change]));
            size_t index = change;
            radio->Bind(wxEVT_RADIOBOX, [this, index](wxCommandEvent& e) {
                m_picks[index] = static_cast<silk::Pick>(e.GetSelection());
                m_choicesChanged = true;
            });
            box->Add(radio, 0, wxALL, FromDIP(6));
            cs->Add(box, 0, wxEXPAND | wxALL, FromDIP(6));
            ++change;
            prev = nullptr;
        }
        scroll->SetSizer(cs);
        m_book->AddPage(scroll, wxString::Format(_("Changes (%zu)"), total));

        // Result
        auto* rp = new wxPanel(m_book);
        auto* rs = new wxBoxSizer(wxVERTICAL);
        m_result = new wxTextCtrl(rp, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_DONTWRAP);
        m_result->SetFont(MonoFont());
        m_result->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { m_resultEdited = true; });
        auto* rebuild = new wxButton(rp, wxID_ANY, _("Rebuild from the choices"));
        rebuild->SetToolTip(_("Replace the text below by the merge of the choices (your manual edits are lost)"));
        rebuild->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Rebuild(); });
        rs->Add(new wxStaticText(rp, wxID_ANY, _("The merged file; you can still edit it.")), 0, wxALL, FromDIP(6));
        rs->Add(m_result, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(6));
        rs->Add(rebuild, 0, wxALL, FromDIP(6));
        rp->SetSizer(rs);
        m_book->AddPage(rp, _("Result"));
        m_book->Bind(wxEVT_NOTEBOOK_PAGE_CHANGED, [this](wxBookCtrlEvent& e) {
            if (e.GetSelection() == 1 && m_choicesChanged && !m_resultEdited) Rebuild();
            else if (e.GetSelection() == 1 && m_choicesChanged)
                MessageBox(_("You edited the result by hand, so it was not rebuilt from your new choices. "
                               "Press \"Rebuild from the choices\" to start again from them."),
                             _("Merge"), wxOK | wxICON_INFORMATION, this);
            e.Skip();
        });
        s->Add(m_book, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(12));

        auto* row = new wxBoxSizer(wxHORIZONTAL);
        row->AddStretchSpacer();
        m_save = new wxButton(this, wxID_ANY, _("Save merged file..."));
        m_cancel = new wxButton(this, wxID_CANCEL, _("Cancel"));
        row->Add(m_save, 0, wxRIGHT, FromDIP(6));
        row->Add(m_cancel, 0);
        s->Add(row, 0, wxEXPAND | wxALL, FromDIP(12));
        m_save->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Save(); });
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& e) {
            if (m_pending && e.CanVeto()) {
                MessageBox(_("Please wait until the merged file is saved."), "Silk", wxOK, this);
                e.Veto();
                return;
            }
            EndModal(wxID_CANCEL);
        });
        Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); }, wxID_CANCEL);
        SetSizer(s);
        SetSize(FromDIP(wxSize(820, 680)));
        CentreOnParent();
        Rebuild();
    }

private:
    // Recomputes the merged text from the blocks and the current picks,
    // replacing whatever is in the result editor.
    void Rebuild() {
        m_result->ChangeValue(U(silk::mergeText(m_blocks, m_picks)));
        m_resultEdited = false;
        m_choicesChanged = false;
    }

    // Shows what the merged text changes in the current file and, when the
    // user agrees, saves it through the helper (config-merge: current file
    // kept as .orig, owner and mode kept, .new removed); closes the dialog
    // when it worked.
    void Save() {
        if (m_frame->IsBusyNow()) {
            MessageBox(_("A package manager is still running; try again when it has finished."), "Silk", wxOK, this);
            return;
        }
        if (m_choicesChanged && !m_resultEdited) Rebuild();
        std::string content = S(m_result->GetValue());
        if (!content.empty() && content.back() != '\n') content += '\n';
        if (content.size() > silk::kMaxConfigSize) {
            MessageBox(_("The merged file is too large."), _("Merge"), wxOK | wxICON_ERROR, this);
            return;
        }
        // what changes in the current file (from its contents: it may be
        // readable only by root); private temporary files, removed at once
        std::vector<std::string> diff;
        {
            silk::TempFile mine("silk-merged", m_mine), merged("silk-merged", content);
            if (!mine.ok() || !merged.ok()) return;
            silk::runAndCapture({"/usr/bin/diff", "-u", mine.path(), merged.path()}, diff);
        }
        for (auto& l : diff)
            if (l.rfind("--- ", 0) == 0) l = "--- " + m_file.current;
        for (auto& l : diff)
            if (l.rfind("+++ ", 0) == 0) l = "+++ " + m_file.current + " (merged)";
        if (!ShowDiff(this, wxString::Format(_("Save %s"), U(m_file.current)), diff,
                      wxString::Format(_("Save the merged file? Your current file is kept as %s and %s is removed."),
                                       U(m_file.current) + ".orig", U(m_file.path))))
            return;
        silk::activity::write("ACTION", "Merge " + m_file.path + " into " + m_file.current);
        m_pending = true;
        m_save->Disable();
        m_cancel->Disable();
        m_frame->RunConfigJob("config-merge", {m_file.path, silk::toHex(content)},
                              [this](int code, const std::vector<std::string>& out) {
                                  m_pending = false;
                                  if (code != 0) {
                                      wxString msg = _("The merged file was not saved.");
                                      for (const auto& l : out) msg += "\n" + U(l);
                                      MessageBox(msg, _("Merge"), wxOK | wxICON_ERROR, this);
                                      m_save->Enable();
                                      m_cancel->Enable();
                                      return;
                                  }
                                  EndModal(wxID_OK);
                              });
    }

    SilkFrame* m_frame;
    silk::NewConfig m_file;
    std::vector<silk::MergeBlock> m_blocks;
    std::string m_mine;   // the current file's contents
    std::vector<silk::Pick> m_picks;
    bool m_choicesChanged = false;
    bool m_resultEdited = false;
    bool m_pending = false;
    wxNotebook* m_book = nullptr;
    wxTextCtrl* m_result = nullptr;
    wxButton* m_save = nullptr;
    wxButton* m_cancel = nullptr;
};

// Lists pending .new configuration files and lets the user compare them,
// use the new version (current one kept as .orig) or delete the .new file.
// Files left alone stay pending, like slackpkg's "Keep".
class NewConfigDialog : public wxDialog {
public:
    explicit NewConfigDialog(SilkFrame* frame)
        : wxDialog(frame, wxID_ANY, _("Configuration files"), wxDefaultPosition, wxDefaultSize,
                   wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
          m_frame(frame) {
        auto* s = new wxBoxSizer(wxVERTICAL);
        auto* intro = new wxStaticText(
            this, wxID_ANY,
            _("When a package brings a new version of a configuration file that you have changed, "
              "your file is kept and the new one is installed next to it with the extension .new.\n"
              "Compare them and choose what to do: merge them change by change, use the new file, or delete it. "
              "Files you leave here stay pending."));
        intro->Wrap(FromDIP(640));
        s->Add(intro, 0, wxALL, FromDIP(10));

        m_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(680, 240)),
                                wxLC_REPORT | wxLC_HRULES);
        m_list->AppendColumn(_("New file"), wxLIST_FORMAT_LEFT, FromDIP(330));
        m_list->AppendColumn(_("Current file"), wxLIST_FORMAT_LEFT, FromDIP(160));
        m_list->AppendColumn(_("Installed"), wxLIST_FORMAT_LEFT, FromDIP(160));
        s->Add(m_list, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(10));
        m_info = new wxStaticText(this, wxID_ANY, "");
        s->Add(m_info, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(10));

        auto* row = new wxBoxSizer(wxHORIZONTAL);
        auto* diff = new wxButton(this, wxID_ANY, _("Show differences"));
        auto* merge = new wxButton(this, wxID_ANY, _("Merge..."));
        auto* use = new wxButton(this, wxID_ANY, _("Use new file"));
        auto* del = new wxButton(this, wxID_ANY, _("Delete new file"));
        merge->SetToolTip(_("Combine both, change by change; the current file is kept as .orig"));
        use->SetToolTip(_("Replace the current file with the new one; the current file is kept as .orig"));
        del->SetToolTip(_("Delete the .new file and keep the current file unchanged"));
        m_buttons = {diff, merge, use, del};
        row->Add(diff, 0, wxRIGHT, FromDIP(6));
        row->Add(merge, 0, wxRIGHT, FromDIP(6));
        row->Add(use, 0, wxRIGHT, FromDIP(6));
        row->Add(del, 0);
        row->AddStretchSpacer();
        m_close = new wxButton(this, wxID_CLOSE, _("Close"));
        row->Add(m_close, 0);
        s->Add(row, 0, wxEXPAND | wxALL, FromDIP(10));
        SetSizerAndFit(s);

        diff->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnDiff(); });
        merge->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnMerge(); });
        use->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnApply("config-overwrite"); });
        del->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnApply("config-remove"); });
        m_close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
        SetEscapeId(wxID_CLOSE);   // Escape presses Close
        m_list->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent&) { OnDiff(); });
        m_list->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent&) { UpdateButtons(); });
        m_list->Bind(wxEVT_LIST_ITEM_DESELECTED, [this](wxListEvent&) { UpdateButtons(); });
        Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent& e) {
            if (m_pending && e.CanVeto()) {   // a callback still refers to this dialog
                MessageBox(_("Please wait until the current operation finishes."), "Silk", wxOK, this);
                e.Veto();
                return;
            }
            EndModal(wxID_CLOSE);
        });
        Rescan();
    }

private:
    // Looks for .new files again and refills the list (first one selected).
    void Rescan() {
        m_items = silk::findNewConfigs();
        m_list->DeleteAllItems();
        for (size_t i = 0; i < m_items.size(); ++i) {
            const auto& n = m_items[i];
            long item = m_list->InsertItem(static_cast<long>(i), U(n.path));
            m_list->SetItem(item, 1, n.currentExists ? _("present") : _("missing (new file)"));
            m_list->SetItem(item, 2, wxDateTime(n.installed).Format("%Y-%m-%d %H:%M"));
        }
        if (!m_items.empty()) m_list->SetItemState(0, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
        m_info->SetLabel(m_items.empty() ? _("No pending .new configuration files.")
                                         : wxString::Format(wxPLURAL("%zu pending file.", "%zu pending files.",
                                                                     m_items.size()),
                                                            m_items.size()));
        UpdateButtons();
    }

    // The .new files selected in the list.
    std::vector<silk::NewConfig> Selected() const {
        std::vector<silk::NewConfig> v;
        for (long i = m_list->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED); i != -1;
             i = m_list->GetNextItem(i, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED))
            if (static_cast<size_t>(i) < m_items.size()) v.push_back(m_items[static_cast<size_t>(i)]);
        return v;
    }

    // Enables the action buttons when something is selected and no request is
    // waiting for the helper; Close only when nothing is waiting.
    void UpdateButtons() {
        bool any = m_list->GetSelectedItemCount() > 0;
        for (auto* b : m_buttons) b->Enable(any && !m_pending);
        m_close->Enable(!m_pending);
    }

    // Marks that a request is (or is no longer) waiting for the helper.
    void SetPending(bool on) {
        m_pending = on;
        UpdateButtons();
    }

    // True when the main window runs no jobs; otherwise says so and returns
    // false.
    bool CanRun() {
        if (!m_frame->IsBusyNow()) return true;
        MessageBox(_("A package manager is still running; try again when it has finished."), "Silk", wxOK, this);
        return false;
    }

    // Shows the differences between the selected file and its .new version
    // (read through the helper, as some files are readable only by root).
    void OnDiff() {
        auto sel = Selected();
        if (sel.empty() || m_pending || !CanRun()) return;
        std::string path = sel.front().path;
        SetPending(true);
        m_frame->RunConfigJob("config-diff", {path}, [this, path](int code, const std::vector<std::string>& out) {
            SetPending(false);
            if (code > 1) {   // diff: 0 identical, 1 different, 2 trouble
                MessageBox(_("The files could not be compared; see the log."), "Silk", wxOK | wxICON_ERROR, this);
                return;
            }
            ShowDiff(this, wxString::Format(_("Differences: %s"), U(path)), out);
        });
    }

    // Opens the merge for the first selected file.
    void OnMerge() {
        auto sel = Selected();
        if (sel.empty() || m_pending || !CanRun()) return;
        const auto& f = sel.front();
        if (!f.currentExists) {
            MessageBox(wxString::Format(_("%s does not exist yet: there is nothing to merge. Use the new file."),
                                          U(f.current)),
                         _("Merge"), wxOK | wxICON_INFORMATION, this);
            return;
        }
        std::string mine, theirs;
        if (silk::readFile(f.current, mine) && silk::readFile(f.path, theirs)) {
            OpenMerge(f, mine, theirs);
            return;
        }
        // Readable only by root: the helper reads both files and sends them
        // back on its data channel (never logged).
        if (MessageBox(wxString::Format(_("%s can only be read as root.\nRead it with administrator privileges "
                                            "to merge it?"),
                                          U(f.current)),
                         _("Merge"), wxYES_NO | wxICON_QUESTION, this) != wxYES)
            return;
        SetPending(true);
        silk::NewConfig file = f;
        m_frame->RunConfigJob("config-read", {f.path}, [this, file](int code, const std::vector<std::string>& out) {
            SetPending(false);
            std::string current, fresh;
            bool gotNew = false;
            for (const auto& l : out) {
                const std::string tag = std::string("\x01") + "DATA ";
                if (l.rfind(tag, 0) != 0) continue;
                std::string rest = l.substr(tag.size());
                size_t sp = rest.find(' ');
                std::string name = rest.substr(0, sp), data;
                if (sp == std::string::npos || !silk::fromHex(rest.substr(sp + 1), data)) continue;
                if (name == "current") current = data;
                if (name == "new") {
                    fresh = data;
                    gotNew = true;
                }
            }
            if (code != 0 || !gotNew) {
                MessageBox(_("The files could not be read; see the log."), _("Merge"), wxOK | wxICON_ERROR, this);
                return;
            }
            OpenMerge(file, current, fresh);
        });
    }

    // Opens the merge window for the contents of the current and .new file.
    void OpenMerge(const silk::NewConfig& f, const std::string& mine, const std::string& theirs) {
        std::vector<silk::MergeBlock> blocks;
        std::string err;
        if (!silk::diffTextsForMerge(mine, theirs, blocks, err)) {
            MessageBox(wxString::Format(_("Cannot merge: %s."), U(err)), _("Merge"), wxOK | wxICON_WARNING, this);
            return;
        }
        bool anyChange = false;
        for (const auto& b : blocks) anyChange = anyChange || b.change;
        if (!anyChange) {
            MessageBox(_("The two files are identical: the .new file can simply be deleted."), _("Merge"),
                         wxOK | wxICON_INFORMATION, this);
            return;
        }
        MergeDialog dlg(m_frame, f, std::move(blocks), mine);
        if (dlg.ShowModal() == wxID_OK) Rescan();
    }

    // Applies action to the selected files after confirmation:
    // "config-overwrite" (use the new version, current kept as .orig) or
    // "config-remove" (delete the .new file); then rescans.
    void OnApply(const std::string& action) {
        auto sel = Selected();
        if (sel.empty() || m_pending || !CanRun()) return;
        bool use = action == "config-overwrite";
        wxString msg = (use ? _("Replace these files with their new versions?\nEach current file is kept with "
                                "the extension .orig.")
                            : _("Delete these .new files?\nYour current files stay as they are; the new "
                                "versions from the packages are lost.")) +
                       "\n\n";
        std::vector<std::string> paths;
        wxString toolWarning;   // about the package managers' own settings among them
        for (const auto& n : sel) {
            paths.push_back(n.path);
            msg += U(use ? n.current : n.path) + "\n";
            if (!silk::isEditableConfig(n.current) || !n.currentExists) continue;
            toolWarning += "\n" + U(n.current) + ":";
            if (use) {
                toolWarning += " " + _("your settings in it (mirror, repositories, options) are replaced by the "
                                       "package's defaults.");
                std::string fresh;
                if (silk::readFile(n.path, fresh))
                    for (const auto& problem : silk::checkConfig(n.current, fresh))
                        toolWarning += " " + wxString::Format(_("The new file: %s."), U(problem));
            } else {
                toolWarning += " " + _("the package manager may need the new options in it (slackpkg 16 does not "
                                       "run with an outdated slackpkg.conf).");
            }
        }
        if (!toolWarning.empty())
            msg += "\n" + _("These are package manager settings:") + toolWarning + "\n\n" +
                   _("Merge... keeps your settings and takes the new options.") + "\n";
        if (MessageBox(msg, use ? _("Use new files") : _("Delete new files"),
                         wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES)
            return;
        SetPending(true);
        m_frame->RunConfigJob(action, paths, [this](int code, const std::vector<std::string>&) {
            SetPending(false);
            if (code != 0)
                MessageBox(_("Not every file could be handled; see the log."), "Silk", wxOK | wxICON_ERROR, this);
            Rescan();
        });
    }

    SilkFrame* m_frame;
    wxListCtrl* m_list = nullptr;
    wxStaticText* m_info = nullptr;
    std::vector<wxButton*> m_buttons;
    wxButton* m_close = nullptr;
    std::vector<silk::NewConfig> m_items;
    bool m_pending = false;
};

} // namespace

void SilkFrame::ReviewNewConfigs() {
    NewConfigDialog dlg(this);
    dlg.ShowModal();
}

} // namespace silk::gui
