# Disney 2D Animation Studio — Nintendo DSi

A portable 2D animation studio for the **Nintendo DSi / DSi XL**, written in
C++ with devkitPro / devkitARM / libnds. The build produces a homebrew
`.nds` (DSi-enhanced: unit code 2, ARM9i/ARM7i sections are emitted by
`ndstool` when both ELFs are present — it also runs in DS mode on a
flashcard / Twilight Menu++ DS-mode launch) that you copy to the DSi SD
card and launch with a homebrew loader (Twilight Menu++, Unlaunch +
exploit menu, or an NDS flashcard).

> Status: **Phase 1 (skeleton, remote build verification).** The full
> editor is implemented phase by phase in this repository; see
> *Implementation status* below. Nothing is declared working until the
> GitHub Actions build that contains it has gone green.

## Features (target, implemented incrementally)

- Traditional frame-by-frame drawing on the touch screen (pencil, brush,
  eraser, line, rectangle, circle, fill, eyedropper, selection/move,
  zoom), custom palette, undo/redo, onion skin.
- Timeline: create / delete / duplicate / move frames, playback
  (12 FPS, 24 FPS, custom), loop, flipbook.
- Layers: create / delete / duplicate / reorder / hide / lock / rename,
  per-layer opacity.
- **SD-card PNG/BMP import** (libpng + zlib portlibs): file browser with
  previews, single images, PNG sequences, sprite-sheet editor
  (rows/columns/frame size/margins/spacing, per-cell selection).
- Sprite Animation Studio: image parts (head/body/limbs…) with position,
  rotation, scale, opacity, anchor points and hierarchy.
- Keyframes with linear / ease-in / ease-out / ease-in-out interpolation.
- Projects in the documented binary `.d2a` format, autosave, recovery.
- Export: BMP frames, PNG frames, `.d2a` project (GIF export is only
  listed once an encoder exists and is verified).

## Hardware limits (honest constraints)

- Main RAM is treated as the DS-mode budget (~4 MB) so the same binary is
  safe in DS mode; the internal drawing canvas is 160x120 RGB5551
  (38,400 bytes per layer-frame) and allocations are lazy and budgeted.
  Frame/layer/image caps are therefore enforced in-app with messages
  instead of crashing.
- PNG: libpng handles interlaced and all common colour types; oversized
  images are downscaled/rejected based on the memory budget.
- No functionality is claimed without a passing build; on-hardware
  testing on a physical DSi is reported separately from CI/compile tests.

## Build (remote only)

This project is **not** built on the developer PC. Compilation happens
exclusively in GitHub Actions (`.github/workflows/build.yml`) inside the
official `devkitpro/devkitarm` container, which installs the portlibs
(`nds-dev`, `nds-libpng`, `nds-zlib`) and runs `make`. The resulting
`Disney2DAnimationStudio.nds` is published as a workflow artifact.

Local layout:

```
source/      C++ sources (graphics, input, animation, drawing, sprites,
             timeline, layers, storage, ui)
include/     shared headers
assets/      icons / interface / fonts / palettes (see ASSET_CREDITS.md)
documentation/ architecture, guides, .d2a format specification
tests/       host-side checks and the .d2a example generator
```

## Running it on a DSi

1. Download `Disney2DAnimationStudio.nds` from the GitHub Actions
   artifact (or a tagged release, once published).
2. Copy it to the root of the DSi SD card (FAT32 recommended).
3. Launch it with Twilight Menu++ (DSi mode), Unlaunch/exploit homebrew
   menu, or a compatible flashcard. A physical-cartridge `.nds` cannot be
   booted from the stock DSi menu without a homebrew loader — this is a
   console/OS limitation, not an application limitation.

## License

Source code: see `LICENSE` (added with the first feature phase).
Third-party libraries (libnds, libpng, zlib, libfat) keep their own
licenses; see `ASSET_CREDITS.md`.
