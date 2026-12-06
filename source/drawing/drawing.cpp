#include "drawing.h"
#include <vector>

namespace d2a {
namespace {
void norm(int& a, int& b) { if (a > b) { int t = a; a = b; b = t; } }
} // namespace

void drawLinePx(uint16_t* c, int w, int h, int x0, int y0, int x1, int y1, uint16_t col) {
    int dx = x1 >= x0 ? x1 - x0 : x0 - x1;
    int dy = y1 >= y0 ? y1 - y0 : y0 - y1;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx - dy;
    while (true) {
        cPx(c, w, h, x0, y0, col);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx)  { err += dx; y0 += sy; }
    }
}

void drawDiscPx(uint16_t* c, int w, int h, int cx, int cy, int r, uint16_t col) {
    if (r < 0) r = -r;
    for (int y = cy - r; y <= cy + r; ++y)
        for (int x = cx - r; x <= cx + r; ++x) {
            int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= r * r) cPx(c, w, h, x, y, col);
        }
}

void drawRectOutlinePx(uint16_t* c, int w, int h, int x0, int y0, int x1, int y1, uint16_t col) {
    norm(x0, x1); norm(y0, y1);
    drawLinePx(c, w, h, x0, y0, x1, y0, col);
    drawLinePx(c, w, h, x0, y1, x1, y1, col);
    drawLinePx(c, w, h, x0, y0, x0, y1, col);
    drawLinePx(c, w, h, x1, y0, x1, y1, col);
}

void drawCirclePx(uint16_t* c, int w, int h, int cx, int cy, int r, uint16_t col) {
    if (r < 0) r = -r;
    int x = r, y = 0, err = 1 - r;
    auto plot8 = [&](int px, int py) {
        cPx(c, w, h, cx + px, cy + py, col); cPx(c, w, h, cx - px, cy + py, col);
        cPx(c, w, h, cx + px, cy - py, col); cPx(c, w, h, cx - px, cy - py, col);
        cPx(c, w, h, cx + py, cy + px, col); cPx(c, w, h, cx - py, cy + px, col);
        cPx(c, w, h, cx + py, cy - px, col); cPx(c, w, h, cx - py, cy - px, col);
    };
    while (x >= y) {
        plot8(x, y);
        ++y;
        if (err < 0) err += 2 * y + 1;
        else { --x; err += 2 * (y - x) + 1; }
    }
}

void floodFillPx(uint16_t* c, int w, int h, int x0, int y0, uint16_t col) {
    if ((unsigned)x0 >= (unsigned)w || (unsigned)y0 >= (unsigned)h) return;
    uint16_t target = c[y0 * w + x0];
    if (target == col) return;
    std::vector<int> stack;
    stack.reserve(4096);
    stack.push_back(y0 * w + x0);
    while (!stack.empty()) {
        int idx = stack.back(); stack.pop_back();
        int x = idx % w, y = idx / w;
        int xStart = x;
        while (xStart >= 0 && c[y * w + xStart] == target) --xStart;
        ++xStart;
        bool above = false, below = false;
        int xx = xStart;
        while (xx < w && c[y * w + xx] == target) {
            c[y * w + xx] = col;
            if (y > 0) {
                bool m = c[(y - 1) * w + xx] == target;
                if (m && !above) { stack.push_back((y - 1) * w + xx); above = true; }
                else if (!m) above = false;
            }
            if (y + 1 < h) {
                bool m = c[(y + 1) * w + xx] == target;
                if (m && !below) { stack.push_back((y + 1) * w + xx); below = true; }
                else if (!m) below = false;
            }
            ++xx;
        }
    }
}

} // namespace d2a
