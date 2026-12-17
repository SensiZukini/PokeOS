#!/usr/bin/env python3
"""Convert Spleen BDF fonts (BSD-2-Clause) into PokéOS C glyph tables.

Usage: gen_font.py <spleen_dir> <out.c> [<shinonome_pcf_dir> <text_source.c>...]

With the optional Shinonome directory (public-domain Japanese bitmap font,
Debian package xfonts-shinonome), wide 12x12 and 16x16 glyph tables are
added containing kana plus every non-Latin character used in the given
source files (gen3_data.c, rom.c registry titles, ...).
Fonts: 6x12 (small), 8x16 (body), 12x24 (title).  Coverage: ASCII 0x20-0x7E
and Latin-1 0xA0-0xFF where the source has them, plus a few original
PokéOS glyphs (♂ ♀ ★ ▶ ◀ ▲ ▼ ●, and ‘ ’ “ ” … Œ œ at 6x12) drawn for this project for sizes that lack them.
"""
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from pcf import jis_to_unicode, read_pcf  # noqa: E402

# Original glyphs (this project, same license as PokéOS source).
CUSTOM_6x12 = {
    0x2642: ["......", "...###", "....##", "...#.#", ".###..", "#...#.", "#...#.", "#...#.", ".###..", "......", "......", "......"],
    0x2640: ["......", ".###..", "#...#.", "#...#.", "#...#.", ".###..", "..#...", "#####.", "..#...", "..#...", "......", "......"],
    0x2605: ["......", "..#...", "..#...", "#####.", ".###..", ".###..", "##.##.", "#...#.", "......", "......", "......", "......"],
    0x25B6: ["......", "#.....", "##....", "###...", "####..", "###...", "##....", "#.....", "......", "......", "......", "......"],
    0x25C0: ["......", "....#.", "...##.", "..###.", ".####.", "..###.", "...##.", "....#.", "......", "......", "......", "......"],
    0x25B2: ["......", "......", "..#...", ".###..", "#####.", "......", "......", "......", "......", "......", "......", "......"],
    0x25BC: ["......", "......", "#####.", ".###..", "..#...", "......", "......", "......", "......", "......", "......", "......"],
    0x25CF: ["......", "......", ".###..", "#####.", "#####.", "#####.", ".###..", "......", "......", "......", "......", "......"],
    0x2018: ["......", "..#...", ".#....", ".##...", "......", "......", "......", "......", "......", "......", "......", "......"],
    0x2019: ["......", ".##...", "..#...", ".#....", "......", "......", "......", "......", "......", "......", "......", "......"],
    0x201C: ["......", ".#.#..", "#.#...", "##.##.", "......", "......", "......", "......", "......", "......", "......", "......"],
    0x201D: ["......", "##.##.", ".#.#..", "#.#...", "......", "......", "......", "......", "......", "......", "......", "......"],
    0x2026: ["......", "......", "......", "......", "......", "......", "......", "......", "#.#.#.", "......", "......", "......"],
    0x0152: ["......", ".#####", "#..#..", "#..#..", "#..###", "#..#..", "#..#..", "#..#..", ".#####", "......", "......", "......"],
    0x0153: ["......", "......", "......", ".##.#.", "#..#.#", "#..###", "#..#..", "#..#.#", ".##.#.", "......", "......", "......"],
}
CUSTOM_8x16 = {
    0x2605: ["........", "........", "...#....", "...#....", "..###...", "#######.", ".#####..", "..###...", ".##.##..", ".#...#..", "........", "........", "........", "........", "........", "........"],
    0x25B6: ["........", "........", "........", ".#......", ".##.....", ".###....", ".####...", ".#####..", ".####...", ".###....", ".##.....", ".#......", "........", "........", "........", "........"],
    0x25C0: ["........", "........", "........", "......#.", ".....##.", "....###.", "...####.", "..#####.", "...####.", "....###.", ".....##.", "......#.", "........", "........", "........", "........"],
    0x25B2: ["........", "........", "........", "........", "...#....", "..###...", ".#####..", "#######.", "........", "........", "........", "........", "........", "........", "........", "........"],
    0x25BC: ["........", "........", "........", "........", "#######.", ".#####..", "..###...", "...#....", "........", "........", "........", "........", "........", "........", "........", "........"],
    0x25CF: ["........", "........", "........", "........", "..####..", ".######.", ".######.", ".######.", ".######.", "..####..", "........", "........", "........", "........", "........", "........"],
}


def parse_bdf(path):
    glyphs, cur, bitmap, w, h = {}, None, None, 0, 0
    for line in Path(path).read_text(encoding="latin-1").splitlines():
        if line.startswith("FONTBOUNDINGBOX"):
            _, w, h, _, _ = line.split()
            w, h = int(w), int(h)
        elif line.startswith("ENCODING"):
            cur = int(line.split()[1])
        elif line == "BITMAP":
            bitmap = []
        elif line == "ENDCHAR":
            glyphs[cur] = bitmap
            bitmap = None
        elif bitmap is not None:
            bitmap.append(int(line, 16))
    return w, h, glyphs


