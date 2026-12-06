#pragma once
// PNG (libpng) / BMP image decode, PNG/BMP encode for frame export.
// Pixels are RGB5551; alpha is thresholded to 1 bit (opaque if >=128)
// because the DS canvas format stores a single alpha bit per pixel.
#include "model.h"
#include <string>

namespace d2a {

bool loadImageFile(const char* path, ImageAsset& out, int maxDim, std::string& err);
bool savePngPixels(const char* path, const uint16_t* px, int w, int h, std::string& err);
bool saveBmpPixels(const char* path, const uint16_t* px, int w, int h, std::string& err);
bool hasExtension(const std::string& name, const char* ext);

} // namespace d2a
