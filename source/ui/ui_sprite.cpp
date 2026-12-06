// Sprite Animation Studio (parts, anchors, hierarchy) and Keys mode
// (keyframe tracks with linear/ease interpolation).
#include "app.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>

namespace d2a {
namespace {
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
std::string shortName(const std::string& s, size_t n) {
    return s.size() > n ? s.substr(0, n) : s;
}
const char* INTERP_NAMES[4] = {"LIN", "IN", "OUT", "INOUT"};
// stepper geometry shared by sprite/keys right columns (x=178, w=76)
const int PROP_X = 178, PROP_W = 76;
bool propMinusHit(const App& a, int y) { return a.pressDelta(PROP_X, y, 15, 11); }
bool propPlusHit(const App& a, int y) { return a.pressDelta(PROP_X + 61, y, 15, 11); }
void rotVecD(int x, int y, int deg, int& ox, int& oy) {
    double a = (double)deg * 3.14159265358979 / 180.0;
    ox = (int)lround(x * cos(a) - y * sin(a));
    oy = (int)lround(x * sin(a) + y * cos(a));
}
} // namespace

SpriteInst* App::selSprite() {
    if (curFrame < 0 || curFrame >= (int)proj.frames.size()) return nullptr;
    Frame& fr = proj.frames[curFrame];
    if (selSpriteIdx < 0 || selSpriteIdx >= (int)fr.sprites.size()) return nullptr;
    return &fr.sprites[selSpriteIdx];
}
const SpriteInst* App::selSprite() const {
    if (curFrame < 0 || curFrame >= (int)proj.frames.size()) return nullptr;
    const Frame& fr = proj.frames[curFrame];
    if (selSpriteIdx < 0 || selSpriteIdx >= (int)fr.sprites.size()) return nullptr;
    return &fr.sprites[selSpriteIdx];
}
void App::addSpriteFromSelectedImage() {
    if (proj.images.empty()) { setStatus("No images - import via FILE tab"); return; }
    Frame& fr = proj.frames[curFrame];
    if ((int)fr.sprites.size() >= MAX_SPRITES_PER_FRAME) { setStatus("Sprite limit on this frame"); return; }
    if (selImageIdx < 0 || selImageIdx >= (int)proj.images.size()) selImageIdx = 0;
    SpriteInst s;
    s.image = selImageIdx;
    s.x = 80 + (int)fr.sprites.size() * 4;
    s.y = 60 + (int)fr.sprites.size() * 4;
    fr.sprites.push_back(s);
    selSpriteIdx = (int)fr.sprites.size() - 1;
    dirty = true;
    setStatus("Part added - DRAG box bottom-left moves it");
}
void App::deleteSelectedSprite() {
    Frame& fr = proj.frames[curFrame];
    if (selSpriteIdx < 0 || selSpriteIdx >= (int)fr.sprites.size()) return;
    fr.sprites.erase(fr.sprites.begin() + selSpriteIdx);
    // keep tracks aligned with slots
    for (int t = (int)proj.tracks.size() - 1; t >= 0; --t) {
        if (proj.tracks[t].slot == selSpriteIdx) proj.tracks.erase(proj.tracks.begin() + t);
        else if (proj.tracks[t].slot > selSpriteIdx) proj.tracks[t].slot--;
    }
    if (selSpriteIdx >= (int)fr.sprites.size()) selSpriteIdx = (int)fr.sprites.size() - 1;
    dirty = true;
    setStatus("Part deleted");
}
void App::cycleSpriteParent(int /*dir*/) {
    SpriteInst* s = selSprite();
    if (!s) return;
    Frame& fr = proj.frames[curFrame];
    int n = (int)fr.sprites.size();
    int cur = s->parent;
    // resolved positions (for converting absolute <-> relative offsets)
    std::vector<EvalSprite> resolved = buildSpriteList(proj, curFrame);
    auto finalPos = [&](int slot, int& fx, int& fy, int& frot) {
        if (slot >= 0 && slot < (int)resolved.size()) {
            fx = resolved[slot].x; fy = resolved[slot].y; frot = resolved[slot].rot;
        } else { fx = 0; fy = 0; frot = 0; }
    };
    // find next candidate parent: -1, 0..n-1 excluding self
    int next = cur;
    for (int step = 1; step <= n; ++step) {
        int cand = cur + step;
        if (cand >= n) cand = -1 - (cand - n); // wrap: ... n-1, -1, 0 ...
        if (cand == selSpriteIdx) continue;
        if (cand < -1) cand = -1;
        next = cand;
        break;
    }
    if (next == cur) next = -1;
    if (cur >= 0) { // detach: offset -> absolute
        int fx, fy, fr2;
        finalPos(cur, fx, fy, fr2);
        int rx, ry;
        rotVecD(s->x, s->y, fr2, rx, ry);
        s->x = fx + rx; s->y = fy + ry;
    }
    s->parent = next;
    if (next >= 0) { // attach: absolute -> offset from parent anchor point
        int fx, fy, fr2;
        // NOTE: buildSpriteList was computed with the old parent; for a
        // previously unparented parent candidate its resolved pos is exact.
        finalPos(next, fx, fy, fr2);
        int rx, ry;
        rotVecD(s->x - fx, s->y - fy, -fr2, rx, ry);
        s->x = rx; s->y = ry;
    }
    dirty = true;
    setStatus(next < 0 ? "No parent" : "Parent = slot " + intStr(next));
}

Keyframe* App::keyAtCurrentFrame(KeyTrack& tr) {
    for (size_t i = 0; i < tr.keys.size(); ++i)
        if (tr.keys[i].frame == curFrame) return &tr.keys[i];
    return nullptr;
}
Keyframe* App::ensureKeyAtCurrentFrame(KeyTrack& tr, const EvalSprite& from) {
    Keyframe* ex = keyAtCurrentFrame(tr);
    if (ex) {
        ex->x = from.x; ex->y = from.y; ex->rot = from.rot;
        ex->scaleX = from.scaleX; ex->scaleY = from.scaleY; ex->opacity = from.opacity;
        ex->anchorX = from.anchorX; ex->anchorY = from.anchorY; ex->parent = from.parent;
        ex->visible = from.visible;
        return ex;
    }
    Keyframe k;
    k.frame = curFrame;
    k.x = from.x; k.y = from.y; k.rot = from.rot;
    k.scaleX = from.scaleX; k.scaleY = from.scaleY; k.opacity = from.opacity;
    k.anchorX = from.anchorX; k.anchorY = from.anchorY; k.parent = from.parent;
    k.visible = from.visible;
    size_t pos = 0;
    while (pos < tr.keys.size() && tr.keys[pos].frame < curFrame) ++pos;
    tr.keys.insert(tr.keys.begin() + (long)pos, k);
    return &tr.keys[pos];
}

namespace {
void drawPropSteppers(App& app, bool hasSel, const char* vals[8]) {
    for (int i = 0; i < 8; ++i) {
        int y = 23 + i * 13;
        app.stepper(PROP_X, y, PROP_W, 11, hasSel ? vals[i] : "---");
    }
}
} // namespace

// ---------------- SPRITE MODE ----------------
void App::drawSpriteMode() {
    drawText(bottom, 4, 16, "IMAGES", Palette::get(Palette::TEXT_DIM), 1);
    int imgCount = (int)proj.images.size();
    int firstImg = 0;
    if (imgCount > 7) {
        firstImg = selImageIdx - 3;
        if (firstImg < 0) firstImg = 0;
        if (firstImg > imgCount - 7) firstImg = imgCount - 7;
    }
    if (imgCount == 0) {
        drawText(bottom, 4, 28, "NONE", Palette::get(Palette::WARN), 1);
        drawText(bottom, 4, 38, "FILE TAB:", Palette::get(Palette::TEXT_DIM), 1);
        drawText(bottom, 4, 46, "IMPORT PNG", Palette::get(Palette::TEXT_DIM), 1);
    }
    for (int r = 0; r < 7 && firstImg + r < imgCount; ++r) {
        int idx = firstImg + r;
        int y = 26 + r * 13;
        uint16_t bg = (idx == selImageIdx) ? Palette::get(Palette::SEL) : Palette::get(Palette::PANEL_HI);
        bottom.rect(2, y, 93, y + 11, bg);
        bottom.frame(2, y, 93, y + 11, Palette::get(Palette::BORDER));
        char line[32];
        snprintf(line, sizeof(line), "%d:%s", idx, shortName(proj.images[idx].name, 11).c_str());
        drawText(bottom, 4, y + 2, line, Palette::get(Palette::TEXT), 1);
    }
    bottom.frame(2, 118, 93, 137, Palette::get(Palette::BORDER));
    drawText(bottom, 4, 121, "DRAG HERE:", Palette::get(Palette::TEXT_DIM), 1);
    drawText(bottom, 4, 130, "MOVE PART", Palette::get(Palette::TEXT_DIM), 1);

    drawText(bottom, 100, 16, ("PARTS F" + intStr(curFrame + 1)).c_str(), Palette::get(Palette::TEXT_DIM), 1);
    Frame& fr = proj.frames[curFrame];
    int firstPart = 0;
    if ((int)fr.sprites.size() > 6) {
        firstPart = selSpriteIdx - 2;
        if (firstPart < 0) firstPart = 0;
        if (firstPart > (int)fr.sprites.size() - 6) firstPart = (int)fr.sprites.size() - 6;
    }
    for (int r = 0; r < 6 && firstPart + r < (int)fr.sprites.size(); ++r) {
        int idx = firstPart + r;
        int y = 26 + r * 13;
        const SpriteInst& s = fr.sprites[idx];
        uint16_t bg = (idx == selSpriteIdx) ? Palette::get(Palette::SEL) : Palette::get(Palette::PANEL_HI);
        bottom.rect(98, y, 173, y + 11, bg);
        bottom.frame(98, y, 173, y + 11, Palette::get(Palette::BORDER));
        std::string nm = (s.image >= 0 && s.image < (int)proj.images.size())
                             ? shortName(proj.images[s.image].name, 8) : std::string("?");
        drawText(bottom, 100, y + 2, (intStr(idx) + ":" + nm).c_str(),
                 s.visible ? Palette::get(Palette::TEXT) : Palette::get(Palette::TEXT_DIM), 1);
    }
    btn(98, 106, 24, 12, "ADD", false, imgCount > 0);
    btn(124, 106, 24, 12, "DEL", false, selSpriteIdx >= 0);
    btn(150, 106, 24, 12, "DUP", false, selSpriteIdx >= 0);
    btn(98, 120, 76, 12, spriteStep == 1 ? "STEP x1" : "STEP x10", spriteStep == 10);

    const SpriteInst* s = selSprite();
    const char* vals[8];
    char buf[8][16];
    if (s) {
        snprintf(buf[0], 16, "X%d", s->x);
        snprintf(buf[1], 16, "Y%d", s->y);
        snprintf(buf[2], 16, "R%d", s->rot);
        snprintf(buf[3], 16, "SX%d", s->scaleX);
        snprintf(buf[4], 16, "SY%d", s->scaleY);
        snprintf(buf[5], 16, "O%d", s->opacity);
        snprintf(buf[6], 16, "AX%d", s->anchorX);
        snprintf(buf[7], 16, "AY%d", s->anchorY);
        for (int i = 0; i < 8; ++i) vals[i] = buf[i];
    }
    drawPropSteppers(*this, s != nullptr, vals);
    btn(PROP_X, 128, 36, 11, s && s->visible ? "VIS" : "HID", s && s->visible, s != nullptr);
    char pb[12];
    snprintf(pb, sizeof(pb), "PAR%d", s ? s->parent : -9);
    btn(PROP_X + 38, 128, 38, 11, pb, s && s->parent >= 0, s != nullptr);
}

void App::touchSpriteMode() {
    Frame& fr = proj.frames[curFrame];
    int imgCount = (int)proj.images.size();
    int firstImg = 0;
    if (imgCount > 7) {
        firstImg = selImageIdx - 3;
        if (firstImg < 0) firstImg = 0;
        if (firstImg > imgCount - 7) firstImg = imgCount - 7;
    }
    int firstPart = 0;
    if ((int)fr.sprites.size() > 6) {
        firstPart = selSpriteIdx - 2;
        if (firstPart < 0) firstPart = 0;
        if (firstPart > (int)fr.sprites.size() - 6) firstPart = (int)fr.sprites.size() - 6;
    }
    if (tDown) {
        for (int r = 0; r < 7 && firstImg + r < imgCount; ++r)
            if (hit(2, 26 + r * 13, 92, 12)) { selImageIdx = firstImg + r; return; }
        for (int r = 0; r < 6 && firstPart + r < (int)fr.sprites.size(); ++r)
            if (hit(98, 26 + r * 13, 76, 12)) { selSpriteIdx = firstPart + r; return; }
        if (hit(98, 106, 24, 12)) { addSpriteFromSelectedImage(); return; }
        if (hit(124, 106, 24, 12) && selSpriteIdx >= 0) { askConfirm(CONF_DELETE_SPRITE, "Delete selected part?"); return; }
        if (hit(150, 106, 24, 12) && selSpriteIdx >= 0) {
            if ((int)fr.sprites.size() >= MAX_SPRITES_PER_FRAME) { setStatus("Sprite limit"); return; }
            SpriteInst copyS = fr.sprites[selSpriteIdx];
            copyS.x += 6; copyS.y += 6; copyS.parent = -1;
            fr.sprites.insert(fr.sprites.begin() + selSpriteIdx + 1, copyS);
            ++selSpriteIdx;
            dirty = true;
            setStatus("Part duplicated");
            return;
        }
        if (hit(98, 120, 76, 12)) { spriteStep = (spriteStep == 1) ? 10 : 1; return; }
        if (hit(PROP_X, 128, 36, 11)) {
            SpriteInst* s = selSprite();
            if (s) { s->visible = !s->visible; dirty = true; }
            return;
        }
        if (hit(PROP_X + 38, 128, 38, 11)) { cycleSpriteParent(1); return; }
        // start drag in the DRAG box (bottom-left, clear of all controls);
        // once grabbed, the stylus may move anywhere on the workspace.
        if (selSprite() && tx >= 2 && tx < 174 && ty >= 118 && ty < 139) {
            spriteDragging = true;
            spriteDragPrevX = tx; spriteDragPrevY = ty;
            return;
        }
    }
    if (spriteDragging && tHeld) {
        SpriteInst* s = selSprite();
        if (s) {
            int dx = (tx * CANVAS_W / 256) - (spriteDragPrevX * CANVAS_W / 256);
            int dy = (ty * CANVAS_H / 192) - (spriteDragPrevY * CANVAS_H / 192);
            s->x += dx; s->y += dy;
            dirty = true;
        }
        spriteDragPrevX = tx; spriteDragPrevY = ty;
    }
    if (tUp) spriteDragging = false;

    SpriteInst* s = selSprite();
    if (!s) return;
    int stXY = spriteStep;
    int stRot = (spriteStep == 10) ? 15 : 1;
    int stSc = (spriteStep == 10) ? 5 : 1;
    int stOp = (spriteStep == 10) ? 16 : 1;
    int stAn = (spriteStep == 10) ? 10 : 1;
    auto applyRow = [&](int row, int delta, int lo, int hi, int* field) {
        if (delta == 0) return;
        *field = clampi(*field + delta, lo, hi);
        dirty = true;
    };
    // rows y = 23 + i*13
    if (propMinusHit(*this, 23)) applyRow(0, -stXY, -200, 360, &s->x);
    if (propPlusHit(*this, 23)) applyRow(0, stXY, -200, 360, &s->x);
    if (propMinusHit(*this, 36)) applyRow(1, -stXY, -200, 260, &s->y);
    if (propPlusHit(*this, 36)) applyRow(1, stXY, -200, 260, &s->y);
    if (propMinusHit(*this, 49)) { s->rot = ((s->rot - stRot) % 360 + 360) % 360; dirty = true; }
    if (propPlusHit(*this, 49)) { s->rot = (s->rot + stRot) % 360; dirty = true; }
    if (propMinusHit(*this, 62)) applyRow(3, -stSc, 1, 400, &s->scaleX);
    if (propPlusHit(*this, 62)) applyRow(3, stSc, 1, 400, &s->scaleX);
    if (propMinusHit(*this, 75)) applyRow(4, -stSc, 1, 400, &s->scaleY);
    if (propPlusHit(*this, 75)) applyRow(4, stSc, 1, 400, &s->scaleY);
    if (propMinusHit(*this, 88)) applyRow(5, -stOp, 0, 255, &s->opacity);
    if (propPlusHit(*this, 88)) applyRow(5, stOp, 0, 255, &s->opacity);
    if (propMinusHit(*this, 101)) applyRow(6, -stAn, 0, 100, &s->anchorX);
    if (propPlusHit(*this, 101)) applyRow(6, stAn, 0, 100, &s->anchorX);
    if (propMinusHit(*this, 114)) applyRow(7, -stAn, 0, 100, &s->anchorY);
    if (propPlusHit(*this, 114)) applyRow(7, stAn, 0, 100, &s->anchorY);
}

// ---------------- KEYS MODE ----------------
void App::drawKeysMode() {
    drawText(bottom, 4, 16, "TRACKS", Palette::get(Palette::TEXT_DIM), 1);
    for (int i = 0; i < (int)proj.tracks.size() && i < 7; ++i) {
        int y = 26 + i * 13;
        const KeyTrack& tr = proj.tracks[i];
        std::string nm = (tr.image >= 0 && tr.image < (int)proj.images.size())
                             ? shortName(proj.images[tr.image].name, 7) : std::string("?");
        uint16_t bg = (i == selTrackIdx) ? Palette::get(Palette::SEL) : Palette::get(Palette::PANEL_HI);
        bottom.rect(2, y, 93, y + 11, bg);
        bottom.frame(2, y, 93, y + 11, Palette::get(Palette::BORDER));
        drawText(bottom, 4, y + 2, (intStr(tr.slot) + ":" + nm + " k" + intStr((int)tr.keys.size())).c_str(),
                 Palette::get(Palette::TEXT), 1);
    }
    btn(2, 106, 44, 12, "NEW", false);
    btn(48, 106, 44, 12, "DEL", false, selTrackIdx >= 0);
    drawText(bottom, 4, 122, "NEW uses selected", Palette::get(Palette::TEXT_DIM), 1);
    drawText(bottom, 4, 130, "sprite slot (SPRT)", Palette::get(Palette::TEXT_DIM), 1);

    drawText(bottom, 100, 16, ("KEYS F" + intStr(curFrame + 1)).c_str(), Palette::get(Palette::TEXT_DIM), 1);
    if (selTrackIdx >= 0 && selTrackIdx < (int)proj.tracks.size()) {
        const KeyTrack& tr = proj.tracks[selTrackIdx];
        for (int i = 0; i < (int)tr.keys.size() && i < 6; ++i) {
            int y = 26 + i * 13;
            const Keyframe& k = tr.keys[i];
            uint16_t bg = (k.frame == curFrame) ? Palette::get(Palette::SEL) : Palette::get(Palette::PANEL_HI);
            bottom.rect(98, y, 173, y + 11, bg);
            bottom.frame(98, y, 173, y + 11, Palette::get(Palette::BORDER));
            drawText(bottom, 100, y + 2, ("F" + intStr(k.frame + 1) + " " + INTERP_NAMES[k.interp]).c_str(),
                     Palette::get(Palette::TEXT), 1);
        }
    }
    btn(98, 106, 36, 12, "ADDKEY", false, selTrackIdx >= 0);
    btn(136, 106, 38, 12, "DELKEY", false, selTrackIdx >= 0);
    KeyTrack* trp = (selTrackIdx >= 0 && selTrackIdx < (int)proj.tracks.size()) ? &proj.tracks[selTrackIdx] : nullptr;
    Keyframe* kk = trp ? keyAtCurrentFrame(*trp) : nullptr;
    char ib[20];
    snprintf(ib, sizeof(ib), "INTERP:%s", kk ? INTERP_NAMES[kk->interp] : "-");
    btn(98, 120, 76, 12, ib, false, kk != nullptr);

    const char* vals[8];
    char buf[8][16];
    bool has = false;
    if (kk) {
        has = true;
        snprintf(buf[0], 16, "X%d", kk->x);
        snprintf(buf[1], 16, "Y%d", kk->y);
        snprintf(buf[2], 16, "R%d", kk->rot);
        snprintf(buf[3], 16, "SX%d", kk->scaleX);
        snprintf(buf[4], 16, "SY%d", kk->scaleY);
        snprintf(buf[5], 16, "O%d", kk->opacity);
        snprintf(buf[6], 16, "AX%d", kk->anchorX);
        snprintf(buf[7], 16, "AY%d", kk->anchorY);
        for (int i = 0; i < 8; ++i) vals[i] = buf[i];
        btn(PROP_X, 128, 36, 11, kk->visible ? "VIS" : "HID", kk->visible, true);
        char pb[12];
        snprintf(pb, sizeof(pb), "PAR%d", kk->parent);
        btn(PROP_X + 38, 128, 38, 11, pb, kk->parent >= 0, true);
    } else {
        btn(PROP_X, 128, 36, 11, "HID", false, false);
        btn(PROP_X + 38, 128, 38, 11, "PAR-", false, false);
    }
    drawPropSteppers(*this, has, vals);
    if (!has) drawText(bottom, PROP_X, 128 - 9, "ADDKEY FIRST", Palette::get(Palette::WARN), 1);
}

void App::touchKeysMode() {
    if (tDown) {
        for (int i = 0; i < (int)proj.tracks.size() && i < 7; ++i)
            if (hit(2, 26 + i * 13, 92, 12)) { selTrackIdx = i; return; }
        if (hit(2, 106, 44, 12)) { // NEW track from selected sprite slot
            Frame& fr = proj.frames[curFrame];
            int slot = selSpriteIdx;
            if (slot < 0 || slot >= (int)fr.sprites.size()) slot = fr.sprites.empty() ? -1 : 0;
            if (slot < 0) { setStatus("Add a part first (SPRT tab)"); return; }
            if (proj.trackForSlot(slot)) {
                for (size_t t = 0; t < proj.tracks.size(); ++t)
                    if (proj.tracks[t].slot == slot) selTrackIdx = (int)t;
                setStatus("Track exists for slot " + intStr(slot));
                return;
            }
            if ((int)proj.tracks.size() >= MAX_TRACKS) { setStatus("Track limit (16)"); return; }
            KeyTrack tr;
            tr.slot = slot;
            tr.image = fr.sprites[slot].image;
            proj.tracks.push_back(tr);
            selTrackIdx = (int)proj.tracks.size() - 1;
            dirty = true;
            setStatus("Track created - ADDKEY at frame " + intStr(curFrame + 1));
            return;
        }
        if (hit(48, 106, 44, 12) && selTrackIdx >= 0) {
            askConfirm(CONF_DELETE_TRACK, "Delete selected track?");
            return;
        }
        if (selTrackIdx >= 0 && selTrackIdx < (int)proj.tracks.size()) {
            KeyTrack& tr = proj.tracks[selTrackIdx];
            if (hit(98, 106, 36, 12)) { // ADDKEY
                primaryAction(); // shared logic (mode is KEYS here)
                return;
            }
            if (hit(136, 106, 38, 12)) { // DELKEY
                for (size_t i = 0; i < tr.keys.size(); ++i)
                    if (tr.keys[i].frame == curFrame) {
                        tr.keys.erase(tr.keys.begin() + (long)i);
                        dirty = true;
                        setStatus("Key deleted");
                        break;
                    }
                return;
            }
            Keyframe* kk = keyAtCurrentFrame(tr);
            if (hit(98, 120, 76, 12) && kk) {
                kk->interp = (kk->interp + 1) % 4;
                dirty = true;
                setStatus(std::string("Interp to next: ") + INTERP_NAMES[kk->interp]);
                return;
            }
            for (int i = 0; i < (int)tr.keys.size() && i < 6; ++i)
                if (hit(98, 26 + i * 13, 76, 12)) { curFrame = tr.keys[i].frame; return; }
            if (hit(PROP_X, 128, 36, 11) && kk) { kk->visible = !kk->visible; dirty = true; return; }
            if (!kk) {
                // any stepper touch without a key: hint once via status
                for (int r = 0; r < 8; ++r)
                    if (propMinusHit(*this, 23 + r * 13) || propPlusHit(*this, 23 + r * 13)) {
                        setStatus("Press ADDKEY first");
                        return;
                    }
            }
        }
    }
    if (selTrackIdx < 0 || selTrackIdx >= (int)proj.tracks.size()) return;
    KeyTrack& tr = proj.tracks[selTrackIdx];
    Keyframe* kk = keyAtCurrentFrame(tr);
    if (!kk) return;
    int stXY = spriteStep;
    int stRot = (spriteStep == 10) ? 15 : 1;
    int stSc = (spriteStep == 10) ? 5 : 1;
    int stOp = (spriteStep == 10) ? 16 : 1;
    int stAn = (spriteStep == 10) ? 10 : 1;
    auto row = [&](int y, int delta, int lo, int hi, int* f) {
        if (delta) { *f = clampi(*f + delta, lo, hi); dirty = true; }
    };
    if (propMinusHit(*this, 23)) row(23, -stXY, -200, 360, &kk->x);
    if (propPlusHit(*this, 23)) row(23, stXY, -200, 360, &kk->x);
    if (propMinusHit(*this, 36)) row(36, -stXY, -200, 260, &kk->y);
    if (propPlusHit(*this, 36)) row(36, stXY, -200, 260, &kk->y);
    if (propMinusHit(*this, 49)) { kk->rot = ((kk->rot - stRot) % 360 + 360) % 360; dirty = true; }
    if (propPlusHit(*this, 49)) { kk->rot = (kk->rot + stRot) % 360; dirty = true; }
    if (propMinusHit(*this, 62)) row(62, -stSc, 1, 400, &kk->scaleX);
    if (propPlusHit(*this, 62)) row(62, stSc, 1, 400, &kk->scaleX);
    if (propMinusHit(*this, 75)) row(75, -stSc, 1, 400, &kk->scaleY);
    if (propPlusHit(*this, 75)) row(75, stSc, 1, 400, &kk->scaleY);
    if (propMinusHit(*this, 88)) row(88, -stOp, 0, 255, &kk->opacity);
    if (propPlusHit(*this, 88)) row(88, stOp, 0, 255, &kk->opacity);
    if (propMinusHit(*this, 101)) row(101, -stAn, 0, 100, &kk->anchorX);
    if (propPlusHit(*this, 101)) row(101, stAn, 0, 100, &kk->anchorX);
    if (propMinusHit(*this, 114)) row(114, -stAn, 0, 100, &kk->anchorY);
    if (propPlusHit(*this, 114)) row(114, stAn, 0, 100, &kk->anchorY);
}

} // namespace d2a
