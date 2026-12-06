# `.d2a` project format — specification v1

A `.d2a` file is the complete project: drawn frames, layers, imported
image pixels, sprite instances, keyframe tracks and settings. Imported
images are **embedded as pixels**, so a project never loses its asset
links; the original PNG/BMP files on the SD card are never modified.

All integers are little-endian. Strings are `u16 length` + that many
bytes (no NUL terminator), length ≤ 250. Pixel data is RGB5551
(`bit15` alpha, bits 0–4 red, 5–9 green, 10–14 blue), row-major,
16-bit little-endian per pixel. Canvas is always 160×120 in v1.

## Layout

| Offset | Type | Field |
|---:|---|---|
| 0 | `char[4]` | magic `D2A1` |
| 4 | u32 | version = 1 |
| 8 | u32 | canvas width (160) |
| 12 | u32 | canvas height (120) |
| 16 | u32 | fps (1–240) |
| 20 | u32 | frame count (1–64) |
| 24 | u32 | layer count (1–4) |
| 28 | u32 | image count (0–48) |
| 32 | u32 | track count (0–16) |
| 36 | u32 | flags: bit0 onion skin, bit1 guides, bit2 loop |
| 40 | i32 | onion previous frames shown (0–8) |
| 44 | i32 | onion next frames shown (0–8) |
| 48 | i32 | onion alpha (0–255) |
| 52 | u32 | brush size (1–12) |
| 56 | `char[24]` | project name, NUL-padded |
| 80 | u32 × 8 | custom palette, RGB888 `0xRRGGBB` |

Then, in order:

### Layers (× layer count)
| Type | Field |
|---|---|
| string | name |
| u32 | visible (0/1) |
| u32 | locked (0/1) |
| u32 | opacity (0–255) |

### Frames (× frame count)
| Type | Field |
|---|---|
| u32 | duration in fps-beats (1–99) |
| repeat layer count: u32 byte size (0 = transparent/unallocated, else 38400), then pixels |
| u32 | sprite instance count (0–16) |
| per sprite, 11 × i32 | imageIndex, x, y, rotDeg, scaleX%, scaleY%, opacity, anchorX%, anchorY%, parentSlot, visible |

### Images (× image count)
| Type | Field |
|---|---|
| string | name |
| u32 × 4 | width, height, original width, original height |
| u32 | byte size = width × height × 2 (checked by the loader) |
| pixels | RGB5551 data |

### Keyframe tracks (× track count)
| Type | Field |
|---|---|
| i32 | slot driven (index within a frame's sprite list) |
| i32 | image index |
| u32 | key count (0–64) |
| per key, 12 × i32 | frame, x, y, rotDeg, scaleX%, scaleY%, opacity, anchorX%, anchorY%, parentSlot, visible, interp (0 linear, 1 ease-in, 2 ease-out, 3 ease-in-out — interpolation *to the next key*) |

### Trailer
| Type | Field |
|---|---|
| u32 | byte-sum checksum of every preceding byte (wrapping u32) |

## Loader rules (enforced in `source/storage/projectio.cpp`)

- Canvas must be 160×120, version must be 1, counts must be within the
  maxima above; image byte sizes must equal `w*h*2`; bitmap sizes must
  be 0 or 38400. Anything else is rejected and the current project is
  kept untouched.
- A checksum mismatch is reported as a warning but the file still loads.
- Out-of-range numeric fields (opacity, scales, anchors, …) are clamped.
- Files larger than 6 MB are rejected.

## Coordinates and sprite semantics

- `(x, y)` is the canvas position of the sprite's **anchor point**.
  Anchor (50, 50) is the image centre; (0, 0) is its top-left corner.
- Rotation is degrees clockwise on screen, around the anchor point;
  scale is a percentage (100 = natural size).
- If `parentSlot >= 0`, the sprite's `x, y` are **offsets from the
  parent sprite's anchor point**, rotated/scaled by the parent's
  accumulated transform. Keep part order consistent across frames so
  slots (and therefore tracks/parents) line up.
- A keyframe track drives the sprite instance at its slot on every
  frame (interpolated between keys, held outside the key range). A
  track whose slot has no instance on a frame only draws between its
  first and last key.

## Reference implementation

`tests/generate_example_d2a.py` writes `examples/DisneyStudio_Demo.d2a`
from this specification; `tests/verify_d2a.py` re-parses any `.d2a`
file independently. Both run in CI.
