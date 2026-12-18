/* Pokémon summary: Info / Stats / Moves pages. Read-only. */
#include <stdio.h>
#include <string.h>

#include "app/app.h"
#include "core/convert.h"
#include "core/inspect.h"
#include "core/trade.h"
#include "data/gen1_data.h"
#include "data/gen3_data.h"

/* Trade evolution available for the viewed HOME Pokémon (0 if none). */
static int trade_to(const app_t *a, bool *uses, int *need) {
    const mon_view_t *m = &a->summary;
    if (!m->present || !m->from_home) return 0;
    if (m->gen == 3) return m->pk.is_egg ? 0 : trade_target(3, m->pk.national, m->pk.item, uses, need);
    if (m->gen == 2) return m->pk2.is_egg ? 0 : trade_target(2, m->pk2.species, m->pk2.item, uses, need);
    return trade_target(1, m->pk1.species, 0, uses, need);
}

static int mon_national(const mon_view_t *m) {
    return m->gen == 3 ? m->pk.national : m->gen == 2 ? m->pk2.species : m->pk1.species;
}

static void summary_footer(app_t *a) {
    static const ui_hint_t h[] = {{BTN_L, "◀▶ Page"}, {BTN_B, "Back"}, {0, NULL}};
    static const ui_hint_t ht[] = {{BTN_L, "◀▶ Page"}, {BTN_A, "Trade"}, {BTN_B, "Back"}, {0, NULL}};
    ui_footer(&a->ui, trade_to(a, NULL, NULL) ? ht : h);
}

void summary_dialog_result(app_t *a, int action, bool ok) {
    if (action != DLG_TRADE || !ok) return;
    mon_view_t *m = &a->summary;
    int from = mon_national(m);
    char why[120];
    if (!app_ensure_home(a)) { app_toast(a, "PICO HOME storage unavailable.", true); return; }
    int to = home_trade_evolve(&a->home, m->rec.uuid, why, sizeof why);
    if (!to) { app_toast(a, why, true); return; }
    home_record_read(&a->home, m->rec.uuid, &m->rec);
    if (m->gen == 3) gen3_pk3_parse(m->rec.payload, &m->pk);
    else if (m->gen == 2) gen2_payload_parse(m->rec.payload, m->gen2_game, &m->pk2);
    else gen1_payload_parse(m->rec.payload, &m->pk1);
    a->pico_reload = true;
    char msg[120];
    snprintf(msg, sizeof msg, "%s evolved into %s!", ui_species_name(a, from), ui_species_name(a, to));
    app_toast(a, msg, false);
}

void summary_key(app_t *a, int k) {
    if (k == KEY_A) {
        bool uses = false;
        int need = 0, to = trade_to(a, &uses, &need);
        if (!to) return;
        const mon_view_t *m = &a->summary;
        int gen = m->gen, from = mon_national(m);
        char body[320];
        snprintf(body, sizeof body,
                 "%s evolves into %s, as if traded away and back.%s%s%s Moves stay as they are. Stored in PICO HOME; "
                 "withdraw it to a game afterwards.",
                 ui_species_name(a, from), ui_species_name(a, to), uses ? " Its " : "",
                 uses ? trade_item_name(gen, need) : "", uses ? " is used up." : "");
        app_confirm(a, "Link trade?", body, DLG_TRADE, false);
        return;
    }
    if (k == KEY_B || k == KEY_MENU) app_pop(a);
    else if (k == KEY_RIGHT || k == KEY_R) a->summary_page = (a->summary_page + 1) % 4;
    else if (k == KEY_LEFT || k == KEY_L) a->summary_page = (a->summary_page + 3) % 4;
}

static void kv(app_t *a, int y, const char *k, const char *v) {
    font_draw(a->ui.fb, &font_small, 14, y, k, a->ui.th->text_dim);
    font_draw_fit(a->ui.fb, &font_small, 86, y, FB_W - 100, v, a->ui.th->text);
}

