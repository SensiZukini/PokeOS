#include "ui/fb.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/util.h"

uint16_t rgb_mix(uint16_t a, uint16_t b, int t) {
    int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
    int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
    int r = ar + ((br - ar) * t >> 8), g = ag + ((bg - ag) * t >> 8), bl = ab + ((bb - ab) * t >> 8);
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

void fb_clip(fb_t *fb, int x, int y, int w, int h) {
    fb->cx0 = x < 0 ? 0 : x; fb->cy0 = y < 0 ? 0 : y;
    fb->cx1 = x + w > FB_W ? FB_W : x + w; fb->cy1 = y + h > FB_H ? FB_H : y + h;
}
void fb_noclip(fb_t *fb) { fb->cx0 = 0; fb->cy0 = 0; fb->cx1 = FB_W; fb->cy1 = FB_H; }

void fb_clear(fb_t *fb, uint16_t c) {
    for (int i = 0; i < FB_W * FB_H; i++) fb->px[i] = c;
    fb_noclip(fb);
}

void fb_pixel(fb_t *fb, int x, int y, uint16_t c) {
    if (x >= fb->cx0 && x < fb->cx1 && y >= fb->cy0 && y < fb->cy1) fb->px[y * FB_W + x] = c;
}

void fb_fill(fb_t *fb, int x, int y, int w, int h, uint16_t c) {
    int x0 = x < fb->cx0 ? fb->cx0 : x, y0 = y < fb->cy0 ? fb->cy0 : y;
    int x1 = x + w > fb->cx1 ? fb->cx1 : x + w, y1 = y + h > fb->cy1 ? fb->cy1 : y + h;
    for (int yy = y0; yy < y1; yy++) {
        uint16_t *row = fb->px + yy * FB_W;
        for (int xx = x0; xx < x1; xx++) row[xx] = c;
    }
}

void fb_blend(fb_t *fb, int x, int y, int w, int h, uint16_t c, int a) {
    int x0 = x < fb->cx0 ? fb->cx0 : x, y0 = y < fb->cy0 ? fb->cy0 : y;
    int x1 = x + w > fb->cx1 ? fb->cx1 : x + w, y1 = y + h > fb->cy1 ? fb->cy1 : y + h;
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++) fb->px[yy * FB_W + xx] = rgb_mix(fb->px[yy * FB_W + xx], c, a);
}

void fb_hline(fb_t *fb, int x, int y, int w, uint16_t c) { fb_fill(fb, x, y, w, 1, c); }
void fb_vline(fb_t *fb, int x, int y, int h, uint16_t c) { fb_fill(fb, x, y, 1, h, c); }
void fb_rect(fb_t *fb, int x, int y, int w, int h, uint16_t c) {
    fb_hline(fb, x, y, w, c); fb_hline(fb, x, y + h - 1, w, c);
    fb_vline(fb, x, y, h, c); fb_vline(fb, x + w - 1, y, h, c);
}

/* Inset of a rounded corner at row dy for radius r. */
static int corner_inset(int r, int dy) {
    if (dy >= r) return 0;
    int yy = r - dy, i = 0;
    while (i < r && (r - i) * (r - i) + (yy - 1) * (yy - 1) > r * r) i++;
    (void)yy;
    return i;
}

void fb_round(fb_t *fb, int x, int y, int w, int h, int r, uint16_t c) {
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    for (int dy = 0; dy < h; dy++) {
        int d = dy < r ? dy : (dy >= h - r ? h - 1 - dy : r);
        int in = corner_inset(r, d);
        fb_hline(fb, x + in, y + dy, w - 2 * in, c);
    }
}

void fb_round_outline(fb_t *fb, int x, int y, int w, int h, int r, uint16_t c) {
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    for (int dy = 0; dy < h; dy++) {
        int d = dy < r ? dy : (dy >= h - r ? h - 1 - dy : r);
        int in = corner_inset(r, d);
        if (dy == 0 || dy == h - 1) { fb_hline(fb, x + in, y + dy, w - 2 * in, c); continue; }
        int dn = dy + 1 < r ? dy + 1 : (dy + 1 >= h - r ? h - 2 - dy : r);
        int dp = dy - 1 < r ? dy - 1 : (dy - 1 >= h - r ? h - dy : r);
        int in2 = corner_inset(r, dn < dp ? dn : dp);
        int span = in2 > in ? in2 - in : 1;
        if (span < 1) span = 1;
        fb_hline(fb, x + in, y + dy, span, c);
        fb_hline(fb, x + w - in - span, y + dy, span, c);
    }
}

