#include "imageio.h"
#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

namespace d2a {
namespace {

void fitSize(int w, int h, int maxDim, int& tw, int& th) {
    tw = w; th = h;
    if (tw > maxDim) { th = h * maxDim / w; tw = maxDim; }
    if (th > maxDim) { tw = tw * maxDim / th; th = maxDim; }
    if (tw < 1) tw = 1;
    if (th < 1) th = 1;
}

uint32_t le32(const unsigned char* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
uint16_t le16(const unsigned char* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
void putLe32(unsigned char* p, uint32_t v) {
    p[0] = v & 255; p[1] = (v >> 8) & 255; p[2] = (v >> 16) & 255; p[3] = (v >> 24) & 255;
}
void putLe16(unsigned char* p, uint16_t v) { p[0] = v & 255; p[1] = (v >> 8) & 255; }

bool loadPng(const char* path, ImageAsset& out, int maxDim, std::string& err) {
    FILE* fp = fopen(path, "rb");
    if (!fp) { err = "cannot open file"; return false; }
    unsigned char header[8];
    if (fread(header, 1, 8, fp) != 8 || png_sig_cmp(header, 0, 8)) {
        fclose(fp); err = "not a PNG file"; return false;
    }
    png_structp png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png_ptr) { fclose(fp); err = "libpng init failed"; return false; }
    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) { png_destroy_read_struct(&png_ptr, NULL, NULL); fclose(fp); err = "libpng init failed"; return false; }

    ImageAsset result;
    // NOTE: no C++ destructible objects are created between setjmp and a
    // possible longjmp except `result`, which lives in the caller frame
    // and is only assigned after successful decode.
    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp);
        err = "PNG decode error (corrupt or unsupported)";
        return false;
    }
    png_init_io(png_ptr, fp);
    png_set_sig_bytes(png_ptr, 8);
    png_read_info(png_ptr, info_ptr);
    png_uint_32 w = 0, h = 0;
    int bitDepth = 0, colorType = 0, interlace = 0;
    png_get_IHDR(png_ptr, info_ptr, &w, &h, &bitDepth, &colorType, &interlace, NULL, NULL);
    if (w == 0 || h == 0 || w > 4096 || h > 4096) {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp); err = "PNG size out of range"; return false;
    }
    bool hasTrns = png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS) != 0;
    png_set_expand(png_ptr);
    png_set_strip_16(png_ptr);
    if (colorType == PNG_COLOR_TYPE_GRAY || colorType == PNG_COLOR_TYPE_GRAY_ALPHA)
        png_set_gray_to_rgb(png_ptr);
    if (!(colorType & PNG_COLOR_MASK_ALPHA) && !hasTrns)
        png_set_add_alpha(png_ptr, 0xFF, PNG_FILLER_AFTER);
    png_read_update_info(png_ptr, info_ptr);

    int tw, th;
    fitSize((int)w, (int)h, maxDim, tw, th);
    result.w = tw; result.h = th;
    result.origW = (int)w; result.origH = (int)h;
    result.px.assign((size_t)tw * th, 0);

    size_t rowBytes = png_get_rowbytes(png_ptr, info_ptr);
    png_bytep row = (png_bytep)malloc(rowBytes ? rowBytes : 1);
    if (!row) {
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
        fclose(fp); err = "out of memory decoding PNG"; return false;
    }
    int lastDestY = -1;
    for (png_uint_32 sy = 0; sy < h; ++sy) {
        png_read_row(png_ptr, row, NULL);
        int destY = (int)(sy * (png_uint_32)th / h);
        if (destY == lastDestY || destY >= th) continue;
        lastDestY = destY;
        for (int dx = 0; dx < tw; ++dx) {
            int sx = dx * (int)w / tw;
            size_t o = (size_t)sx * 4;
            if (o + 3 >= rowBytes && o + 2 >= rowBytes) break;
            int a = (o + 3 < rowBytes) ? row[o + 3] : 255;
            if (a < 128) { result.px[(size_t)destY * tw + dx] = 0; continue; }
            result.px[(size_t)destY * tw + dx] = packRGB(row[o], row[o + 1], row[o + 2]);
        }
    }
    free(row);
    png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
    fclose(fp);
    out = result;
    return true;
}

bool loadBmp(const char* path, ImageAsset& out, int maxDim, std::string& err) {
    FILE* fp = fopen(path, "rb");
    if (!fp) { err = "cannot open file"; return false; }
    unsigned char fh[54];
    if (fread(fh, 1, 54, fp) != 54 || fh[0] != 'B' || fh[1] != 'M') {
        fclose(fp); err = "not a BMP file"; return false;
    }
    uint32_t dataOff = le32(fh + 10);
    uint32_t dib = le32(fh + 14);
    int32_t wSigned = (int32_t)le32(fh + 18);
    int32_t hSigned = (int32_t)le32(fh + 22);
    uint16_t bpp = le16(fh + 28);
    uint32_t compression = le32(fh + 30);
    if (dib < 40 || wSigned <= 0 || hSigned == 0 || (bpp != 24 && bpp != 32) || compression != 0) {
        fclose(fp); err = "unsupported BMP (need 24/32bpp BI_RGB)"; return false;
    }
    int w = wSigned;
    int h = hSigned < 0 ? -hSigned : hSigned;
    bool topDown = hSigned < 0;
    if (w > 4096 || h > 4096) { fclose(fp); err = "BMP size out of range"; return false; }
    int bytesPP = bpp / 8;
    size_t rowSize = ((size_t)w * bytesPP + 3u) & ~3u;
    unsigned char* row = (unsigned char*)malloc(rowSize);
    if (!row) { fclose(fp); err = "out of memory"; return false; }

    ImageAsset result;
    int tw, th;
    fitSize(w, h, maxDim, tw, th);
    result.w = tw; result.h = th; result.origW = w; result.origH = h;
    result.px.assign((size_t)tw * th, 0);
    int lastDestY = -1;
    for (int fileRow = 0; fileRow < h; ++fileRow) {
        int srcY = topDown ? fileRow : (h - 1 - fileRow);
        if (fseek(fp, (long)(dataOff + (uint32_t)fileRow * rowSize), SEEK_SET) != 0 ||
            fread(row, 1, rowSize, fp) != rowSize) {
            free(row); fclose(fp); err = "BMP data truncated"; return false;
        }
        int destY = srcY * th / h;
        if (destY == lastDestY || destY >= th) continue;
        lastDestY = destY;
        for (int dx = 0; dx < tw; ++dx) {
            int sx = dx * w / tw;
            size_t o = (size_t)sx * bytesPP;
            int a = (bytesPP == 4) ? row[o + 3] : 255;
            if (a < 128) { result.px[(size_t)destY * tw + dx] = 0; continue; }
            result.px[(size_t)destY * tw + dx] = packRGB(row[o + 2], row[o + 1], row[o]);
        }
    }
    free(row);
    fclose(fp);
    out = result;
    return true;
}

} // namespace

