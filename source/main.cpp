// Disney 2D Animation Studio - Nintendo DSi (homebrew)
// PHASE 1 smoke build: verifies the devkitARM/libnds dual-screen bitmap
// pipeline, touchscreen read and SD presence on the remote CI runner.
// The full editor (drawing, timeline, layers, PNG import, sprites,
// keyframes, .d2a projects, export) is added in the following phases
// in this same repository - see README.md "Implementation status".

#include <nds.h>
#include <fat.h>
#include <stdio.h>
#include <string.h>

static u16*       g_top    = nullptr;  // main engine BG (top screen)
static u16*       g_bottom = nullptr;  // sub engine BG (touch screen)
static const int  FB_STRIDE = 256;     // 256x256 bitmap, 192 rows used

static inline u16 C(int r, int g, int b) { return (u16)(0x8000 | RGB8(r, g, b)); }

static void putPx(u16* fb, int x, int y, u16 col) {
    if ((unsigned)x < 256 && (unsigned)y < 256) fb[y * FB_STRIDE + x] = col;
}
static void fillRect(u16* fb, int x0, int y0, int x1, int y1, u16 col) {
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) putPx(fb, x, y, col);
}
static void frameRect(u16* fb, int x0, int y0, int x1, int y1, u16 col) {
    for (int x = x0; x <= x1; ++x) { putPx(fb, x, y0, col); putPx(fb, x, y1, col); }
    for (int y = y0; y <= y1; ++y) { putPx(fb, x0, y, col); putPx(fb, x1, y, col); }
}

int main(void) {
    // ---- Top screen: extended-rotation 16bpp bitmap background ----
    videoSetMode(MODE_5_2D | DISPLAY_BG3_ACTIVE);
    vramSetBankA(VRAM_A_MAIN_BG);
    bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    g_top = BG_GFX;

    // ---- Bottom (touch) screen: same setup on the sub engine ----
    videoSetModeSub(MODE_5_2D | DISPLAY_BG3_ACTIVE);
    vramSetBankC(VRAM_C_SUB_BG);
    bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    g_bottom = BG_GFX_SUB;

    setBackdropColor(C(245, 240, 228));
    setBackdropColorSub(C(30, 30, 38));

    // SD card (DSi slot) - optional at boot; editor reports failure later.
    bool sdOk = fatInitDefault();

    const u16 paper   = C(250, 246, 236);
    const u16 inkBlue = C(43, 63, 122);
    const u16 accent  = C(214, 132, 46);
    const u16 panel   = C(38, 39, 52);
    const u16 panelHi = C(58, 60, 80);
    const u16 okCol   = C(70, 170, 90);
    const u16 badCol  = C(200, 70, 70);

    while (1) {
        scanKeys();
        touchPosition touch;
        touchRead(&touch);
        int tx = touch.px, ty = touch.py;
        bool touching = (keysHeld() & KEY_TOUCH) != 0;

        // --- top: paper sheet preview with margin + animation stripes ---
        fillRect(g_top, 0, 0, 255, 191, paper);
        frameRect(g_top, 8, 8, 247, 183, inkBlue);
        frameRect(g_top, 16, 16, 239, 175, accent);
        for (int i = 0; i < 8; ++i)
            fillRect(g_top, 24 + i * 26, 150, 24 + i * 26 + 18, 166,
                     C(120 + i * 14, 90, 200 - i * 18));

        // --- bottom: editor panel + touch crosshair / position bars ---
        fillRect(g_bottom, 0, 0, 255, 191, panel);
        fillRect(g_bottom, 0, 0, 255, 22, panelHi);
        fillRect(g_bottom, 8, 60, 247, 66, panelHi);
        // X position bar and Y position bar (visual touchscreen self-test)
        fillRect(g_bottom, 8, 76, 8 + (tx * 239) / 255, 88, accent);
        frameRect(g_bottom, 8, 76, 247, 88, C(200, 200, 210));
        fillRect(g_bottom, 8, 96, 8 + (ty * 239) / 191, 108, okCol);
        frameRect(g_bottom, 8, 96, 247, 108, C(200, 200, 210));
        // SD status block: green = fatInitDefault() succeeded
        fillRect(g_bottom, 8, 120, 40, 140, sdOk ? okCol : badCol);
        if (touching) {
            for (int r = 3; r <= 9; ++r)
                for (int a = -r; a <= r; ++a) {
                    putPx(g_bottom, tx + a, ty + r, accent);
                    putPx(g_bottom, tx + a, ty - r, accent);
                    putPx(g_bottom, tx + r, ty + a, accent);
                    putPx(g_bottom, tx - r, ty + a, accent);
                }
            fillRect(g_bottom, tx - 1, ty - 1, tx + 1, ty + 1, paper);
        }

        if (keysDown() & KEY_START) break; // leave (phase-1 smoke only)
        swiWaitForVBlank();
    }
    return 0;
}
