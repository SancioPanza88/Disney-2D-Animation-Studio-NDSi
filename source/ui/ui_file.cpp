// FILE mode: SD browser, PNG/BMP import (+place), PNG sequences,
// sprite-sheet editor, .d2a load entry point, project save/load/new.
#include "app.h"
#include <dirent.h>
#include <sys/stat.h>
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
std::string parentOf(const std::string& p) {
    if (p.size() <= 1) return "/";
    size_t pos = p.find_last_of('/');
    if (pos == std::string::npos || pos == 0) return "/";
    return p.substr(0, pos);
}
std::string stripExt(const std::string& name) {
    size_t pos = name.find_last_of('.');
    return pos == std::string::npos ? name : name.substr(0, pos);
}
std::string sanitizeName(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                  (c >= '0' && c <= '9') || c == '_' || c == '-';
        out += ok ? c : '_';
    }
    if (out.empty()) out = "Untitled";
    if (out.size() > 20) out = out.substr(0, 20);
    return out;
}
void normalizePath(std::string& p) {
    if (p.empty()) p = "/";
    while (p.size() > 1 && p[p.size() - 1] == '/') p.erase(p.size() - 1);
}
} // namespace

void App::ensureStorageDirs() {
    if (!sdOk) return;
    mkdir("/DisneyStudio", 0777);
    mkdir("/DisneyStudio/projects", 0777);
    mkdir("/DisneyStudio/exports", 0777);
}

void App::refreshBrowser() {
    entries.clear();
    normalizePath(browserPath);
    if (!sdOk) return;
    DIR* d = opendir(browserPath.c_str());
    if (!d) {
        browserPath = "/";
        d = opendir("/");
        if (!d) return;
    }
    if (browserPath != "/") {
        DirEntry up;
        up.name = "..";
        up.fullPath = parentOf(browserPath);
        up.isDir = true;
        entries.push_back(up);
    }
    struct dirent* e;
    while ((e = readdir(d)) != nullptr) {
        std::string name = e->d_name;
        if (name == "." || name == "..") continue;
        std::string full = (browserPath == "/") ? ("/" + name) : (browserPath + "/" + name);
        struct stat st;
        if (stat(full.c_str(), &st) != 0) continue;
        DirEntry de;
        de.name = name;
        de.fullPath = full;
        de.isDir = S_ISDIR(st.st_mode) != 0;
        de.size = (uint32_t)st.st_size;
        if (de.isDir || hasExtension(name, ".png") || hasExtension(name, ".bmp") ||
            hasExtension(name, ".d2a")) {
            entries.push_back(de);
        }
    }
    closedir(d);
    std::sort(entries.begin(), entries.end(), [](const DirEntry& a, const DirEntry& b) {
        if (a.name == "..") return true;
        if (b.name == "..") return false;
        if (a.isDir != b.isDir) return a.isDir;
        return a.name < b.name;
    });
    if (browserSel >= (int)entries.size()) browserSel = entries.empty() ? 0 : (int)entries.size() - 1;
    if (browserSel < 0) browserSel = 0;
    thumbForPath = "";
    thumbTried = false;
    thumbCache = ImageAsset();
}

void App::browserEnter(const std::string& path) {
    browserPath = path;
    normalizePath(browserPath);
    browserSel = 0;
    browserScroll = 0;
    refreshBrowser();
    setStatus("Folder: " + browserPath);
}

bool App::isSeqChecked(const std::string& full) const {
    for (size_t i = 0; i < seqChecked.size(); ++i)
        if (seqChecked[i] == full) return true;
    return false;
}
void App::toggleSeqChecked(const std::string& full) {
    for (size_t i = 0; i < seqChecked.size(); ++i)
        if (seqChecked[i] == full) { seqChecked.erase(seqChecked.begin() + (long)i); return; }
    seqChecked.push_back(full);
}

bool App::addImageAsset(const ImageAsset& img, std::string& err) {
    if ((int)proj.images.size() >= MAX_IMAGES) { err = "Image limit (48)"; return false; }
    if (proj.imageBytes() + img.px.size() * 2 > IMAGE_BUDGET) {
        err = "Image memory budget full";
        return false;
    }
    proj.images.push_back(img);
    selImageIdx = (int)proj.images.size() - 1;
    dirty = true;
    return true;
}