/* Inspector rows shared by all generations. */
static void kv_hp(app_t *a, int y, int type, int power) {
    char l[48];
    snprintf(l, sizeof l, "%s · power %d", a->cfg.japanese_names ? gen3_type_name_ja[type] : gen3_type_name_en[type], power);
    kv(a, y, "Hidden Pwr", l);
}

/* Gen I/II: DVs, Hidden Power and shininess (as Gold/Silver/Crystal see them). */
static int legacy_inspect(app_t *a, int y, const uint8_t dv[5], const uint16_t stat_exp[5], bool gen1) {
    char l[96];
    snprintf(l, sizeof l, "Atk %d · Def %d", dv[1], dv[2]);
    kv(a, y, "DVs", l);
    snprintf(l, sizeof l, "Spe %d · Spc %d", dv[3], dv[4]);
    kv(a, y + 14, "", l);
    snprintf(l, sizeof l, "%d · total %d/75", dv[0], dv[0] + dv[1] + dv[2] + dv[3] + dv[4]);
    kv(a, y + 28, "HP DV", l);
    int pw, ty = inspect_hp_gen2(dv, &pw);
    kv_hp(a, y + 42, ty, pw);
    bool sh = inspect_gen2_shiny(dv);
    kv(a, y + 56, gen1 ? "In G/S/C" : "Shiny", gen1 ? (sh ? "Shiny ★" : "Not shiny") : (sh ? "Yes ★" : "No"));
    unsigned long se = 0;
    for (int i = 0; i < 5; i++) se += stat_exp[i];
    snprintf(l, sizeof l, "%lu / %lu", se, 5ul * 65535ul);
    kv(a, y + 70, "Stat Exp", l);
    return y + 84;
}

static void draw_tabs(app_t *a, int ty) {
    static const char *tabs[] = {"Info", "Stats", "Moves", "Inspect"};
    int tw = (FB_W - 12) / 4;
    for (int i = 0; i < 4; i++) {
        bool f = i == a->summary_page;
        fb_round(a->ui.fb, 6 + i * tw, ty, tw - 2, 16, 4, f ? a->ui.th->accent : a->ui.th->panel_alt);
        font_draw_center(a->ui.fb, &font_small, 6 + i * tw, ty + 2, tw - 2, tabs[i], f ? a->ui.th->text_on_accent : a->ui.th->text_dim);
    }
}

/* Gen II (Gold/Silver/Crystal) Pokémon: read-only view.  Gen II has no
 * natures or abilities; it uses DVs (0-15) and Stat Exp instead of IVs/EVs. */
