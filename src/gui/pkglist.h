// Silk - the package lists of the main window's tabs: a report list with
// check boxes, sorting, filtering and the security mark.
#pragma once

#include "guiutil.h"

#include <wx/imaglist.h>
#include <wx/listctrl.h>

#include <algorithm>
#include <functional>
#include <vector>

namespace silk::gui {

// The columns a package list can show.
enum class Field { Name, Tool, Series, Status, Installed, Available, Description, Origin };

// One column of a package list: its heading, what it shows, its width.
struct ColumnDef {
    wxString title;
    Field field;
    int width;
};

// The text of one cell: field f of row r.
wxString FieldText(const PkgRow& r, Field f);

// The mark of a security fix in a package list: a small amber triangle with an
// exclamation mark, size pixels square, on a transparent background.
wxBitmap SecurityMark(int size);

// A report-mode list with check boxes, sorting and filtering.
class PkgList : public wxListCtrl {
public:
    PkgList(wxWindow* parent, std::vector<ColumnDef> cols, std::function<wxColour(ToolId)> colourFor)
        : wxListCtrl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                     wxLC_REPORT | wxLC_HRULES | wxLC_VRULES),
          m_cols(std::move(cols)), m_colourFor(std::move(colourFor)) {
        EnableCheckBoxes(true);
        // Images of the first column: 0 a blank (keeps the names aligned), 1
        // the security mark, between the check box and the name.
        int mark = FromDIP(16);
        auto* images = new wxImageList(mark, mark, true, 2);
        wxImage blank(mark, mark);
        blank.InitAlpha();
        std::fill_n(blank.GetAlpha(), mark * mark, 0);
        images->Add(wxBitmap(blank));
        images->Add(SecurityMark(mark));
        AssignImageList(images, wxIMAGE_LIST_SMALL);
        for (const auto& c : m_cols) AppendColumn(c.title, wxLIST_FORMAT_LEFT, FromDIP(c.width));
        Bind(wxEVT_LIST_COL_CLICK, &PkgList::OnColClick, this);
        Bind(wxEVT_LIST_ITEM_CHECKED, [this](wxListEvent& e) { SetChecked(e.GetIndex(), true); });
        Bind(wxEVT_LIST_ITEM_UNCHECKED, [this](wxListEvent& e) { SetChecked(e.GetIndex(), false); });
        Bind(wxEVT_LIST_ITEM_RIGHT_CLICK, [this](wxListEvent& e) {
            long item = e.GetIndex();
            if (item < 0 || !onInfo) return;
            size_t idx = static_cast<size_t>(GetItemData(item));
            if (idx < m_rows.size()) onInfo(m_rows[idx]);
        });
        OnMenuKey(this, [this](long item) {   // the keyboard's way to a right-click
            if (!onInfo) return;
            size_t idx = static_cast<size_t>(GetItemData(item));
            if (idx < m_rows.size()) onInfo(m_rows[idx]);
        });
        Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent& e) {   // double-click
            long i = e.GetIndex();
            CheckItem(i, !IsItemChecked(i));
            SetChecked(i, IsItemChecked(i));
        });
        // Space or Enter: tick the selected rows (several with Shift + arrows
        // or Shift + click). The list passes key presses here first; others
        // (and Ctrl + Space, which selects or deselects a row) go on to it.
        Bind(wxEVT_CHAR, [this](wxKeyEvent& e) {
            int key = e.GetKeyCode();
            if ((key != WXK_SPACE && key != WXK_RETURN && key != WXK_NUMPAD_ENTER) || e.ControlDown() ||
                e.AltDown()) {
                e.Skip();
                return;
            }
            ToggleSelected();
        });
        // Ctrl + A: tick every row shown (as the Select all button does) and
        // highlight them, so that Space then unticks them all. Ctrl + Shift + A:
        // untick every row shown (as Select none does).
        Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent& e) {
            if (e.GetKeyCode() != 'A' || !e.ControlDown() || e.AltDown()) {
                e.Skip();
                return;
            }
            if (e.ShiftDown()) {
                CheckAll(false);
                return;
            }
            CheckAll(true);
            if (GetItemCount() > 0) {
                long focus = GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_FOCUSED);
                SelectRange(0, GetItemCount() - 1, focus < 0 ? 0 : focus);
            }
        });
        // Mouse clicks on the rows go to the generic list's inner window.
        for (wxWindow* child : GetChildren())
            if (static_cast<void*>(child) == static_cast<void*>(m_mainWin))
                child->Bind(wxEVT_LEFT_DOWN, &PkgList::OnLeftDown, this);
    }

    std::function<void()> onChanged;
    std::function<void(PkgRow&)> annotate;   // fills derived fields (series) of new rows
    std::function<bool(const PkgRow&)> extraFilter;   // rows it rejects are hidden
    std::function<void(const PkgRow&)> onInfo;         // right-click on a row

    // Replaces all rows (each passed through annotate first) and redraws.
    void SetRows(std::vector<PkgRow> rows) {
        if (annotate)
            for (auto& r : rows) annotate(r);
        m_rows = std::move(rows);
        Rebuild();
    }
    // Adds rows after the existing ones (passed through annotate) and redraws.
    void AddRows(std::vector<PkgRow> rows) {
        if (annotate)
            for (auto& r : rows) annotate(r);
        m_rows.insert(m_rows.end(), rows.begin(), rows.end());
        Rebuild();
    }
    // Update rows in place; rows for which fn returns false are dropped.
    void Transform(const std::function<bool(PkgRow&)>& fn) {
        std::vector<PkgRow> kept;
        for (auto& r : m_rows)
            if (fn(r)) kept.push_back(r);
        m_rows.swap(kept);
        Rebuild();
    }
    // Shows only rows whose name, description, origin or series contain f
    // (ignoring case); an empty f shows all.
    void SetFilter(const wxString& f) {
        m_filter = f.Lower();
        Rebuild();
    }
    // Ticks or unticks every visible row.
    void CheckAll(bool on) {
        for (size_t i : m_visible) m_rows[i].checked = on;
        Rebuild();
    }
    // Only visible rows: never act on something the user cannot see.
    std::vector<PkgRow> CheckedRows() const {
        std::vector<PkgRow> out;
        for (size_t i : m_visible)
            if (m_rows[i].checked) out.push_back(m_rows[i]);
        return out;
    }
    size_t RowCount() const { return m_rows.size(); }
    size_t VisibleCount() const { return m_visible.size(); }
    // Rows marked as security fixes: all of them, or only the visible ones.
    size_t SecurityCount(bool visibleOnly) const {
        size_t n = 0;
        if (visibleOnly) {
            for (size_t i : m_visible) n += m_rows[i].security;
        } else {
            for (const auto& r : m_rows) n += r.security;
        }
        return n;
    }
    size_t CheckedCount() const { return CheckedRows().size(); }

    // After a change of dark mode: takes the colours of the new theme. GTK
    // redraws its own widgets, but this list (drawn by wxWidgets) and its
    // header keep the colours they were made with.
    void Recolour() {
        wxVisualAttributes attr = wxListCtrl::GetClassDefaultAttributes();
        SetBackgroundColour(attr.colBg);
        SetForegroundColour(attr.colFg);
        wxVisualAttributes header = wxPanel::GetClassDefaultAttributes();
        for (wxWindow* child : GetChildren())
            if (static_cast<void*>(child) == static_cast<void*>(m_headerWin)) {   // its class is not public
                child->SetOwnBackgroundColour(header.colBg);
                child->SetOwnForegroundColour(header.colFg);
            }
        Refresh();
    }

    // Recomputes which rows are visible (extraFilter and the text filter), sorts
    // them by the chosen column, and refills the control keeping the ticks.
    void Rebuild() {
        m_visible.clear();
        for (size_t i = 0; i < m_rows.size(); ++i) {
            if (extraFilter && !extraFilter(m_rows[i])) continue;
            if (!m_filter.empty()) {
                wxString hay =
                    (U(m_rows[i].name) + " " + U(m_rows[i].description) + " " + U(m_rows[i].origin) + " " +
                     U(m_rows[i].series)).Lower();
                if (!hay.Contains(m_filter)) continue;
            }
            m_visible.push_back(i);
        }
        if (m_sortCol >= 0) {
            Field f = m_cols[m_sortCol].field;
            std::stable_sort(m_visible.begin(), m_visible.end(), [&](size_t a, size_t b) {
                int c = FieldText(m_rows[a], f).CmpNoCase(FieldText(m_rows[b], f));
                return m_sortAsc ? c < 0 : c > 0;
            });
        }
        m_anchor = -1;   // positions change
        m_rebuilding = true;
        Freeze();
        DeleteAllItems();
        // Room for the security mark only in a list that shows one.
        bool marks = std::any_of(m_visible.begin(), m_visible.end(), [this](size_t i) { return m_rows[i].security; });
        for (size_t n = 0; n < m_visible.size(); ++n) {
            const PkgRow& r = m_rows[m_visible[n]];
            long item = InsertItem(static_cast<long>(n), FieldText(r, m_cols[0].field), marks ? (r.security ? 1 : 0) : -1);
            for (size_t c = 1; c < m_cols.size(); ++c) SetItem(item, static_cast<int>(c), FieldText(r, m_cols[c].field));
            SetItemData(item, static_cast<long>(m_visible[n]));
            if (r.checked) CheckItem(item, true);
            wxColour col = m_colourFor(r.tool);
            if (col.IsOk()) SetItemTextColour(item, col);
        }
        Thaw();
        m_rebuilding = false;
        if (onChanged) onChanged();
    }

