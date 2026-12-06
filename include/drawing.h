#pragma once
// Bitmap drawing operations on CANVAS_W x CANVAS_H RGB5551 buffers.
#include "model.h"

namespace d2a {

inline uint16_t blendOver(uint16_t dst, uint16_t src, int alpha255) {
    if ((src & 0x8000) == 0 || alpha255 <= 0) return dst;
    if (alpha255 >= 255 || (dst & 0x8000) == 0) return (uint16_t)(src | 0x8000);
    int a = alpha255;
    int r = (((src & 31) * a) + ((dst & 31) * (255 - a))) / 255;
    int g = ((((src >> 5) & 31) * a) + (((dst >> 5) & 31) * (255 - a))) / 255;
    int b = ((((src >> 10) & 31) * a) + (((dst >> 10) & 31) * (255 - a))) / 255;
    return (uint16_t)(0x8000 | r | (g << 5) | (b << 10));
}

inline void cPx(uint16_t* c, int w, int h, int x, int y, uint16_t col) {
    if ((unsigned)x < (unsigned)w && (unsigned)y < (unsigned)h) c[y * w + x] = col;
}
inline uint16_t cGet(const uint16_t* c, int w, int h, int x, int y) {
    if ((unsigned)x < (unsigned)w && (unsigned)y < (unsigned)h) return c[y * w + x];
    return 0;
}

void drawLinePx(uint16_t* c, int w, int h, int x0, int y0, int x1, int y1, uint16_t col);
void drawDiscPx(uint16_t* c, int w, int h, int cx, int cy, int r, uint16_t col);
void drawRectOutlinePx(uint16_t* c, int w, int h, int x0, int y0, int x1, int y1, uint16_t col);
void drawCirclePx(uint16_t* c, int w, int h, int cx, int cy, int r, uint16_t col);
void floodFillPx(uint16_t* c, int w, int h, int x0, int y0, uint16_t col);

} // namespace d2a