static void summary_draw_gen2(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    const gen2_pk2_t *p = &a->summary.pk2;
    ui_background(ui);
    ui_header(ui, "Summary");
    int t1 = 0, t2 = 0;
    const gen3_species_info_t *si = NULL;
    if (p->species >= 1 && p->species <= GEN2_DEX_MAX) {
        si = &gen3_species[gen3_national_to_internal[p->species]];
        t1 = si->types[0];
        t2 = si->types[1];
    }
    int y0 = CONTENT_Y + 4;
    ui_panel(ui, 6, y0, FB_W - 12, 56);
    ui_mon_token(ui, 12, y0 + 6, 44, p->species, t1, t2, p->shiny, p->is_egg, false);
    char nick[32], l[128];
    gen2_pk2_nickname(p, nick, sizeof nick);
    font_draw_fit(ui->fb, &font_body, 62, y0 + 4, 120, p->is_egg ? "Egg" : nick, t->text);
    if (!p->is_egg) {
        snprintf(l, sizeof l, "Lv%d", p->level);
        font_draw_right(ui->fb, &font_body, FB_W - 12, y0 + 4, l, t->text);
        const char *g = p->gender == 0 ? "♂" : p->gender == 1 ? "♀" : "";
        if (p->unown_letter) snprintf(l, sizeof l, "#%03d %s %c %s", p->species, ui_species_name(a, p->species), p->unown_letter, g);
        else snprintf(l, sizeof l, "#%03d %s %s", p->species, ui_species_name(a, p->species), g);
        font_draw_fit(ui->fb, &font_small, 62, y0 + 22, FB_W - 74, l, t->text_dim);
        int bx = 62;
        bx += ui_type_badge(ui, bx, y0 + 38, t1, true) + 4;
        if (t2 != t1) ui_type_badge(ui, bx, y0 + 38, t2, true);
    }
    if (p->shiny) font_draw_right(ui->fb, &font_small, FB_W - 12, y0 + 40, "★ Shiny", rgb(230, 180, 30));
    int ty = y0 + 60;
    draw_tabs(a, ty);
    int y = ty + 20;
    ui_panel(ui, 6, y, FB_W - 12, FB_H - FOOTER_H - y - 4);
    y += 5;
    if (p->is_egg) {
        ui_wrap(ui, &font_small, 14, y, FB_W - 28, 13, "Eggs keep their details hidden until they hatch in the game.", t->text_dim, 4);
    } else if (a->summary_page == 0) {
        char ot[32];
        gen2_pk2_ot_name(p, ot, sizeof ot);
        snprintf(l, sizeof l, "%s · ID %05u", ot, (unsigned)p->otid);
        kv(a, y, "Trainer", l);
        kv(a, y + 14, "Held item", ui_item_name(2, p->item));
        if (a->summary.gen2_game != GEN2_GAME_C) snprintf(l, sizeof l, "Not recorded (G/S)");
        else if (!p->caught_level) snprintf(l, sizeof l, "Not recorded");
        else {
            static const char *tod[] = {"", "morning", "day", "night"};
            snprintf(l, sizeof l, "Lv%d%s%s", p->caught_level, p->caught_time ? " · " : "", tod[p->caught_time & 3]);
        }
        kv(a, y + 28, "Met", l);
        snprintf(l, sizeof l, "%d", p->happiness);
        kv(a, y + 42, "Friendship", l);
        kv(a, y + 56, "Pokérus", p->pokerus ? ((p->pokerus & 15) ? "Infected" : "Cured") : "None");
        kv(a, y + 70, "Stored in", a->summary.source_label);
        if (a->summary.from_home) kv(a, y + 84, "Origin save", a->summary.rec.source_game);
        kv(a, y + 84, "Access", "Read-only (Gen II)");
    } else if (a->summary_page == 1) {
        static const char *names[] = {"HP", "Attack", "Defense", "Speed", "Sp. Atk", "Sp. Def"};
        static const int order[] = {0, 1, 2, 4, 5, 3};
        static const int src_idx[] = {0, 1, 2, 3, 4, 4};   /* DV / Stat Exp index */
        int v[6], vmax = 1;
        for (int s = 0; s < 6; s++) {
            if (p->in_party) v[s] = s == 0 ? p->max_hp : p->stats[s - 1];   /* stored: Atk Def Spe SpA SpD */
            else v[s] = gen2_calc_stat(p, s);
            if (v[s] > vmax) vmax = v[s];
        }
        font_draw(ui->fb, &font_small, 150, y, "DV", t->text_dim);
        font_draw(ui->fb, &font_small, 176, y, "StatExp", t->text_dim);
        for (int r = 0; r < 6; r++) {
            int s = order[r], yy = y + 14 + r * 15;
            font_draw(ui->fb, &font_small, 14, yy, names[s], t->text);
            snprintf(l, sizeof l, "%d", v[s]);
            font_draw_right(ui->fb, &font_small, 90, yy, l, t->text);
            ui_stat_bar(ui, 94, yy + 3, 50, 6, v[s], vmax, type_color(t1));
            int dv = p->dv[src_idx[s]];
            snprintf(l, sizeof l, "%d", dv);
            font_draw_right(ui->fb, &font_small, 166, yy, l, dv == 15 ? t->good : t->text);
            snprintf(l, sizeof l, "%u", (unsigned)p->stat_exp[src_idx[s]]);
            font_draw_right(ui->fb, &font_small, 220, yy, l, t->text);
        }
        uint8_t gr = si ? si->growth_rate : 0;
        uint32_t next = p->level < 100 ? gen3_exp_for_level(gr, p->level + 1) : p->exp;
        snprintf(l, sizeof l, "Next Lv: %u EXP", (unsigned)(next > p->exp ? next - p->exp : 0));
        font_draw_fit(ui->fb, &font_small, 14, y, 128, l, t->text_dim);
    } else if (a->summary_page == 3) {
        int yy = legacy_inspect(a, y, p->dv, p->stat_exp, false);
        snprintf(l, sizeof l, "%s", p->pokerus ? ((p->pokerus & 0x0F) ? "Infected" : "Cured (immune)") : "Never had it");
        kv(a, yy, "Pokérus", l);
    } else {
        for (int i = 0; i < 4; i++) {
            int yy = y + i * 26;
            int mv = p->moves[i];
            if (!mv) { font_draw(ui->fb, &font_body, 18, yy + 4, "-", t->text_dim); continue; }
            fb_round(ui->fb, 12, yy + 1, FB_W - 36, 23, 4, t->panel_alt);
            font_draw_fit(ui->fb, &font_body, 18, yy + 4, 130, ui_move_name(a, mv), t->text);
            snprintf(l, sizeof l, "PP %d%s", p->pp[i], p->pp_ups[i] ? "+" : "");
            font_draw_right(ui->fb, &font_small, FB_W - 30, yy + 7, l, t->text_dim);
        }
    }
    summary_footer(a);
}

