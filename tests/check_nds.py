#!/usr/bin/env python3
"""Static checks on a built .nds: size, header fields, DSi unit code.

Usage: python3 tests/check_nds.py path/to/Disney2DAnimationStudio.nds
These are static/header tests only - they do not run the ROM.
"""
import struct
import sys
from pathlib import Path


def main():
    if len(sys.argv) < 2:
        print("usage: check_nds.py <file.nds>")
        return 2
    p = Path(sys.argv[1])
    data = p.read_bytes()
    size = len(data)
    assert size > 32768, f".nds too small ({size} bytes)"
    h = data[:0x200]
    title12 = h[0x00:0x0C]
    gamecode = h[0x0C:0x10]
    unitcode = h[0x12]
    arm9_rom_off, = struct.unpack_from("<I", h, 0x20)
    arm9_entry, = struct.unpack_from("<I", h, 0x24)
    arm9_ram, = struct.unpack_from("<I", h, 0x28)
    arm9_size, = struct.unpack_from("<I", h, 0x2C)
    rom_header_size, = struct.unpack_from("<I", h, 0x84)
    print(f"file={p} size={size}")
    print(f"title12={title12!r} gamecode={gamecode!r} unitcode={unitcode} "
          f"(2=NDS+DSi enhanced, 3=DSi-only, 0=NDS-only)")
    print(f"arm9: rom_off={arm9_rom_off:#x} entry={arm9_entry:#x} "
          f"ram={arm9_ram:#x} size={arm9_size:#x} rom_header_size={rom_header_size:#x}")
    assert arm9_entry != 0 and arm9_size > 0, "ARM9 binary missing"
    assert 0 <= arm9_rom_off < size, "ARM9 ROM offset out of file"
    # The Nintendo logo at 0x04..0xA0 should be present for header sizes > 0x200
    if rom_header_size > 0x200:
        logo = h[0x04:0xA0]
        nz = sum(1 for b in logo if b != 0)
        # the logo bitmap legitimately contains many zero bytes; only an
        # (almost) all-zero area indicates a broken header
        assert nz > 20, "Nintendo logo area suspiciously empty"
        print(f"nintendo logo area: {nz} non-zero bytes (ok)")
    print("PASS: header checks succeeded (static test only, ROM not executed)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
