#include "ui/widgets.h"

#include <stdio.h>
#include <string.h>

#include "app/input.h"

void ui_background(ui_t *ui) {
    fb_noclip(ui->fb);
    fb_vgrad(ui->fb, 0, 0, FB_W, FB_H, ui->th->bg_top, ui->th->bg_bottom);
    /* subtle pixel grid texture every 8px for a handheld feel */
    for (int y = 4; y < FB_H; y += 8)
        for (int x = 4; x < FB_W; x += 8) fb_pixel(ui->fb, x, y, rgb_mix(ui->th->bg_top, ui->th->bg_bottom, 160));
}

static void battery_icon(ui_t *ui, int x, int y) {
    const theme_t *t = ui->th;
    fb_rect(ui->fb, x, y, 18, 10, t->text_on_accent);
    fb_fill(ui->fb, x + 18, y + 3, 2, 4, t->text_on_accent);
    int pct = ui->battery_pct < 0 ? 0 : ui->battery_pct > 100 ? 100 : ui->battery_pct;
    int w = (14 * pct + 50) / 100;
    uint16_t c = pct <= 15 ? t->bad : t->text_on_accent;
    fb_fill(ui->fb, x + 2, y + 2, w, 6, c);
    if (ui->charging) {
        static const char *bolt[] = {"..#.", ".##.", "####", ".##.", ".#.."};
        fb_pattern(ui->fb, x + 7, y + 2, bolt, 5, 1, t->accent_dark);
    }
}

void ui_header(ui_t *ui, const char *title) {
    const theme_t *t = ui->th;
    fb_fill(ui->fb, 0, 0, FB_W, HEADER_H, t->accent);
    fb_hline(ui->fb, 0, HEADER_H - 2, FB_W, t->accent_dark);
    fb_hline(ui->fb, 0, HEADER_H - 1, FB_W, t->shadow);
    ui_pokeball(ui, 12, 12, 7, t->text_on_accent, t->accent_dark, t->accent_dark);
    int right = FB_W - 6;
    if (ui->battery_pct >= 0) { right -= 22; battery_icon(ui, right, 8); right -= 6; }
    if (ui->clock[0]) { int w = font_text_width(&font_small, ui->clock); font_draw(ui->fb, &font_small, right - w, 7, ui->clock, t->text_on_accent); right -= w + 6; }
    font_draw_fit(ui->fb, &font_body, 24, 5, right - 26, title, t->text_on_accent);
}

void ui_button_glyph(ui_t *ui, int x, int y, ui_btn_t b) {
    static const char *lab[] = {"A", "B", "X", "Y", "L", "R", "ST", "M"};
    const theme_t *t = ui->th;
    if (b == BTN_L || b == BTN_R || b == BTN_START || b == BTN_MENU) {
        int w = b == BTN_START ? 18 : 14;
        fb_round(ui->fb, x, y, w, 12, 3, t->text);
        font_draw_center(ui->fb, &font_small, x, y, w, lab[b], t->panel);
        return;
    }
    fb_circle(ui->fb, x + 6, y + 6, 6, t->text);
    font_draw(ui->fb, &font_small, x + 3, y, lab[b], t->panel);
}

void ui_footer(ui_t *ui, const ui_hint_t *h) {
    const theme_t *t = ui->th;
    int y = FB_H - FOOTER_H;
    fb_fill(ui->fb, 0, y, FB_W, FOOTER_H, t->panel);
    fb_hline(ui->fb, 0, y, FB_W, t->accent_dark);
    int x = 6;
    for (; h && h->label; h++) {
        ui_button_glyph(ui, x, y + 4, h->btn);
        int gw = (h->btn == BTN_START) ? 18 : 14;
        x += gw + 3;
        x += font_draw(ui->fb, &font_small, x, y + 4, h->label, t->text) + 9;
    }
}

void ui_panel(ui_t *ui, int x, int y, int w, int h) {
    fb_round(ui->fb, x + 1, y + 2, w, h, 5, ui->th->shadow);
    fb_round(ui->fb, x, y, w, h, 5, ui->th->panel);
}

int ui_type_badge(ui_t *ui, int x, int y, int type, bool small) {
    extern const char *const gen3_type_name_en[];
    const char *n = (type >= 0 && type < 18) ? gen3_type_name_en[type] : "???";
    char up[16];
    snprintf(up, sizeof up, "%s", n);
    for (char *c = up; *c; c++) if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 32);
    const pk_font_t *f = &font_small;
    int w = small ? 44 : 56, h = small ? 13 : 14;
    uint16_t c = type_color(type);
    fb_round(ui->fb, x, y, w, h, 4, c);
    fb_hline(ui->fb, x + 3, y + h - 1, w - 6, rgb_mix(c, 0, 90));
    font_draw_center(ui->fb, f, x, y + (h - f->h) / 2 + 1, w, up, rgb(255, 255, 255));
    return w;
}

void ui_stat_bar(ui_t *ui, int x, int y, int w, int h, int v, int max, uint16_t color) {
    fb_fill(ui->fb, x, y, w, h, ui->th->panel_alt);
    int fw = max > 0 ? (w * (v > max ? max : v)) / max : 0;
    fb_fill(ui->fb, x, y, fw, h, color);
}

void ui_pokeball(ui_t *ui, int cx, int cy, int r, uint16_t top, uint16_t bottom, uint16_t line) {
    fb_circle(ui->fb, cx, cy, r, line);
    fb_circle(ui->fb, cx, cy, r - 1, bottom);
    fb_clip(ui->fb, cx - r, cy - r, 2 * r + 1, r);
    fb_circle(ui->fb, cx, cy, r - 1, top);
    fb_noclip(ui->fb);
    fb_hline(ui->fb, cx - r, cy, 2 * r + 1, line);
    fb_circle(ui->fb, cx, cy, r / 3 + 1, line);
    fb_circle(ui->fb, cx, cy, r / 3, bottom == top ? line : rgb(250, 250, 250));
}

