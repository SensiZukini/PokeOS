#!/usr/bin/env python3
"""Write two synthetic test ROMs (an endless loop; no copyrighted content)
for tools/core_smoke.c: test.gb (MBC1+RAM+battery, 32 KiB SRAM like
Pokémon Red) and test.gba. Usage: make_test_roms.py OUTDIR"""
import os, sys

out = sys.argv[1] if len(sys.argv) > 1 else "."
r = bytearray(32768)
r[0x100:0x104] = bytes([0x00, 0xC3, 0x50, 0x01])   # nop; jp 0x150
r[0x150:0x152] = bytes([0x18, 0xFE])                 # jr -2
r[0x134:0x13F] = b"PKOSTEST".ljust(11, b"\0")
r[0x147], r[0x148], r[0x149] = 0x03, 0x00, 0x03
c = 0
for b in r[0x134:0x14D]:
    c = (c - b - 1) & 0xFF
r[0x14D] = c
open(os.path.join(out, "test.gb"), "wb").write(r)

g = bytearray(0x10000)
g[0:4] = (0xEAFFFFFE).to_bytes(4, "little")          # b . (ARM)
g[0xA0:0xAC] = b"PKOSTEST".ljust(12, b"\0")
g[0xAC:0xB0] = b"TEST"
g[0xB2] = 0x96
c = 0
for b in g[0xA0:0xBD]:
    c = (c - b) & 0xFF
g[0xBD] = (c - 0x19) & 0xFF
open(os.path.join(out, "test.gba"), "wb").write(g)
