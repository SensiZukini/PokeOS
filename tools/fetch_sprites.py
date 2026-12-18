#!/usr/bin/env python3
"""Builds the PokéOS sprite pack from PokeAPI/sprites.

Downloads only what PokéOS draws.  Gen III sprites for species #1-386:
  versions/generation-iii/emerald/{n}.png            front, 64x64
  versions/generation-iii/emerald/shiny/{n}.png      shiny front
  versions/generation-iii/emerald/animated/{n}.png   APNG idle animation (Buddy)
  versions/generation-iii/icons/{n}.png              32x32 icon (lists, boxes)
plus the Unown forms (201-a ... 201-z, 201-exclamation, 201-question).
Pokédex-only species #387-1025:
  {n}.png, shiny/{n}.png                             96x96 pixel sprites
  versions/generation-vii/icons/{n}.png              icon, where it exists
High-resolution artwork and other generations are never fetched.

Output (git-ignored, see assets/sprites/README.md):
  assets/sprites/cache/<commit>/...   downloaded PNGs, same paths as upstream
  assets/sprites/pokeos-sprites.pak   pack read by the firmware
  assets/sprites/manifest.txt         source commit, counts, missing files

Pack format (little endian), read by src/core/sprites.c:
  header 64 B: "PKSPAK1\\0", u32 n_entries, u32 n_pals, u32 pix_bytes,
               char source[44]
  entries, 16 B each, sorted by (national, kind, form, shiny, frame):
               u16 national, u8 kind (0 front, 1 icon, 2 anim), u8 form,
               u8 shiny, u8 frame, u8 nframes, u8 delay (10 ms units),
               u8 w/8, u8 h/8, u16 palette, u32 pixel offset
  palettes:    n_pals x 16 x u16 RGB565 (index 0 = transparent)
  pixels:      GBA-style 4bpp 8x8 tiles, row-major tiles, low nibble first

Images become 16-colour 4bpp so the device needs no PNG decoder.
Sprites are copyright The Pokémon Company: the pack is for your own device
and must not be committed or published.

Usage:
  python3 tools/fetch_sprites.py               # download + build
  python3 tools/fetch_sprites.py --source DIR  # use a local PokeAPI/sprites checkout
  python3 tools/fetch_sprites.py --offline     # rebuild from the cache only
Requires Python 3.8+ and Pillow.
"""
import argparse
import concurrent.futures
import hashlib
import io
import os
import struct
import sys
import time
import urllib.error
import urllib.request

try:
    from PIL import Image
except ImportError:  # pragma: no cover
    sys.exit("fetch_sprites: Pillow is required (pip install Pillow)")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_COMMIT = "d7b009d97244ac1454f6ef44ed808ad5b9f8edab"   # PokeAPI/sprites master, 2026-12-18
RAW = "https://raw.githubusercontent.com/PokeAPI/sprites/{commit}/sprites/pokemon/{path}"
GEN3 = "versions/generation-iii/"
GEN3_MAX = 386          # species with Gen III (Emerald) sprites
DEX_MAX = 1025          # National Pokédex
UNOWN = 201
UNOWN_FORMS = [chr(c) for c in range(ord("a"), ord("z") + 1)] + ["exclamation", "question"]
KIND_FRONT, KIND_ICON, KIND_ANIM = 0, 1, 2
MAX_DIM = 96


