# Architecture

## Screens and rendering

Both screens are driven as direct 16-bit bitmap backgrounds
(`MODE_5_2D`, BG3, 256×256 bitmaps, `BG_GFX` / `BG_GFX_SUB`), so the
whole UI is software-rendered pixels. There are no tile/sprite/OAM
limits in play; every control on screen is custom-drawn and hit-tested
against the same rectangles.

- **Top screen — preview.** The current frame is composited into a
  160×120 RGB5551 buffer and scaled to fill the screen (nearest
  neighbour, optional 2×/3× zoom + pan). Guides (thirds, safe area,
  ruler ticks), the selected-sprite outline, project info and the
  status line are overlaid.
- **Bottom screen — editor.** Tab bar (Draw, Layers, Sprite, Keys,
  File, Proj + Undo/Redo), the active mode workspace, the timeline
  (frame thumbnails, transport) live here.

Compositing order for a frame (`source/animation/project.cpp`):
layers bottom → top (locked layers still draw; locking only blocks
editing), then sprites. Sprite transforms (position, rotation around
the anchor, non-uniform scale, opacity, parent hierarchy) are evaluated
per pixel with integer trigonometry tables and nearest sampling.
Keyframed tracks override the instance at their slot; evaluation is
eased (linear / ease-in / ease-out / ease-in-out) on plain frame
numbers.

The editor canvas additionally composites onion skin: previous frames
tinted red underneath, next frames tinted blue on top, each with the
configured count and alpha.

## Modules

| File | Responsibility |
|---|---|
| `include/model.h`, `source/animation/project.cpp` | Project/Frame/Layer/Sprite/KeyTrack model, memory budgets, keyframe evaluation, hierarchy resolution, frame compositing |
| `include/screen.h`, `source/graphics/screen.cpp` | Framebuffer primitives (rect/frame/line/disc) and UI palette |
| `include/font.h`, `source/ui/font.cpp` | Project-defined 5×7 bitmap font |
| `include/drawing.h`, `source/drawing/drawing.cpp` | Canvas pixel ops: lines, discs, rects, circles, flood fill, alpha blending |
| `include/imageio.h`, `source/storage/imageio.cpp` | PNG decode/encode (libpng), BMP decode/encode, down-scaling to fit budgets |
| `include/projectio.h`, `source/storage/projectio.cpp` | `.d2a` v1 streaming save / validating load (see FORMAT_D2A.md) |
| `include/app.h`, `source/ui/ui_main.cpp` | App state, main loop, input dispatch, physical-button map, top preview, tab bar, timeline |
| `source/ui/ui_draw.cpp` | Draw mode: tools, palette, canvas mapping, strokes, selection/clipboard/floating move, undo/redo, frame ops |
| `source/ui/ui_layers.cpp` | Layers mode |
| `source/ui/ui_sprite.cpp` | Sprite mode (parts/anchors/hierarchy) and Keys mode (tracks/keyframes) |
| `source/ui/ui_file.cpp` | SD file browser, image/sequence import, sprite-sheet editor, project save/load/new |
| `source/ui/ui_project.cpp` | Proj mode (settings, export), on-screen keyboard, help, confirm modal |
| `source/main.cpp` | Entry point |

State is one `App` struct (`include/app.h`); UI files are partial
classes (methods) grouped by mode. There is no hidden global state to
keep the modes consistent.

## Memory model (DS-mode-safe)

The binary is built once and runs both in DS mode (flashcard/Twilight
DS launch) and DSi mode, so RAM is budgeted as if it were the
~4 MB DS layout:

- Canvas 160×120 × 2 bytes = 38,400 bytes per layer-frame bitmap,
  allocated lazily (empty layers cost nothing), capped by a 1.9 MB
  bitmap budget.
- Imported images are capped by a 1.0 MB budget (48 images max).
- PNG decoding is row-streamed; only the down-scaled result is kept.
  Images larger than 256×256 (512×512 for sheets) are nearest-sampled
  down during decode, and their original dimensions are recorded.
- `.d2a` saving streams to the SD card byte-by-byte (no in-RAM copy of
  the project); loading parses into a temporary project and only
  replaces the current one on full success.
- Undo keeps up to 8 whole-bitmap snapshots of one layer-frame.

When a budget is hit the UI reports it (`Memory budget full`, …)
instead of crashing.

## Input map (physical buttons)

| Button | Action |
|---|---|
| START | play/pause |
| SELECT | next workspace tab |
| L / R, D-Pad ◀ ▶ | previous/next frame |
| D-Pad ▲ ▼ | layer up/down (in FILE mode: list selection) |
| X / Y | undo / redo |
| A | mode primary action (paste / add layer / add part / add key / import+place / save) |
| B | cancel stroke → stop playback → close modal |

## Build

`Makefile` is the standard devkitPro libnds template, extended with
`-lfat -lpng -lz -lm` and the extra `source/*` directories.
`.github/workflows/build.yml` runs everything inside the official
`devkitpro/devkitarm` container: `dkp-pacman` installs `nds-dev`,
`nds-libpng`, `nds-zlib`, then `make` produces
`Disney2DAnimationStudio.nds`. `ndstool` (via `ds_rules`) emits a
DSi-enhanced image (unit code 2, visible in the header check in CI).
Nothing is compiled on the developer machine.
