# Asset credits

## External raster assets

**None bundled.** No character, sprite, texture, icon or illustration files
are shipped in `assets/` at this stage. The interface is drawn with
in-code vector primitives (rectangles, lines, circles) so that the visual
identity stays uniform without mixing third-party art styles, in line with
the project rule: *if no suitable licensed online asset is found, use
simple, coherent graphic primitives*.

Any future third-party asset must be listed here with: source URL,
author, exact license name + URL, and any required attribution text.
Material with unknown/unverified licences will not be added.

## Fonts

The on-screen text uses a small 5x7 bitmap font defined in source code
written for this project (see `source/ui/font.cpp`, added in Phase 2).
No third-party font file is embedded.

## Libraries (not assets, for licence completeness)

| Library | Licence | Notes |
|---|---|---|
| libnds / Calico (devkitPro) | zlib-style licence (upstream `LICENSE`) | toolchain + system library, remote build only |
| libpng (devkitPro `nds-libpng`) | libpng licence | PNG decode/encode at runtime |
| zlib (devkitPro `nds-zlib`) | zlib licence | inflate/deflate used by PNG |
| libfat | zlib public licence (ZPL) | SD-card FAT filesystem |
| devkitARM / ndstool / grit | GPL (tools only, not linked into the .nds except Calico core) | build-time only |
