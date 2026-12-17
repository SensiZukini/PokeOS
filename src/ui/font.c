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

/* Finds the glyph for cp in f or its wide fallback; returns the font used. */
static const pk_font_t *lookup(const pk_font_t *f, uint32_t cp, int *gi) {
    *gi = glyph_index(f, cp);
    if (*gi >= 0) return f;
    if (f->wide) {
        *gi = glyph_index(f->wide, cp);
        if (*gi >= 0) return f->wide;
    }
    *gi = glyph_index(f, '?');
    return f;
}

static int advance(const pk_font_t *f, const pk_font_t *used) {
    return used == f ? f->w : 2 * f->w;   /* wide glyphs occupy two cells */
}

int font_has(const pk_font_t *f, uint32_t cp) {
    return glyph_index(f, cp) >= 0 || (f->wide && glyph_index(f->wide, cp) >= 0);
}

int font_cp_width(const pk_font_t *f, uint32_t cp) {
    int gi;
    return advance(f, lookup(f, cp, &gi));
}

int font_text_width(const pk_font_t *f, const char *s) {
    int w = 0, gi;
    uint32_t cp;
    while ((cp = utf8_next(&s))) w += advance(f, lookup(f, cp, &gi));
    return w;
}

static int draw_glyph(fb_t *fb, const pk_font_t *f, int x, int y, uint32_t cp, uint16_t color) {
    int gi;
    const pk_font_t *u = lookup(f, cp, &gi);
    int adv = advance(f, u);
    if (gi < 0) return adv;
    const uint8_t *g = u->bits + (size_t)gi * u->h * u->bpr;
    int ox = u == f ? 0 : (adv - u->w) / 2, oy = u == f ? 0 : f->wide_dy;
    for (int r = 0; r < u->h; r++)
        for (int c = 0; c < u->w; c++)
            if (g[r * u->bpr + c / 8] & (0x80 >> (c % 8))) fb_pixel(fb, x + ox + c, y + oy + r, color);
    return adv;
}

int font_draw(fb_t *fb, const pk_font_t *f, int x, int y, const char *s, uint16_t color) {
    int x0 = x;
    uint32_t cp;
    while ((cp = utf8_next(&s))) x += draw_glyph(fb, f, x, y, cp, color);
    return x - x0;
}

int font_draw_fit(fb_t *fb, const pk_font_t *f, int x, int y, int max_w, const char *s, uint16_t color) {
    int total = font_text_width(f, s);
    if (total <= max_w) return font_draw(fb, f, x, y, s, color);
    int limit = max_w - f->w, x0 = x, gi;
    uint32_t cp;
    const char *p = s;
    while ((cp = utf8_next(&p))) {
        int adv = advance(f, lookup(f, cp, &gi));
        if (x - x0 + adv > limit) break;
        x += draw_glyph(fb, f, x, y, cp, color);
    }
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
