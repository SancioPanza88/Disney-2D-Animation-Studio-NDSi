#include "screen.h"

namespace d2a {

void FB::rect(int x0, int y0, int x1, int y1, uint16_t c) const {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;
    if (x1 > 255) x1 = 255; if (y1 > 255) y1 = 255;
    for (int y = y0; y <= y1; ++y) {
        uint16_t* row = &p[y * STRIDE];
        for (int x = x0; x <= x1; ++x) row[x] = c;
    }
}
void FB::frame(int x0, int y0, int x1, int y1, uint16_t c) const {
    hline(x0, x1, y0, c); hline(x0, x1, y1, c);
    vline(y0, y1, x0, c); vline(y0, y1, x1, c);
}
void FB::hline(int x0, int x1, int y, uint16_t c) const {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    for (int x = x0; x <= x1; ++x) px(x, y, c);
}
void FB::vline(int y0, int y1, int x, uint16_t c) const {
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int y = y0; y <= y1; ++y) px(x, y, c);
}
void FB::disc(int cx, int cy, int r, uint16_t c) const {
    if (r < 0) r = -r;
    for (int y = cy - r; y <= cy + r; ++y)
        for (int x = cx - r; x <= cx + r; ++x) {
            int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= r * r) px(x, y, c);
        }
}

uint16_t Palette::get(int which) {
    switch (which) {
        case PANEL:    return COL(37, 38, 52);
        case PANEL_HI: return COL(64, 66, 86);
        case PANEL_LO: return COL(22, 23, 32);
        case TEXT:     return COL(240, 238, 228);
        case TEXT_DIM: return COL(168, 171, 186);
        case ACCENT:   return COL(232, 151, 45);
        case PAPER:    return COL(250, 246, 236);
        case INK:      return COL(40, 44, 66);
        case SEL:      return COL(66, 112, 192);
        case OK:       return COL(90, 192, 104);
        case WARN:     return COL(228, 92, 82);
        case BORDER:   return COL(112, 116, 136);
        default:       return COL(255, 0, 255);
    }
}

} // namespace d2a
