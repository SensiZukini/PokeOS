/* Bitmap font rendering (UTF-8). */
#ifndef POKEOS_FONT_H
#define POKEOS_FONT_H
#include <stdint.h>

typedef struct pk_font {
    uint8_t w, h, bpr;
    uint16_t count;
    const uint16_t *cps;
    const uint8_t *bits;
    const struct pk_font *wide;   /* fallback for full-width (Japanese) glyphs */
    int8_t wide_dy;               /* vertical offset of fallback glyphs */
} pk_font_t;

extern const pk_font_t font_small;  /* 6x12 */
extern const pk_font_t font_body;   /* 8x16 */
extern const pk_font_t font_title;  /* 12x24 */
extern const pk_font_t font_small_wide;  /* 12x12 JP */
extern const pk_font_t font_body_wide;   /* 16x16 JP */

struct fb;
/* Decode one UTF-8 codepoint; advances *s. Returns 0 at end. */
uint32_t utf8_next(const char **s);
int font_has(const pk_font_t *f, uint32_t cp);
int font_text_width(const pk_font_t *f, const char *s);
int font_cp_width(const pk_font_t *f, uint32_t cp);
/* Draws text; returns advance width. */
int font_draw(struct fb *fb, const pk_font_t *f, int x, int y, const char *s, uint16_t color);
/* Draws text clipped to max_w pixels with an ellipsis when needed. */
int font_draw_fit(struct fb *fb, const pk_font_t *f, int x, int y, int max_w, const char *s, uint16_t color);
/* Centered within [x, x+w). */
void font_draw_center(struct fb *fb, const pk_font_t *f, int x, int y, int w, const char *s, uint16_t color);
void font_draw_right(struct fb *fb, const pk_font_t *f, int right_x, int y, const char *s, uint16_t color);
#endif
