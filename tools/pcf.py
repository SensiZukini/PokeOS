"""Minimal reader for fixed-cell X11 PCF bitmap fonts (used for Shinonome)."""
import gzip
import struct

PCF_METRICS, PCF_BITMAPS, PCF_BDF_ENCODINGS = 1 << 2, 1 << 3, 1 << 5


def _rev8(b):
    return int(f"{b:08b}"[::-1], 2)


def read_pcf(path, width, height):
    """Returns {encoding: [row ints, left-aligned in ceil(width/8) bytes]}."""
    data = gzip.open(path).read() if str(path).endswith(".gz") else open(path, "rb").read()
    assert data[:4] == b"\x01fcp", "not a PCF file"
    (count,) = struct.unpack_from("<i", data, 4)
    toc = {}
    for i in range(count):
        t, fmt, size, off = struct.unpack_from("<iiii", data, 8 + 16 * i)
        toc[t] = (fmt, off)

    def table(t):
        fmt0, off = toc[t]
        (fmt,) = struct.unpack_from("<i", data, off)
        e = ">" if fmt & (1 << 2) else "<"
        return fmt, off + 4, e

    fmt, p, e = table(PCF_BITMAPS)
    (n,) = struct.unpack_from(e + "i", data, p)
    offsets = struct.unpack_from(e + "%di" % n, data, p + 4)
    sizes = struct.unpack_from(e + "4i", data, p + 4 + 4 * n)
    pad = 1 << (fmt & 3)
    msb_bits = bool(fmt & (1 << 3))
    base = p + 4 + 4 * n + 16
    rowbytes = ((width + 7) // 8 + pad - 1) // pad * pad
    outbytes = (width + 7) // 8
    glyph_rows = []
    for i in range(n):
        g = data[base + offsets[i]: base + offsets[i] + rowbytes * height]
        rows = []
        for r in range(height):
            raw = g[r * rowbytes: r * rowbytes + outbytes]
            raw = raw if msb_bits else bytes(_rev8(b) for b in raw)
            raw = raw.ljust(outbytes, b"\0")
            rows.append(int.from_bytes(raw, "big"))
        glyph_rows.append(rows)

    fmt, p, e = table(PCF_BDF_ENCODINGS)
    min2, max2, min1, max1, _default = struct.unpack_from(e + "5h", data, p)
    cols = max2 - min2 + 1
    total = cols * (max1 - min1 + 1)
    idx = struct.unpack_from(e + "%dH" % total, data, p + 10)
    out = {}
    for k, gi in enumerate(idx):
        if gi == 0xFFFF:
            continue
        b1, b2 = min1 + k // cols, min2 + k % cols
        out[(b1 << 8) | b2] = glyph_rows[gi]
    return out


def jis_to_unicode(code):
    """JIS X 0208 row/cell code (e.g. 0x2422) -> Unicode code point or None."""
    try:
        s = bytes([(code >> 8) | 0x80, (code & 0xFF) | 0x80]).decode("euc_jp")
    except UnicodeDecodeError:
        return None
    return ord(s) if len(s) == 1 else None