void App::importSelectedImage(bool place) {
    if (!sdOk) { setStatus("SD not available"); return; }
    if (browserSel < 0 || browserSel >= (int)entries.size()) { setStatus("No file selected"); return; }
    const DirEntry& en = entries[browserSel];
    if (en.isDir) { setStatus("Select a PNG/BMP file"); return; }
    if (!hasExtension(en.name, ".png") && !hasExtension(en.name, ".bmp")) {
        setStatus("Only PNG/BMP can be imported as images");
        return;
    }
    ImageAsset img;
    std::string err;
    if (!loadImageFile(en.fullPath.c_str(), img, 256, err)) {
        setStatus("Import failed: " + err);
        return;
    }
    img.name = stripExt(en.name);
    if (!addImageAsset(img, err)) { setStatus("Import failed: " + err); return; }
    setStatus("Imported " + img.name + " " + intStr(img.origW) + "x" + intStr(img.origH) +
              (img.origW != img.w ? " (scaled)" : ""));
    if (place) addSpriteFromSelectedImage();
}

void App::importSequence(bool asDrawnFrames) {
    if (seqChecked.empty()) { setStatus("SEQ ON: tap images to check them"); return; }
    std::vector<std::string> files = seqChecked;
    std::sort(files.begin(), files.end());
    int added = 0;
    for (size_t i = 0; i < files.size(); ++i) {
        ImageAsset img;
        std::string err;
        if (!loadImageFile(files[i].c_str(), img, 256, err)) continue;
        img.name = stripExt(baseNameOf(files[i]));
        if (!addImageAsset(img, err)) { setStatus("Sequence stopped: " + err); break; }
        int imgIdx = selImageIdx;
        if ((int)proj.frames.size() >= MAX_FRAMES) { setStatus("Frame limit reached"); break; }
        addFrameAt((int)proj.frames.size());
        if (asDrawnFrames) {
            uint16_t* bm = proj.bitmap(curFrame, 0, true);
            if (bm) {
                int dw = img.w, dh = img.h;
                // fit into canvas preserving aspect
                float sc = 160.0f / (float)dw;
                float sc2 = 120.0f / (float)dh;
                if (sc2 < sc) sc = sc2;
                dw = (int)(img.w * sc); dh = (int)(img.h * sc);
                if (dw < 1) dw = 1; if (dh < 1) dh = 1;
                int ox = (CANVAS_W - dw) / 2, oy = (CANVAS_H - dh) / 2;
                for (int y = 0; y < dh; ++y) {
                    int sy = y * img.h / dh;
                    for (int x = 0; x < dw; ++x) {
                        int sx = x * img.w / dw;
                        uint16_t c = img.px[(size_t)sy * img.w + sx];
                        if (c & 0x8000) cPx(bm, CANVAS_W, CANVAS_H, ox + x, oy + y, c);
                    }
                }
            }
        } else {
            SpriteInst s;
            s.image = imgIdx;
            s.x = 80; s.y = 60;
            proj.frames[curFrame].sprites.push_back(s);
            selSpriteIdx = 0;
        }
        ++added;
    }
    seqChecked.clear();
    seqMode = false;
    dirty = true;
    setStatus("Sequence: " + intStr(added) + " frame(s) created");
}

void App::openSheetEditor(const std::string& path) {
    ImageAsset img;
    std::string err;
    if (!loadImageFile(path.c_str(), img, 512, err)) {
        setStatus("Sheet load failed: " + err);
        return;
    }
    sheetImg = img;
    sheetPath = path;
    if (sheetImg.w >= sheetImg.h) { sheetCols = 4; sheetRows = 2; }
    else { sheetCols = 2; sheetRows = 4; }
    sheetFW = sheetImg.w / sheetCols;
    sheetFH = sheetImg.h / sheetRows;
    if (sheetFW < 1) sheetFW = 1;
    if (sheetFH < 1) sheetFH = 1;
    sheetMargin = 0; sheetSpacing = 0;
    sheetCellCursor = 0;
    sheetCellOn.assign((size_t)sheetCols * sheetRows, 1);
    sheetOpen = true;
    setStatus("Sheet editor - tap cells to toggle");
}

