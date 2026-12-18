/* Adventures: local library grouped by region, plus game details. */
#include <stdio.h>
#include <string.h>

#include "app/app.h"

/* Display rows: region headers interleaved with games. */
typedef struct { int game; const char *region; } row_t;
static row_t rows[LIB_MAX_GAMES + 8];
static int nrows;
static ui_list_t list;
#define ROW_H 30

static void build_rows(app_t *a) {
    nrows = 0;
    const char *last = NULL;
    for (int i = 0; a->lib && i < a->lib->count; i++) {
        const char *r = a->lib->games[i].rom.entry->region_label;
        if (!last || strcmp(last, r)) { rows[nrows].game = -1; rows[nrows].region = r; nrows++; last = r; }
        rows[nrows].game = i; rows[nrows].region = r; nrows++;
    }
}

static void skip_header(int dir) {
    if (nrows == 0) return;
    for (int n = 0; n < nrows && rows[list.sel].game < 0; n++) {
        list.sel = (list.sel + dir + nrows) % nrows;
    }
    ui_list_set(&list, nrows, list.visible);
}

void worlds_enter(app_t *a) {
    app_rescan(a);
    build_rows(a);
    ui_list_set(&list, nrows, CONTENT_H / ROW_H);
    skip_header(1);
}

static bool has_events(app_t *a, int g) {
    const ev_def_t *e[8];
    return g >= 0 && app_game_events(&a->lib->games[g], e, 8) > 0;
}

static void open_events(app_t *a, int g) {
    if (!has_events(a, g)) return;
    a->events_game = g;
    app_push(a, SCR_EVENTS);
}

void worlds_key(app_t *a, int k) {
    if (k == KEY_B || k == KEY_MENU) { app_pop(a); return; }
    if (nrows == 0) return;
    int before = list.sel;
    if (ui_list_key(&list, k)) skip_header(list.sel >= before ? 1 : -1);
    if (k == KEY_UP && list.sel == 0) skip_header(1);
    int g = rows[list.sel].game;
    if (g < 0) return;
    if (k == KEY_A) launch_game(a, g);
    else if (k == KEY_X) { a->gameinfo_index = g; app_push(a, SCR_GAMEINFO); }
    else if (k == KEY_Y) open_events(a, g);
}

static const char *save_state(const lib_game_t *g) {
    if (g->save_ambiguous) return "Two save files found";
    if (g->save_path[0]) return "Save found";
    return "No save yet";
}

void worlds_draw(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    ui_background(ui);
    ui_header(ui, "Adventures");
    if (nrows == 0) {
        ui_panel(ui, 10, CONTENT_Y + 12, FB_W - 20, CONTENT_H - 24);
        font_draw(ui->fb, &font_body, 20, CONTENT_Y + 22, "No games found", t->text);
        ui_wrap(ui, &font_small, 20, CONTENT_Y + 46, FB_W - 40, 13,
                "Copy your own legally obtained Pokémon game files into the Game Boy Advance, "
                "Game Boy Color or Game Boy folders on the SD card. PokéOS never ships games. "
                "Unrecognised files are ignored.", t->text_dim, 9);
        static const ui_hint_t h[] = {{BTN_B, "Back"}, {0, NULL}};
        ui_footer(ui, h);
        return;
    }
    for (int i = 0; i < list.visible && list.top + i < nrows; i++) {
        const row_t *r = &rows[list.top + i];
        int y = CONTENT_Y + i * ROW_H;
        if (r->game < 0) {
            font_draw(ui->fb, &font_small, 10, y + 14, r->region, t->accent);
            fb_hline(ui->fb, 14 + font_text_width(&font_small, r->region), y + 20, FB_W - 34 - font_text_width(&font_small, r->region), t->text_dim);
            continue;
        }
        const lib_game_t *g = &a->lib->games[r->game];
        bool f = list.top + i == list.sel;
        fb_round(ui->fb, 6, y + 2, FB_W - 18, ROW_H - 4, 5, f ? t->focus : t->panel);
        uint16_t fg = f ? t->text_on_accent : t->text, dim = f ? t->text_on_accent : t->text_dim;
        /* cartridge glyph */
        uint16_t cart = g->rom.platform == PK_PLAT_GBA ? rgb(120, 110, 200) : g->rom.platform == PK_PLAT_GBC ? rgb(220, 120, 60) : rgb(150, 150, 140);
        fb_round(ui->fb, 11, y + 6, 14, 18, 2, cart);
        fb_fill(ui->fb, 13, y + 8, 10, 7, rgb(235, 235, 225));
        font_draw_fit(ui->fb, &font_body, 31, y + 3, FB_W - 70, g->rom.entry->title, fg);
        char sub[96];
        snprintf(sub, sizeof sub, "%s · %s · %s", pk_platform_name(g->rom.platform), g->rom.entry->language, save_state(g));
        font_draw_fit(ui->fb, &font_small, 31, y + 16, FB_W - 70, sub, dim);
        if (!g->rom.header_ok) font_draw_right(ui->fb, &font_small, FB_W - 18, y + 4, "!", t->warn);
    }
    ui_scrollbar(ui, FB_W - 8, CONTENT_Y + 2, CONTENT_H - 4, list.top, list.visible, nrows);
    static const ui_hint_t h[] = {{BTN_A, "Play"}, {BTN_X, "Details"}, {BTN_B, "Back"}, {0, NULL}};
    static const ui_hint_t he[] = {{BTN_A, "Play"}, {BTN_X, "Info"}, {BTN_Y, "Events"}, {BTN_B, "Back"}, {0, NULL}};
    ui_footer(ui, has_events(a, rows[list.sel].game) ? he : h);
}