void ui_mon_token(ui_t *ui, int x, int y, int size, int national, int t1, int t2, bool shiny, bool egg, bool dim) {
    uint16_t c1 = egg ? rgb(236, 228, 196) : type_color(t1), c2 = egg ? rgb(196, 220, 160) : type_color(t2);
    if (dim) { c1 = rgb_mix(c1, ui->th->panel, 150); c2 = rgb_mix(c2, ui->th->panel, 150); }
    int r = size / 2 - 1, cx = x + size / 2, cy = y + size / 2;
    fb_circle(ui->fb, cx, cy + 1, r, ui->th->shadow);
    fb_circle(ui->fb, cx, cy, r, c1);
    if (t2 != t1 && !egg) {
        fb_clip(ui->fb, cx, y, size / 2 + 1, size);
        fb_circle(ui->fb, cx, cy, r, c2);
        fb_noclip(ui->fb);
    }
    fb_circle(ui->fb, cx - r / 3, cy - r / 3, r / 4, rgb_mix(c1, rgb(255, 255, 255), 120));
    if (egg) {
        font_draw_center(ui->fb, &font_small, x, cy - 6, size, "EGG", rgb(90, 80, 60));
    } else {
        char num[8];
        snprintf(num, sizeof num, "%d", national);
        const pk_font_t *f = size >= 30 && national < 100 ? &font_body : &font_small;
        int tw = font_text_width(f, num);
        int tx = cx - tw / 2, ty = cy - f->h / 2;
        font_draw(ui->fb, f, tx + 1, ty + 1, num, rgb(0, 0, 0));
        font_draw(ui->fb, f, tx, ty, num, rgb(255, 255, 255));
    }
    if (shiny) {
        static const char *star[] = {"..#..", "..#..", "#####", ".###.", ".#.#."};
        fb_pattern(ui->fb, x + size - 8, y, star, 5, 1, rgb(255, 220, 40));
    }
}

int ui_wrap(ui_t *ui, const pk_font_t *f, int x, int y, int w, int lh, const char *text, uint16_t color, int max_lines) {
    int lines = 0;
    const char *p = text;
    char line[128];
    while (*p && lines < max_lines) {
        /* take glyphs while they fit in w pixels, break at last space */
        const char *s = p, *last_space = NULL, *end = p;
        int px = 0;
        bool full = false;
        while (*s) {
            if (*s == '\n') break;
            const char *q = s;
            int cw = font_cp_width(f, utf8_next(&q));
            if (px + cw > w) { full = true; break; }
            if (*s == ' ') last_space = s;
            px += cw;
            s = q;
            end = s;
        }
        if (end == p && *s && *s != '\n') { utf8_next(&s); end = s; }  /* always progress */
        if (full && last_space && last_space > p) end = last_space;
        size_t len = (size_t)(end - p);
        if (len >= sizeof line) len = sizeof line - 1;
        memcpy(line, p, len);
        line[len] = 0;
        font_draw(ui->fb, f, x, y + lines * lh, line, color);
        lines++;
        p = end;
        while (*p == ' ' || *p == '\n') p++;
    }
    return lines;
}

void ui_scrollbar(ui_t *ui, int x, int y, int h, int first, int visible, int total) {
    if (total <= visible) return;
    fb_fill(ui->fb, x, y, 3, h, ui->th->panel_alt);
    int th = h * visible / total;
    if (th < 8) th = 8;
    int ty = y + (h - th) * first / (total - visible);
    fb_fill(ui->fb, x, ty, 3, th, ui->th->accent);
}

void ui_dim(ui_t *ui) { fb_blend(ui->fb, 0, 0, FB_W, FB_H, ui->th->shadow, 150); }

void ui_toast(ui_t *ui, const char *text, bool error) {
    int w = FB_W - 24, h = 40, x = 12, y = FB_H - FOOTER_H - h - 8;
    fb_round(ui->fb, x + 1, y + 2, w, h, 6, ui->th->shadow);
    fb_round(ui->fb, x, y, w, h, 6, error ? ui->th->bad : ui->th->accent_dark);
    ui_wrap(ui, &font_small, x + 8, y + 8, w - 16, 13, text, ui->th->text_on_accent, 2);
}

void ui_list_set(ui_list_t *l, int count, int visible) {
    l->count = count;
    l->visible = visible;
    if (l->sel >= count) l->sel = count > 0 ? count - 1 : 0;
    if (l->sel < 0) l->sel = 0;
    if (l->top > l->sel) l->top = l->sel;
    if (l->sel >= l->top + visible) l->top = l->sel - visible + 1;
    if (l->top < 0) l->top = 0;
}

bool ui_list_key(ui_list_t *l, int key) {
    int old = l->sel;
    if (l->count <= 0) return false;
    if (key == KEY_UP) l->sel = l->sel > 0 ? l->sel - 1 : l->count - 1;
    else if (key == KEY_DOWN) l->sel = l->sel + 1 < l->count ? l->sel + 1 : 0;
    else if (key == KEY_L) { l->sel -= l->visible; if (l->sel < 0) l->sel = 0; }
    else if (key == KEY_R) { l->sel += l->visible; if (l->sel >= l->count) l->sel = l->count - 1; }
    ui_list_set(l, l->count, l->visible);
    return old != l->sel;
}