void App::splitSheet(bool asFrames) {
    if (sheetImg.empty()) { setStatus("No sheet loaded"); return; }
    if ((int)sheetCellOn.size() != sheetCols * sheetRows)
        sheetCellOn.assign((size_t)sheetCols * sheetRows, 1);
    int created = 0;
    for (int row = 0; row < sheetRows; ++row) {
        for (int col = 0; col < sheetCols; ++col) {
            int idx = row * sheetCols + col;
            if (!sheetCellOn[(size_t)idx]) continue;
            int ox = sheetMargin + col * (sheetFW + sheetSpacing);
            int oy = sheetMargin + row * (sheetFH + sheetSpacing);
            if (ox >= sheetImg.w || oy >= sheetImg.h) continue;
            int cw = std::min(sheetFW, sheetImg.w - ox);
            int chh = std::min(sheetFH, sheetImg.h - oy);
            if (cw < 1 || chh < 1) continue;
            ImageAsset cell;
            cell.name = stripExt(baseNameOf(sheetPath)) + "_" + intStr(idx);
            cell.w = cw; cell.h = chh; cell.origW = cw; cell.origH = chh;
            cell.px.assign((size_t)cw * chh, 0);
            for (int y = 0; y < chh; ++y)
                for (int x = 0; x < cw; ++x)
                    cell.px[(size_t)y * cw + x] = sheetImg.px[(size_t)(oy + y) * sheetImg.w + (ox + x)];
            std::string err;
            if (!addImageAsset(cell, err)) { setStatus("Sheet stopped: " + err); sheetOpen = false; return; }
            int imgIdx = selImageIdx;
            if (asFrames) {
                if ((int)proj.frames.size() >= MAX_FRAMES) { setStatus("Frame limit reached"); break; }
                addFrameAt((int)proj.frames.size());
                SpriteInst s;
                s.image = imgIdx; s.x = 80; s.y = 60;
                proj.frames[curFrame].sprites.push_back(s);
                selSpriteIdx = 0;
            }
            ++created;
        }
    }
    sheetOpen = false;
    dirty = true;
    setStatus("Sheet: " + intStr(created) + " cell(s) -> " + (asFrames ? "frames" : "images"));
}

std::string App::savedProjectDefaultName() const {
    return std::string("/DisneyStudio/projects/") + sanitizeName(proj.name) + ".d2a";
}

void App::saveProjectTo(const std::string& path) {
    if (!sdOk) { setStatus("SD not available"); return; }
    ensureStorageDirs();
    std::string err;
    if (!saveProjectFile(proj, path.c_str(), err)) {
        setStatus("Save failed: " + err);
        return;
    }
    projectPath = path;
    dirty = false;
    setStatus("Saved " + baseNameOf(path));
}

void App::loadProjectFrom(const std::string& path) {
    bool warned = false;
    std::string err;
    // loadProjectFile parses into a temporary and only assigns on success,
    // so the current project stays intact if loading fails.
    if (!loadProjectFile(proj, path.c_str(), err, warned)) {
        setStatus("Load failed: " + err);
        return;
    }
    curFrame = 0; curLayer = 0;
    selSpriteIdx = -1; selTrackIdx = -1; selImageIdx = 0;
    undoStack.clear(); redoStack.clear();
    hasSel = false; floating = false; clipboard.clear(); clipW = clipH = 0;
    playing = false; flipMode = false;
    zoom = 1; panX = panY = 0;
    projectPath = path;
    dirty = false;
    clampState();
    setStatus(warned ? "Loaded (checksum warning)" : ("Loaded " + baseNameOf(path)));
}

