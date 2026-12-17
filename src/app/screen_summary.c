/* Pokémon summary: Info / Stats / Moves pages. Read-only. */
#include <stdio.h>
#include <string.h>

#include "app/app.h"
#include "data/gen3_data.h"

void summary_key(app_t *a, int k) {
    if (k == KEY_B || k == KEY_MENU) app_pop(a);
    else if (k == KEY_RIGHT || k == KEY_R) a->summary_page = (a->summary_page + 1) % 3;
    else if (k == KEY_LEFT || k == KEY_L) a->summary_page = (a->summary_page + 2) % 3;
}

static void kv(app_t *a, int y, const char *k, const char *v) {
    font_draw(a->ui.fb, &font_small, 14, y, k, a->ui.th->text_dim);
    font_draw_fit(a->ui.fb, &font_small, 86, y, FB_W - 100, v, a->ui.th->text);
}

static const char *safe(const char *const *tab, int n, int i) { return (i >= 0 && i < n && tab[i]) ? tab[i] : "?"; }

void summary_draw(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    const gen3_pk3_t *p = &a->summary.pk;
    ui_background(ui);
    ui_header(ui, "Summary");
    int t1 = 0, t2 = 0;
    const gen3_species_info_t *si = p->species < GEN3_NUM_SPECIES ? &gen3_species[p->species] : NULL;
    if (si) { t1 = si->types[0]; t2 = si->types[1]; }

    /* identity card */
    int y0 = CONTENT_Y + 4;
    ui_panel(ui, 6, y0, FB_W - 12, 56);
    ui_mon_token(ui, 12, y0 + 6, 44, p->national, t1, t2, p->shiny, p->is_egg, false);
    char nick[32], l[128];
    gen3_pk3_nickname(p, nick, sizeof nick);
    font_draw_fit(ui->fb, &font_body, 62, y0 + 4, 120, p->is_egg ? "Egg" : nick, t->text);
    if (!p->is_egg) {
        snprintf(l, sizeof l, "Lv%d", p->level);
        font_draw_right(ui->fb, &font_body, FB_W - 12, y0 + 4, l, t->text);
        const char *g = p->gender == 0 ? "♂" : p->gender == 1 ? "♀" : "";
        snprintf(l, sizeof l, "#%03d %s %s", p->national, p->national ? pk_species_name_en[p->national] : "?", g);
        font_draw_fit(ui->fb, &font_small, 62, y0 + 22, FB_W - 74, l, t->text_dim);
        int bx = 62;
        bx += ui_type_badge(ui, bx, y0 + 38, t1, true) + 4;
        if (t2 != t1) ui_type_badge(ui, bx, y0 + 38, t2, true);
    }
    if (p->shiny) font_draw_right(ui->fb, &font_small, FB_W - 12, y0 + 40, "★ Shiny", rgb(230, 180, 30));

    /* tabs */
    static const char *tabs[] = {"Info", "Stats", "Moves"};
    int ty = y0 + 60, tw = (FB_W - 12) / 3;
    for (int i = 0; i < 3; i++) {
        bool f = i == a->summary_page;
        fb_round(ui->fb, 6 + i * tw, ty, tw - 2, 16, 4, f ? t->accent : t->panel_alt);
        font_draw_center(ui->fb, &font_small, 6 + i * tw, ty + 2, tw - 2, tabs[i], f ? t->text_on_accent : t->text_dim);
    }
    int y = ty + 20;
    ui_panel(ui, 6, y, FB_W - 12, FB_H - FOOTER_H - y - 4);
    y += 5;
    if (p->is_egg) {
        ui_wrap(ui, &font_small, 14, y, FB_W - 28, 13, "Eggs keep their details hidden until they hatch in the game.", t->text_dim, 4);
    } else if (a->summary.pk.bad_egg || !p->checksum_ok) {
        ui_wrap(ui, &font_small, 14, y, FB_W - 28, 13, "This entry failed its integrity check. PokéOS keeps it untouched and will not transfer it.", t->bad, 5);
    } else if (a->summary_page == 0) {
        char ot[32];
        gen3_pk3_ot_name(p, ot, sizeof ot);
        snprintf(l, sizeof l, "%s · ID %05u", ot, (unsigned)(p->otid & 0xFFFF));
        kv(a, y, "Trainer", l);
        const gen3_nature_t *n = &gen3_natures[p->nature % 25];
        static const char *sn[] = {"Atk", "Def", "Spe", "SpA", "SpD"};
        if (n->up >= 0) snprintf(l, sizeof l, "%s (+%s -%s)", n->name_en, sn[n->up], sn[n->down]);
        else snprintf(l, sizeof l, "%s", n->name_en);
        kv(a, y + 14, "Nature", l);
        int ab = si ? si->abilities[p->ability_slot && si->abilities[1] ? 1 : 0] : 0;
        kv(a, y + 28, "Ability", safe(gen3_ability_name_en, GEN3_NUM_ABILITIES, ab));
        kv(a, y + 42, "Held item", p->item ? safe(gen3_item_name, GEN3_NUM_ITEMS, p->item) : "None");
        if (p->met_level) snprintf(l, sizeof l, "Lv%d · %s", p->met_level, origin_game_name(p->origin_game));
        else snprintf(l, sizeof l, "Hatched · %s", origin_game_name(p->origin_game));
        kv(a, y + 56, "Met", l);
        kv(a, y + 70, "Stored in", a->summary.source_label);
        if (a->summary.from_home) {
            snprintf(l, sizeof l, "%s", a->summary.rec.source_game);
            kv(a, y + 84, "Origin save", l);
        }
    } else if (a->summary_page == 1) {
        static const char *names[] = {"HP", "Attack", "Defense", "Speed", "Sp. Atk", "Sp. Def"};
        static const int order[] = {0, 1, 2, 4, 5, 3};   /* display HP Atk Def SpA SpD Spe */
        const gen3_nature_t *n = &gen3_natures[p->nature % 25];
        font_draw(ui->fb, &font_small, 150, y, "IV", t->text_dim);
        int vmax = 1;
        for (int s = 0; s < 6; s++) { int v = gen3_calc_stat(p, s); if (v > vmax) vmax = v; }
        font_draw(ui->fb, &font_small, 184, y, "EV", t->text_dim);
        for (int r = 0; r < 6; r++) {
            int s = order[r], yy = y + 14 + r * 15;
            int v = gen3_calc_stat(p, s);
            /* nature arrows: nature index uses Atk Def Spe SpA SpD = stat-1 */
            uint16_t c = t->text;
            if (s > 0 && n->up == s - 1) c = t->bad;
            if (s > 0 && n->down == s - 1) c = rgb(70, 110, 220);
            font_draw(ui->fb, &font_small, 14, yy, names[s], c);
            snprintf(l, sizeof l, "%d", v);
            font_draw_right(ui->fb, &font_small, 90, yy, l, t->text);
            ui_stat_bar(ui, 94, yy + 3, 50, 6, v, vmax, type_color(t1));
            snprintf(l, sizeof l, "%d", p->ivs[s]);
            font_draw_right(ui->fb, &font_small, 166, yy, l, p->ivs[s] == 31 ? t->good : t->text);
            snprintf(l, sizeof l, "%d", p->evs[s]);
            font_draw_right(ui->fb, &font_small, 202, yy, l, t->text);
        }
        uint8_t gr = si ? si->growth_rate : 0;
        uint32_t next = p->level < 100 ? gen3_exp_for_level(gr, p->level + 1) : p->exp;
        snprintf(l, sizeof l, "EXP %u · next level in %u", (unsigned)p->exp, (unsigned)(next > p->exp ? next - p->exp : 0));
        font_draw_fit(ui->fb, &font_small, 14, y + 106, FB_W - 28, l, t->text_dim);
    } else {
        for (int i = 0; i < 4; i++) {
            int yy = y + i * 26;
            int mv = p->moves[i];
            if (!mv) { font_draw(ui->fb, &font_body, 18, yy + 4, "-", t->text_dim); continue; }
            fb_round(ui->fb, 12, yy + 1, FB_W - 36, 23, 4, t->panel_alt);
            font_draw_fit(ui->fb, &font_body, 18, yy + 4, 130, safe(gen3_move_name_en, GEN3_NUM_MOVES, mv), t->text);
            int ppup = (p->pp_bonuses >> (2 * i)) & 3;
            snprintf(l, sizeof l, "PP %d%s", p->pp[i], ppup ? "+" : "");
            font_draw_right(ui->fb, &font_small, FB_W - 30, yy + 7, l, t->text_dim);
        }
    }
    static const ui_hint_t h[] = {{BTN_L, "◀▶ Page"}, {BTN_B, "Back"}, {0, NULL}};
    ui_footer(ui, h);
}
