/* Home: Continue card + main sections. */
#include <stdio.h>
#include <string.h>

#include "app/app.h"
#include "data/dex_data.h"
#include "data/gen3_data.h"

enum { H_CONTINUE, H_WORLDS, H_PICO, H_DEX, H_TRAINER, H_SETTINGS, H_JOURNAL, H_COUNT, H_BUDDY = H_COUNT };
static int sel;
static int last_idx = -1;

static void find_last(app_t *a) {
    last_idx = -1;
    if (!a->lib || !a->cfg.last_game[0]) return;
    for (int i = 0; i < a->lib->count; i++)
        if (!strcmp(a->lib->games[i].path, a->cfg.last_game)) { last_idx = i; return; }
}

void home_enter(app_t *a) {
    if (a->depth == 1 && a->stack[0] == SCR_HOME && !a->home_visited) { sel = 0; a->home_visited = true; }
    find_last(a);
    app_buddy(a);
}

void home_key(app_t *a, int k) {
    /* layout: row0 = continue (full width), then 2 columns x 3 rows */
    /* row 0: Continue | Buddy; columns line up with Adventures | PICO HOME */
    if (k == KEY_UP) {
        if (sel == H_CONTINUE) sel = H_SETTINGS;
        else if (sel == H_BUDDY) sel = H_JOURNAL;
        else if (sel == H_WORLDS) sel = H_CONTINUE;
        else if (sel == H_PICO) sel = H_BUDDY;
        else sel -= 2;
    } else if (k == KEY_DOWN) {
        if (sel == H_CONTINUE) sel = H_WORLDS;
        else if (sel == H_BUDDY) sel = H_PICO;
        else if (sel == H_SETTINGS) sel = H_CONTINUE;
        else if (sel == H_JOURNAL) sel = H_BUDDY;
        else sel += 2;
    } else if (k == KEY_LEFT || k == KEY_RIGHT) {
        if (sel == H_CONTINUE) sel = H_BUDDY;
        else if (sel == H_BUDDY) sel = H_CONTINUE;
        else sel = ((sel - 1) ^ 1) + 1;
    } else if (k == KEY_A) {
        switch (sel) {
        case H_CONTINUE:
            if (last_idx >= 0) launch_game(a, last_idx);
            else app_push(a, SCR_WORLDS);
            break;
        case H_WORLDS: app_push(a, SCR_WORLDS); break;
        case H_PICO: app_push(a, SCR_PICO); break;
        case H_DEX: app_push(a, SCR_DEX); break;
        case H_TRAINER: app_push(a, SCR_TRAINER); break;
        case H_JOURNAL: app_push(a, SCR_JOURNAL); break;
        case H_SETTINGS: app_push(a, SCR_SETTINGS); break;
        case H_BUDDY: app_push(a, SCR_BUDDY); break;
        }
    }
}

static void tile(app_t *a, int x, int y, int w, int h, const char *title, const char *sub, bool focus, int icon) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    fb_round(ui->fb, x + 1, y + 2, w, h, 6, t->shadow);
    fb_round(ui->fb, x, y, w, h, 6, focus ? t->focus : t->panel);
    if (focus) fb_round_outline(ui->fb, x, y, w, h, 6, t->accent_dark);
    uint16_t fg = focus ? t->text_on_accent : t->text, dim = focus ? t->text_on_accent : t->text_dim;
    /* icon disc */
    int cx = x + 13, cy = y + h / 2;
    fb_circle(ui->fb, cx, cy, 10, focus ? t->accent_dark : t->panel_alt);
    switch (icon) {
    case 0: { static const char *p[] = {"#....", "###..", "#####", "###..", "#...."}; fb_pattern(ui->fb, cx - 4, cy - 5, p, 5, 2, fg); break; }
    case 1: { static const char *p[] = {".###.", "#...#", "#.#.#", "#...#", ".###."}; fb_pattern(ui->fb, cx - 5, cy - 5, p, 5, 2, fg); break; }
    case 2: ui_pokeball(ui, cx, cy, 7, t->bad, rgb(250, 250, 250), rgb(30, 30, 30)); break;
    case 3: { static const char *p[] = {"####.", "#..#.", "####.", "#..#.", "####."}; fb_pattern(ui->fb, cx - 4, cy - 5, p, 5, 2, fg); break; }
    case 4: { static const char *p[] = {"#.#.#", ".###.", "##.##", ".###.", "#.#.#"}; fb_pattern(ui->fb, cx - 5, cy - 5, p, 5, 2, fg); break; }
    case 5: { static const char *p[] = {"##.##", "#.#.#", "#.#.#", "#.#.#", "##.##"}; fb_pattern(ui->fb, cx - 5, cy - 5, p, 5, 2, fg); break; }
    case 6: { static const char *p[] = {"..#..", ".....", "..#..", "..#..", "..#.."}; fb_pattern(ui->fb, cx - 5, cy - 5, p, 5, 2, fg); break; }
    }
    font_draw_fit(ui->fb, &font_body, x + 27, y + (sub ? 3 : (h - 16) / 2), w - 28, title, fg);
    if (sub) font_draw_fit(ui->fb, &font_small, x + 27, y + h - 15, w - 28, sub, dim);
}