private:
    // Records the tick of a shown item in its row (ignored while the control is
    // being refilled) and remembers it as the anchor for Shift+click.
    void SetChecked(long item, bool on) {
        if (m_rebuilding || item < 0) return;
        size_t idx = static_cast<size_t>(GetItemData(item));
        if (idx < m_rows.size()) m_rows[idx].checked = on;
        m_anchor = item;
        if (onChanged) onChanged();
    }

    // Ticks (on true) or unticks the shown items, recording it in their rows.
    void CheckItems(const std::vector<long>& items, bool on) {
        m_rebuilding = true;   // our own CheckItem calls must not re-enter SetChecked
        for (long i : items) {
            CheckItem(i, on);
            size_t idx = static_cast<size_t>(GetItemData(i));
            if (idx < m_rows.size()) m_rows[idx].checked = on;
        }
        m_rebuilding = false;
        if (onChanged) onChanged();
    }

    // Space or Enter: ticks the selected rows (the focused one when none is
    // selected), or unticks them when they are all ticked already.
    void ToggleSelected() {
        std::vector<long> items;
        for (long i = GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED); i >= 0;
             i = GetNextItem(i, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED))
            items.push_back(i);
        long focused = GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_FOCUSED);
        if (items.empty() && focused >= 0) items.push_back(focused);
        if (items.empty()) return;
        bool on = std::any_of(items.begin(), items.end(), [this](long i) { return !IsItemChecked(i); });
        m_anchor = focused >= 0 ? focused : items.back();
        CheckItems(items, on);
    }

    // Highlights the shown items lo to hi (and no others), with item focus
    // as the current one.
    void SelectRange(long lo, long hi, long focus) {
        for (long i = GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED); i >= 0;
             i = GetNextItem(i, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED))
            if (i < lo || i > hi) SetItemState(i, 0, wxLIST_STATE_SELECTED);
        for (long i = lo; i <= hi; ++i) SetItemState(i, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
        SetItemState(focus, wxLIST_STATE_FOCUSED, wxLIST_STATE_FOCUSED);
    }

    // Shift+click: tick (or untick) every row between the last row clicked
    // and this one, in the order shown, and highlight them. The new state is
    // the opposite of the clicked row's current state.
    void OnLeftDown(wxMouseEvent& e) {
        int flags = 0;
        long item = HitTest(e.GetPosition(), flags);
        if (item < 0 || !e.ShiftDown() || m_anchor < 0 || m_anchor >= GetItemCount()) {
            if (item >= 0) m_anchor = item;
            e.Skip();   // normal click
            return;
        }
        bool on = !IsItemChecked(item);
        long lo = std::min(m_anchor, item), hi = std::max(m_anchor, item);
        std::vector<long> items;
        for (long i = lo; i <= hi; ++i) items.push_back(i);
        m_anchor = item;
        CheckItems(items, on);
        SelectRange(lo, hi, item);
        // not skipped: the click is fully handled
    }
    // A click on a column heading: sort by that column, or reverse the order
    // when it already is the sort column.
    void OnColClick(wxListEvent& e) {
        int col = e.GetColumn();
        if (col < 0) return;
        m_sortAsc = (col == m_sortCol) ? !m_sortAsc : true;
        m_sortCol = col;
        Rebuild();
    }

    std::vector<ColumnDef> m_cols;
    std::function<wxColour(ToolId)> m_colourFor;
    std::vector<PkgRow> m_rows;
    std::vector<size_t> m_visible;
    wxString m_filter;
    int m_sortCol = 0;
    bool m_sortAsc = true;
    bool m_rebuilding = false;
    long m_anchor = -1;   // last row clicked, for Shift+click ranges
};

} // namespace silk::gui