bool hasExtension(const std::string& name, const char* ext) {
    size_t nl = name.size(), el = strlen(ext);
    if (nl < el) return false;
    for (size_t i = 0; i < el; ++i)
        if (tolower((unsigned char)name[nl - el + i]) != tolower((unsigned char)ext[i])) return false;
    return true;
}

bool loadImageFile(const char* path, ImageAsset& out, int maxDim, std::string& err) {
    std::string p = path;
    if (hasExtension(p, ".png")) return loadPng(path, out, maxDim, err);
    if (hasExtension(p, ".bmp")) return loadBmp(path, out, maxDim, err);
    err = "unsupported image type (PNG/BMP only)";
    return false;
}

bool savePngPixels(const char* path, const uint16_t* px, int w, int h, std::string& err) {
    FILE* fp = fopen(path, "wb");
    if (!fp) { err = "cannot create PNG"; return false; }
    png_structp png_ptr = png_create_write_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!png_ptr) { fclose(fp); err = "libpng init failed"; return false; }
    png_infop info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr) { png_destroy_write_struct(&png_ptr, NULL); fclose(fp); err = "libpng init failed"; return false; }
    if (setjmp(png_jmpbuf(png_ptr))) {
        png_destroy_write_struct(&png_ptr, &info_ptr);
        fclose(fp);
        err = "PNG encode error";
        return false;
    }
    png_init_io(png_ptr, fp);
    png_set_IHDR(png_ptr, info_ptr, (png_uint_32)w, (png_uint_32)h, 8,
                 PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png_ptr, info_ptr);
    unsigned char* row = (unsigned char*)malloc((size_t)w * 3);
    if (!row) {
        png_destroy_write_struct(&png_ptr, &info_ptr);
        fclose(fp); err = "out of memory"; return false;
    }
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint16_t c = px[(size_t)y * w + x];
            unsigned char* o = row + (size_t)x * 3;
            if ((c & 0x8000) == 0) { o[0] = 250; o[1] = 246; o[2] = 236; }
            else {
                int r, g, b;
                unpackRGB(c, r, g, b);
                o[0] = (unsigned char)r; o[1] = (unsigned char)g; o[2] = (unsigned char)b;
            }
        }
        png_write_row(png_ptr, row);
    }
    free(row);
    png_write_end(png_ptr, NULL);
    png_destroy_write_struct(&png_ptr, &info_ptr);
    fclose(fp);
    return true;
}

bool saveBmpPixels(const char* path, const uint16_t* px, int w, int h, std::string& err) {
    size_t rowSize = ((size_t)w * 3 + 3u) & ~3u;
    uint32_t imgSize = (uint32_t)(rowSize * h);
    uint32_t fileSize = 54 + imgSize;
    unsigned char fh[54];
    memset(fh, 0, sizeof(fh));
    fh[0] = 'B'; fh[1] = 'M';
    putLe32(fh + 2, fileSize);
    putLe32(fh + 10, 54);
    putLe32(fh + 14, 40);
    putLe32(fh + 18, (uint32_t)w);
    putLe32(fh + 22, (uint32_t)h);
    putLe16(fh + 26, 1);
    putLe16(fh + 28, 24);
    putLe32(fh + 34, imgSize);
    putLe32(fh + 38, 2835);
    putLe32(fh + 42, 2835);
    FILE* fp = fopen(path, "wb");
    if (!fp) { err = "cannot create BMP"; return false; }
    bool ok = fwrite(fh, 1, 54, fp) == 54;
    unsigned char* row = (unsigned char*)calloc(rowSize, 1);
    if (!row) ok = false;
    for (int fileRow = h - 1; ok && fileRow >= 0; --fileRow) {
        memset(row, 0, rowSize);
        for (int x = 0; x < w; ++x) {
            uint16_t c = px[(size_t)fileRow * w + x];
            unsigned char* o = row + (size_t)x * 3;
            if ((c & 0x8000) == 0) { o[0] = 236; o[1] = 246; o[2] = 250; }
            else {
                int r, g, b;
                unpackRGB(c, r, g, b);
                o[0] = (unsigned char)b; o[1] = (unsigned char)g; o[2] = (unsigned char)r;
            }
        }
        ok = fwrite(row, 1, rowSize, fp) == rowSize;
    }
    free(row);
    fclose(fp);
    if (!ok) err = "BMP write failed (SD full?)";
    return ok;
}

} // namespace d2a