def wanted(anim_shiny):
    """(cache path, national, kind, form, shiny) for every file PokéOS uses."""
    out = []
    names = [(n, 0, str(n)) for n in range(1, GEN3_MAX + 1)]
    names += [(UNOWN, i + 1, "%d-%s" % (UNOWN, f)) for i, f in enumerate(UNOWN_FORMS)]
    for n, form, name in names:
        out.append((GEN3 + "emerald/%s.png" % name, n, KIND_FRONT, form, 0))
        out.append((GEN3 + "emerald/shiny/%s.png" % name, n, KIND_FRONT, form, 1))
        out.append((GEN3 + "icons/%s.png" % name, n, KIND_ICON, form, 0))
        out.append((GEN3 + "emerald/animated/%s.png" % name, n, KIND_ANIM, form, 0))
        if anim_shiny:
            out.append((GEN3 + "emerald/animated/shiny/%s.png" % name, n, KIND_ANIM, form, 1))
    # #387-1025 exist only in the Pokédex: PokeAPI's default 96x96 pixel
    # sprites (Gen V style, <= 16 colours) and Gen VII icons where they exist
    # (the loader shows the front picture scaled down otherwise).
    for n in range(GEN3_MAX + 1, DEX_MAX + 1):
        out.append(("%d.png" % n, n, KIND_FRONT, 0, 0))
        out.append(("shiny/%d.png" % n, n, KIND_FRONT, 0, 1))
        out.append(("versions/generation-vii/icons/%d.png" % n, n, KIND_ICON, 0, 0))
    return out


def optional(rel):
    """Files PokeAPI does not have for every species; absence is expected."""
    return rel.startswith("versions/generation-vii/icons/")


def fetch(url, dest, retries=4):
    for attempt in range(retries):
        try:
            with urllib.request.urlopen(url, timeout=60) as r:
                data = r.read()
            tmp = dest + ".part"
            with open(tmp, "wb") as f:
                f.write(data)
            os.replace(tmp, dest)
            return "ok"
        except urllib.error.HTTPError as e:
            if e.code == 404:
                return "missing"
            err = e
        except (urllib.error.URLError, OSError) as e:
            err = e
        time.sleep(2 ** attempt)
    return "error: %s" % err


def rgb565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def frames_of(path):
    """List of (RGBA image, duration ms). APNG frames come composited by Pillow."""
    im = Image.open(path)
    out = []
    for i in range(getattr(im, "n_frames", 1)):
        im.seek(i)
        out.append((im.convert("RGBA"), int(im.info.get("duration", 100) or 100)))
    return out


def build_palette(images):
    """Shared <=15-colour palette (plus transparent index 0) for images."""
    colours = {}
    for im in images:
        for count, (r, g, b, a) in im.getcolors(1 << 20) or []:
            if a >= 128:
                colours[(r, g, b)] = colours.get((r, g, b), 0) + count
    if len(colours) <= 15:
        return sorted(colours, key=lambda c: -colours[c])
    # Too many colours: quantise the opaque pixels of all frames together.
    w = sum(im.width for im in images)
    h = max(im.height for im in images)
    strip = Image.new("RGB", (w, h))
    x = 0
    for im in images:
        strip.paste(im.convert("RGB"), (x, 0))
        x += im.width
    q = strip.quantize(colors=15, method=Image.Quantize.MEDIANCUT)
    pal = q.getpalette()[:45]
    return [tuple(pal[i:i + 3]) for i in range(0, len(pal), 3)][:15]


def nearest(pal, c, memo):
    if c not in memo:
        memo[c] = 1 + min(range(len(pal)),
                          key=lambda i: sum((pal[i][k] - c[k]) ** 2 for k in range(3)))
    return memo[c]


def pixels_of(im):
    """Flat RGBA pixel list on any Pillow version (getdata goes in Pillow 14)."""
    f = getattr(im, "get_flattened_data", None)
    return list(f()) if f else list(im.getdata())


def crop_frames(frames):
    """Crops all frames to the union of their opaque areas, 8-pixel aligned,
    so animation keeps its relative motion and empty space costs nothing."""
    box = None
    for im, _ in frames:
        b = im.getchannel("A").point(lambda a: 255 if a >= 128 else 0).getbbox()
        if b:
            box = b if box is None else (min(box[0], b[0]), min(box[1], b[1]), max(box[2], b[2]), max(box[3], b[3]))
    if box is None:
        return frames
    x0, y0 = box[0] & ~7, box[1] & ~7
    return [(im.crop((x0, y0, box[2], box[3])), ms) for im, ms in frames]