void fb_vgrad(fb_t *fb, int x, int y, int w, int h, uint16_t top, uint16_t bottom) {
    for (int dy = 0; dy < h; dy++) fb_hline(fb, x, y + dy, w, rgb_mix(top, bottom, h > 1 ? dy * 256 / (h - 1) : 0));
}

void fb_circle(fb_t *fb, int cx, int cy, int r, uint16_t c) {
    for (int dy = -r; dy <= r; dy++) {
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= r * r + r) dx++;
        fb_hline(fb, cx - dx, cy + dy, 2 * dx + 1, c);
    }
}

void fb_pattern(fb_t *fb, int x, int y, const char *const *rows, int n, int s, uint16_t c) {
    for (int r = 0; r < n; r++)
        for (int i = 0; rows[r][i]; i++)
            if (rows[r][i] == '#') fb_fill(fb, x + i * s, y + r * s, s, s, c);
}

/* ---- PNG writer (stored deflate blocks, no zlib dependency) ---- */
static void be32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = (uint8_t)v; }
static void chunk(FILE *f, const char *type, const uint8_t *data, uint32_t len) {
    uint8_t h[8];
    be32(h, len);
    memcpy(h + 4, type, 4);
    fwrite(h, 1, 8, f);
    if (len) fwrite(data, 1, len, f);
    uint32_t crc = pk_crc32(0, type, 4);
    crc = pk_crc32(crc, data, len);
    uint8_t c[4];
    be32(c, crc);
    fwrite(c, 1, 4, f);
}

int fb_write_png(const fb_t *fb, const char *path, int s) {
    if (s < 1) s = 1;
    if (s > 8) s = 8;
    int W = FB_W * s, H = FB_H * s;
    size_t rowlen = (size_t)W * 3 + 1, rawlen = rowlen * (size_t)H;
    uint8_t *raw = malloc(rawlen);
    if (!raw) return -1;
    for (int y = 0; y < H; y++) {
        uint8_t *r = raw + (size_t)y * rowlen;
        r[0] = 0;
        for (int x = 0; x < W; x++) {
            uint16_t p = fb->px[(y / s) * FB_W + x / s];
            int R = (p >> 11) & 31, G = (p >> 5) & 63, B = p & 31;
            r[1 + x * 3] = (uint8_t)((R << 3) | (R >> 2));
            r[2 + x * 3] = (uint8_t)((G << 2) | (G >> 4));
            r[3 + x * 3] = (uint8_t)((B << 3) | (B >> 2));
        }
    }
    size_t nblocks = (rawlen + 65534) / 65535;
    size_t zlen = 2 + rawlen + nblocks * 5 + 4;
    uint8_t *z = malloc(zlen);
    if (!z) { free(raw); return -1; }
    size_t o = 0;
    z[o++] = 0x78; z[o++] = 0x01;
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < rawlen; i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
    for (size_t off = 0; off < rawlen; off += 65535) {
        size_t n = rawlen - off > 65535 ? 65535 : rawlen - off;
        z[o++] = off + n >= rawlen ? 1 : 0;
        z[o++] = (uint8_t)n; z[o++] = (uint8_t)(n >> 8);
        z[o++] = (uint8_t)~n; z[o++] = (uint8_t)(~n >> 8);
        memcpy(z + o, raw + off, n);
        o += n;
    }
    be32(z + o, (b << 16) | a);
    o += 4;
    FILE *f = fopen(path, "wb");
    if (!f) { free(raw); free(z); return -1; }
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);
    uint8_t ihdr[13];
    be32(ihdr, (uint32_t)W); be32(ihdr + 4, (uint32_t)H);
    ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
    chunk(f, "IHDR", ihdr, 13);
    chunk(f, "IDAT", z, (uint32_t)o);
    chunk(f, "IEND", NULL, 0);
    int ok = fclose(f) == 0;
    free(raw);
    free(z);
    return ok ? 0 : -1;
}
