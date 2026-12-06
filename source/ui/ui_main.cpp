// App core: screens, main loop, top preview, tab bar, timeline, widgets.
#include "app.h"
#include <nds.h>
#include <fat.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>

namespace d2a {
namespace {
const char* TAB_LABELS[MODE_COUNT] = {"DRAW", "LAYR", "SPRT", "KEYS", "FILE", "PROJ"};
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
std::string truncStr(const std::string& s, size_t n) {
    return s.size() > n ? s.substr(0, n) : s;
}
} // namespace

void App::initScreens() {
    videoSetMode(MODE_5_2D | DISPLAY_BG3_ACTIVE);
    vramSetBankA(VRAM_A_MAIN_BG);
    bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    top.p = BG_GFX;
    videoSetModeSub(MODE_5_2D | DISPLAY_BG3_ACTIVE);
    vramSetBankC(VRAM_C_SUB_BG);
    bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    bottom.p = BG_GFX_SUB;
    setBackdropColor(COL(250, 246, 236));
    setBackdropColorSub(COL(37, 38, 52));
}

void App::setStatus(const std::string& s) {
    statusMsg = s;
    statusTtl = 300; // ~5 seconds of vblanks
}

void App::clampState() {
    if (proj.frames.empty()) proj.initEmpty("Untitled");
    curFrame = clampi(curFrame, 0, (int)proj.frames.size() - 1);
    curLayer = clampi(curLayer, 0, (int)proj.layers.size() - 1);
    if (selImageIdx < 0 || selImageIdx >= (int)proj.images.size()) selImageIdx = 0;
    if (proj.fps < 1) proj.fps = 12;
    if (proj.fps > 240) proj.fps = 240;
}

bool App::hit(int x, int y, int w, int h) const {
    return tx >= x && tx < x + w && ty >= y && ty < y + h;
}
bool App::pressDelta(int x, int y, int w, int h) const {
    if (!hit(x, y, w, h)) return false;
    if (tDown) return true;
    if (tHeld && heldFrames > 22 && ((vcount / 4) % 2 == 0)) return true;
    return false;
}
void App::btn(int x, int y, int w, int h, const char* label, bool selected, bool enabled) {
    uint16_t bg = !enabled ? Palette::get(Palette::PANEL_LO)
                    : selected ? Palette::get(Palette::SEL)
                    : Palette::get(Palette::PANEL_HI);
    bottom.rect(x, y, x + w - 1, y + h - 1, bg);
    bool pressed = enabled && tHeld && hit(x, y, w, h);
    bottom.frame(x, y, x + w - 1, y + h - 1,
                 pressed ? Palette::get(Palette::ACCENT) : Palette::get(Palette::BORDER));
    int tw = textWidth(label);
    drawText(bottom, x + (w - tw) / 2, y + (h - 7) / 2, label,
             enabled ? Palette::get(Palette::TEXT) : Palette::get(Palette::TEXT_DIM));
}
void App::segBtn(int x, int y, int w, int h, const char* label, bool selected, bool enabled) {
    btn(x, y, w, h, label, selected, enabled);
}
int App::stepper(int x, int y, int w, int h, const char* valueText) {
    int bw = w / 5;
    if (bw < 12) bw = 12;
    int midW = w - bw * 2;
    btn(x, y, bw, h, "-");
    btn(x + bw + midW, y, bw, h, "+");
    bottom.rect(x + bw, y, x + bw + midW - 1, y + h - 1, Palette::get(Palette::PANEL_LO));
    bottom.frame(x + bw, y, x + bw + midW - 1, y + h - 1, Palette::get(Palette::BORDER));
    int tw = textWidth(valueText);
    drawText(bottom, x + bw + (midW - tw) / 2, y + (h - 7) / 2, valueText,
             Palette::get(Palette::TEXT));
    if (pressDelta(x, y, bw, h)) return -1;
    if (pressDelta(x + bw + midW, y, bw, h)) return 1;
    return 0;
}

// ---------- canvas mapping (draw mode) ----------
// (viewScale() is defined inline in app.h)
void App::clampPan() {
    float s = viewScale();
    float visW = (float)DVW / s, visH = (float)DVH / s;
    float maxX = (float)CANVAS_W - visW, maxY = (float)CANVAS_H - visH;
    if (maxX < 0) maxX = 0;
    if (maxY < 0) maxY = 0;
    if (panX < 0) panX = 0; if (panX > maxX) panX = maxX;
    if (panY < 0) panY = 0; if (panY > maxY) panY = maxY;
    if (zoom <= 1) { panX = 0; panY = 0; }
}
bool App::viewToCanvas(int vx, int vy, int& cx, int& cy) const {
    if (vx < DVX || vx >= DVX + DVW || vy < DVY || vy >= DVY + DVH) return false;
    float s = viewScale();
    cx = (int)(panX + (float)(vx - DVX) / s);
    cy = (int)(panY + (float)(vy - DVY) / s);
    return cx >= 0 && cx < CANVAS_W && cy >= 0 && cy < CANVAS_H;
}
void App::canvasToView(int cx, int cy, int& vx, int& vy) const {
    float s = viewScale();
    vx = DVX + (int)(((float)cx - panX) * s);
    vy = DVY + (int)(((float)cy - panY) * s);
}

// ---------- compositing for the editor ----------
void App::renderEditorInto(uint16_t* out) {
    memset(out, 0, (size_t)CANVAS_W * CANVAS_H * 2);
    auto blendTintInto = [&](uint16_t* dst, const uint16_t* src, int tr, int tg, int tb, int alpha255) {
        if (alpha255 <= 0) return;
        int f = alpha255; // tint/opacity factor 0..255 applied to src
        for (int i = 0; i < CANVAS_W * CANVAS_H; ++i) {
            uint16_t sp = src[i];
            if ((sp & 0x8000) == 0) continue;
            int sr, sg, sb;
            unpackRGB(sp, sr, sg, sb);
            // tinted source: pull halfway-f towards the onion colour
            sr = (sr * (255 - f / 2) + tr * (f / 2)) / 255;
            sg = (sg * (255 - f / 2) + tg * (f / 2)) / 255;
            sb = (sb * (255 - f / 2) + tb * (f / 2)) / 255;
            uint16_t tp = packRGB(sr, sg, sb);
            dst[i] = blendOver(dst[i], tp, f);
        }
    };
    if (proj.onion) {
        for (int i = proj.onionPrev; i >= 1; --i) {
            int f = curFrame - i;
            if (f < 0) continue;
            renderFrame(proj, f, compTmpA.data());
            int a = proj.onionAlpha * (i == 1 ? 2 : 1) / 2;
            blendTintInto(out, compTmpA.data(), 255, 90, 90, a);
        }
    }
    renderFrame(proj, curFrame, compTmpB.data());
    for (int i = 0; i < CANVAS_W * CANVAS_H; ++i)
        if (compTmpB[(size_t)i] & 0x8000) out[i] = compTmpB[(size_t)i];
    if (proj.onion) {
        for (int i = 1; i <= proj.onionNext; ++i) {
            int f = curFrame + i;
            if (f >= (int)proj.frames.size()) continue;
            renderFrame(proj, f, compTmpA.data());
            int a = proj.onionAlpha * 3 / 5;
            if (i > 1) a = a * 3 / 5;
            blendTintInto(out, compTmpA.data(), 80, 170, 255, a);
        }
    }
    if (floating) {
        for (int y = 0; y < floatH; ++y)
            for (int x = 0; x < floatW; ++x) {
                uint16_t sp = floatPx[(size_t)y * floatW + x];
                if (sp & 0x8000) cPx(out, CANVAS_W, CANVAS_H, floatX + x, floatY + y, sp);
            }
    }
}

int App::topDisplayFrame() const {
    if (flipMode && flipAlt && curFrame > 0) return curFrame - 1;
    return curFrame;
}

// ---------- top screen ----------
void App::drawTop() {
    uint16_t paper = Palette::get(Palette::PAPER);
    top.clear(paper);
    renderFrame(proj, topDisplayFrame(), compTmpA.data());
    // animated-preview() area, zoomed/panned
    float visW = (float)CANVAS_W / (float)previewZoom;
    float visH = (float)CANVAS_H / (float)previewZoom;
    float maxPX = (float)CANVAS_W - visW, maxPY = (float)CANVAS_H - visH;
    if (previewPanX < 0) previewPanX = 0; if (previewPanX > maxPX) previewPanX = maxPX;
    if (previewPanY < 0) previewPanY = 0; if (previewPanY > maxPY) previewPanY = maxPY;
    if (previewZoom <= 1) { previewPanX = 0; previewPanY = 0; }
    {
        // integer lookup tables: avoids float math per pixel on the ARM9
        int xmap[256];
        for (int sx = 0; sx < 256; ++sx) {
            int cx = (int)(previewPanX + (float)sx * visW / 256.0f);
            if (cx < 0) cx = 0; if (cx >= CANVAS_W) cx = CANVAS_W - 1;
            xmap[sx] = cx;
        }
        for (int sy = 0; sy < 192; ++sy) {
            int cy = (int)(previewPanY + (float)sy * visH / 192.0f);
            if (cy < 0) cy = 0; if (cy >= CANVAS_H) cy = CANVAS_H - 1;
            const uint16_t* srcRow = &compTmpA[(size_t)cy * CANVAS_W];
            uint16_t* dstRow = &top.p[sy * FB::STRIDE];
            for (int sx = 0; sx < 256; ++sx) {
                uint16_t c = srcRow[xmap[sx]];
                dstRow[sx] = (c & 0x8000) ? c : paper;
            }
        }
    }
    if (proj.guides) {
        uint16_t gc = Palette::get(Palette::ACCENT);
        top.vline(0, 191, 85, gc); top.vline(0, 191, 170, gc);
        top.hline(0, 255, 64, gc); top.hline(0, 255, 128, gc);
        top.frame(16, 16, 239, 175, Palette::get(Palette::SEL));
        top.frame(32, 24, 223, 167, Palette::get(Palette::SEL));
        for (int x = 8; x < 256; x += 16) top.vline(0, 5, x, gc);
        for (int y = 8; y < 192; y += 16) top.hline(0, 5, y, gc);
    }
    // selected-sprite outline in sprite/keys modes
    if ((mode == MODE_SPRITE || mode == MODE_KEYS) && selSpriteIdx >= 0 && curFrame < (int)proj.frames.size()) {
        const Frame& fr = proj.frames[curFrame];
        if (selSpriteIdx < (int)fr.sprites.size()) {
            const SpriteInst& s = fr.sprites[selSpriteIdx];
            if (s.image >= 0 && s.image < (int)proj.images.size()) {
                const ImageAsset& im = proj.images[s.image];
                int hw = im.w * s.scaleX / 100 / 2 + 4, hh = im.h * s.scaleY / 100 / 2 + 4;
                int ax = s.x + (50 - s.anchorX) * im.w * s.scaleX / 100 / 100;
                int ay = s.y + (50 - s.anchorY) * im.h * s.scaleY / 100 / 100;
                // map canvas -> preview screen coords
                int sx0 = (int)(((float)(ax - hw) - previewPanX) * 256.0f / visW);
                int sy0 = (int)(((float)(ay - hh) - previewPanY) * 192.0f / visH);
                int sx1 = (int)(((float)(ax + hw) - previewPanX) * 256.0f / visW);
                int sy1 = (int)(((float)(ay + hh) - previewPanY) * 192.0f / visH);
                top.frame(sx0, sy0, sx1, sy1, Palette::get(Palette::WARN));
                top.frame(sx0 + 1, sy0 + 1, sx1 - 1, sy1 - 1, Palette::get(Palette::WARN));
                int ccx = (int)(((float)s.x - previewPanX) * 256.0f / visW);
                int ccy = (int)(((float)s.y - previewPanY) * 192.0f / visH);
                top.hline(ccx - 5, ccx + 5, ccy, Palette::get(Palette::WARN));
                top.vline(ccy - 5, ccy + 5, ccx, Palette::get(Palette::WARN));
            }
        }
    }
    // info box
    top.rect(0, 0, 150, 30, Palette::get(Palette::INK));
    std::string info = truncStr(proj.name, 22);
    drawText(top, 4, 3, info.c_str(), Palette::get(Palette::TEXT), 1);
    char buf[48];
    snprintf(buf, sizeof(buf), "F%d/%d L%d %dFPS%s", curFrame + 1, (int)proj.frames.size(),
             curLayer + 1, proj.fps, playing ? " PLAY" : "");
    drawText(top, 4, 12, buf, Palette::get(Palette::ACCENT), 1);
    if (proj.layers.size() > (size_t)curLayer && curLayer >= 0) {
        std::string ln = truncStr(proj.layers[curLayer].name, 20);
        drawText(top, 4, 21, ln.c_str(), Palette::get(Palette::TEXT), 1);
    }
    drawStatusStrip(top, 182);
}

void App::drawStatusStrip(FB& fb, int y) {
    fb.rect(0, y, 255, y + 9, Palette::get(Palette::INK));
    std::string s = (statusTtl > 0) ? statusMsg : std::string("READY");
    if (s.size() > 41) s = s.substr(0, 41);
    drawText(fb, 3, y + 1, s.c_str(), Palette::get(Palette::TEXT), 1);
}

// ---------- bottom: tab bar ----------
void App::drawTabBar() {
    bottom.rect(0, 0, 255, 13, Palette::get(Palette::PANEL_LO));
    for (int i = 0; i < MODE_COUNT; ++i)
        segBtn(1 + i * 32, 1, 31, 12, TAB_LABELS[i], mode == i);
    segBtn(196, 1, 29, 12, "UNDO", false, !undoStack.empty());
    segBtn(227, 1, 28, 12, "REDO", false, !redoStack.empty());
}

// ---------- bottom: timeline ----------
namespace {
const int TL_CELL_X0 = 2, TL_CELL_Y = 141, TL_CELL_H = 20, TL_CELL_W = 20, TL_CELL_GAP = 1;
int tlVisibleCells() { return (255 - TL_CELL_X0) / (TL_CELL_W + TL_CELL_GAP); }
} // namespace

void App::drawTimeline() {
    bottom.rect(0, 139, 255, 191, Palette::get(Palette::PANEL_LO));
    int vis = tlVisibleCells();
    if (curFrame < frameScroll) frameScroll = curFrame;
    if (curFrame >= frameScroll + vis) frameScroll = curFrame - vis + 1;
    if (frameScroll < 0) frameScroll = 0;
    for (int i = 0; i < vis; ++i) {
        int f = frameScroll + i;
        int x = TL_CELL_X0 + i * (TL_CELL_W + TL_CELL_GAP);
        uint16_t bg = (f == curFrame) ? Palette::get(Palette::SEL) : Palette::get(Palette::PANEL_HI);
        bottom.rect(x, TL_CELL_Y, x + TL_CELL_W - 1, TL_CELL_Y + TL_CELL_H - 1, bg);
        bottom.frame(x, TL_CELL_Y, x + TL_CELL_W - 1, TL_CELL_Y + TL_CELL_H - 1,
                     f == curFrame ? Palette::get(Palette::ACCENT) : Palette::get(Palette::BORDER));
        if (f < (int)proj.frames.size()) {
            // thumbnail (topmost painted pixel wins)
            for (int ty = 0; ty < 12; ++ty) {
                for (int tx2 = 0; tx2 < 16; ++tx2) {
                    int cx = tx2 * 10, cy = ty * 10;
                    uint16_t c = 0;
                    for (int l = (int)proj.layers.size() - 1; l >= 0; --l) {
                        const uint16_t* bm = proj.bitmapConst(f, l);
                        if (bm) { c = bm[cy * CANVAS_W + cx]; if (c & 0x8000) break; }
                    }
                    if (!c && !proj.frames[f].sprites.empty()) {
                        // mark sprite presence with accent dot in centre row
                        if (ty == 5 && tx2 == 7) c = Palette::get(Palette::ACCENT);
                    }
                    if (c & 0x8000) bottom.px(x + 2 + tx2, TL_CELL_Y + 1 + ty, c);
                }
            }
            char nb[8];
            snprintf(nb, sizeof(nb), "%d", f + 1);
            drawText(bottom, x + 2, TL_CELL_Y + 13, nb, Palette::get(Palette::TEXT), 1);
            if (proj.frames[f].duration > 1) {
                char db[6];
                snprintf(db, sizeof(db), "x%d", proj.frames[f].duration);
                drawText(bottom, x + 9, TL_CELL_Y + 13, db, Palette::get(Palette::ACCENT), 1);
            }
        }
    }
    // transport row 1
    const int BY = 163, BH = 14;
    btn(2, BY, 24, BH, "<", false);
    btn(28, BY, 30, BH, playing ? "PAUSE" : "PLAY", playing);
    btn(60, BY, 28, BH, "STOP", false);
    btn(90, BY, 24, BH, ">", false);
    btn(116, BY, 32, BH, "LOOP", proj.loop);
    btn(150, BY, 22, BH, "FPS-", false);
    {
        char fb2[16];
        snprintf(fb2, sizeof(fb2), "%d", proj.fps);
        btn(174, BY, 26, BH, fb2, false);
    }
    btn(202, BY, 22, BH, "FPS+", false);
    btn(226, BY, 28, BH, "FLIP", flipMode);
    // transport row 2
    const int BY2 = 178;
    btn(2, BY2, 30, BH, "ADD", false);
    btn(34, BY2, 30, BH, "DUP", false);
    btn(66, BY2, 30, BH, "DEL", false);
    btn(98, BY2, 24, BH, "MV<", false);
    btn(124, BY2, 24, BH, "MV>", false);
    btn(150, BY2, 24, BH, "DUR-", false);
    btn(176, BY2, 24, BH, "DUR+", false);
    char inf[40];
    snprintf(inf, sizeof(inf), "F%d L%s", curFrame + 1,
             proj.layers.size() ? truncStr(proj.layers[curLayer < (int)proj.layers.size() ? curLayer : 0].name, 6).c_str() : "-");
    drawText(bottom, 204, BY2 + 4, inf, Palette::get(Palette::TEXT_DIM), 1);
}

void App::drawBottom() {
    bottom.clear(Palette::get(Palette::PANEL));
    if (kbOpen) { drawKeyboard(); return; }
    if (helpOpen) { drawHelp(); return; }
    if (confirmOpen) { drawConfirm(); return; }
    drawTabBar();
    switch (mode) {
        case MODE_DRAW: drawDrawMode(); break;
        case MODE_LAYERS: drawLayersMode(); break;
        case MODE_SPRITE: drawSpriteMode(); break;
        case MODE_KEYS: drawKeysMode(); break;
        case MODE_FILE: drawFileMode(); break;
        case MODE_PROJ: drawProjMode(); break;
        default: break;
    }
    drawTimeline();
}

void App::primaryAction() {
    switch (mode) {
        case MODE_DRAW:
            if (hasSel) stampClipboard();
            else setStatus("Pick SELECT, drag a box, then PASTE/MOVE");
            break;
        case MODE_LAYERS:
            if ((int)proj.layers.size() < MAX_LAYERS) {
                LayerInfo L;
                L.name = "Layer" + intStr((int)proj.layers.size() + 1);
                proj.layers.push_back(L);
                proj.ensureInvariant();
                curLayer = (int)proj.layers.size() - 1;
                dirty = true;
                setStatus("Layer added");
            } else setStatus("Layer limit reached (4)");
            break;
        case MODE_SPRITE: addSpriteFromSelectedImage(); break;
        case MODE_KEYS:
            if (selTrackIdx >= 0 && selTrackIdx < (int)proj.tracks.size()) {
                KeyTrack& tr = proj.tracks[selTrackIdx];
                EvalSprite ev;
                SpriteInst* si = (tr.slot >= 0 && curFrame < (int)proj.frames.size() &&
                                  tr.slot < (int)proj.frames[curFrame].sprites.size())
                                     ? &proj.frames[curFrame].sprites[tr.slot] : nullptr;
                if (si) {
                    ev.image = si->image; ev.x = si->x; ev.y = si->y; ev.rot = si->rot;
                    ev.scaleX = si->scaleX; ev.scaleY = si->scaleY; ev.opacity = si->opacity;
                    ev.anchorX = si->anchorX; ev.anchorY = si->anchorY; ev.parent = si->parent;
                    ev.visible = si->visible;
                } else {
                    ev.image = tr.image; ev.x = 80; ev.y = 60;
                }
                ensureKeyAtCurrentFrame(tr, ev);
                dirty = true;
                setStatus("Key added at frame " + intStr(curFrame + 1));
            } else setStatus("Select or create a track first");
            break;
        case MODE_FILE: importSelectedImage(true); break;
        case MODE_PROJ: saveProjectTo(savedProjectDefaultName()); break;
        default: break;
    }
}

// ---------- main loop ----------
void App::run() {
    initScreens();
    proj.initEmpty("Untitled");
    compCur.assign((size_t)CANVAS_W * CANVAS_H, 0);
    compTmpA.assign((size_t)CANVAS_W * CANVAS_H, 0);
    compTmpB.assign((size_t)CANVAS_W * CANVAS_H, 0);
    curR = 30; curG = 30; curB = 34;
    for (int i = 0; i < 8; ++i) {
        uint32_t c = proj.customPalette[i];
        proj.customPalette[i] = c;
    }
    sdOk = fatInitDefault();
    ensureStorageDirs();
    refreshBrowser();
    setStatus(sdOk ? "SD OK - DRAW ready" : "SD not found - check card");
    clampState();

    int pendingDraws = 0;
    while (true) {
        scanKeys();
        uint32_t kd = keysDown();
        uint32_t kdr = keysDownRepeat();
        uint32_t kh = keysHeld();
        touchPosition tp;
        touchRead(&tp);
        tx = tp.px; ty = tp.py;
        prevTx = tx; prevTy = ty;
        tHeld = (kh & KEY_TOUCH) != 0;
        tDown = tHeld && !prevHeld;
        tUp = !tHeld && prevHeld;
        if (tHeld) ++heldFrames; else heldFrames = 0;
        ++vcount;
        if (statusTtl > 0) --statusTtl;

        // playback advance
        if (playing) {
            if (--playCountdown <= 0) {
                if (flipMode) {
                    flipAlt = !flipAlt;
                    playCountdown = 5; // 12 fps flipbook
                } else {
                    if (curFrame + 1 < (int)proj.frames.size()) {
                        ++curFrame;
                    } else if (proj.loop) {
                        curFrame = 0;
                    } else {
                        playing = false;
                        setStatus("End of animation");
                    }
                    int dur = (curFrame >= 0 && curFrame < (int)proj.frames.size())
                                  ? proj.frames[curFrame].duration : 1;
                    int ticks = (60 * dur + proj.fps - 1) / (proj.fps > 0 ? proj.fps : 12);
                    playCountdown = ticks < 1 ? 1 : ticks;
                }
            }
        }
        if (pendingExport != EXP_NONE) {
            if (pendingDraws >= 1) {
                exportAllFrames(pendingExport);
                pendingExport = EXP_NONE;
                pendingDraws = 0;
            } else ++pendingDraws;
        }

        // ----- touch dispatch -----
        bool dragged = tHeld && (tx != prevTx || ty != prevTy);
        (void)dragged;
        if (kbOpen) {
            touchKeyboard();
            if ((kd & KEY_B) && kbOpen) { kbOpen = false; setStatus("Keyboard cancelled"); }
        } else if (helpOpen) {
            touchHelp();
        } else if (confirmOpen) {
            touchConfirm();
        } else if (tDown && ty < 14 && tx < 194) {
            int m = tx / 32;
            if (m >= 0 && m < MODE_COUNT) { mode = (Mode)m; playing = false; }
        } else if (tDown && ty < 14 && tx >= 196) {
            if (tx < 225) doUndo(); else doRedo();
        } else if (tDown && ty >= 139) {
            // timeline cells
            if (ty >= TL_CELL_Y - 2 && ty < TL_CELL_Y + TL_CELL_H + 1) {
                int idx = (tx - TL_CELL_X0) / (TL_CELL_W + TL_CELL_GAP);
                int f = frameScroll + idx;
                if (idx >= 0 && f >= 0 && f < (int)proj.frames.size()) {
                    curFrame = f;
                    flipAlt = false;
                }
            } else if (ty >= 163 && ty < 177) {
                const int BY = 163;
                if (hit(2, BY, 24, 14) && curFrame > 0) { --curFrame; flipAlt = false; }
                else if (hit(28, BY, 30, 14)) {
                    playing = !playing;
                    if (playing) playCountdown = 1;
                    if (flipMode && playing) flipAlt = false;
                } else if (hit(60, BY, 28, 14)) { playing = false; flipMode = false; }
                else if (hit(90, BY, 24, 14) && curFrame + 1 < (int)proj.frames.size()) { ++curFrame; flipAlt = false; }
                else if (hit(116, BY, 32, 14)) { proj.loop = !proj.loop; setStatus(proj.loop ? "Loop ON" : "Loop OFF"); }
                else if (hit(150, BY, 22, 14)) { if (proj.fps > 1) --proj.fps; }
                else if (hit(174, BY, 26, 14)) {
                    static const int presets[5] = {8, 12, 24, 30, 60};
                    int next = 8;
                    for (int i = 0; i < 5; ++i) if (proj.fps < presets[i]) { next = presets[i]; break; }
                    if (next == 8 && proj.fps >= 60) next = 8;
                    proj.fps = next;
                }
                else if (hit(202, BY, 22, 14)) { if (proj.fps < 120) ++proj.fps; }
                else if (hit(226, BY, 28, 14)) {
                    flipMode = !flipMode;
                    playing = flipMode;
                    if (flipMode) { playCountdown = 1; flipAlt = false; }
                    setStatus(flipMode ? "Flipbook ON" : "Flipbook OFF");
                }
            } else if (ty >= 178) {
                const int BY2 = 178;
                if (hit(2, BY2, 30, 14)) addFrameAt(curFrame + 1);
                else if (hit(34, BY2, 30, 14)) duplicateCurrentFrame();
                else if (hit(66, BY2, 30, 14)) askConfirm(CONF_DELETE_FRAME, "Delete this frame?");
                else if (hit(98, BY2, 24, 14)) moveCurrentFrame(-1);
                else if (hit(124, BY2, 24, 14)) moveCurrentFrame(1);
                else if (hit(150, BY2, 24, 14)) {
                    Frame& fr = proj.frames[curFrame];
                    if (fr.duration > 1) --fr.duration;
                } else if (hit(176, BY2, 24, 14)) {
                    Frame& fr = proj.frames[curFrame];
                    if (fr.duration < 30) ++fr.duration;
                }
            }
        } else {
            switch (mode) {
                case MODE_DRAW: touchDrawMode(); break;
                case MODE_LAYERS: touchLayersMode(); break;
                case MODE_SPRITE: touchSpriteMode(); break;
                case MODE_KEYS: touchKeysMode(); break;
                case MODE_FILE: touchFileMode(); break;
                case MODE_PROJ: touchProjMode(); break;
                default: break;
            }
        }

        // ----- physical buttons -----
        if (!kbOpen && !helpOpen && !confirmOpen) {
            if (kd & KEY_START) {
                playing = !playing;
                if (playing) playCountdown = 1;
            }
            if (kd & KEY_SELECT) mode = (Mode)((mode + 1) % MODE_COUNT);
            if (kdr & KEY_L) { if (curFrame > 0) --curFrame; }
            if (kdr & KEY_R) { if (curFrame + 1 < (int)proj.frames.size()) ++curFrame; }
            if (kdr & KEY_LEFT) { if (curFrame > 0) --curFrame; }
            if (kdr & KEY_RIGHT) { if (curFrame + 1 < (int)proj.frames.size()) ++curFrame; }
            if (kdr & KEY_UP) {
                if (mode == MODE_FILE) { if (browserSel > 0) --browserSel; }
                else if (curLayer + 1 < (int)proj.layers.size()) ++curLayer;
            }
            if (kdr & KEY_DOWN) {
                if (mode == MODE_FILE) { if (browserSel + 1 < (int)entries.size()) ++browserSel; }
                else if (curLayer > 0) --curLayer;
            }
            if (kd & KEY_X) doUndo();
            if (kd & KEY_Y) doRedo();
            if (kd & KEY_A) primaryAction();
            if (kd & KEY_B) {
                if (strokeActive) strokeEnd(true);
                else if (playing) { playing = false; }
            }
        }

        prevHeld = tHeld;
        clampState();
        drawTop();
        drawBottom();
        swiWaitForVBlank();
    }
}

} // namespace d2a