/* Gen I (Red/Blue/Yellow) Pokémon: read-only view.  Gen I has no held
 * items, gender, shininess, natures or abilities; it has a single Special
 * stat, DVs (0-15) and Stat Exp.  Types come from Gen I data (e.g. Magnemite
 * is pure Electric). */
static void summary_draw_gen1(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    const gen1_pk1_t *p = &a->summary.pk1;
    ui_background(ui);
    ui_header(ui, "Summary");
    int t1 = 0, t2 = 0;
    if (p->species >= 1 && p->species <= GEN1_DEX_MAX) {
        t1 = gen1_species[p->species].types[0];
        t2 = gen1_species[p->species].types[1];
    }
    int y0 = CONTENT_Y + 4;
    ui_panel(ui, 6, y0, FB_W - 12, 56);
    ui_mon_token(ui, 12, y0 + 6, 44, p->species, t1, t2, false, false, false);
    char nick[32], l[128];
    gen1_pk1_nickname(p, nick, sizeof nick);
    font_draw_fit(ui->fb, &font_body, 62, y0 + 4, 120, nick, t->text);
    snprintf(l, sizeof l, "Lv%d", p->level);
    font_draw_right(ui->fb, &font_body, FB_W - 12, y0 + 4, l, t->text);
    snprintf(l, sizeof l, "#%03d %s", p->species, ui_species_name(a, p->species));
    font_draw_fit(ui->fb, &font_small, 62, y0 + 22, FB_W - 74, l, t->text_dim);
    int bx = 62;
    bx += ui_type_badge(ui, bx, y0 + 38, t1, true) + 4;
    if (t2 != t1) ui_type_badge(ui, bx, y0 + 38, t2, true);
    int ty = y0 + 60;
    draw_tabs(a, ty);
    int y = ty + 20;
    ui_panel(ui, 6, y, FB_W - 12, FB_H - FOOTER_H - y - 4);
    y += 5;
    if (a->summary_page == 0) {
        char ot[32];
        gen1_pk1_ot_name(p, ot, sizeof ot);
        snprintf(l, sizeof l, "%s · ID %05u", ot, (unsigned)p->otid);
        kv(a, y, "Trainer", l);
        snprintf(l, sizeof l, "%u", (unsigned)p->exp);
        kv(a, y + 14, "EXP", l);
        if (p->in_party) snprintf(l, sizeof l, "%u / %u", (unsigned)p->hp, (unsigned)p->max_hp);
        else snprintf(l, sizeof l, "%u / %d", (unsigned)p->hp, gen1_calc_stat(p, 0));
        kv(a, y + 28, "HP", l);
        kv(a, y + 42, "Met", "Not recorded (Gen I)");
        kv(a, y + 56, "Stored in", a->summary.source_label);
        if (a->summary.from_home) kv(a, y + 70, "Origin save", a->summary.rec.source_game);
        kv(a, y + 70, "Access", "Read-only (Gen I)");
    } else if (a->summary_page == 1) {
        static const char *names[] = {"HP", "Attack", "Defense", "Speed", "Special"};
        static const int order[] = {0, 1, 2, 4, 3};   /* HP Atk Def Special Speed */
        int v[5], vmax = 1;
        for (int s = 0; s < 5; s++) {
            if (p->in_party) v[s] = s == 0 ? p->max_hp : p->stats[s - 1];   /* stored: Atk Def Spe Spc */
            else v[s] = gen1_calc_stat(p, s);
            if (v[s] > vmax) vmax = v[s];
        }
        font_draw(ui->fb, &font_small, 150, y, "DV", t->text_dim);
        font_draw(ui->fb, &font_small, 176, y, "StatExp", t->text_dim);
        for (int r = 0; r < 5; r++) {
            int s = order[r], yy = y + 14 + r * 15;
            font_draw(ui->fb, &font_small, 14, yy, names[s], t->text);
            snprintf(l, sizeof l, "%d", v[s]);
            font_draw_right(ui->fb, &font_small, 90, yy, l, t->text);
            ui_stat_bar(ui, 94, yy + 3, 50, 6, v[s], vmax, type_color(t1));
            snprintf(l, sizeof l, "%d", p->dv[s]);
            font_draw_right(ui->fb, &font_small, 166, yy, l, p->dv[s] == 15 ? t->good : t->text);
            snprintf(l, sizeof l, "%u", (unsigned)p->stat_exp[s]);
            font_draw_right(ui->fb, &font_small, 220, yy, l, t->text);
        }
        const gen3_species_info_t *si = p->species ? &gen3_species[gen3_national_to_internal[p->species]] : NULL;
        uint8_t gr = si ? si->growth_rate : 0;
        uint32_t next = p->level < 100 ? gen3_exp_for_level(gr, p->level + 1) : p->exp;
        snprintf(l, sizeof l, "Next Lv: %u EXP", (unsigned)(next > p->exp ? next - p->exp : 0));
        font_draw_fit(ui->fb, &font_small, 14, y, 128, l, t->text_dim);
    } else if (a->summary_page == 3) {
        int yy = legacy_inspect(a, y, p->dv, p->stat_exp, true);
        kv(a, yy, "G/S/C item", ui_item_name(2, pk_capsule_item_from_catch_rate(p->catch_rate)));
    } else {
        for (int i = 0; i < 4; i++) {
            int yy = y + i * 26;
            int mv = p->moves[i];
            if (!mv) { font_draw(ui->fb, &font_body, 18, yy + 4, "-", t->text_dim); continue; }
            fb_round(ui->fb, 12, yy + 1, FB_W - 36, 23, 4, t->panel_alt);
            font_draw_fit(ui->fb, &font_body, 18, yy + 4, 130, ui_move_name(a, mv), t->text);
            snprintf(l, sizeof l, "PP %d%s", p->pp[i], p->pp_ups[i] ? "+" : "");
            font_draw_right(ui->fb, &font_small, FB_W - 30, yy + 7, l, t->text_dim);
        }
    }
    summary_footer(a);
}

