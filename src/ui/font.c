#include "ui/font.h"

#include <string.h>

#include "ui/fb.h"

uint32_t utf8_next(const char **ps) {
    const unsigned char *s = (const unsigned char *)*ps;
    uint32_t c = s[0];
    if (!c) return 0;
    int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
    if (n == 1) { *ps += 1; return c < 0x80 ? c : 0xFFFD; }
    c &= (0x3F >> (n - 1));
    for (int i = 1; i < n; i++) {
        if ((s[i] & 0xC0) != 0x80) { *ps += i; return 0xFFFD; }
        c = (c << 6) | (s[i] & 0x3F);
    }
    *ps += n;
    return c;
}

static int glyph_index(const pk_font_t *f, uint32_t cp) {
    int lo = 0, hi = f->count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (f->cps[mid] == cp) return mid;
        if (f->cps[mid] < cp) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

int font_has(const pk_font_t *f, uint32_t cp) { return glyph_index(f, cp) >= 0; }

int font_text_width(const pk_font_t *f, const char *s) {
    int n = 0;
    while (utf8_next(&s)) n++;
    return n * f->w;
}

static void draw_glyph(fb_t *fb, const pk_font_t *f, int x, int y, uint32_t cp, uint16_t color) {
    int gi = glyph_index(f, cp);
    if (gi < 0) gi = glyph_index(f, '?');
    if (gi < 0) return;
    const uint8_t *g = f->bits + (size_t)gi * f->h * f->bpr;
    for (int r = 0; r < f->h; r++)
        for (int c = 0; c < f->w; c++)
            if (g[r * f->bpr + c / 8] & (0x80 >> (c % 8))) fb_pixel(fb, x + c, y + r, color);
}

int font_draw(fb_t *fb, const pk_font_t *f, int x, int y, const char *s, uint16_t color) {
    int x0 = x;
    uint32_t cp;
    while ((cp = utf8_next(&s))) { draw_glyph(fb, f, x, y, cp, color); x += f->w; }
    return x - x0;
}

int font_draw_fit(fb_t *fb, const pk_font_t *f, int x, int y, int max_w, const char *s, uint16_t color) {
    int total = font_text_width(f, s);
    if (total <= max_w) return font_draw(fb, f, x, y, s, color);
    int maxc = max_w / f->w - 1, n = 0, x0 = x;
    uint32_t cp;
    while (n < maxc && (cp = utf8_next(&s))) { draw_glyph(fb, f, x, y, cp, color); x += f->w; n++; }
    /* ellipsis: three pixels at baseline */
    int by = y + f->h - (f->h >= 16 ? 5 : 3);
    for (int i = 0; i < 3; i++) fb_pixel(fb, x + 1 + i * 2, by, color);
    return x + f->w - x0;
}

void font_draw_center(fb_t *fb, const pk_font_t *f, int x, int y, int w, const char *s, uint16_t color) {
    int tw = font_text_width(f, s);
    if (tw > w) font_draw_fit(fb, f, x, y, w, s, color);
    else font_draw(fb, f, x + (w - tw) / 2, y, s, color);
}

void font_draw_right(fb_t *fb, const pk_font_t *f, int rx, int y, const char *s, uint16_t color) {
    font_draw(fb, f, rx - font_text_width(f, s), y, s, color);
}
