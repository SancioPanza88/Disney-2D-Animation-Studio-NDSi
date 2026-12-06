// Draw mode: tools, palette, canvas, strokes, undo, frame operations.
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>

namespace d2a {
namespace {
const char* TOOL_LABELS[TOOL_COUNT] = {"PEN", "BRU", "ERA", "LIN", "REC", "OVL",
                                       "FIL", "PIC", "SEL", "MOV", "ZOM"};
const int STD_RGB[16][3] = {
    {22, 22, 28}, {250, 250, 250}, {220, 40, 40}, {240, 130, 30},
    {245, 210, 60}, {70, 180, 80}, {40, 170, 160}, {50, 100, 220},
    {140, 70, 200}, {245, 140, 180}, {130, 85, 45}, {245, 205, 170},
    {215, 160, 115}, {150, 150, 155}, {35, 45, 110}, {250, 246, 236}};
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int absi(int v) { return v < 0 ? -v : v; }
void normRect(int& x0, int& y0, int& x1, int& y1) {
    if (x0 > x1) std::swap(x0, x1);
    if (y0 > y1) std::swap(y0, y1);
}
} // namespace

uint16_t* App::curBitmap(bool alloc) { return proj.bitmap(curFrame, curLayer, alloc); }
bool App::curLayerLocked() const {
    return curLayer >= 0 && curLayer < (int)proj.layers.size() && proj.layers[curLayer].locked;
}
void App::setColor5551(uint16_t c) { unpackRGB(c, curR, curG, curB); }

void App::pushUndo() {
    const uint16_t* bm = proj.bitmapConst(curFrame, curLayer);
    if (!bm) return;
    UndoEntry e;
    e.frame = curFrame; e.layer = curLayer;
    e.before.assign(bm, bm + (size_t)CANVAS_W * CANVAS_H);
    undoStack.push_back(e);
    while (undoStack.size() > 8) undoStack.erase(undoStack.begin());
    redoStack.clear();
}
void App::doUndo() {
    if (undoStack.empty()) { setStatus("Nothing to undo"); return; }
    UndoEntry e = undoStack.back();
    undoStack.pop_back();
    uint16_t* bm = proj.bitmap(e.frame, e.layer, true);
    if (!bm) { setStatus("Undo failed: memory"); return; }
    UndoEntry r;
    r.frame = e.frame; r.layer = e.layer;
    r.before.assign(bm, bm + (size_t)CANVAS_W * CANVAS_H);
    redoStack.push_back(r);
    memcpy(bm, e.before.data(), (size_t)CANVAS_W * CANVAS_H * 2);
    dirty = true;
    setStatus("Undo");
}
void App::doRedo() {
    if (redoStack.empty()) { setStatus("Nothing to redo"); return; }
    UndoEntry e = redoStack.back();
    redoStack.pop_back();
    uint16_t* bm = proj.bitmap(e.frame, e.layer, true);
    if (!bm) { setStatus("Redo failed: memory"); return; }
    UndoEntry u;
    u.frame = e.frame; u.layer = e.layer;
    u.before.assign(bm, bm + (size_t)CANVAS_W * CANVAS_H);
    undoStack.push_back(u);
    memcpy(bm, e.before.data(), (size_t)CANVAS_W * CANVAS_H * 2);
    dirty = true;
    setStatus("Redo");
}

void App::strokeBegin(int cx, int cy) {
    uint16_t* bm = curBitmap(true);
    if (!bm) { setStatus("Memory budget full - fewer frames/layers"); return; }
    pushUndo();
    strokeBackup.assign(bm, bm + (size_t)CANVAS_W * CANVAS_H);
    strokeBackupValid = true;
    strokeActive = true;
    strokeStartX = strokeLastX = cx;
    strokeStartY = strokeLastY = cy;
    uint16_t col = (tool == TOOL_ERASE) ? 0 : currentColor();
    if (tool == TOOL_PENCIL) cPx(bm, CANVAS_W, CANVAS_H, cx, cy, col);
    else if (tool == TOOL_BRUSH || tool == TOOL_ERASE)
        drawDiscPx(bm, CANVAS_W, CANVAS_H, cx, cy, proj.brushSize, col);
    dirty = true;
}
void App::strokeDrag(int cx, int cy) {
    if (!strokeActive) return;
    uint16_t* bm = proj.bitmap(curFrame, curLayer, false);
    if (!bm) return;
    uint16_t col = (tool == TOOL_ERASE) ? 0 : currentColor();
    if (tool == TOOL_LINE || tool == TOOL_RECT || tool == TOOL_OVAL) {
        applyShapePreview(cx, cy);
    } else if (tool == TOOL_PENCIL) {
        drawLinePx(bm, CANVAS_W, CANVAS_H, strokeLastX, strokeLastY, cx, cy, col);
    } else if (tool == TOOL_BRUSH || tool == TOOL_ERASE) {
        int dx = cx - strokeLastX, dy = cy - strokeLastY;
        int steps = std::max(absi(dx), absi(dy));
        if (steps == 0) steps = 1;
        for (int i = 1; i <= steps; ++i) {
            int x = strokeLastX + dx * i / steps;
            int y = strokeLastY + dy * i / steps;
            drawDiscPx(bm, CANVAS_W, CANVAS_H, x, y, proj.brushSize, col);
        }
    }
    strokeLastX = cx; strokeLastY = cy;
    dirty = true;
}
void App::applyShapePreview(int cx, int cy) {
    uint16_t* bm = proj.bitmap(curFrame, curLayer, false);
    if (!bm || !strokeBackupValid) return;
    memcpy(bm, strokeBackup.data(), (size_t)CANVAS_W * CANVAS_H * 2);
    uint16_t col = currentColor();
    if (tool == TOOL_LINE) {
        int dx = cx - strokeStartX, dy = cy - strokeStartY;
        int steps = std::max(absi(dx), absi(dy));
        if (steps == 0) steps = 1;
        int r = proj.brushSize > 1 ? (proj.brushSize - 1) / 2 : 0;
        for (int i = 0; i <= steps; ++i) {
            int x = strokeStartX + dx * i / steps;
            int y = strokeStartY + dy * i / steps;
            if (r > 0) drawDiscPx(bm, CANVAS_W, CANVAS_H, x, y, r, col);
            else cPx(bm, CANVAS_W, CANVAS_H, x, y, col);
        }
    } else if (tool == TOOL_RECT) {
        drawRectOutlinePx(bm, CANVAS_W, CANVAS_H, strokeStartX, strokeStartY, cx, cy, col);
    } else if (tool == TOOL_OVAL) {
        int ccx = (strokeStartX + cx) / 2, ccy = (strokeStartY + cy) / 2;
        int rx = absi(cx - strokeStartX) / 2, ry = absi(cy - strokeStartY) / 2;
        if (rx == 0 && ry == 0) { cPx(bm, CANVAS_W, CANVAS_H, ccx, ccy, col); return; }
        for (int i = 0; i < 72; ++i) {
            double a = (double)i * 6.283185307179586 / 72.0;
            int x = ccx + (int)lround(cos(a) * rx);
            int y = ccy + (int)lround(sin(a) * ry);
            cPx(bm, CANVAS_W, CANVAS_H, x, y, col);
        }
    }
}
void App::strokeEnd(bool cancel) {
    if (strokeActive && cancel && strokeBackupValid) {
        uint16_t* bm = proj.bitmap(curFrame, curLayer, false);
        if (bm) memcpy(bm, strokeBackup.data(), (size_t)CANVAS_W * CANVAS_H * 2);
        setStatus("Stroke cancelled");
    }
    strokeActive = false;
    strokeBackupValid = false;
    selDragActive = false;
    dirty = true;
}
void App::commitStrokeIfNeeded() { strokeEnd(false); }

void App::copySelection(bool eraseSource) {
    if (!hasSel) { setStatus("No selection - use SEL tool first"); return; }
    if (curLayerLocked()) { setStatus("Layer locked"); return; }
    uint16_t* bm = curBitmap(true);
    if (!bm) { setStatus("No bitmap"); return; }
    if (eraseSource) pushUndo();
    clipW = selW; clipH = selH;
    clipboard.assign((size_t)clipW * clipH, 0);
    for (int y = 0; y < clipH; ++y)
        for (int x = 0; x < clipW; ++x) {
            uint16_t c = cGet(bm, CANVAS_W, CANVAS_H, selX + x, selY + y);
            clipboard[(size_t)y * clipW + x] = c;
            if (eraseSource) cPx(bm, CANVAS_W, CANVAS_H, selX + x, selY + y, 0);
        }
    dirty = true;
    setStatus(eraseSource ? "Cut region copied" : "Region copied");
}
void App::stampClipboard() {
    if (clipW <= 0 || clipboard.empty()) { setStatus("Clipboard empty - COPY first"); return; }
    if (curLayerLocked()) { setStatus("Layer locked"); return; }
    uint16_t* bm = curBitmap(true);
    if (!bm) { setStatus("Memory budget full"); return; }
    pushUndo();
    int ox = hasSel ? selX : (CANVAS_W - clipW) / 2;
    int oy = hasSel ? selY : (CANVAS_H - clipH) / 2;
    for (int y = 0; y < clipH; ++y)
        for (int x = 0; x < clipW; ++x) {
            uint16_t c = clipboard[(size_t)y * clipW + x];
            if (c & 0x8000) cPx(bm, CANVAS_W, CANVAS_H, ox + x, oy + y, c);
        }
    hasSel = true;
    selX = ox; selY = oy; selW = clipW; selH = clipH;
    dirty = true;
    setStatus("Pasted - MOV tool drags it");
}
void App::clearCurrentLayer() {
    if (curLayerLocked()) { setStatus("Layer locked"); return; }
    uint16_t* bm = curBitmap(false);
    if (!bm) return;
    pushUndo();
    memset(bm, 0, (size_t)CANVAS_W * CANVAS_H * 2);
    dirty = true;
    setStatus("Layer frame cleared");
}

// ---------- frame operations ----------
void App::addFrameAt(int at) {
    if ((int)proj.frames.size() >= MAX_FRAMES) { setStatus("Frame limit reached (64)"); return; }
    at = clampi(at, 0, (int)proj.frames.size());
    Frame f;
    f.layers.assign(proj.layers.size(), std::vector<uint16_t>());
    proj.frames.insert(proj.frames.begin() + at, f);
    curFrame = at;
    dirty = true;
    setStatus("Frame added");
}
void App::duplicateCurrentFrame() {
    if ((int)proj.frames.size() >= MAX_FRAMES) { setStatus("Frame limit reached (64)"); return; }
    Frame copyF = proj.frames[curFrame];
    proj.frames.insert(proj.frames.begin() + curFrame + 1, copyF);
    ++curFrame;
    dirty = true;
    setStatus("Frame duplicated");
}
void App::deleteCurrentFrame() {
    if (proj.frames.size() <= 1) { setStatus("Cannot delete the only frame"); return; }
    proj.frames.erase(proj.frames.begin() + curFrame);
    if (curFrame >= (int)proj.frames.size()) curFrame = (int)proj.frames.size() - 1;
    dirty = true;
    setStatus("Frame deleted");
}
void App::moveCurrentFrame(int dir) {
    int to = curFrame + dir;
    if (to < 0 || to >= (int)proj.frames.size()) return;
    std::swap(proj.frames[curFrame], proj.frames[to]);
    curFrame = to;
    for (size_t t = 0; t < proj.tracks.size(); ++t)
        for (size_t k = 0; k < proj.tracks[t].keys.size(); ++k) {
            int& kf = proj.tracks[t].keys[k].frame;
            if (kf == curFrame) kf = to;
            else if (kf == to) kf = curFrame;
        }
    dirty = true;
}

// ---------- drawing the mode ----------
void App::drawDrawMode() {
    // tool strip
    for (int i = 0; i < TOOL_COUNT; ++i) {
        int x = 1 + i * 19;
        segBtn(x, 15, 18, 16, TOOL_LABELS[i], tool == i);
    }
    segBtn(1 + TOOL_COUNT * 19, 15, 18, 16, "UND", false, !undoStack.empty());
    segBtn(1 + (TOOL_COUNT + 1) * 19, 15, 18, 16, "RED", false, !redoStack.empty());

    // left panel
    btn(2, 34, 60, 13, "UNDO", false, !undoStack.empty());
    btn(2, 49, 60, 13, "REDO", false, !redoStack.empty());
    drawText(bottom, 2, 65, "BRUSH", Palette::get(Palette::TEXT_DIM), 1);
    {
        char b[8]; snprintf(b, sizeof(b), "%d", proj.brushSize);
        int d = stepper(2, 72, 60, 12, b);
        (void)d; // applied in touch handler (also consumes press there? no: touch handler re-checks)
    }
    drawText(bottom, 2, 87, "ZOOM", Palette::get(Palette::TEXT_DIM), 1);
    {
        char b[8]; snprintf(b, sizeof(b), "x%d", zoom);
        stepper(2, 94, 60, 12, b);
    }
    segBtn(2, 109, 60, 13, proj.onion ? "ONION ON" : "ONION OFF", proj.onion);
    bottom.disc(32, 132, proj.brushSize > 4 ? 4 : proj.brushSize, currentColor());
    drawText(bottom, 38, 129, intStr(proj.brushSize).c_str(), Palette::get(Palette::TEXT_DIM), 1);

    // right panel: colour + RGB steppers + palette grid
    drawText(bottom, 196, 34, "COLOUR", Palette::get(Palette::TEXT_DIM), 1);
    bottom.rect(195, 42, 252, 55, currentColor());
    bottom.frame(195, 42, 252, 55, Palette::get(Palette::BORDER));
    {
        char b[16];
        snprintf(b, sizeof(b), "R%d", curR); stepper(195, 58, 58, 11, b);
        snprintf(b, sizeof(b), "G%d", curG); stepper(195, 70, 58, 11, b);
        snprintf(b, sizeof(b), "B%d", curB); stepper(195, 82, 58, 11, b);
    }
    for (int i = 0; i < 16; ++i) {
        int col = i % 8, row = i / 8;
        int x = 195 + col * 7, y = 95 + row * 11;
        bottom.rect(x, y, x + 6, y + 10, packRGB(STD_RGB[i][0], STD_RGB[i][1], STD_RGB[i][2]));
        if (swatchSel == i) bottom.frame(x, y, x + 6, y + 10, Palette::get(Palette::ACCENT));
        else bottom.frame(x, y, x + 6, y + 10, Palette::get(Palette::BORDER));
    }
    for (int i = 0; i < 8; ++i) {
        int x = 195 + i * 7, y = 117;
        uint32_t c = proj.customPalette[i];
        bottom.rect(x, y, x + 6, y + 10,
                    packRGB((int)((c >> 16) & 255), (int)((c >> 8) & 255), (int)(c & 255)));
        if (swatchSel == 16 + i) bottom.frame(x, y, x + 6, y + 10, Palette::get(Palette::ACCENT));
        else bottom.frame(x, y, x + 6, y + 10, Palette::get(Palette::BORDER));
    }
    drawText(bottom, 195, 129, "CUST: RGB EDITS SLOT", Palette::get(Palette::TEXT_DIM), 1);

    // canvas viewport
    renderEditorInto(compCur.data());
    bottom.rect(DVX - 1, DVY - 1, DVX + DVW, DVY + DVH, Palette::get(Palette::BORDER));
    {
        // integer lookup tables instead of float division per pixel
        float s = viewScale();
        int cxmap[DVW], cymap[DVH];
        for (int i = 0; i < DVW; ++i) cxmap[i] = (int)(panX + (float)i / s);
        for (int i = 0; i < DVH; ++i) cymap[i] = (int)(panY + (float)i / s);
        for (int iy = 0; iy < DVH; ++iy) {
            int cy = cymap[iy];
            int vy = DVY + iy;
            bool yOk = (unsigned)cy < (unsigned)CANVAS_H;
            for (int ix = 0; ix < DVW; ++ix) {
                int cx = cxmap[ix];
                uint16_t c = 0;
                if (yOk && (unsigned)cx < (unsigned)CANVAS_W)
                    c = compCur[(size_t)cy * CANVAS_W + cx];
                uint16_t out;
                if (c & 0x8000) out = c;
                else {
                    bool chk = ((cx / 8) + (cy / 8)) & 1;
                    out = chk ? COL(214, 212, 205) : COL(238, 236, 230);
                }
                bottom.px(DVX + ix, vy, out);
            }
        }
    }
    if (proj.guides) {
        uint16_t gc = Palette::get(Palette::SEL);
        for (int gx = 0; gx <= CANVAS_W; gx += 20) {
            int vx, vy; canvasToView(gx, 0, vx, vy);
            if (vx >= DVX && vx < DVX + DVW) bottom.vline(DVY, DVY + DVH - 1, vx, gc);
        }
        for (int gy = 0; gy <= CANVAS_H; gy += 20) {
            int vx, vy; canvasToView(0, gy, vx, vy);
            if (vy >= DVY && vy < DVY + DVH) bottom.hline(DVX, DVX + DVW - 1, vy, gc);
        }
    }
    if (hasSel) {
        int x0, y0, x1, y1;
        canvasToView(selX, selY, x0, y0);
        canvasToView(selX + selW - 1, selY + selH - 1, x1, y1);
        bottom.frame(x0, y0, x1, y1, Palette::get(Palette::ACCENT));
        bottom.frame(x0 - 1, y0 - 1, x1 + 1, y1 + 1, Palette::get(Palette::BORDER));
    }
    if (floating) {
        int x0, y0, x1, y1;
        canvasToView(floatX, floatY, x0, y0);
        canvasToView(floatX + floatW - 1, floatY + floatH - 1, x1, y1);
        bottom.frame(x0, y0, x1, y1, Palette::get(Palette::WARN));
    }
    if (strokeActive && (tool == TOOL_SELECT)) {
        int cx, cy;
        if (viewToCanvas(tx, ty, cx, cy)) {
            int x0 = std::min(strokeStartX, cx), x1 = std::max(strokeStartX, cx);
            int y0 = std::min(strokeStartY, cy), y1 = std::max(strokeStartY, cy);
            int vx0, vy0, vx1, vy1;
            canvasToView(x0, y0, vx0, vy0);
            canvasToView(x1, y1, vx1, vy1);
            bottom.frame(vx0, vy0, vx1, vy1, Palette::get(Palette::TEXT));
        }
    }

    // strip under canvas: COPY CUT PASTE CLR
    btn(DVX, 123, 31, 15, "COPY");
    btn(DVX + 32, 123, 31, 15, "CUT");
    btn(DVX + 64, 123, 31, 15, "PASTE");
    btn(DVX + 96, 123, 31, 15, "CLR", false);
}

// ---------- touching in draw mode ----------
void App::touchDrawMode() {
    // tool strip
    if (tDown) {
        for (int i = 0; i < TOOL_COUNT; ++i) {
            if (hit(1 + i * 19, 15, 18, 16)) { tool = i; return; }
        }
        if (hit(1 + TOOL_COUNT * 19, 15, 18, 16)) { doUndo(); return; }
        if (hit(1 + (TOOL_COUNT + 1) * 19, 15, 18, 16)) { doRedo(); return; }
        if (hit(2, 34, 60, 13)) { doUndo(); return; }
        if (hit(2, 49, 60, 13)) { doRedo(); return; }
        if (hit(2, 109, 60, 13)) { proj.onion = !proj.onion; return; }
        if (hit(DVX, 123, 31, 15)) { copySelection(false); return; }
        if (hit(DVX + 32, 123, 31, 15)) { copySelection(true); return; }
        if (hit(DVX + 64, 123, 31, 15)) { stampClipboard(); return; }
        if (hit(DVX + 96, 123, 31, 15)) { askConfirm(CONF_CLEAR_LAYER, "Clear this layer frame?"); return; }
        // palette swatches
        for (int i = 0; i < 16; ++i) {
            int col = i % 8, row = i / 8;
            if (hit(195 + col * 7, 95 + row * 11, 7, 11)) {
                curR = STD_RGB[i][0]; curG = STD_RGB[i][1]; curB = STD_RGB[i][2];
                swatchSel = i;
                tool = (tool == TOOL_PICK) ? TOOL_PENCIL : tool;
                return;
            }
        }
        for (int i = 0; i < 8; ++i) {
            if (hit(195 + i * 7, 117, 7, 11)) {
                uint32_t c = proj.customPalette[i];
                curR = (int)((c >> 16) & 255); curG = (int)((c >> 8) & 255); curB = (int)(c & 255);
                swatchSel = 16 + i;
                return;
            }
        }
    }
    // hold-repeat steppers (brush, zoom, RGB): hit-test the same rectangles
    // that stepper() draws (bw = w/5 = 12 for w=60, 11 for w=58).
    if (pressDelta(2, 72, 12, 12)) proj.brushSize = std::max(1, proj.brushSize - 1);
    if (pressDelta(50, 72, 12, 12)) proj.brushSize = std::min(12, proj.brushSize + 1);
    if (pressDelta(2, 94, 12, 12)) { zoom = std::max(1, zoom - 1); clampPan(); }
    if (pressDelta(50, 94, 12, 12)) { zoom = std::min(4, zoom + 1); clampPan(); }
    auto rgbStep = [&](int y, int& ch) {
        if (pressDelta(195, y, 11, 11)) ch = std::max(0, ch - 4);
        if (pressDelta(242, y, 11, 11)) ch = std::min(255, ch + 4);
    };
    rgbStep(58, curR); rgbStep(70, curG); rgbStep(82, curB);
    if (swatchSel >= 16 && swatchSel < 24) {
        int i = swatchSel - 16;
        proj.customPalette[i] = ((uint32_t)curR << 16) | ((uint32_t)curG << 8) | (uint32_t)curB;
    }

    // canvas interaction
    int cx, cy;
    bool inCanvas = viewToCanvas(tx, ty, cx, cy);
    if (tool == TOOL_ZOOM || (tool == TOOL_MOVE && !floating && !hasSel)) {
        if (tDown && tx >= DVX && tx < DVX + DVW && ty >= DVY && ty < DVY + DVH) {
            panDragActive = true;
            panStartTx = tx; panStartTy = ty;
            panStartX = panX; panStartY = panY;
        } else if (panDragActive && tHeld) {
            float s = viewScale();
            panX = panStartX - (float)(tx - panStartTx) / s;
            panY = panStartY - (float)(ty - panStartTy) / s;
            clampPan();
        }
        if (tUp && panDragActive) {
            int dx = tx - panStartTx, dy = ty - panStartTy;
            if (dx * dx + dy * dy < 16) { // tap: cycle zoom centred on tap
                if (inCanvas) {
                    zoom = (zoom >= 4) ? 1 : zoom + 1;
                    clampPan();
                    if (zoom > 1) {
                        float s = viewScale();
                        panX = (float)cx - (float)DVW / s / 2.0f;
                        panY = (float)cy - (float)DVH / s / 2.0f;
                        clampPan();
                    }
                }
            }
            panDragActive = false;
        }
        return;
    }
    if (tool == TOOL_MOVE && floating) {
        if (tDown && inCanvas) {
            floatDrag = true;
            floatGrabDX = cx - floatX; floatGrabDY = cy - floatY;
        } else if (floatDrag && tHeld && inCanvas) {
            floatX = cx - floatGrabDX;
            floatY = cy - floatGrabDY;
        }
        if (tUp && floatDrag) {
            floatDrag = false;
            uint16_t* bm = curBitmap(true);
            if (bm) {
                for (int y = 0; y < floatH; ++y)
                    for (int x = 0; x < floatW; ++x) {
                        uint16_t c = floatPx[(size_t)y * floatW + x];
                        if (c & 0x8000) cPx(bm, CANVAS_W, CANVAS_H, floatX + x, floatY + y, c);
                    }
                dirty = true;
                setStatus("Region moved");
            }
            floating = false;
            hasSel = true;
            selX = floatX; selY = floatY; selW = floatW; selH = floatH;
        }
        return;
    }
    if (tool == TOOL_MOVE && hasSel && !floating) {
        // grab the selection as floating pixels
        if (tDown && inCanvas && cx >= selX && cx < selX + selW && cy >= selY && cy < selY + selH) {
            if (curLayerLocked()) { setStatus("Layer locked"); return; }
            uint16_t* bm = curBitmap(true);
            if (!bm) { setStatus("No bitmap"); return; }
            pushUndo();
            floatW = selW; floatH = selH;
            floatPx.assign((size_t)floatW * floatH, 0);
            for (int y = 0; y < floatH; ++y)
                for (int x = 0; x < floatW; ++x) {
                    floatPx[(size_t)y * floatW + x] = cGet(bm, CANVAS_W, CANVAS_H, selX + x, selY + y);
                    cPx(bm, CANVAS_W, CANVAS_H, selX + x, selY + y, 0);
                }
            floatX = selX; floatY = selY;
            floating = true;
            floatDrag = true;
            floatGrabDX = cx - floatX;
            floatGrabDY = cy - floatY;
            dirty = true;
            return;
        }
        // tapping outside selection with MOVE just pans (handled by zoom branch condition above on next frames)
        return;
    }
    if (tool == TOOL_SELECT) {
        if (tDown && inCanvas) {
            selDragActive = true;
            strokeStartX = strokeLastX = cx;
            strokeStartY = strokeLastY = cy;
            hasSel = false;
        } else if (selDragActive && tHeld && inCanvas) {
            strokeLastX = cx; strokeLastY = cy;
        }
        if (tUp && selDragActive) {
            selDragActive = false;
            int x0 = strokeStartX, y0 = strokeStartY, x1 = strokeLastX, y1 = strokeLastY;
            if (inCanvas) { x1 = cx; y1 = cy; }
            normRect(x0, y0, x1, y1);
            selX = x0; selY = y0;
            selW = x1 - x0 + 1; selH = y1 - y0 + 1;
            hasSel = selW >= 1 && selH >= 1;
            if (hasSel) setStatus("Selection " + intStr(selW) + "x" + intStr(selH));
        }
        return;
    }
    if (tool == TOOL_PICK) {
        if (tDown && inCanvas) {
            uint16_t c = compCur[(size_t)cy * CANVAS_W + cx];
            if ((c & 0x8000) == 0) {
                const uint16_t* bm = proj.bitmapConst(curFrame, curLayer);
                if (bm) c = bm[(size_t)cy * CANVAS_W + cx];
            }
            if (c & 0x8000) { setColor5551(c); swatchSel = -1; setStatus("Colour picked"); }
            else setStatus("Transparent pixel");
        }
        return;
    }
    if (tool == TOOL_FILL) {
        if (tDown && inCanvas) {
            if (curLayerLocked()) { setStatus("Layer locked"); return; }
            uint16_t* bm = curBitmap(true);
            if (!bm) { setStatus("Memory budget full"); return; }
            pushUndo();
            floodFillPx(bm, CANVAS_W, CANVAS_H, cx, cy, currentColor());
            dirty = true;
            setStatus("Filled");
        }
        return;
    }
    // freehand + shape tools
    if (tDown && inCanvas) {
        if (curLayerLocked()) { setStatus("Layer locked"); return; }
        strokeBegin(cx, cy);
    } else if (strokeActive && tHeld && inCanvas) {
        strokeDrag(cx, cy);
    }
    if (tUp && strokeActive) strokeEnd(false);
}

} // namespace d2a