def wanted(cp):
    return 0x20 <= cp <= 0x7E or 0xA0 <= cp <= 0xFF or 0x2010 <= cp <= 0x2027 or cp in (0x152, 0x153, 0x2642, 0x2640, 0x2605, 0x25B6, 0x25C0, 0x25B2, 0x25BC, 0x25CF, 0x2026, 0x2022)


def custom_rows(rows, w):
    # left-aligned in whole bytes, like BDF bitmap rows
    width = ((w + 7) // 8) * 8
    out = []
    for r in rows:
        v = 0
        for i, ch in enumerate(r):
            if ch == "#":
                v |= 1 << (width - 1 - i)
        out.append(v)
    return out


def main():
    src, out = Path(sys.argv[1]), Path(sys.argv[2])
    rev = subprocess.check_output(["git", "-C", str(src), "rev-parse", "HEAD"], text=True).strip()
    L = ["/* GENERATED by tools/gen_font.py from Spleen (BSD-2-Clause, (c) Frederic Cambus)",
         " * fcambus/spleen@" + rev + "; custom glyphs are original PokéOS art. */",
         '#include "ui/font.h"', ""]
    fonts = []
    wide = {}
    if len(sys.argv) > 4:
        jdir = Path(sys.argv[3])
        need = set(range(0x3041, 0x3097)) | set(range(0x30A1, 0x30FB)) | {0x30FC, 0x30FB, 0x3001, 0x3002, 0x300C, 0x300D, 0x3000}
        for datac in sys.argv[4:]:
            need |= {ord(ch) for ch in Path(datac).read_text(encoding="utf-8") if ord(ch) >= 0x2E80}
        for name, fname, size in (("small_wide", "shnmk12.pcf.gz", 12), ("body_wide", "shnmk16.pcf.gz", 16)):
            src_glyphs = read_pcf(jdir / fname, size, size)
            sel = {}
            for code, rows in src_glyphs.items():
                u = jis_to_unicode(code)
                if u is not None and u in need:
                    sel[u] = rows
            missing = sorted(need - set(sel))
            if missing:
                print(name, "missing", "".join(chr(c) for c in missing[:40]), file=sys.stderr)
            cps = sorted(sel)
            L.append("/* Japanese glyphs: Shinonome %s (public domain, /efont/ project). */" % fname)
            L.append("static const uint16_t %s_cps[] = {%s};" % (name, ",".join(str(c) for c in cps)))
            data = []
            for cp in cps:
                for r in sel[cp]:
                    data += [(r >> 8) & 0xFF, r & 0xFF]
            L.append("static const uint8_t %s_bits[] = {%s};" % (name, ",".join(str(b) for b in data)))
            L.append("const pk_font_t font_%s = {%d, %d, 2, %d, %s_cps, %s_bits, 0, 0};" % (name, size, size, len(cps), name, name))
            L.append("")
            wide[name] = len(cps)
            fonts.append((name, len(cps)))
    for name, fname, custom in (("small", "spleen-6x12.bdf", CUSTOM_6x12), ("body", "spleen-8x16.bdf", CUSTOM_8x16),
                                ("title", "spleen-12x24.bdf", {})):
        w, h, g = parse_bdf(src / fname)
        sel = {cp: rows for cp, rows in g.items() if wanted(cp)}
        for cp, rows in custom.items():
            if cp not in sel:
                sel[cp] = custom_rows(rows, w)
        if name == "title":
            # 12x24 has no extra symbols: scale the 6x12 custom glyphs 2x
            for cp, rows in CUSTOM_6x12.items():
                if cp in sel:
                    continue
                big = []
                for r in rows:
                    line = "".join(ch * 2 for ch in r)
                    big += [line, line]
                sel[cp] = custom_rows(big, w)
        # aliases: midline horizontal ellipsis (JP charmap) drawn as ellipsis
        for alias, target in ((0x22EF, 0x2026),):
            if alias not in sel and target in sel:
                sel[alias] = sel[target]
        missing = [hex(c) for c in (0x2018, 0x2019, 0x201C, 0x201D, 0x2026, 0x152, 0x153) if c not in sel]
        if missing:
            print(name, "missing", missing, file=sys.stderr)
        cps = sorted(sel)
        bpr = (w + 7) // 8
        L.append("static const uint16_t %s_cps[] = {%s};" % (name, ",".join(str(c) for c in cps)))
        data = []
        for cp in cps:
            rows = sel[cp] + [0] * (h - len(sel[cp]))
            for r in rows[:h]:
                # BDF rows are left-aligned in bpr bytes
                for b in range(bpr):
                    data.append((r >> (8 * (bpr - 1 - b))) & 0xFF)
        L.append("static const uint8_t %s_bits[] = {%s};" % (name, ",".join(str(b) for b in data)))
        wref, dy = {"small": ("small_wide", 0), "body": ("body_wide", 0), "title": ("body_wide", 4)}[name]
        wptr = "&font_%s" % wref if wref in wide else "0"
        L.append("const pk_font_t font_%s = {%d, %d, %d, %d, %s_cps, %s_bits, %s, %d};" % (name, w, h, bpr, len(cps), name, name, wptr, dy))
        L.append("")
        fonts.append((name, len(cps)))
    out.write_text("\n".join(L) + "\n", encoding="utf-8")
    print(fonts)


if __name__ == "__main__":
    main()
