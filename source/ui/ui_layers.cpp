// Layers mode: stack list (top layer first), visibility/lock/opacity,
// add, delete, duplicate, reorder, rename, clear frame content.
#include "app.h"
#include <stdio.h>
#include <string.h>

namespace d2a {
namespace {
const int OP_VALUES[4] = {255, 192, 128, 64};
int opacityIndex(int op) {
    for (int i = 0; i < 4; ++i) if (OP_VALUES[i] == op) return i;
    return 0;
}
} // namespace

void App::drawLayersMode() {
    drawText(bottom, 4, 17, "LAYERS - TOP FIRST", Palette::get(Palette::TEXT_DIM), 1);
    int rows = (int)proj.layers.size();
    for (int r = 0; r < rows; ++r) {
        int li = rows - 1 - r; // topmost drawn first
        int y = 27 + r * 23;
        const LayerInfo& L = proj.layers[li];
        uint16_t bg = (li == curLayer) ? Palette::get(Palette::SEL) : Palette::get(Palette::PANEL_HI);
        bottom.rect(2, y, 253, y + 20, bg);
        bottom.frame(2, y, 253, y + 20,
                     li == curLayer ? Palette::get(Palette::ACCENT) : Palette::get(Palette::BORDER));
        std::string nm = L.name.size() > 16 ? L.name.substr(0, 16) : L.name;
        drawText(bottom, 6, y + 3, ("L" + intStr(li + 1) + " ").c_str(), Palette::get(Palette::ACCENT), 1);
        drawText(bottom, 24, y + 3, nm.c_str(), Palette::get(Palette::TEXT), 1);
        char ob[10];
        snprintf(ob, sizeof(ob), "%d%%", L.opacity * 100 / 255);
        drawText(bottom, 6, y + 13, ob, Palette::get(Palette::TEXT_DIM), 1);
        segBtn(126, y + 3, 36, 15, L.visible ? "VIS" : "HID", L.visible);
        segBtn(165, y + 3, 36, 15, L.locked ? "LOCK" : "OPEN", L.locked);
        segBtn(204, y + 3, 42, 15, "OPA", false);
    }
    const int BY = 121;
    btn(2, BY, 35, 15, "ADD", false, (int)proj.layers.size() < MAX_LAYERS);
    btn(39, BY, 35, 15, "DEL", false, proj.layers.size() > 1);
    btn(76, BY, 35, 15, "DUP", false, (int)proj.layers.size() < MAX_LAYERS);
    btn(113, BY, 35, 15, "UP", false, curLayer + 1 < (int)proj.layers.size());
    btn(150, BY, 35, 15, "DN", false, curLayer > 0);
    btn(187, BY, 35, 15, "REN");
    btn(224, BY, 30, 15, "CLR");
}

void App::touchLayersMode() {
    if (!tDown) return;
    int rows = (int)proj.layers.size();
    for (int r = 0; r < rows; ++r) {
        int li = rows - 1 - r;
        int y = 27 + r * 23;
        if (hit(126, y + 3, 36, 15)) { proj.layers[li].visible = !proj.layers[li].visible; dirty = true; return; }
        if (hit(165, y + 3, 36, 15)) { proj.layers[li].locked = !proj.layers[li].locked; dirty = true; return; }
        if (hit(204, y + 3, 42, 15)) {
            int idx = (opacityIndex(proj.layers[li].opacity) + 1) % 4;
            proj.layers[li].opacity = OP_VALUES[idx];
            dirty = true;
            return;
        }
        if (hit(2, y, 124, 21)) { curLayer = li; return; }
    }
    const int BY = 121;
    if (hit(2, BY, 35, 15)) { // ADD
        if ((int)proj.layers.size() >= MAX_LAYERS) { setStatus("Layer limit (4)"); return; }
        LayerInfo L;
        L.name = "Layer" + intStr((int)proj.layers.size() + 1);
        proj.layers.push_back(L);
        proj.ensureInvariant();
        curLayer = (int)proj.layers.size() - 1;
        dirty = true;
        setStatus("Layer added");
        return;
    }
    if (hit(39, BY, 35, 15)) {
        if (proj.layers.size() <= 1) { setStatus("Keep at least one layer"); return; }
        askConfirm(CONF_DELETE_LAYER, "Delete this layer (all frames)?");
        return;
    }
    if (hit(76, BY, 35, 15)) { // DUP
        if ((int)proj.layers.size() >= MAX_LAYERS) { setStatus("Layer limit (4)"); return; }
        LayerInfo copyL = proj.layers[curLayer];
        copyL.name = (copyL.name + " copy");
        if (copyL.name.size() > 24) copyL.name = copyL.name.substr(0, 24);
        proj.layers.insert(proj.layers.begin() + curLayer + 1, copyL);
        for (size_t f = 0; f < proj.frames.size(); ++f) {
            Frame& fr = proj.frames[f];
            std::vector<uint16_t> emptyVec;
            const uint16_t* src = (curLayer < (int)fr.layers.size()) ? fr.layers[curLayer].data() : nullptr;
            bool has = curLayer < (int)fr.layers.size() && !fr.layers[curLayer].empty();
            if (has) emptyVec.assign(src, src + (size_t)CANVAS_W * CANVAS_H);
            fr.layers.insert(fr.layers.begin() + curLayer + 1, emptyVec);
        }
        ++curLayer;
        dirty = true;
        setStatus("Layer duplicated");
        return;
    }
    if (hit(113, BY, 35, 15) && curLayer + 1 < (int)proj.layers.size()) { // UP
        std::swap(proj.layers[curLayer], proj.layers[curLayer + 1]);
        for (size_t f = 0; f < proj.frames.size(); ++f)
            std::swap(proj.frames[f].layers[curLayer], proj.frames[f].layers[curLayer + 1]);
        ++curLayer;
        dirty = true;
        return;
    }
    if (hit(150, BY, 35, 15) && curLayer > 0) { // DN
        std::swap(proj.layers[curLayer], proj.layers[curLayer - 1]);
        for (size_t f = 0; f < proj.frames.size(); ++f)
            std::swap(proj.frames[f].layers[curLayer], proj.frames[f].layers[curLayer - 1]);
        --curLayer;
        dirty = true;
        return;
    }
    if (hit(187, BY, 35, 15)) {
        openKeyboard(KB_LAYER_RENAME, proj.layers[curLayer].name);
        return;
    }
    if (hit(224, BY, 30, 15)) {
        askConfirm(CONF_CLEAR_LAYER, "Clear this layer frame?");
        return;
    }
}

} // namespace d2a
