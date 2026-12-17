/* PokéUI shared components. */
#ifndef POKEOS_WIDGETS_H
#define POKEOS_WIDGETS_H
#include <stdbool.h>
#include "ui/fb.h"
#include "ui/font.h"
#include "ui/theme.h"

#define HEADER_H 26
#define FOOTER_H 20
#define CONTENT_Y HEADER_H
#define CONTENT_H (FB_H - HEADER_H - FOOTER_H)

typedef struct {
    fb_t *fb;
    const theme_t *th;
    int battery_pct;      /* -1 unknown: indicator hidden */
    bool charging;
    char clock[8];        /* "" hides the clock */
    bool animations;
    unsigned frame;
} ui_t;

typedef enum { BTN_A, BTN_B, BTN_X, BTN_Y, BTN_L, BTN_R, BTN_START, BTN_MENU } ui_btn_t;

void ui_background(ui_t *ui);
void ui_header(ui_t *ui, const char *title);
/* hints: pairs of (button, label), terminated by label == NULL */
typedef struct { ui_btn_t btn; const char *label; } ui_hint_t;
void ui_footer(ui_t *ui, const ui_hint_t *hints);
void ui_panel(ui_t *ui, int x, int y, int w, int h);
void ui_button_glyph(ui_t *ui, int x, int y, ui_btn_t b);
int ui_type_badge(ui_t *ui, int x, int y, int type, bool small);
void ui_stat_bar(ui_t *ui, int x, int y, int w, int h, int value, int max, uint16_t color);
void ui_pokeball(ui_t *ui, int cx, int cy, int r, uint16_t top, uint16_t bottom, uint16_t line);
/* Procedural token for a Pokémon (no copyrighted sprite). */
void ui_mon_token(ui_t *ui, int x, int y, int size, int national, int type1, int type2, bool shiny, bool egg, bool dim);
int ui_wrap(ui_t *ui, const pk_font_t *f, int x, int y, int w, int line_h, const char *text, uint16_t color, int max_lines);
void ui_scrollbar(ui_t *ui, int x, int y, int h, int first, int visible, int total);
void ui_dim(ui_t *ui);
void ui_toast(ui_t *ui, const char *text, bool error);

/* Simple vertical list state. */
typedef struct {
    int sel, top, count, visible;
} ui_list_t;
void ui_list_set(ui_list_t *l, int count, int visible);
bool ui_list_key(ui_list_t *l, int key);  /* true if selection changed */
#endif