def to_tiles(im, pal):
    """RGBA image -> (w8, h8, 4bpp tile bytes) using pal (index 0 transparent)."""
    bbox_w = min(im.width, MAX_DIM)
    bbox_h = min(im.height, MAX_DIM)
    w8, h8 = (bbox_w + 7) // 8, (bbox_h + 7) // 8
    px = im.load()
    memo = {p: i + 1 for i, p in enumerate(pal)}
    out = bytearray(w8 * h8 * 32)
    for ty in range(h8):
        for tx in range(w8):
            base = (ty * w8 + tx) * 32
            for y in range(8):
                for x in range(0, 8, 2):
                    v = 0
                    for k in range(2):
                        sx, sy = tx * 8 + x + k, ty * 8 + y
                        idx = 0
                        if sx < bbox_w and sy < bbox_h:
                            r, g, b, a = px[sx, sy]
                            if a >= 128:
                                idx = nearest(pal, (r, g, b), memo)
                        v |= idx << (4 * k)
                    out[base + y * 4 + x // 2] = v
    return w8, h8, bytes(out)


def dedupe_frames(frames, max_frames):
    """Drops flash/silhouette frames (<= 2 opaque colours), merges consecutive
    identical frames, then samples down to max_frames."""
    def solid(im):
        cols = {c[:3] for _, c in im.getcolors(1 << 20) or [] if c[3] >= 128}
        return len(cols) <= 2
    kept = [(im, ms) for im, ms in frames if not solid(im)]
    if kept and len(kept) < len(frames):
        frames = kept
    out = []
    for im, ms in frames:
        if out and out[-1][0].tobytes() == im.tobytes():
            out[-1] = (out[-1][0], out[-1][1] + ms)
        else:
            out.append((im, ms))
    if len(out) > 1 and out[0][0].tobytes() == out[-1][0].tobytes():
        out[0] = (out[0][0], out[0][1] + out[-1][1])
        out.pop()
    if len(out) > max_frames:
        step = len(out) / max_frames
        picked = []
        for i in range(max_frames):
            lo, hi = int(i * step), int((i + 1) * step)
            picked.append((out[lo][0], sum(ms for _, ms in out[lo:hi])))
        out = picked
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--commit", default=DEFAULT_COMMIT, help="PokeAPI/sprites commit to use")
    ap.add_argument("--source", help="local PokeAPI/sprites checkout instead of downloading")
    ap.add_argument("--offline", action="store_true", help="use the cache only")
    ap.add_argument("--out", default=os.path.join(ROOT, "assets", "sprites"))
    ap.add_argument("--max-frames", type=int, default=4, help="animation frames kept per species")
    ap.add_argument("--no-anim", action="store_true", help="skip Buddy animations")
    ap.add_argument("--anim-shiny", action="store_true", help="also animate shiny sprites")
    ap.add_argument("--jobs", type=int, default=8)
    args = ap.parse_args()

    cache = os.path.join(args.out, "cache", args.commit[:12])
    items = [w for w in wanted(args.anim_shiny) if not (args.no_anim and w[2] == KIND_ANIM)]
    status = {}

    def local(rel):
        if args.source:
            return os.path.join(args.source, "sprites", "pokemon", rel)
        return os.path.join(cache, rel)

    if not args.source and not args.offline:
        todo = []
        for rel, *_ in items:
            dest = local(rel)
            if os.path.exists(dest):
                status[rel] = "ok"
            else:
                os.makedirs(os.path.dirname(dest), exist_ok=True)
                todo.append(rel)
        print("fetch_sprites: %d cached, %d to download from PokeAPI/sprites@%s"
              % (len(items) - len(todo), len(todo), args.commit[:12]))
        with concurrent.futures.ThreadPoolExecutor(args.jobs) as ex:
            futs = {ex.submit(fetch, RAW.format(commit=args.commit, path=rel), local(rel)): rel for rel in todo}
            for i, f in enumerate(concurrent.futures.as_completed(futs), 1):
                status[futs[f]] = f.result()
                if i % 200 == 0:
                    print("  %d/%d" % (i, len(todo)))
        errors = [r for r, s in status.items() if s.startswith("error")]
        if errors:
            sys.exit("fetch_sprites: %d downloads failed (first: %s: %s); run again to retry"
                     % (len(errors), errors[0], status[errors[0]]))

    pals, pal_index, pixels, entries, missing = [], {}, bytearray(), [], []
    pix_index = {}
    fronts = {}      # (national, form) -> (cropped RGBA, palette) of the normal front

    def add_pix(data):
        if data not in pix_index:
            pix_index[data] = len(pixels)
            pixels.extend(data)
        return pix_index[data]

    def shiny_swap(front, pal, shiny):
        """Palette for shiny that keeps the front's indices, or None."""
        if front.size != shiny.size:
            return None
        m = {}
        for (r, g, b, a), (r2, g2, b2, a2) in zip(pixels_of(front), pixels_of(shiny)):
            if (a >= 128) != (a2 >= 128):
                return None
            if a >= 128 and m.setdefault((r, g, b), (r2, g2, b2)) != (r2, g2, b2):
                return None
        return [m.get(c, c) for c in pal]

    def add_pal(pal):
        key = tuple(pal)
        if key not in pal_index:
            pal_index[key] = len(pals)
            pals.append(key)
        return pal_index[key]

    for rel, n, kind, form, shiny in items:
        path = local(rel)
        if not os.path.exists(path) or status.get(rel) == "missing":
            if not optional(rel):
                missing.append(rel)
            continue
        try:
            frames = frames_of(path)
        except Exception as e:  # corrupt download: report, skip
            missing.append("%s (unreadable: %s)" % (rel, e))
            continue
        if kind == KIND_ANIM:
            frames = dedupe_frames(frames, args.max_frames)
            if len(frames) < 2:      # nothing moves: the still front covers it
                continue
        else:
            frames = frames[:1]
        frames = crop_frames(frames)
        pal = build_palette([im for im, _ in frames])
        data_pal = pal
        if kind == KIND_FRONT and shiny and (n, form) in fronts:
            fim, fpal = fronts[(n, form)]
            swap = shiny_swap(fim, fpal, frames[0][0])
            if swap is not None:     # same pixels as the front, other colours
                pal, data_pal = swap, fpal
                frames = [(fim, frames[0][1])]
        elif kind == KIND_FRONT:
            fronts[(n, form)] = (frames[0][0], pal)
        pi = add_pal(pal)
        for f, (im, ms) in enumerate(frames):
            w8, h8, data = to_tiles(im, data_pal)
            entries.append((n, kind, form, shiny, f, len(frames), min(255, max(1, ms // 10)),
                            w8, h8, pi, add_pix(data)))

    entries.sort(key=lambda e: e[:5])
    source = ("PokeAPI/sprites %s" % args.commit[:12]).encode()[:43]
    out = bytearray(b"PKSPAK1\0")
    out += struct.pack("<III", len(entries), len(pals), len(pixels))
    out += source.ljust(44, b"\0")
    for e in entries:
        out += struct.pack("<HBBBBBBBBHI", *e)
    for p in pals:
        cols = [rgb565(*c) for c in p] + [0] * (15 - len(p))
        out += struct.pack("<16H", 0, *cols)
    out += pixels

    os.makedirs(args.out, exist_ok=True)
    pak = os.path.join(args.out, "pokeos-sprites.pak")
    with open(pak + ".part", "wb") as f:
        f.write(out)
    os.replace(pak + ".part", pak)

    def count(kind, shiny=0):
        return len({(e[0], e[2]) for e in entries if e[1] == kind and e[3] == shiny})

    lines = [
        "PokéOS sprite pack",
        "source: PokeAPI/sprites commit %s" % args.commit,
        "sha256: %s" % hashlib.sha256(out).hexdigest(),
        "size: %d bytes" % len(out),
        "entries: %d, palettes: %d" % (len(entries), len(pals)),
        "front: %d, shiny: %d, icons: %d, animated: %d (max %d frames)"
        % (count(KIND_FRONT), count(KIND_FRONT, 1), count(KIND_ICON), count(KIND_ANIM), args.max_frames),
        "missing upstream (fallbacks apply): %d" % len(missing),
    ] + ["  " + m for m in missing]
    with open(os.path.join(args.out, "manifest.txt"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines[:7]))
    print("fetch_sprites: wrote %s" % pak)


if __name__ == "__main__":
    main()
