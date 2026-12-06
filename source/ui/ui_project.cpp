// PROJ mode: project management, export, settings; plus the on-screen
// keyboard, help pages and confirmation modal used across modes.
#include "app.h"
#include <stdio.h>
#include <string.h>
#include <algorithm>

namespace d2a {
namespace {
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
std::string baseNameOf(const std::string& p) {
    size_t pos = p.find_last_of('/');
    return pos == std::string::npos ? p : p.substr(pos + 1);
}
} // namespace

// ---------------- PROJ mode ----------------
void App::drawProjMode() {
    drawText(bottom, 4, 16, "PROJECT", Palette::get(Palette::TEXT_DIM), 1);
    const int BX = 4, BW = 57, BH = 15;
    // left button pairs
    btn(BX, 24, BW, BH, "NEW");
    btn(BX + 59, 24, BW, BH, "SAVE");
    btn(BX, 41, BW, BH, "SAVEAS");
    btn(BX + 59, 41, BW, BH, "AUTOSAVE");
    btn(BX, 58, BW, BH, "OPEN");
    btn(BX + 59, 58, BW, BH, "RENAME");
    btn(BX, 75, BW, BH, "BMP");
    btn(BX + 59, 75, BW, BH, "PNG");
    btn(BX, 92, BW, BH, "D2A");
    btn(BX + 59, 92, BW, BH, "HELP");
    std::string pf = projectPath.empty() ? std::string("unsaved") : baseNameOf(projectPath);
    if (pf.size() > 18) pf = pf.substr(0, 18);
    drawText(bottom, 4, 112, pf.c_str(), Palette::get(Palette::TEXT), 1);
    drawText(bottom, 4, 121, dirty ? "* UNSAVED CHANGES" : "SAVED OK",
             dirty ? Palette::get(Palette::WARN) : Palette::get(Palette::OK), 1);
    {
        std::string counts = intStr((int)proj.frames.size()) + "F " +
                             intStr((int)proj.layers.size()) + "L " +
                             intStr((int)proj.images.size()) + "IMG";
        drawText(bottom, 4, 131, counts.c_str(), Palette::get(Palette::TEXT_DIM), 1);
    }

    // right settings panel
    const int RX = 126;
    drawText(bottom, RX, 16, "SETTINGS", Palette::get(Palette::TEXT_DIM), 1);
    segBtn(RX, 24, 60, 13, proj.onion ? "ONION ON" : "ONION OFF", proj.onion);
    {
        char b[12]; snprintf(b, sizeof(b), "P%d", proj.onionPrev);
        stepper(190, 24, 62, 13, b);
    }
    drawText(bottom, RX, 41, "NEXT", Palette::get(Palette::TEXT_DIM), 1);
    {
        char b[12]; snprintf(b, sizeof(b), "N%d", proj.onionNext);
        stepper(190, 39, 62, 13, b);
    }
    drawText(bottom, RX, 56, "ALPHA", Palette::get(Palette::TEXT_DIM), 1);
    {
        char b[12]; snprintf(b, sizeof(b), "%d%%", proj.onionAlpha * 100 / 255);
        stepper(190, 54, 62, 13, b);
    }
    segBtn(RX, 69, 60, 13, proj.guides ? "GUIDES" : "GUIDES", proj.guides);
    segBtn(190, 69, 62, 13, proj.loop ? "LOOP" : "LOOP", proj.loop);
    drawText(bottom, RX, 86, "PREVZOOM", Palette::get(Palette::TEXT_DIM), 1);
    {
        char b[12]; snprintf(b, sizeof(b), "x%d", previewZoom);
        stepper(190, 84, 62, 13, b);
    }
    btn(RX, 99, 31, 13, "<");
    btn(RX + 32, 99, 31, 13, ">");
    btn(RX + 64, 99, 31, 13, "^");
    btn(RX + 96, 99, 31, 13, "v");
    char mem[64];
    snprintf(mem, sizeof(mem), "BITMAPS %dKB/%dKB", (int)(proj.bitmapBytes() / 1024),
             (int)(BITMAP_BUDGET / 1024));
    drawText(bottom, RX, 116, mem, Palette::get(Palette::TEXT_DIM), 1);
    snprintf(mem, sizeof(mem), "IMAGES %dKB/%dKB", (int)(proj.imageBytes() / 1024),
             (int)(IMAGE_BUDGET / 1024));
    drawText(bottom, RX, 125, mem, Palette::get(Palette::TEXT_DIM), 1);
    drawText(bottom, RX, 134, "1-BIT ALPHA CANVAS", Palette::get(Palette::TEXT_DIM), 1);
}

void App::touchProjMode() {
    auto stepperAt = [&](int x, int y, int& field, int lo, int hi, int step) {
        int bw = 62 / 5; // 12 for w=62
        if (pressDelta(x, y, bw, 13)) field = clampi(field - step, lo, hi);
        if (pressDelta(x + bw + (62 - bw * 2), y, bw, 13)) field = clampi(field + step, lo, hi);
    };
    // settings steppers (hold-repeat)
    stepperAt(190, 24, proj.onionPrev, 0, 4, 1);
    stepperAt(190, 39, proj.onionNext, 0, 4, 1);
    {
        int pct = proj.onionAlpha * 100 / 255;
        int before = pct;
        stepperAt(190, 54, pct, 0, 100, 5);
        if (pct != before) proj.onionAlpha = pct * 255 / 100;
    }
    {
        int before = previewZoom;
        stepperAt(190, 84, previewZoom, 1, 3, 1);
        if (previewZoom != before) { previewPanX = previewPanY = 0; }
    }
    if (!tDown) return;
    const int RX = 126;
    if (hit(RX, 24, 60, 13)) { proj.onion = !proj.onion; return; }
    if (hit(RX, 69, 60, 13)) { proj.guides = !proj.guides; setStatus(proj.guides ? "Guides ON (top screen)" : "Guides OFF"); return; }
    if (hit(190, 69, 62, 13)) { proj.loop = !proj.loop; return; }
    float visW = (float)CANVAS_W / (float)previewZoom;
    float visH = (float)CANVAS_H / (float)previewZoom;
    float stepX = std::max(4.0f, visW / 4.0f), stepY = std::max(4.0f, visH / 4.0f);
    if (hit(RX, 99, 31, 13)) { previewPanX -= stepX; return; }
    if (hit(RX + 32, 99, 31, 13)) { previewPanX += stepX; return; }
    if (hit(RX + 64, 99, 31, 13)) { previewPanY -= stepY; return; }
    if (hit(RX + 96, 99, 31, 13)) { previewPanY += stepY; return; }

    const int BX = 4, BW = 57, BH = 15;
    if (hit(BX, 24, BW, BH)) { askConfirm(CONF_NEW_PROJECT, "Start a new project?\nUnsaved work is lost."); return; }
    if (hit(BX + 59, 24, BW, BH)) {
        saveProjectTo(projectPath.empty() ? savedProjectDefaultName() : projectPath);
        return;
    }
    if (hit(BX, 41, BW, BH)) { openKeyboard(KB_SAVE_AS, proj.name); return; }
    if (hit(BX + 59, 41, BW, BH)) {
        std::string err;
        if (saveProjectFile(proj, "/DisneyStudio/autosave.d2a", err))
            setStatus("Autosaved to /DisneyStudio/autosave.d2a");
        else setStatus("Autosave failed: " + err);
        return;
    }
    if (hit(BX, 58, BW, BH)) { mode = MODE_FILE; setStatus("Pick a .d2a then LOAD"); return; }
    if (hit(BX + 59, 58, BW, BH)) { openKeyboard(KB_PROJECT_NAME, proj.name); return; }
    if (hit(BX, 75, BW, BH)) { pendingExport = EXP_BMP; setStatus("EXPORTING BMP..."); return; }
    if (hit(BX + 59, 75, BW, BH)) { pendingExport = EXP_PNG; setStatus("EXPORTING PNG..."); return; }
    if (hit(BX, 92, BW, BH)) { saveProjectTo(savedProjectDefaultName()); return; }
    if (hit(BX + 59, 92, BW, BH)) { helpOpen = true; helpPage = 0; return; }
}

void App::exportAllFrames(int kind) {
    if (!sdOk) { setStatus("SD not available"); return; }
    ensureStorageDirs();
    int okFrames = 0;
    for (size_t f = 0; f < proj.frames.size(); ++f) {
        renderFrame(proj, (int)f, compTmpA.data());
        char path[64];
        char num[8];
        snprintf(num, sizeof(num), "%03d", (int)f + 1);
        snprintf(path, sizeof(path), "/DisneyStudio/exports/f%s.%s", num,
                 kind == EXP_BMP ? "bmp" : "png");
        std::string err;
        bool ok = (kind == EXP_BMP) ? saveBmpPixels(path, compTmpA.data(), CANVAS_W, CANVAS_H, err)
                                    : savePngPixels(path, compTmpA.data(), CANVAS_W, CANVAS_H, err);
        if (!ok) { setStatus("Export failed at frame " + intStr((int)f + 1) + ": " + err); return; }
        ++okFrames;
    }
    setStatus("Exported " + intStr(okFrames) + " frames to SD:/DisneyStudio/exports");
}

// ---------------- keyboard modal ----------------
void App::openKeyboard(int target, const std::string& initial) {
    kbTarget = target;
    kbText = initial;
    if (kbText.size() > 24) kbText = kbText.substr(0, 24);
    kbOpen = true;
    playing = false;
}
namespace {
const char* KB_ROWS[4] = {"ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ1234", "567890_-."};
const char* kbTitle(int target) {
    switch (target) {
        case KB_SAVE_AS: return "SAVE PROJECT AS (.D2A)";
        case KB_LAYER_RENAME: return "RENAME LAYER";
        case KB_NEW_PROJECT: return "NEW PROJECT NAME";
        default: return "PROJECT NAME";
    }
}
} // namespace

void App::drawKeyboard() {
    bottom.clear(Palette::get(Palette::PANEL));
    bottom.rect(0, 0, 255, 15, Palette::get(Palette::PANEL_LO));
    drawText(bottom, 4, 4, kbTitle(kbTarget), Palette::get(Palette::ACCENT), 1);
    bottom.rect(4, 20, 251, 39, Palette::get(Palette::PANEL_LO));
    bottom.frame(4, 20, 251, 39, Palette::get(Palette::BORDER));
    std::string shown = kbText + "_";
    if (shown.size() > 38) shown = shown.substr(shown.size() - 38);
    drawText(bottom, 8, 26, shown.c_str(), Palette::get(Palette::TEXT), 1);
    for (int r = 0; r < 4; ++r) {
        int y = 50 + r * 24;
        const char* row = KB_ROWS[r];
        int n = (int)strlen(row);
        for (int i = 0; i < n; ++i) {
            char lab[2] = {row[i], 0};
            int x = 3 + i * 25;
            btn(x, y, 24, 22, lab);
        }
    }
    btn(3, 150, 80, 24, "SPACE");
    btn(85, 150, 52, 24, "DEL");
    btn(139, 150, 58, 24, "OK", true);
    btn(199, 150, 54, 24, "CANCEL");
}

void App::touchKeyboard() {
    if (!tDown) return;
    for (int r = 0; r < 4; ++r) {
        int y = 50 + r * 24;
        const char* row = KB_ROWS[r];
        int n = (int)strlen(row);
        for (int i = 0; i < n; ++i) {
            if (hit(3 + i * 25, y, 24, 22)) {
                if (kbText.size() < 24) kbText += row[i];
                return;
            }
        }
    }
    if (hit(3, 150, 80, 24)) { if (kbText.size() < 24) kbText += ' '; return; }
    if (hit(85, 150, 52, 24)) {
        if (!kbText.empty()) kbText.erase(kbText.size() - 1);
        return;
    }
    if (hit(199, 150, 54, 24)) { kbOpen = false; setStatus("Cancelled"); return; }
    if (hit(139, 150, 58, 24)) {
        kbOpen = false;
        std::string name = kbText;
        // trim spaces
        while (!name.empty() && name[0] == ' ') name.erase(0, 1);
        while (!name.empty() && name[name.size() - 1] == ' ') name.erase(name.size() - 1);
        if (name.empty()) name = "Untitled";
        if (kbTarget == KB_PROJECT_NAME) {
            proj.name = name;
            dirty = true;
            setStatus("Project renamed");
        } else if (kbTarget == KB_LAYER_RENAME) {
            if (curLayer >= 0 && curLayer < (int)proj.layers.size()) {
                proj.layers[curLayer].name = name;
                dirty = true;
                setStatus("Layer renamed");
            }
        } else if (kbTarget == KB_NEW_PROJECT) {
            newProject(name);
        } else if (kbTarget == KB_SAVE_AS) {
            std::string path = "/DisneyStudio/projects/" + name;
            if (!hasExtension(path, ".d2a")) path += ".d2a";
            std::string base = baseNameOf(path);
            if (hasExtension(base, ".d2a")) proj.name = base.substr(0, base.size() - 4);
            saveProjectTo(path);
        }
    }
}

// ---------------- help modal ----------------
namespace {
const char* HELP_LINES[4][10] = {
    {"1-DRAWING", "PEN/BRUSH draw with stylus.", "LIN/REC/OVL: drag=shape.", "FIL: tap=flood fill.", "PIC: tap=pick colour.", "SEL: drag box, COPY/CUT,", "PASTE stamps, MOV drags it.", "ZOM tool tap: zoom cycle.", "X=UNDO  Y=REDO  START=PLAY", ""},
    {"2-TIMELINE", "ADD/DUP/DEL frames, MV<> move.", "DUR: frame length in beats.", "PLAY/STOP on bottom strip,", "LOOP repeats. FLIP: flipbook.", "FPS- / FPS+ or tap number.", "L/R or D-PAD: prev/next frame.", "ONION shows prev(RED)/next", "(BLUE) frames. Amount in PROJ.", ""},
    {"3-FILES+SPRITES", "FILE: tap folder to enter.", "IMP imports PNG/BMP.", "IMP+PL imports + places part.", "SEQ ticks many PNGs sorted.", "SHEET opens grid editor:", "tap cells on/off, FRAMES or", "ASSETS splits. SPRT tab edits", "part pose; KEYS animates it.", ""},
    {"4-LIMITS+HELP", "Canvas 160x120, 1-bit alpha.", "12/24/custom FPS. Max 64", "frames, 4 layers, 48 images.", "PNG alpha thresholded opaque/", "transparent. Big images scaled.", "Export: BMP/PNG frames + .D2A", "in SD:/DisneyStudio/exports.", "No GIF exporter (not claimed).", "Homebrew loader required on DSi."},
};
} // namespace

void App::drawHelp() {
    bottom.clear(Palette::get(Palette::PANEL));
    bottom.rect(0, 0, 255, 15, Palette::get(Palette::PANEL_LO));
    drawText(bottom, 4, 4, ("HELP " + intStr(helpPage + 1) + "/4").c_str(), Palette::get(Palette::ACCENT), 1);
    for (int i = 0; i < 9; ++i) {
        const char* line = HELP_LINES[helpPage][i];
        if (!line[0]) continue;
        drawText(bottom, 8, 24 + i * 15, line, Palette::get(i == 0 ? Palette::TEXT : Palette::TEXT_DIM), 1);
    }
    btn(4, 165, 70, 22, "PREV", false, helpPage > 0);
    btn(76, 165, 70, 22, "NEXT", false, helpPage < 3);
    btn(148, 165, 104, 22, "CLOSE", true);
}
void App::touchHelp() {
    if (keysDown() & KEY_B) { helpOpen = false; return; }
    if (!tDown) return;
    if (hit(4, 165, 70, 22) && helpPage > 0) --helpPage;
    else if (hit(76, 165, 70, 22) && helpPage < 3) ++helpPage;
    else if (hit(148, 165, 104, 22)) helpOpen = false;
}

// ---------------- confirm modal ----------------
void App::askConfirm(int action, const std::string& msg, const std::string& path) {
    confirmAction = action;
    confirmMsg = msg;
    confirmPath = path;
    confirmParam = 0;
    confirmOpen = true;
    playing = false;
}
void App::drawConfirm() {
    // dim behind via panel (drawBottom already cleared; draw a translucent-ish dark panel)
    bottom.rect(6, 14, 249, 139, Palette::get(Palette::PANEL_LO));
    bottom.frame(6, 14, 249, 139, Palette::get(Palette::BORDER));
    // split message on '\n' (max 3 lines)
    int line = 0;
    size_t start = 0;
    while (start < confirmMsg.size() && line < 3) {
        size_t pos = confirmMsg.find('\n', start);
        std::string s = confirmMsg.substr(start, pos == std::string::npos ? std::string::npos : pos - start);
        int tw = textWidth(s.c_str());
        drawText(bottom, (256 - tw) / 2, 34 + line * 12, s.c_str(), Palette::get(Palette::TEXT), 1);
        if (pos == std::string::npos) break;
        start = pos + 1;
        ++line;
    }
    btn(48, 100, 70, 24, "YES", true);
    btn(138, 100, 70, 24, "NO");
}
void App::touchConfirm() {
    if (keysDown() & KEY_B) { confirmOpen = false; setStatus("Cancelled"); return; }
    if (!tDown) return;
    if (hit(48, 100, 70, 24)) doConfirmAction();
    else if (hit(138, 100, 70, 24)) { confirmOpen = false; setStatus("Cancelled"); }
}
void App::doConfirmAction() {
    int act = confirmAction;
    confirmOpen = false;
    switch (act) {
        case CONF_NEW_PROJECT:
            openKeyboard(KB_NEW_PROJECT, proj.name);
            return;
        case CONF_LOAD_PROJECT:
            loadProjectFrom(confirmPath);
            return;
        case CONF_DELETE_FRAME:
            deleteCurrentFrame();
            return;
        case CONF_DELETE_LAYER:
            if (proj.layers.size() > 1) {
                proj.layers.erase(proj.layers.begin() + curLayer);
                for (size_t f = 0; f < proj.frames.size(); ++f)
                    if (curLayer < (int)proj.frames[f].layers.size())
                        proj.frames[f].layers.erase(proj.frames[f].layers.begin() + curLayer);
                if (curLayer >= (int)proj.layers.size()) curLayer = (int)proj.layers.size() - 1;
                dirty = true;
                setStatus("Layer deleted");
            }
            return;
        case CONF_DELETE_TRACK:
            if (selTrackIdx >= 0 && selTrackIdx < (int)proj.tracks.size()) {
                proj.tracks.erase(proj.tracks.begin() + selTrackIdx);
                selTrackIdx = -1;
                dirty = true;
                setStatus("Track deleted");
            }
            return;
        case CONF_DELETE_SPRITE:
            deleteSelectedSprite();
            return;
        case CONF_CLEAR_LAYER:
            clearCurrentLayer();
            return;
        default:
            return;
    }
}

} // namespace d2a