void App::newProject(const std::string& name) {
    proj.initEmpty(name);
    curFrame = 0; curLayer = 0;
    selSpriteIdx = -1; selTrackIdx = -1; selImageIdx = 0;
    undoStack.clear(); redoStack.clear();
    hasSel = false; floating = false; clipboard.clear(); clipW = clipH = 0;
    playing = false; flipMode = false; flipAlt = false;
    zoom = 1; panX = panY = 0;
    projectPath = "";
    dirty = false;
    clampState();
    setStatus("New project created");
}

// ---------------- drawing ----------------
void App::drawFileMode() {
    if (sheetOpen) { drawSheetEditor(); return; }
    drawText(bottom, 4, 16, ("SD:" + browserPath).c_str(), Palette::get(Palette::TEXT_DIM), 1);
    int visCount = 7;
    if (browserSel < browserScroll) browserScroll = browserSel;
    if (browserSel >= browserScroll + visCount) browserScroll = browserSel - visCount + 1;
    if (browserScroll < 0) browserScroll = 0;
    for (int r = 0; r < visCount && browserScroll + r < (int)entries.size(); ++r) {
        int idx = browserScroll + r;
        int y = 26 + r * 13;
        const DirEntry& en = entries[idx];
        uint16_t bg = (idx == browserSel) ? Palette::get(Palette::SEL) : Palette::get(Palette::PANEL_HI);
        bottom.rect(2, y, 151, y + 11, bg);
        bottom.frame(2, y, 151, y + 11, Palette::get(Palette::BORDER));
        std::string label = en.isDir ? ("/" + en.name) : en.name;
        if (seqMode && !en.isDir && isSeqChecked(en.fullPath)) label = "OK " + label;
        if (label.size() > 22) label = label.substr(0, 22);
        drawText(bottom, 4, y + 2, label.c_str(), Palette::get(Palette::TEXT), 1);
    }
    if (entries.empty())
        drawText(bottom, 4, 30, sdOk ? "EMPTY FOLDER" : "NO SD CARD", Palette::get(Palette::WARN), 1);
    bool selIsD2A = browserSel >= 0 && browserSel < (int)entries.size() &&
                    hasExtension(entries[browserSel].name, ".d2a");
    btn(2, 120, 150, 15, "LOAD .D2A PROJECT", false, selIsD2A);

    // preview / info panel
    bottom.rect(155, 18, 253, 71, Palette::get(Palette::PANEL_LO));
    bottom.frame(155, 18, 253, 71, Palette::get(Palette::BORDER));
    const DirEntry* sel = (browserSel >= 0 && browserSel < (int)entries.size()) ? &entries[browserSel] : nullptr;
    if (sel && !sel->isDir && (hasExtension(sel->name, ".png") || hasExtension(sel->name, ".bmp"))) {
        if (thumbForPath != sel->fullPath) {
            thumbForPath = sel->fullPath;
            std::string err;
            thumbTried = loadImageFile(sel->fullPath.c_str(), thumbCache, 128, err);
            if (!thumbTried) thumbCache = ImageAsset();
        }
        if (!thumbCache.empty()) {
            int iw = thumbCache.w, ih = thumbCache.h;
            float sc = 94.0f / (float)iw;
            float sc2 = 49.0f / (float)ih;
            if (sc2 < sc) sc = sc2;
            int dw = (int)(iw * sc), dh = (int)(ih * sc);
            int ox = 155 + (98 - dw) / 2, oy = 18 + (53 - dh) / 2;
            for (int y = 0; y < dh; ++y) {
                int sy = y * ih / dh;
                for (int x = 0; x < dw; ++x) {
                    int sx = x * iw / dw;
                    uint16_t c = thumbCache.px[(size_t)sy * iw + sx];
                    if (c & 0x8000) bottom.px(ox + x, oy + y, c);
                }
            }
        }
    }
    if (sel) {
        std::string nm = sel->name.size() > 15 ? sel->name.substr(0, 15) : sel->name;
        drawText(bottom, 155, 74, nm.c_str(), Palette::get(Palette::TEXT), 1);
        char ib[32];
        if (sel->isDir) snprintf(ib, sizeof(ib), "FOLDER");
        else snprintf(ib, sizeof(ib), "%u KB", (unsigned)(sel->size / 1024));
        drawText(bottom, 155, 83, ib, Palette::get(Palette::TEXT_DIM), 1);
        if (!thumbCache.empty() && thumbForPath == sel->fullPath) {
            char db[32];
            snprintf(db, sizeof(db), "%dx%d orig", thumbCache.origW, thumbCache.origH);
            drawText(bottom, 155, 92, db, Palette::get(Palette::TEXT_DIM), 1);
        }
    }
    btn(155, 101, 48, 12, "UP", false, browserPath != "/");
    btn(205, 101, 48, 12, "REF", false);
    btn(155, 114, 48, 12, seqMode ? "SEQ" : "IMP", seqMode);
    btn(205, 114, 48, 12, seqMode ? "SEQDRW" : "IMP+PL", false);
    btn(155, 127, 48, 12, "SEQMDE", seqMode);
    bool selIsPng = sel && hasExtension(sel->name, ".png");
    btn(205, 127, 48, 12, "SHEET", false, selIsPng);
}

