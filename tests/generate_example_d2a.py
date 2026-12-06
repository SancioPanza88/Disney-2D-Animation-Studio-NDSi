#!/usr/bin/env python3
"""Generate examples/DisneyStudio_Demo.d2a.

Independent host-side implementation of the documented .d2a v1 format
(see documentation/FORMAT_D2A.md). It exists so the byte layout can be
tested without a Nintendo DS: the C++ loader must accept this file, and
verify_d2a.py re-parses it from scratch.

The example is an abstract test pattern only (a bouncing disc), not a
character asset: 3 frames, 2 layers, 1 twelve-by-twelve test image used
as a sprite, and one keyframe track moving that sprite.
"""
import struct
import sys
from pathlib import Path

W, H = 160, 120
NPX = W * H


def pack_rgb(r, g, b):
    return 0x8000 | ((r >> 3) & 31) | (((g >> 3) & 31) << 5) | (((b >> 3) & 31) << 10)


def blank():
    return [0] * NPX


def disc(bm, cx, cy, rad, col):
    for y in range(cy - rad, cy + rad + 1):
        for x in range(cx - rad, cx + rad + 1):
            if 0 <= x < W and 0 <= y < H and (x - cx) ** 2 + (y - cy) ** 2 <= rad * rad:
                bm[y * W + x] = col


def build():
    out = bytearray()

    def u32(v):
        out.extend(struct.pack("<I", v & 0xFFFFFFFF))

    def i32(v):
        out.extend(struct.pack("<i", v))

    def u16(v):
        out.extend(struct.pack("<H", v & 0xFFFF))

    def s(name):
        b = name.encode("ascii")
        u16(len(b))
        out.extend(b)

    def pixels(px):
        for v in px:
            u16(v)

    out.extend(b"D2A1")
    u32(1)            # version
    u32(W)
    u32(H)
    u32(12)           # fps
    u32(3)            # frameCount
    u32(2)            # layerCount
    u32(1)            # imageCount
    u32(1)            # trackCount
    u32(0b00000101)   # flags: onion=1, guides=0, loop=1
    i32(1)            # onionPrev
    i32(1)            # onionNext
    i32(64)           # onionAlpha (0..255)
    u32(2)            # brushSize
    name = b"Demo Project"
    out.extend(name + b"\x00" * (24 - len(name)))
    for c in (0x000000, 0x804020, 0xFF8000, 0x40C040,
              0x2080FF, 0xFF40C0, 0xE0C080, 0x606060):
        u32(c)

    # layers
    for lname, visible, locked, opacity in (("Background", 1, 0, 255),
                                            ("Character", 1, 0, 255)):
        s(lname)
        u32(visible)
        u32(locked)
        u32(opacity)

    paper = pack_rgb(250, 246, 236)
    ground = pack_rgb(120, 90, 60)
    disc_col = pack_rgb(232, 151, 45)
    # frames: background bitmap + character bitmap (bouncing disc)
    for cx, cy in ((50, 78), (80, 52), (110, 78)):
        bg = blank()
        for y in range(96, H):
            for x in range(W):
                bg[y * W + x] = paper if y > 100 else ground
        for x in range(W):
            bg[20 * W + x] = paper
        ch = blank()
        disc(ch, cx, cy, 12, disc_col)
        u32(1)  # duration
        for bm in (bg, ch):
            u32(NPX * 2)
            pixels(bm)
        # sprites: the test image on every frame (slot 0, will be keyframed)
        u32(1)
        i32(0)    # image
        i32(cx)   # x
        i32(24)   # y
        i32(0)    # rot
        i32(100)  # scaleX
        i32(100)  # scaleY
        i32(255)  # opacity
        i32(50)   # anchorX
        i32(50)   # anchorY
        i32(-1)   # parent
        i32(1)    # visible

    # images: one 16x16 checker test pattern
    s("test_square")
    u32(16); u32(16); u32(16); u32(16)
    px = []
    red = pack_rgb(220, 40, 40)
    white = pack_rgb(250, 250, 250)
    for y in range(16):
        for x in range(16):
            px.append(red if ((x // 4) + (y // 4)) % 2 == 0 else white)
    u32(len(px) * 2)
    pixels(px)

    # tracks: slot 0 (test_square) slides right with ease-out, rotating
    i32(0)  # slot
    i32(0)  # image
    u32(2)  # keyCount
    # key frame=0 interp=2 (ease out to next)
    for v in (0, 50, 24, 0, 100, 100, 255, 50, 50, -1, 1, 2):
        i32(v)
    # key frame=2 interp=0
    for v in (2, 110, 24, 90, 100, 100, 255, 50, 50, -1, 1, 0):
        i32(v)

    checksum = sum(out) & 0xFFFFFFFF
    out.extend(struct.pack("<I", checksum))
    return bytes(out)


def main():
    default = Path(__file__).resolve().parent.parent / "examples" / "DisneyStudio_Demo.d2a"
    target = Path(sys.argv[1]) if len(sys.argv) > 1 else default
    target.parent.mkdir(parents=True, exist_ok=True)
    data = build()
    target.write_bytes(data)
    print(f"wrote {target} ({len(data)} bytes)")


if __name__ == "__main__":
    main()
