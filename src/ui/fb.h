/* 240x240 RGB565 software framebuffer and drawing primitives. */
#ifndef POKEOS_FB_H
#define POKEOS_FB_H
#include <stdbool.h>
#include <stdint.h>

#define FB_W 240
#define FB_H 240

typedef struct fb {
    uint16_t px[FB_W * FB_H];
    int cx0, cy0, cx1, cy1;  /* clip rect, inclusive-exclusive */
} fb_t;

static inline uint16_t rgb(int r, int g, int b) {
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
uint16_t rgb_mix(uint16_t a, uint16_t b, int t256); /* t=0 -> a, 256 -> b */

void fb_clip(fb_t *fb, int x, int y, int w, int h);
void fb_noclip(fb_t *fb);
void fb_clear(fb_t *fb, uint16_t c);
void fb_pixel(fb_t *fb, int x, int y, uint16_t c);
void fb_fill(fb_t *fb, int x, int y, int w, int h, uint16_t c);
void fb_blend(fb_t *fb, int x, int y, int w, int h, uint16_t c, int alpha256);
void fb_rect(fb_t *fb, int x, int y, int w, int h, uint16_t c);
void fb_round(fb_t *fb, int x, int y, int w, int h, int r, uint16_t c);
void fb_round_outline(fb_t *fb, int x, int y, int w, int h, int r, uint16_t c);
void fb_vgrad(fb_t *fb, int x, int y, int w, int h, uint16_t top, uint16_t bottom);
void fb_circle(fb_t *fb, int cx, int cy, int r, uint16_t c);
void fb_hline(fb_t *fb, int x, int y, int w, uint16_t c);
void fb_vline(fb_t *fb, int x, int y, int h, uint16_t c);
/* Draws a 1-bit pattern (rows of '#'/'.' strings) scaled by s. */
void fb_pattern(fb_t *fb, int x, int y, const char *const *rows, int nrows, int s, uint16_t c);
/* Writes a PNG (uncompressed deflate) of the framebuffer, scale 1..8. */
int fb_write_png(const fb_t *fb, const char *path, int scale);
#endif