void home_draw(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    ui_background(ui);
    ui_header(ui, "PokéOS");

    /* Continue card */
    int x = 8, y = CONTENT_Y + 6, w = FB_W - 16 - 74, h = 54;
    bool f = sel == H_CONTINUE;
    fb_round(ui->fb, x + 1, y + 2, w, h, 8, t->shadow);
    fb_vgrad(ui->fb, x, y, w, h, f ? t->focus : t->panel, f ? t->accent_dark : t->panel_alt);
    fb_round_outline(ui->fb, x, y, w, h, 8, f ? t->accent_dark : t->panel_alt);
    uint16_t fg = f ? t->text_on_accent : t->text;
    char line[160];
    if (last_idx >= 0) {
        const lib_game_t *g = &a->lib->games[last_idx];
        font_draw(ui->fb, &font_small, x + 10, y + 6, "CONTINUE", f ? t->text_on_accent : t->accent);
        font_draw_fit(ui->fb, &font_body, x + 10, y + 18, w - 50, g->rom.entry->title, fg);
        snprintf(line, sizeof line, "%s · %s", g->rom.entry->region_label, pk_platform_name(g->rom.platform));
        font_draw_fit(ui->fb, &font_small, x + 10, y + 36, w - 50, line, f ? t->text_on_accent : t->text_dim);
        fb_circle(ui->fb, x + w - 24, y + h / 2, 14, f ? t->text_on_accent : t->accent);
        static const char *play[] = {"#...", "##..", "###.", "####", "###.", "##..", "#..."};
        fb_pattern(ui->fb, x + w - 28, y + h / 2 - 7, play, 7, 2, f ? t->accent_dark : t->text_on_accent);
    } else {
        int n = a->lib ? a->lib->count : 0;
        font_draw(ui->fb, &font_small, x + 10, y + 6, "WELCOME, TRAINER", f ? t->text_on_accent : t->accent);
        font_draw_fit(ui->fb, &font_body, x + 10, y + 18, w - 20, n ? "Pick a game" : "No games found yet", fg);
        if (n) snprintf(line, sizeof line, "%d game%s ready to play", n, n == 1 ? "" : "s");
        else snprintf(line, sizeof line, "See About: Adding games");
        font_draw_fit(ui->fb, &font_small, x + 10, y + 36, w - 20, line, f ? t->text_on_accent : t->text_dim);
    }

    /* Buddy card */
    {
        int bx = x + w + 6, bw = 68;
        bool bf = sel == H_BUDDY;
        const buddy_t *b = &a->buddy;
        fb_round(ui->fb, bx + 1, y + 2, bw, h, 8, t->shadow);
        fb_vgrad(ui->fb, bx, y, bw, h, bf ? t->focus : t->panel, bf ? t->accent_dark : t->panel_alt);
        fb_round_outline(ui->fb, bx, y, bw, h, 8, bf ? t->accent_dark : t->panel_alt);
        uint16_t bfg = bf ? t->text_on_accent : t->text_dim;
        if (b->active) {
            const gen3_species_info_t *si = &gen3_species[gen3_national_to_internal[b->species]];
            ui_sprite_t spr;
            if (ui_sprite_for(b->species, false, 40, &spr)) ui_sprite_draw(ui, &spr, bx + 14, y + 2, 40, 38, b->asleep);
            else ui_mon_token(ui, bx + 20, y + 6, 28, b->species, si->types[0], si->types[1], false, false, b->asleep);
            buddy_mood_t md = buddy_mood(b);
            const char *st = md == BMOOD_ASLEEP ? "Asleep" : md <= BMOOD_LONELY ? "Needs you" : "Buddy";
            int tw = font_text_width(&font_small, st);
            font_draw(ui->fb, &font_small, bx + (bw - tw) / 2, y + h - 14, st, md > BMOOD_ASLEEP && md <= BMOOD_LONELY && !bf ? t->bad : bfg);
            if (md > BMOOD_ASLEEP && md <= BMOOD_LONELY) fb_circle(ui->fb, bx + bw - 9, y + 9, 4, t->bad);
        } else {
            fb_circle(ui->fb, bx + bw / 2, y + 20, 13, bf ? t->accent_dark : t->panel_alt);
            font_draw(ui->fb, &font_body, bx + bw / 2 - 4, y + 12, "?", bf ? t->text_on_accent : t->text);
            int tw = font_text_width(&font_small, "Buddy");
            font_draw(ui->fb, &font_small, bx + (bw - tw) / 2, y + h - 14, "Buddy", bfg);
        }
    }

    static const char *titles[] = {NULL, "Adventures", "PICO HOME", "Pokédex", "Trainer", "Settings", "Journal"};
    char subs[7][48];
    int ng = a->lib ? a->lib->count : 0;
    snprintf(subs[1], 48, "%d game%s", ng, ng == 1 ? "" : "s");
    if (a->home_ok) snprintf(subs[2], 48, "%d stored", home_count(&a->home));
    else snprintf(subs[2], 48, "Storage");
    snprintf(subs[3], 48, "National #%d", DEX_MAX);
    snprintf(subs[4], 48, "Cards & saves");
    snprintf(subs[5], 48, "%s", theme_get(a->cfg.theme)->name);
    snprintf(subs[6], 48, "Your sessions");
    int ty = y + h + 8, tw = (FB_W - 16 - 6) / 2, th = 38;
    for (int i = H_WORLDS; i < H_COUNT; i++) {
        int col = (i - 1) % 2, row = (i - 1) / 2;
        tile(a, 8 + col * (tw + 6), ty + row * (th + 4), tw, th, titles[i], subs[i], sel == i, i - 1);
    }
    static const ui_hint_t hints[] = {{BTN_A, "Open"}, {0, NULL}};
    ui_footer(ui, hints);
}
