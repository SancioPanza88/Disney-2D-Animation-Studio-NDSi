#include "projectio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <utility>

namespace d2a {
namespace {

// Streaming writer: bytes go straight to the SD file while the running
// checksum is accumulated, so saving never duplicates the whole project
// in RAM.
struct Writer {
    FILE* f = nullptr;
    uint32_t sum = 0;
    bool ok = true;
    void u8(uint32_t v) {
        if (fputc((int)(v & 255), f) == EOF) ok = false;
        sum += (v & 255);
    }
    void u16(uint32_t v) { u8(v); u8(v >> 8); }
    void u32(uint32_t v) { u8(v); u8(v >> 8); u8(v >> 16); u8(v >> 24); }
    void i32(int32_t v) { u32((uint32_t)v); }
    void u32raw(uint32_t v) { // trailer checksum: not part of the sum
        if (fputc((int)(v & 255), f) == EOF) ok = false;
        if (fputc((int)((v >> 8) & 255), f) == EOF) ok = false;
        if (fputc((int)((v >> 16) & 255), f) == EOF) ok = false;
        if (fputc((int)((v >> 24) & 255), f) == EOF) ok = false;
    }
    void str(const std::string& s) {
        size_t n = s.size();
        if (n > 250) n = 250;
        u16((uint32_t)n);
        for (size_t i = 0; i < n; ++i) u8((uint8_t)s[i]);
    }
    void pixels(const std::vector<uint16_t>& px) {
        for (size_t i = 0; i < px.size(); ++i) u16(px[i]);
    }
};

struct Reader {
    const uint8_t* d = nullptr;
    size_t n = 0, pos = 0;
    bool ok = true;
    uint32_t u8() {
        if (pos + 1 > n) { ok = false; return 0; }
        return d[pos++];
    }
    uint32_t u16() { uint32_t a = u8(), b = u8(); return a | (b << 8); }
    uint32_t u32() { uint32_t a = u16(), b = u16(); return a | (b << 16); }
    int32_t i32() { return (int32_t)u32(); }
    std::string str() {
        uint32_t len = u16();
        if (len > 250 || pos + len > n) { ok = false; return std::string(); }
        std::string s((const char*)&d[pos], len);
        pos += len;
        return s;
    }
    bool pixels(std::vector<uint16_t>& out, size_t count) {
        if (pos + count * 2 > n) { ok = false; return false; }
        out.resize(count);
        for (size_t i = 0; i < count; ++i) {
            out[i] = (uint16_t)(d[pos] | (d[pos + 1] << 8));
            pos += 2;
        }
        return true;
    }
};

int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

} // namespace

bool saveProjectFile(const Project& p, const char* path, std::string& err) {
    FILE* fp = fopen(path, "wb");
    if (!fp) { err = "cannot create project file"; return false; }
    Writer w;
    w.f = fp;
    const char magic[4] = {'D', '2', 'A', '1'};
    for (int i = 0; i < 4; ++i) w.u8((uint8_t)magic[i]);
    w.u32(1);                        // version
    w.u32((uint32_t)CANVAS_W);
    w.u32((uint32_t)CANVAS_H);
    w.u32((uint32_t)p.fps);
    w.u32((uint32_t)p.frames.size());
    w.u32((uint32_t)p.layers.size());
    w.u32((uint32_t)p.images.size());
    w.u32((uint32_t)p.tracks.size());
    uint32_t flags = (p.onion ? 1u : 0u) | (p.guides ? 2u : 0u) | (p.loop ? 4u : 0u);
    w.u32(flags);
    w.i32(p.onionPrev);
    w.i32(p.onionNext);
    w.i32(p.onionAlpha);
    w.u32((uint32_t)p.brushSize);
    char nameBuf[24];
    memset(nameBuf, 0, sizeof(nameBuf));
    memcpy(nameBuf, p.name.c_str(), p.name.size() < 23 ? p.name.size() : 23);
    for (int i = 0; i < 24; ++i) w.u8((uint8_t)nameBuf[i]);
    for (int i = 0; i < 8; ++i) w.u32(p.customPalette[i]);

    for (size_t li = 0; li < p.layers.size(); ++li) {
        const LayerInfo& L = p.layers[li];
        w.str(L.name);
        w.u32(L.visible ? 1 : 0);
        w.u32(L.locked ? 1 : 0);
        w.u32((uint32_t)L.opacity);
    }
    for (size_t fi = 0; fi < p.frames.size(); ++fi) {
        const Frame& f = p.frames[fi];
        w.u32((uint32_t)f.duration);
        for (size_t li = 0; li < p.layers.size(); ++li) {
            const uint16_t* bm = p.bitmapConst((int)fi, (int)li);
            if (!bm) { w.u32(0); continue; }
            w.u32((uint32_t)CANVAS_W * CANVAS_H * 2);
            for (int i = 0; i < CANVAS_W * CANVAS_H; ++i) w.u16(bm[i]);
        }
        w.u32((uint32_t)f.sprites.size());
        for (size_t si = 0; si < f.sprites.size(); ++si) {
            const SpriteInst& s = f.sprites[si];
            w.i32(s.image); w.i32(s.x); w.i32(s.y); w.i32(s.rot);
            w.i32(s.scaleX); w.i32(s.scaleY); w.i32(s.opacity);
            w.i32(s.anchorX); w.i32(s.anchorY); w.i32(s.parent);
            w.i32(s.visible ? 1 : 0);
        }
    }
    for (size_t ii = 0; ii < p.images.size(); ++ii) {
        const ImageAsset& im = p.images[ii];
        w.str(im.name);
        w.u32((uint32_t)im.w); w.u32((uint32_t)im.h);
        w.u32((uint32_t)im.origW); w.u32((uint32_t)im.origH);
        w.u32((uint32_t)(im.px.size() * 2));
        w.pixels(im.px);
    }
    for (size_t ti = 0; ti < p.tracks.size(); ++ti) {
        const KeyTrack& t = p.tracks[ti];
        w.i32(t.slot); w.i32(t.image);
        w.u32((uint32_t)t.keys.size());
        for (size_t ki = 0; ki < t.keys.size(); ++ki) {
            const Keyframe& k = t.keys[ki];
            w.i32(k.frame); w.i32(k.x); w.i32(k.y); w.i32(k.rot);
            w.i32(k.scaleX); w.i32(k.scaleY); w.i32(k.opacity);
            w.i32(k.anchorX); w.i32(k.anchorY); w.i32(k.parent);
            w.i32(k.visible ? 1 : 0); w.i32(k.interp);
        }
    }
    w.u32raw(w.sum);
    fclose(fp);
    if (!w.ok) { err = "project write failed (SD full?)"; return false; }
    return true;
}

bool loadProjectFile(Project& out, const char* path, std::string& err, bool& checksumWarned) {
    checksumWarned = false;
    FILE* fp = fopen(path, "rb");
    if (!fp) { err = "cannot open project file"; return false; }
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); err = "seek failed"; return false; }
    long sz = ftell(fp);
    if (sz < 116 || sz > 6 * 1024 * 1024) { fclose(fp); err = "project file size out of range"; return false; }
    fseek(fp, 0, SEEK_SET);
    std::vector<uint8_t> buf((size_t)sz);
    if (fread(buf.data(), 1, (size_t)sz, fp) != (size_t)sz) { fclose(fp); err = "project read failed"; return false; }
    fclose(fp);

    uint32_t stored = (uint32_t)buf[sz - 4] | ((uint32_t)buf[sz - 3] << 8) |
                      ((uint32_t)buf[sz - 2] << 16) | ((uint32_t)buf[sz - 1] << 24);
    uint32_t sum = 0;
    for (long i = 0; i < sz - 4; ++i) sum += buf[(size_t)i];
    if (sum != stored) checksumWarned = true;

    Reader r;
    r.d = buf.data(); r.n = (size_t)(sz - 4); r.pos = 0;
    char magic[4];
    for (int i = 0; i < 4; ++i) magic[i] = (char)r.u8();
    if (memcmp(magic, "D2A1", 4) != 0) { err = "not a .d2a project"; return false; }
    uint32_t version = r.u32();
    if (version != 1) { err = "unsupported .d2a version"; return false; }
    uint32_t cw = r.u32(), ch = r.u32();
    if (cw != (uint32_t)CANVAS_W || ch != (uint32_t)CANVAS_H) {
        err = "project canvas size not supported by this build";
        return false;
    }
    uint32_t fps = r.u32();
    uint32_t frameCount = r.u32(), layerCount = r.u32();
    uint32_t imageCount = r.u32(), trackCount = r.u32();
    if (fps < 1 || fps > 240 || frameCount < 1 || frameCount > (uint32_t)MAX_FRAMES ||
        layerCount < 1 || layerCount > (uint32_t)MAX_LAYERS ||
        imageCount > (uint32_t)MAX_IMAGES || trackCount > (uint32_t)MAX_TRACKS) {
        err = "project counts out of range";
        return false;
    }
    uint32_t flags = r.u32();
    Project tmp;
    tmp.onion = (flags & 1) != 0;
    tmp.guides = (flags & 2) != 0;
    tmp.loop = (flags & 4) != 0;
    tmp.onionPrev = clampInt(r.i32(), 0, 8);
    tmp.onionNext = clampInt(r.i32(), 0, 8);
    tmp.onionAlpha = clampInt(r.i32(), 0, 255);
    tmp.brushSize = clampInt((int)r.u32(), 1, 12);
    tmp.fps = (int)fps;
    char nameBuf[25];
    for (int i = 0; i < 24; ++i) nameBuf[i] = (char)r.u8();
    nameBuf[24] = 0;
    tmp.name = nameBuf;
    if (tmp.name.empty()) tmp.name = "Untitled";
    for (int i = 0; i < 8; ++i) tmp.customPalette[i] = r.u32();

    tmp.layers.clear();
    for (uint32_t li = 0; li < layerCount; ++li) {
        LayerInfo L;
        L.name = r.str();
        L.visible = r.u32() != 0;
        L.locked = r.u32() != 0;
        L.opacity = clampInt((int)r.u32(), 0, 255);
        tmp.layers.push_back(L);
    }
    tmp.frames.clear();
    for (uint32_t fi = 0; fi < frameCount; ++fi) {
        Frame f;
        f.duration = clampInt((int)r.u32(), 1, 99);
        f.layers.resize(layerCount);
        for (uint32_t li = 0; li < layerCount; ++li) {
            uint32_t byteSize = r.u32();
            if (byteSize == 0) continue;
            if (byteSize != (uint32_t)CANVAS_W * CANVAS_H * 2) { err = "corrupt bitmap size in project"; return false; }
            if (!r.pixels(f.layers[li], (size_t)CANVAS_W * CANVAS_H)) { err = "truncated project"; return false; }
        }
        uint32_t spriteCount = r.u32();
        if (spriteCount > (uint32_t)MAX_SPRITES_PER_FRAME) { err = "too many sprites in project"; return false; }
        for (uint32_t si = 0; si < spriteCount; ++si) {
            SpriteInst s;
            s.image = r.i32(); s.x = r.i32(); s.y = r.i32(); s.rot = r.i32();
            s.scaleX = clampInt(r.i32(), 1, 800); s.scaleY = clampInt(r.i32(), 1, 800);
            s.opacity = clampInt(r.i32(), 0, 255);
            s.anchorX = clampInt(r.i32(), 0, 100); s.anchorY = clampInt(r.i32(), 0, 100);
            s.parent = r.i32();
            s.visible = r.i32() != 0;
            f.sprites.push_back(s);
        }
        tmp.frames.push_back(f);
        if (!r.ok) { err = "truncated project"; return false; }
    }
    tmp.images.clear();
    size_t imgBytes = 0;
    for (uint32_t ii = 0; ii < imageCount; ++ii) {
        ImageAsset im;
        im.name = r.str();
        im.w = (int)r.u32(); im.h = (int)r.u32();
        im.origW = (int)r.u32(); im.origH = (int)r.u32();
        uint32_t byteSize = r.u32();
        if (im.w < 1 || im.h < 1 || im.w > 512 || im.h > 512 ||
            byteSize != (uint32_t)im.w * (uint32_t)im.h * 2u) {
            err = "corrupt image in project"; return false;
        }
        imgBytes += byteSize;
        if (imgBytes > IMAGE_BUDGET) { err = "project images exceed memory budget"; return false; }
        if (!r.pixels(im.px, (size_t)im.w * im.h)) { err = "truncated project"; return false; }
        tmp.images.push_back(im);
        if (!r.ok) { err = "truncated project"; return false; }
    }
    tmp.tracks.clear();
    for (uint32_t ti = 0; ti < trackCount; ++ti) {
        KeyTrack t;
        t.slot = r.i32(); t.image = r.i32();
        uint32_t keyCount = r.u32();
        if (keyCount > (uint32_t)MAX_KEYS_PER_TRACK) { err = "too many keys in project"; return false; }
        for (uint32_t ki = 0; ki < keyCount; ++ki) {
            Keyframe k;
            k.frame = r.i32(); k.x = r.i32(); k.y = r.i32(); k.rot = r.i32();
            k.scaleX = clampInt(r.i32(), 1, 800); k.scaleY = clampInt(r.i32(), 1, 800);
            k.opacity = clampInt(r.i32(), 0, 255);
            k.anchorX = clampInt(r.i32(), 0, 100); k.anchorY = clampInt(r.i32(), 0, 100);
            k.parent = r.i32();
            k.visible = r.i32() != 0;
            k.interp = clampInt(r.i32(), 0, 3);
            t.keys.push_back(k);
        }
        tmp.tracks.push_back(t);
        if (!r.ok) { err = "truncated project"; return false; }
    }
    if (!r.ok) { err = "truncated project"; return false; }
    tmp.ensureInvariant();
    out = std::move(tmp);
    return true;
}

} // namespace d2a