void App::touchFileMode() {
    if (sheetOpen) { touchSheetEditor(); return; }
    if ((keysDown() & KEY_B) && tDown) { /* B handled globally */ }
    if (!tDown) return;
    for (int r = 0; r < 7 && browserScroll + r < (int)entries.size(); ++r) {
        int idx = browserScroll + r;
        if (hit(2, 26 + r * 13, 150, 12)) {
            const DirEntry& en = entries[idx];
            if (en.isDir) {
                browserEnter(en.fullPath);
            } else {
                browserSel = idx;
                if (seqMode && (hasExtension(en.name, ".png") || hasExtension(en.name, ".bmp")))
                    toggleSeqChecked(en.fullPath);
                thumbForPath = "";
            }
            return;
        }
    }
    if (hit(2, 120, 150, 15)) {
        if (browserSel >= 0 && browserSel < (int)entries.size() &&
            hasExtension(entries[browserSel].name, ".d2a"))
            askConfirm(CONF_LOAD_PROJECT, "Load this project? Unsaved work is lost.",
                       entries[browserSel].fullPath);
        return;
    }
    if (hit(155, 101, 48, 12)) { browserEnter(parentOf(browserPath)); return; }
    if (hit(205, 101, 48, 12)) { refreshBrowser(); setStatus("Folder refreshed"); return; }
    if (hit(155, 114, 48, 12)) { // IMP / SEQ as sprite frames
        if (seqMode) importSequence(false); else importSelectedImage(false);
        return;
    }
    if (hit(205, 114, 48, 12)) { // IMP+PLACE / SEQ as drawn frames
        if (seqMode) importSequence(true); else importSelectedImage(true);
        return;
    }
    if (hit(155, 127, 48, 12)) {
        seqMode = !seqMode;
        if (!seqMode) seqChecked.clear();
        setStatus(seqMode ? "Sequence mode: tap images to tick them" : "Sequence mode off");
        return;
    }
    if (hit(205, 127, 48, 12)) {
        if (browserSel >= 0 && browserSel < (int)entries.size() &&
            hasExtension(entries[browserSel].name, ".png"))
            openSheetEditor(entries[browserSel].fullPath);
        else setStatus("Select a PNG sheet first");
        return;
    }
}

// ---------------- sprite-sheet editor ----------------
namespace {
const int SHEET_PX = 158, SHEET_PW = 96; // right panel x / width
int sheetBw() { return SHEET_PW / 5; }     // stepper button width (19)
int sheetPlusX() { return SHEET_PX + sheetBw() + (SHEET_PW - sheetBw() * 2); }
} // namespace

