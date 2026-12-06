#pragma once
// Disney 2D Animation Studio - core data model.
// Canvas pixels are RGB5551: bit15 = alpha(1 = present), bits0-4 R, 5-9 G, 10-14 B.
// A fully transparent pixel is 0x0000. See documentation/FORMAT_D2A.md.
#include <nds.h>
#include <cstdint>
#include <string>
#include <vector>

namespace d2a {

static const int CANVAS_W   = 160;
static const int CANVAS_H   = 120;
static const int MAX_FRAMES = 64;
static const int MAX_LAYERS = 4;
static const int MAX_IMAGES = 48;
static const int MAX_SPRITES_PER_FRAME = 16;
static const int MAX_TRACKS = 16;
static const int MAX_KEYS_PER_TRACK = 64;
// Memory budgets (bytes). Deliberately sized for the DS-mode ~4 MB main RAM
// so the same .nds is safe launched in DS mode as well as DSi mode.
static const size_t BITMAP_BUDGET   = 2400000;
static const size_t IMAGE_BUDGET    = 1200000;
static const size_t MAX_CLIPBOARD_PX = 160 * 120;

inline uint16_t packRGB(int r8, int g8, int b8) {
    if (r8 < 0) r8 = 0; if (r8 > 255) r8 = 255;
    if (g8 < 0) g8 = 0; if (g8 > 255) g8 = 255;
    if (b8 < 0) b8 = 0; if (b8 > 255) b8 = 255;
    return (uint16_t)(0x8000 | ((r8 >> 3) & 31) | (((g8 >> 3) & 31) << 5) | (((b8 >> 3) & 31) << 10));
}
inline void unpackRGB(uint16_t c, int& r, int& g, int& b) {
    int r5 = c & 31, g5 = (c >> 5) & 31, b5 = (c >> 10) & 31;
    r = (r5 << 3) | (r5 >> 2);
    g = (g5 << 3) | (g5 >> 2);
    b = (b5 << 3) | (b5 >> 2);
}

struct ImageAsset {
    std::string name = "image";
    int w = 0, h = 0;
    int origW = 0, origH = 0;      // dimensions before any down-scaling
    std::vector<uint16_t> px;      // RGB5551, w*h
    bool empty() const { return w <= 0 || h <= 0 || px.empty(); }
};

struct SpriteInst {
    int image   = -1;              // index into Project::images
    int x = 80, y = 60;            // canvas position of the anchor point
    int rot     = 0;               // degrees, clockwise on screen
    int scaleX  = 100, scaleY = 100; // percent
    int opacity = 255;             // 0..255
    int anchorX = 50, anchorY = 50;  // percent of image size (pivot)
    int parent  = -1;              // slot index in same frame, -1 = none
    bool visible = true;
};

struct Keyframe {
    int frame = 0;
    int x = 0, y = 0, rot = 0, scaleX = 100, scaleY = 100, opacity = 255;
    int anchorX = 50, anchorY = 50, parent = -1;
    bool visible = true;
    int interp = 0; // interpolation TO THE NEXT key: 0 lin, 1 in, 2 out, 3 in-out
};

struct KeyTrack {
    int slot  = 0;   // sprite slot this track drives (see README/docs)
    int image = -1;  // image index
    std::vector<Keyframe> keys; // sorted by frame
};

struct LayerInfo {
    std::string name = "Layer";
    bool visible = true;
    bool locked = false;
    int opacity = 255; // 0..255
};

struct Frame {
    // layers[l] is empty (transparent, unallocated) or CANVAS_W*CANVAS_H.
    std::vector<std::vector<uint16_t>> layers;
    std::vector<SpriteInst> sprites;
    int duration = 1; // in "fps units": shown for duration/fps seconds
};

struct EvalSprite {
    int image = -1, x = 0, y = 0, rot = 0, scaleX = 100, scaleY = 100;
    int opacity = 255, anchorX = 50, anchorY = 50, parent = -1;
    bool visible = true;
};

struct Project {
    std::string name = "Untitled";
    int fps = 12;
    std::vector<LayerInfo> layers;
    std::vector<Frame> frames;
    std::vector<ImageAsset> images;
    std::vector<KeyTrack> tracks;
    // settings
    bool onion = true, guides = false, loop = true;
    int onionPrev = 1, onionNext = 1, onionAlpha = 64; // alpha 0..255 scaled in UI %
    uint32_t customPalette[8] = {0};
    int brushSize = 2;

    void initEmpty(const std::string& nm);
    void ensureInvariant(); // every frame has layers.size() bitmap slots
    size_t bitmapBytes() const;
    size_t imageBytes() const;
    // Returns pointer to frame/layer bitmap, allocating zeroed storage when
    // alloc=true and the memory budget allows it (nullptr otherwise).
    uint16_t* bitmap(int f, int l, bool alloc);
    const uint16_t* bitmapConst(int f, int l) const;
    bool bitmapAllocated(int f, int l) const;
    KeyTrack* trackForSlot(int slot);
    const KeyTrack* trackForSlot(int slot) const;
};

// Evaluate a track at a frame (holds first/last key outside the key range).
bool evalTrack(const KeyTrack& tr, int frame, EvalSprite& out);
// Final sprite list for a frame: tracks drive their slot, hierarchy resolved.
std::vector<EvalSprite> buildSpriteList(const Project& p, int frame);
// Composite one frame (layers bottom->top, then sprites) into out[160*120].
void renderFrame(const Project& p, int frame, uint16_t* out);
void drawSpriteInto(uint16_t* canvas, int cw, int ch, const EvalSprite& s, const Project& p);

} // namespace d2a