void summary_draw(app_t *a) {
    if (a->summary.gen == 1) { summary_draw_gen1(a); return; }
    if (a->summary.gen == 2) { summary_draw_gen2(a); return; }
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
        snprintf(l, sizeof l, "#%03d %s %s", p->national, ui_species_name(a, p->national), g);
        font_draw_fit(ui->fb, &font_small, 62, y0 + 22, FB_W - 74, l, t->text_dim);
        int bx = 62;
        bx += ui_type_badge(ui, bx, y0 + 38, t1, true) + 4;
        if (t2 != t1) ui_type_badge(ui, bx, y0 + 38, t2, true);
    }
    if (p->shiny) font_draw_right(ui->fb, &font_small, FB_W - 12, y0 + 40, "★ Shiny", rgb(230, 180, 30));

    int ty = y0 + 60;
    draw_tabs(a, ty);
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
        if (n->up >= 0) snprintf(l, sizeof l, "%s (+%s -%s)", ui_nature_name(a, p->nature), sn[n->up], sn[n->down]);
        else snprintf(l, sizeof l, "%s", ui_nature_name(a, p->nature));
        kv(a, y + 14, "Nature", l);
        int ab = si ? si->abilities[p->ability_slot && si->abilities[1] ? 1 : 0] : 0;
        kv(a, y + 28, "Ability", ui_ability_name(a, ab));
        kv(a, y + 42, "Held item", ui_item_name(3, p->item));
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
        snprintf(l, sizeof l, "Next Lv: %u EXP", (unsigned)(next > p->exp ? next - p->exp : 0));
        font_draw_fit(ui->fb, &font_small, 14, y, 128, l, t->text_dim);
    } else if (a->summary_page == 3) {
        static const char *sn[] = {"HP", "Atk", "Def", "Spe", "SpA", "SpD"};
        int tot = 0, best = 0, evs = 0;
        for (int s2 = 0; s2 < 6; s2++) { tot += p->ivs[s2]; evs += p->evs[s2]; if (p->ivs[s2] > best) best = p->ivs[s2]; }
        snprintf(l, sizeof l, "%d / 186", tot);
        kv(a, y, "IV total", l);
        kv(a, y + 14, "Overall", inspect_iv_judge(tot));
        l[0] = 0;
        for (int s2 = 0; s2 < 6; s2++)
            if (p->ivs[s2] == best) snprintf(l + strlen(l), sizeof l - strlen(l), "%s%s", l[0] ? ", " : "", sn[s2]);
        snprintf(l + strlen(l), sizeof l - strlen(l), " %d, %s", best, inspect_iv_stat_word(best));
        kv(a, y + 28, "Best IV", l);
        int pw, ty2 = inspect_hp_gen3(p->ivs, &pw);
        kv_hp(a, y + 42, ty2, pw);
        snprintf(l, sizeof l, "%d / 510 (%d left)", evs, evs < 510 ? 510 - evs : 0);
        kv(a, y + 56, "EVs", l);
        unsigned sv = inspect_gen3_shiny_value(p->pid, p->otid);
        if (sv < 8) snprintf(l, sizeof l, "Yes ★ (value %u)", sv);
        else snprintf(l, sizeof l, "No (value %u)", sv);
        kv(a, y + 70, "Shiny", l);
        snprintf(l, sizeof l, "%08X", (unsigned)p->pid);
        kv(a, y + 84, "PID", l);
    } else {
        for (int i = 0; i < 4; i++) {
            int yy = y + i * 26;
            int mv = p->moves[i];
            if (!mv) { font_draw(ui->fb, &font_body, 18, yy + 4, "-", t->text_dim); continue; }
            fb_round(ui->fb, 12, yy + 1, FB_W - 36, 23, 4, t->panel_alt);
            font_draw_fit(ui->fb, &font_body, 18, yy + 4, 130, ui_move_name(a, mv), t->text);
            int ppup = (p->pp_bonuses >> (2 * i)) & 3;
            snprintf(l, sizeof l, "PP %d%s", p->pp[i], ppup ? "+" : "");
            font_draw_right(ui->fb, &font_small, FB_W - 30, yy + 7, l, t->text_dim);
        }
    }
    summary_footer(a);
}