void App::drawSheetEditor() {
    drawText(bottom, 4, 16, "SPRITE SHEET", Palette::get(Palette::ACCENT), 1);
    std::string fn = baseNameOf(sheetPath);
    if (fn.size() > 20) fn = fn.substr(0, 20);
    drawText(bottom, 4, 25, fn.c_str(), Palette::get(Palette::TEXT_DIM), 1);
    // preview (checker + scaled sheet + grid)
    const int PX = 4, PY = 34, PW = 150, PH = 94;
    bottom.rect(PX, PY, PX + PW - 1, PY + PH - 1, Palette::get(Palette::PANEL_LO));
    bottom.frame(PX, PY, PX + PW - 1, PY + PH - 1, Palette::get(Palette::BORDER));
    if (!sheetImg.empty()) {
        float sc = (float)PW / (float)sheetImg.w;
        float sc2 = (float)PH / (float)sheetImg.h;
        if (sc2 < sc) sc = sc2;
        int dw = (int)(sheetImg.w * sc), dh = (int)(sheetImg.h * sc);
        int ox = PX + (PW - dw) / 2, oy = PY + (PH - dh) / 2;
        for (int y = 0; y < dh; ++y) {
            int sy = y * sheetImg.h / dh;
            for (int x = 0; x < dw; ++x) {
                int sx = x * sheetImg.w / dw;
                uint16_t c = sheetImg.px[(size_t)sy * sheetImg.w + sx];
                if (c & 0x8000) bottom.px(ox + x, oy + y, c);
            }
        }
        if ((int)sheetCellOn.size() != sheetCols * sheetRows)
            sheetCellOn.assign((size_t)sheetCols * sheetRows, 1);
        for (int row = 0; row < sheetRows; ++row) {
            for (int col = 0; col < sheetCols; ++col) {
                int cx0 = sheetMargin + col * (sheetFW + sheetSpacing);
                int cy0 = sheetMargin + row * (sheetFH + sheetSpacing);
                int cx1 = std::min(cx0 + sheetFW, sheetImg.w);
                int cy1 = std::min(cy0 + sheetFH, sheetImg.h);
                int vx0 = ox + (int)(cx0 * sc), vy0 = oy + (int)(cy0 * sc);
                int vx1 = ox + (int)(cx1 * sc), vy1 = oy + (int)(cy1 * sc);
                int idx = row * sheetCols + col;
                bool on = sheetCellOn[(size_t)idx] != 0;
                uint16_t gc = (idx == sheetCellCursor) ? Palette::get(Palette::ACCENT)
                                : on ? Palette::get(Palette::TEXT_DIM) : Palette::get(Palette::WARN);
                bottom.frame(vx0, vy0, vx1, vy1, gc);
                if (!on) drawText(bottom, vx0 + 2, vy0 + 1, "X", Palette::get(Palette::WARN), 1);
            }
        }
    }
    char ib[48];
    snprintf(ib, sizeof(ib), "SRC %dx%d  CELL %d/%d", sheetImg.origW, sheetImg.origH,
             sheetCols * sheetRows, sheetCols * sheetRows);
    drawText(bottom, 4, 130, ib, Palette::get(Palette::TEXT_DIM), 1);

    // right-panel steppers
    struct RowDef { const char* label; int value; };
    char bufs[6][20];
    snprintf(bufs[0], 20, "C%d", sheetCols);
    snprintf(bufs[1], 20, "R%d", sheetRows);
    snprintf(bufs[2], 20, "W%d", sheetFW);
    snprintf(bufs[3], 20, "H%d", sheetFH);
    snprintf(bufs[4], 20, "M%d", sheetMargin);
    snprintf(bufs[5], 20, "S%d", sheetSpacing);
    for (int i = 0; i < 6; ++i)
        stepper(SHEET_PX, 16 + i * 13, SHEET_PW, 11, bufs[i]);
    btn(SHEET_PX, 98, 46, 12, "CELL", sheetCellOn.size() == (size_t)(sheetCols * sheetRows) &&
                                    sheetCellOn[(size_t)sheetCellCursor] != 0);
    btn(SHEET_PX + 48, 98, 46, 12, "ALL");
    btn(SHEET_PX, 112, 46, 12, "FRAMES");
    btn(SHEET_PX + 48, 112, 46, 12, "ASSETS");
    btn(SHEET_PX, 126, 94, 12, "CLOSE");
}