/* ---- Game details ---- */
void gameinfo_key(app_t *a, int k) {
    if (k == KEY_B || k == KEY_MENU) app_pop(a);
    else if (k == KEY_A) launch_game(a, a->gameinfo_index);
    else if (k == KEY_Y) open_events(a, a->gameinfo_index);
}

static void cap_line(app_t *a, int y, const char *name, pk_cap_status_t s) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    uint16_t c = s == CAP_VERIFIED ? t->good : s == CAP_EXPERIMENTAL ? t->warn : t->text_dim;
    fb_circle(ui->fb, 20, y + 6, 3, c);
    font_draw(ui->fb, &font_small, 28, y, name, t->text);
    font_draw_right(ui->fb, &font_small, FB_W - 16, y, s == CAP_VERIFIED ? "Verified" : s == CAP_EXPERIMENTAL ? "Experimental" : "Not supported", c);
}

void gameinfo_draw(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    ui_background(ui);
    const lib_game_t *g = &a->lib->games[a->gameinfo_index];
    const pk_game_entry_t *e = g->rom.entry;
    ui_header(ui, e->title);
    ui_panel(ui, 8, CONTENT_Y + 6, FB_W - 16, 62);
    char l[160];
    snprintf(l, sizeof l, "%s · %s · %d · lang %s", e->region_label, pk_platform_name(g->rom.platform), e->year, e->language);
    font_draw_fit(ui->fb, &font_small, 16, CONTENT_Y + 12, FB_W - 32, l, t->text);
    snprintf(l, sizeof l, "File: %s", g->file);
    font_draw_fit(ui->fb, &font_small, 16, CONTENT_Y + 26, FB_W - 32, l, t->text_dim);
    snprintf(l, sizeof l, "Header %s · %s", g->rom.header_ok ? "OK" : "checksum mismatch", g->rom.hash_verified ? "known dump" : "dump not verified");
    font_draw_fit(ui->fb, &font_small, 16, CONTENT_Y + 40, FB_W - 32, l, g->rom.header_ok ? t->text_dim : t->warn);
    snprintf(l, sizeof l, "Save: %s", g->save_path[0] ? (strrchr(g->save_path, '/') ? strrchr(g->save_path, '/') + 1 : g->save_path) : "none yet");
    font_draw_fit(ui->fb, &font_small, 16, CONTENT_Y + 54, FB_W - 32, l, g->save_ambiguous ? t->warn : t->text_dim);

    int y = CONTENT_Y + 76;
    font_draw(ui->fb, &font_small, 12, y, "POKÉOS SUPPORT", t->accent);
    y += 15;
    ui_panel(ui, 8, y - 2, FB_W - 16, 6 * 15 + 6);
    cap_line(a, y + 1, "Play", e->caps.launch);
    cap_line(a, y + 16, "Trainer info", e->caps.read_trainer);
    cap_line(a, y + 31, "Party", e->caps.read_party);
    cap_line(a, y + 46, "PC boxes", e->caps.read_boxes);
    cap_line(a, y + 61, "Pokédex progress", e->caps.read_dex);
    cap_line(a, y + 76, "PICO HOME transfers", e->caps.write_boxes);
    static const ui_hint_t h[] = {{BTN_A, "Play"}, {BTN_B, "Back"}, {0, NULL}};
    static const ui_hint_t he[] = {{BTN_A, "Play"}, {BTN_Y, "Events"}, {BTN_B, "Back"}, {0, NULL}};
    ui_footer(ui, has_events(a, a->gameinfo_index) ? he : h);
}
