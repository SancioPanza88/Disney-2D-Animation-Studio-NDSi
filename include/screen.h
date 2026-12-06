#pragma once
// Direct 16bpp bitmap framebuffers (256x256 backgrounds, 192 rows visible)
// plus the tiny primitive set the whole UI is drawn with.
#include <nds.h>
#include <cstdint>

namespace d2a {

inline uint16_t COL(int r, int g, int b) { return (uint16_t)(0x8000 | RGB8(r, g, b)); }

struct FB {
    uint16_t* p = nullptr;
    static const int STRIDE = 256;
    void px(int x, int y, uint16_t c) const {
        if ((unsigned)x < 256 && (unsigned)y < 256) p[y * STRIDE + x] = c;
    }
    uint16_t get(int x, int y) const {
        if ((unsigned)x < 256 && (unsigned)y < 256) return p[y * STRIDE + x];
        return 0;
    }
    void clear(uint16_t c) const {
        for (int i = 0; i < 256 * 192; ++i) p[i] = c;
    }
    void rect(int x0, int y0, int x1, int y1, uint16_t c) const;       // filled
    void frame(int x0, int y0, int x1, int y1, uint16_t c) const;      // outline
    void hline(int x0, int x1, int y, uint16_t c) const;
    void vline(int y0, int y1, int x, uint16_t c) const;
    void disc(int cx, int cy, int r, uint16_t c) const;
};

struct Palette {
    static const int PANEL   = 0, PANEL_HI = 1, PANEL_LO = 2, TEXT = 3,
                     TEXT_DIM = 4, ACCENT = 5, PAPER = 6, INK = 7,
                     SEL = 8, OK = 9, WARN = 10, BORDER = 11;
    static uint16_t get(int which);
};

} // namespace d2a