void App::touchSheetEditor() {
    if ((keysDown() & KEY_B) && tDown) { /* handled below via button; B key checked in run loop modals */ }
    if (keysDown() & KEY_B) { sheetOpen = false; setStatus("Sheet editor closed"); return; }
    // preview tap: toggle cell at touch
    const int PX = 4, PY = 34, PW = 150, PH = 94;
    if (tDown && hit(PX, PY, PW, PH) && !sheetImg.empty()) {
        float sc = (float)PW / (float)sheetImg.w;
        float sc2 = (float)PH / (float)sheetImg.h;
        if (sc2 < sc) sc = sc2;
        int dw = (int)(sheetImg.w * sc), dh = (int)(sheetImg.h * sc);
        int ox = PX + (PW - dw) / 2, oy = PY + (PH - dh) / 2;
        int sx = (int)(((float)(tx - ox)) / sc);
        int sy = (int)(((float)(ty - oy)) / sc);
        int relX = sx - sheetMargin, relY = sy - sheetMargin;
        if (relX >= 0 && relY >= 0 && sheetFW > 0 && sheetFH > 0) {
            int cellW = sheetFW + sheetSpacing, cellH = sheetFH + sheetSpacing;
            int col = relX / cellW, row = relY / cellH;
            int inX = relX % cellW, inY = relY % cellH;
            if (inX < sheetFW && inY < sheetFH && col < sheetCols && row < sheetRows) {
                int idx = row * sheetCols + col;
                if ((int)sheetCellOn.size() != sheetCols * sheetRows)
                    sheetCellOn.assign((size_t)sheetCols * sheetRows, 1);
                sheetCellCursor = idx;
                sheetCellOn[(size_t)idx] = sheetCellOn[(size_t)idx] ? 0 : 1;
                return;
            }
        }
        return;
    }
    auto stepRow = [&](int rowIdx, int* field, int lo, int hi) {
        int y = 16 + rowIdx * 13;
        int dv = (rowIdx >= 2) ? 4 : 1; // sizes/margins/spacing step by 4
        if (pressDelta(SHEET_PX, y, sheetBw(), 11)) {
            *field = clampi(*field - dv, lo, hi);
            return true;
        }
        if (pressDelta(sheetPlusX(), y, sheetBw(), 11)) {
            *field = clampi(*field + dv, lo, hi);
            return true;
        }
        return false;
    };
    bool colsRowsChanged = false;
    if (stepRow(0, &sheetCols, 1, 32)) colsRowsChanged = true;
    if (stepRow(1, &sheetRows, 1, 32)) colsRowsChanged = true;
    stepRow(2, &sheetFW, 1, 1024);
    stepRow(3, &sheetFH, 1, 1024);
    stepRow(4, &sheetMargin, 0, 128);
    stepRow(5, &sheetSpacing, 0, 128);
    if (colsRowsChanged) {
        sheetCellOn.assign((size_t)sheetCols * sheetRows, 1);
        sheetCellCursor = 0;
        if (sheetImg.w > 0 && sheetCols > 0) sheetFW = sheetImg.w / sheetCols;
        if (sheetImg.h > 0 && sheetRows > 0) sheetFH = sheetImg.h / sheetRows;
        if (sheetFW < 1) sheetFW = 1;
        if (sheetFH < 1) sheetFH = 1;
    }
    if (!tDown) return;
    if (hit(SHEET_PX, 98, 46, 12)) {
        if ((int)sheetCellOn.size() != sheetCols * sheetRows)
            sheetCellOn.assign((size_t)sheetCols * sheetRows, 1);
        if (sheetCellCursor >= 0 && sheetCellCursor < (int)sheetCellOn.size())
            sheetCellOn[(size_t)sheetCellCursor] = sheetCellOn[(size_t)sheetCellCursor] ? 0 : 1;
        return;
    }
    if (hit(SHEET_PX + 48, 98, 46, 12)) {
        sheetCellOn.assign((size_t)sheetCols * sheetRows, 1);
        setStatus("All cells selected");
        return;
    }
    if (hit(SHEET_PX, 112, 46, 12)) { splitSheet(true); return; }
    if (hit(SHEET_PX + 48, 112, 46, 12)) { splitSheet(false); return; }
    if (hit(SHEET_PX, 126, 94, 12)) { sheetOpen = false; setStatus("Sheet editor closed"); return; }
}

} // namespace d2a
