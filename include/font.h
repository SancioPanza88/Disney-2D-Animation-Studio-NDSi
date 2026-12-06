#pragma once
// 5x7 bitmap font defined in source for this project (no third-party font
// file is embedded - see ASSET_CREDITS.md). Lowercase input is uppercased.
#include "screen.h"

namespace d2a {
int textWidth(const char* s, int scale = 1);
void drawText(const FB& fb, int x, int y, const char* s, uint16_t color, int scale = 1);
} // namespace d2a
