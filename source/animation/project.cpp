// Project model: budgets, keyframe evaluation, hierarchy, compositing.
#include "model.h"
#include "drawing.h"
#include <math.h>
#include <string.h>
#include <algorithm>

namespace d2a {
namespace {

int cosT[360], sinT[360];
bool trigReady = false;
void initTrig() {
    if (trigReady) return;
    for (int i = 0; i < 360; ++i) {
        double a = (double)i * 3.14159265358979 / 180.0;
        cosT[i] = (int)lround(cos(a) * 256.0);
        sinT[i] = (int)lround(sin(a) * 256.0);
    }
    trigReady = true;
}
int normRot(int r) {
    r %= 360;
    if (r < 0) r += 360;
    return r;
}
int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
// Rotate (x,y) clockwise on screen: (1,0) --90deg--> (0,1).
void rotVec(int x, int y, int deg, int& ox, int& oy) {
    int c = cosT[normRot(deg)], s = sinT[normRot(deg)];
    ox = (x * c - y * s) / 256;
    oy = (x * s + y * c) / 256;
}
double easeT(int type, double t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    switch (type) {
        case 1: return t * t;                                  // ease in
        case 2: return 1.0 - (1.0 - t) * (1.0 - t);            // ease out
        case 3: return t < 0.5 ? 2.0 * t * t                   // ease in-out
                               : 1.0 - 2.0 * (1.0 - t) * (1.0 - t);
        default: return t;                                     // linear
    }
}
int lerpI(int a, int b, double t) { return (int)lround(a + (b - a) * t); }
int lerpRot(int a, int b, double t) {
    int d = normRot(b - a);
    if (d > 180) d -= 360;
    return normRot(a + (int)lround(d * t));
}
void keyToEval(const Keyframe& k, int image, EvalSprite& o) {
    o.image = image; o.x = k.x; o.y = k.y; o.rot = normRot(k.rot);
    o.scaleX = k.scaleX; o.scaleY = k.scaleY; o.opacity = k.opacity;
    o.anchorX = k.anchorX; o.anchorY = k.anchorY; o.parent = k.parent;
    o.visible = k.visible;
}

} // namespace

void Project::initEmpty(const std::string& nm) {
    name = nm.empty() ? "Untitled" : nm;
    fps = 12;
    layers.clear();
    LayerInfo bg; bg.name = "Background"; layers.push_back(bg);
    LayerInfo fg; fg.name = "Character";  layers.push_back(fg);
    frames.clear();
    Frame f;
    f.layers.assign(layers.size(), std::vector<uint16_t>());
    frames.push_back(f);
    images.clear();
    tracks.clear();
    onion = true; guides = false; loop = true;
    onionPrev = 1; onionNext = 1; onionAlpha = 64;
    brushSize = 2;
    const uint32_t def[8] = {0x000000, 0x804020, 0xFF8000, 0x40C040,
                             0x2080FF, 0xFF40C0, 0xE0C080, 0x606060};
    for (int i = 0; i < 8; ++i) customPalette[i] = def[i];
}

void Project::ensureInvariant() {
    for (size_t fi = 0; fi < frames.size(); ++fi)
        frames[fi].layers.resize(layers.size());
}

size_t Project::bitmapBytes() const {
    size_t n = 0;
    for (size_t f = 0; f < frames.size(); ++f)
        for (size_t l = 0; l < frames[f].layers.size(); ++l)
            n += frames[f].layers[l].size() * 2;
    return n;
}
size_t Project::imageBytes() const {
    size_t n = 0;
    for (size_t i = 0; i < images.size(); ++i) n += images[i].px.size() * 2;
    return n;
}

uint16_t* Project::bitmap(int f, int l, bool alloc) {
    if (f < 0 || l < 0 || f >= (int)frames.size() || l >= (int)layers.size()) return nullptr;
    ensureInvariant();
    std::vector<uint16_t>& v = frames[f].layers[l];
    if (v.empty()) {
        if (!alloc) return nullptr;
        size_t need = (size_t)CANVAS_W * CANVAS_H * 2;
        if (bitmapBytes() + need > BITMAP_BUDGET) return nullptr;
        v.assign((size_t)CANVAS_W * CANVAS_H, 0);
    }
    return v.data();
}
const uint16_t* Project::bitmapConst(int f, int l) const {
    if (f < 0 || l < 0 || f >= (int)frames.size() || l >= (int)layers.size()) return nullptr;
    if (l >= (int)frames[f].layers.size()) return nullptr;
    const std::vector<uint16_t>& v = frames[f].layers[l];
    return v.empty() ? nullptr : v.data();
}
bool Project::bitmapAllocated(int f, int l) const { return bitmapConst(f, l) != nullptr; }

KeyTrack* Project::trackForSlot(int slot) {
    for (size_t i = 0; i < tracks.size(); ++i)
        if (tracks[i].slot == slot) return &tracks[i];
    return nullptr;
}
const KeyTrack* Project::trackForSlot(int slot) const {
    for (size_t i = 0; i < tracks.size(); ++i)
        if (tracks[i].slot == slot) return &tracks[i];
    return nullptr;
}

bool evalTrack(const KeyTrack& tr, int frame, EvalSprite& out) {
    if (tr.keys.empty()) return false;
    const std::vector<Keyframe>& ks = tr.keys;
    if (frame <= ks.front().frame) { keyToEval(ks.front(), tr.image, out); return true; }
    if (frame >= ks.back().frame)  { keyToEval(ks.back(),  tr.image, out); return true; }
    for (size_t i = 0; i + 1 < ks.size(); ++i) {
        int f0 = ks[i].frame, f1 = ks[i + 1].frame;
        if (frame >= f0 && frame <= f1) {
            double t = (f1 == f0) ? 1.0 : (double)(frame - f0) / (double)(f1 - f0);
            t = easeT(ks[i].interp, t);
            const Keyframe& a = ks[i];
            const Keyframe& b = ks[i + 1];
            out.image = tr.image;
            out.x = lerpI(a.x, b.x, t);
            out.y = lerpI(a.y, b.y, t);
            out.rot = lerpRot(a.rot, b.rot, t);
            out.scaleX = lerpI(a.scaleX, b.scaleX, t);
            out.scaleY = lerpI(a.scaleY, b.scaleY, t);
            out.opacity = lerpI(a.opacity, b.opacity, t);
            out.anchorX = lerpI(a.anchorX, b.anchorX, t);
            out.anchorY = lerpI(a.anchorY, b.anchorY, t);
            out.parent = (t < 0.5) ? a.parent : b.parent;
            out.visible = (t < 0.5) ? a.visible : b.visible;
            return true;
        }
    }
    keyToEval(ks.back(), tr.image, out);
    return true;
}

std::vector<EvalSprite> buildSpriteList(const Project& p, int frame) {
    initTrig();
    std::vector<EvalSprite> list;
    if (frame < 0 || frame >= (int)p.frames.size()) return list;
    const Frame& fr = p.frames[frame];
    std::vector<char> slotUsed(p.tracks.size(), 0);
    for (size_t i = 0; i < fr.sprites.size(); ++i) {
        const KeyTrack* tr = p.trackForSlot((int)i);
        EvalSprite e;
        bool done = false;
        if (tr) {
            for (size_t t = 0; t < p.tracks.size(); ++t)
                if (&p.tracks[t] == tr) slotUsed[t] = 1;
            done = evalTrack(*tr, frame, e);
        }
        if (!done) {
            const SpriteInst& s = fr.sprites[i];
            e.image = s.image; e.x = s.x; e.y = s.y; e.rot = normRot(s.rot);
            e.scaleX = s.scaleX; e.scaleY = s.scaleY; e.opacity = s.opacity;
            e.anchorX = s.anchorX; e.anchorY = s.anchorY; e.parent = s.parent;
            e.visible = s.visible;
        }
        list.push_back(e);
    }
    // Tracks without a base instance on this frame contribute only inside
    // their keyed range (so a walk cycle does not haunt every frame).
    for (size_t t = 0; t < p.tracks.size(); ++t) {
        if (slotUsed[t] || p.tracks[t].keys.empty()) continue;
        const KeyTrack& tr = p.tracks[t];
        if (frame < tr.keys.front().frame || frame > tr.keys.back().frame) continue;
        EvalSprite e;
        if (evalTrack(tr, frame, e)) { e.parent = -1; list.push_back(e); }
    }
    // Resolve hierarchy: parent>=0 means x,y are an offset from the parent
    // anchor point; rotation/scale accumulate down the chain.
    std::vector<EvalSprite> res(list.size());
    std::vector<char> done(list.size(), 0);
    // iterative deepening over at most list.size() passes (chains are short)
    for (size_t pass = 0; pass < list.size() + 1; ++pass) {
        bool progress = false;
        for (size_t i = 0; i < list.size(); ++i) {
            if (done[i]) continue;
            EvalSprite s = list[i];
            int par = s.parent;
            if (par < 0 || par >= (int)list.size() || par == (int)i) {
                res[i] = s; done[i] = 1; progress = true;
            } else if (done[par]) {
                const EvalSprite& pr = res[par];
                int rx, ry;
                rotVec(s.x, s.y, pr.rot, rx, ry);
                s.x = pr.x + rx;
                s.y = pr.y + ry;
                s.rot = normRot(s.rot + pr.rot);
                s.scaleX = clampi(s.scaleX * pr.scaleX / 100, 1, 800);
                s.scaleY = clampi(s.scaleY * pr.scaleY / 100, 1, 800);
                s.parent = -1;
                res[i] = s; done[i] = 1; progress = true;
            }
        }
        if (!progress) break;
    }
    for (size_t i = 0; i < list.size(); ++i)
        if (!done[i]) res[i] = list[i]; // cycle in parents: fall back to local values
    return res;
}

void drawSpriteInto(uint16_t* canvas, int cw, int ch, const EvalSprite& s, const Project& p) {
    initTrig();
    if (!s.visible || s.image < 0 || s.image >= (int)p.images.size()) return;
    if (s.scaleX <= 0 || s.scaleY <= 0 || s.opacity <= 0) return;
    const ImageAsset& img = p.images[s.image];
    if (img.empty()) return;
    int ax = img.w * clampi(s.anchorX, 0, 100) / 100;
    int ay = img.h * clampi(s.anchorY, 0, 100) / 100;
    // bounding box of the rotated/scaled corners
    const int rel[4][2] = {{-ax, -ay}, {img.w - ax, -ay}, {-ax, img.h - ay}, {img.w - ax, img.h - ay}};
    int minX = 1 << 30, minY = 1 << 30, maxX = -(1 << 30), maxY = -(1 << 30);
    for (int i = 0; i < 4; ++i) {
        int sx = rel[i][0] * s.scaleX / 100;
        int sy = rel[i][1] * s.scaleY / 100;
        int rx, ry;
        rotVec(sx, sy, s.rot, rx, ry);
        int dx = s.x + rx, dy = s.y + ry;
        if (dx < minX) minX = dx; if (dx > maxX) maxX = dx;
        if (dy < minY) minY = dy; if (dy > maxY) maxY = dy;
    }
    if (minX < 0) minX = 0; if (minY < 0) minY = 0;
    if (maxX >= cw) maxX = cw - 1; if (maxY >= ch) maxY = ch - 1;
    int c = cosT[normRot(s.rot)], sn = sinT[normRot(s.rot)];
    for (int dyPix = minY; dyPix <= maxY; ++dyPix) {
        for (int dxPix = minX; dxPix <= maxX; ++dxPix) {
            int dx = dxPix - s.x, dy = dyPix - s.y;
            int srcRelX = (dx * c + dy * sn) * 100 / (256 * s.scaleX);
            int srcRelY = (-dx * sn + dy * c) * 100 / (256 * s.scaleY);
            int sx = ax + srcRelX, sy = ay + srcRelY;
            if (!((unsigned)sx < (unsigned)img.w && (unsigned)sy < (unsigned)img.h)) continue;
            uint16_t sp = img.px[(size_t)sy * img.w + sx];
            if ((sp & 0x8000) == 0) continue;
            uint16_t& dp = canvas[(size_t)dyPix * cw + dxPix];
            dp = blendOver(dp, sp, s.opacity);
        }
    }
}

void renderFrame(const Project& p, int frame, uint16_t* out) {
    memset(out, 0, (size_t)CANVAS_W * CANVAS_H * 2);
    if (frame < 0 || frame >= (int)p.frames.size()) return;
    for (size_t l = 0; l < p.layers.size(); ++l) {
        if (!p.layers[l].visible) continue;
        const uint16_t* bm = p.bitmapConst(frame, (int)l);
        if (!bm) continue;
        int op = p.layers[l].opacity;
        if (op >= 255) {
            for (int i = 0; i < CANVAS_W * CANVAS_H; ++i)
                if (bm[i] & 0x8000) out[i] = bm[i];
        } else {
            for (int i = 0; i < CANVAS_W * CANVAS_H; ++i)
                if (bm[i] & 0x8000) out[i] = blendOver(out[i], bm[i], op);
        }
    }
    std::vector<EvalSprite> sprites = buildSpriteList(p, frame);
    for (size_t i = 0; i < sprites.size(); ++i)
        drawSpriteInto(out, CANVAS_W, CANVAS_H, sprites[i], p);
}

} // namespace d2a
