// Silk - the package lists of the main window's tabs. See pkglist.h.
#include "pkglist.h"

#include "parsers.h"

#include <wx/graphics.h>

#include <algorithm>
#include <cmath>
#include <memory>

namespace silk::gui {

// The text of one cell: field f of row r.
wxString FieldText(const PkgRow& r, Field f) {
    switch (f) {
    case Field::Name: return U(r.name);
    case Field::Tool: return r.tool == ToolId::Pkgtools ? wxString() : wxString(silk::toolName(r.tool));
    case Field::Series: return U(r.series);
    case Field::Status:
        if (r.installed.empty()) return _("not installed");
        return silk::supersedes(r.available, r.installed) ? _("older version installed") : _("installed");
    case Field::Installed: return U(r.installed);
    case Field::Available: return U(r.available);
    case Field::Description: return U(r.description);
    case Field::Origin: return U(r.origin);
    }
    return {};
}

// The mark of a security fix in a package list: a small amber triangle with an
// exclamation mark, size pixels square, on a transparent background.
wxBitmap SecurityMark(int size) {
    wxImage img(size, size);
    img.InitAlpha();
    std::fill_n(img.GetAlpha(), size * size, 0);
    std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(img));
    if (gc) {
        double s = size, pen = std::max(1.0, std::round(s / 16));
        wxGraphicsPath tri = gc->CreatePath();
        tri.MoveToPoint(s / 2, pen);
        tri.AddLineToPoint(s - pen, s - pen);
        tri.AddLineToPoint(pen, s - pen);
        tri.CloseSubpath();
        gc->SetPen(wxPen(wxColour(0x80, 0x5b, 0x00), pen));
        gc->SetBrush(wxBrush(wxColour(0xf5, 0xc2, 0x11)));
        gc->DrawPath(tri);
        wxFont font(wxFontInfo(wxSize(0, static_cast<int>(s * 0.85))).Family(wxFONTFAMILY_SWISS).Bold());
        gc->SetFont(font, *wxBLACK);
        double w, h, descent, leading;
        gc->GetTextExtent("!", &w, &h, &descent, &leading);
        gc->DrawText("!", (s - w) / 2, s - 1.5 * pen - (h - descent));   // its baseline just above the bottom edge
        gc.reset();   // the image is complete once the context is gone
    }
    return wxBitmap(img);
}

} // namespace silk::gui
