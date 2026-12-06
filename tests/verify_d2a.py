#!/usr/bin/env python3
"""Parse and validate a .d2a v1 file from scratch (independent reader).

Usage: python3 tests/verify_d2a.py [path/to/file.d2a]
Exit code 0 = structurally valid per documentation/FORMAT_D2A.md.
"""
import struct
import sys
from pathlib import Path


class Reader:
    def __init__(self, data):
        self.d = data
        self.pos = 0

    def u16(self):
        v, = struct.unpack_from("<H", self.d, self.pos)
        self.pos += 2
        return v

    def u32(self):
        v, = struct.unpack_from("<I", self.d, self.pos)
        self.pos += 4
        return v

    def i32(self):
        v, = struct.unpack_from("<i", self.d, self.pos)
        self.pos += 4
        return v

    def s(self):
        n = self.u16()
        assert n <= 250
        v = self.d[self.pos:self.pos + n].decode("ascii")
        self.pos += n
        return v

    def skip(self, n):
        self.pos += n


def main():
    default = Path(__file__).resolve().parent.parent / "examples" / "DisneyStudio_Demo.d2a"
    path = Path(sys.argv[1]) if len(sys.argv) > 1 else default
    data = path.read_bytes()
    assert len(data) >= 116, "file too small"
    stored, = struct.unpack_from("<I", data, len(data) - 4)
    calc = sum(data[:-4]) & 0xFFFFFFFF
    assert calc == stored, f"checksum mismatch: stored {stored:#x} calc {calc:#x}"
    assert data[0:4] == b"D2A1", "bad magic"
    r = Reader(data[:-4])
    r.skip(4)
    version = r.u32()
    assert version == 1, f"version {version}"
    cw, ch = r.u32(), r.u32()
    assert (cw, ch) == (160, 120), f"canvas {cw}x{ch}"
    fps = r.u32()
    frames, layers, images, tracks = r.u32(), r.u32(), r.u32(), r.u32()
    flags = r.u32()
    onion_prev, onion_next, onion_alpha = r.i32(), r.i32(), r.i32()
    brush = r.u32()
    name = data[r.pos:r.pos + 24].split(b"\x00")[0].decode("ascii")
    r.skip(24)
    palette = [r.u32() for _ in range(8)]
    print(f"name={name!r} fps={fps} frames={frames} layers={layers} "
          f"images={images} tracks={tracks} flags={flags:#b} "
          f"onion=({onion_prev},{onion_next},{onion_alpha}) brush={brush}")
    print(f"palette={['%06x' % c for c in palette]}")

    layer_names = []
    for _ in range(layers):
        ln = r.s()
        vis, lock, op = r.u32(), r.u32(), r.u32()
        layer_names.append(ln)
        print(f"  layer {ln!r} visible={vis} locked={lock} opacity={op}")
    for fi in range(frames):
        dur = r.u32()
        for li in range(layers):
            bs = r.u32()
            assert bs in (0, cw * ch * 2), f"bitmap size {bs}"
            r.skip(bs)
        ns = r.u32()
        sprites = []
        for _ in range(ns):
            vals = [r.i32() for _ in range(11)]
            sprites.append(vals)
        print(f"  frame {fi + 1} duration={dur} sprites={sprites}")
    for ii in range(images):
        iname = r.s()
        w, h, ow, oh, bs = r.u32(), r.u32(), r.u32(), r.u32(), r.u32()
        assert bs == w * h * 2, f"image byteSize {bs} != {w*h*2}"
        r.skip(bs)
        print(f"  image {iname!r} {w}x{h} orig {ow}x{oh}")
    for ti in range(tracks):
        slot, image, kc = r.i32(), r.i32(), r.u32()
        keys = [[r.i32() for _ in range(12)] for _ in range(kc)]
        print(f"  track slot={slot} image={image} keys={keys}")
    assert r.pos == len(data) - 4, f"trailing bytes: pos {r.pos} vs {len(data)-4}"
    assert 1 <= fps <= 240 and 1 <= frames <= 64 and 1 <= layers <= 4
    assert images <= 48 and tracks <= 16
    print(f"PASS: {path} is a structurally valid .d2a v1 file ({len(data)} bytes)")


if __name__ == "__main__":
    main()
