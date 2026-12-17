/* Trainer cards: one per readable Gen I / II / III save, plus HOME summary. */
#include <stdio.h>
#include <string.h>

#include "app/app.h"
#include "data/gen1_data.h"
#include "data/gen3_data.h"

#include <stdlib.h>

#define MAX_CARDS 16
typedef struct {
    uint16_t national;
    uint8_t t1, t2;
    bool shiny, egg, bad;
} token_t;

typedef struct {
    int game;
    int gen;
    bool ok;
    char err[128];
    char name[16];
    uint16_t tid;
    uint8_t gender;
    uint16_t hours;
    uint8_t minutes;
    uint16_t owned, seen;
    int party_n;
    token_t party[6];
    int boxed;
    const char *layout;
    int badges;          /* Gen I/II badge count, -1 n/a */
    bool used_backup;
} card_t;
static card_t cards[MAX_CARDS];
static int ncards, cur;

static void types_of(int national, token_t *t) {
    t->national = (uint16_t)national;
    if (national >= 1 && national <= PK_NATIONAL_MAX) {
        const gen3_species_info_t *si = &gen3_species[gen3_national_to_internal[national]];
        t->t1 = si->types[0];
        t->t2 = si->types[1];
    }
}

static int popcount8(unsigned v) { int n = 0; for (; v; v &= v - 1) n++; return n; }

static void card_gen3(app_t *a, const lib_game_t *g, card_t *c) {
    gen3_save_t sv;
    if (app_load_gen3_save(a, g, &sv, c->err, sizeof c->err) != 0) return;
    c->ok = true;
    gen3_trainer_name(&sv, c->name, sizeof c->name);
    c->tid = sv.tid;
    c->gender = sv.gender;
    c->hours = sv.play_hours;
    c->minutes = sv.play_minutes;
    c->owned = sv.dex_owned;
    c->seen = sv.dex_seen;
    c->layout = gen3_game_name(sv.game);
    c->badges = -1;
    c->party_n = sv.party_count;
    for (int p = 0; p < sv.party_count; p++) {
        gen3_pk3_t m;
        gen3_pk3_parse(sv.party[p], &m);
        types_of(m.national, &c->party[p]);
        c->party[p].shiny = m.shiny;
        c->party[p].egg = m.is_egg;
        c->party[p].bad = !m.checksum_ok;
    }
    for (int b = 0; b < GEN3_BOXES; b++) c->boxed += gen3_box_count(&sv, b);
    gen3_save_free(&sv);
}

static void card_gen2(app_t *a, const lib_game_t *g, card_t *c) {
    gen2_save_t *sv = malloc(sizeof *sv);
    if (!sv) { snprintf(c->err, sizeof c->err, "Out of memory."); return; }
    if (app_load_gen2_save(a, g, sv, c->err, sizeof c->err) == 0) {
        c->ok = true;
        gen2_trainer_name(sv, c->name, sizeof c->name);
        c->tid = sv->tid;
        c->gender = sv->gender;
        c->hours = sv->play_hours;
        c->minutes = sv->play_minutes;
        c->owned = sv->dex_owned_count;
        c->seen = sv->dex_seen_count;
        c->layout = gen2_game_name(sv->game);
        c->badges = popcount8(sv->johto_badges) + popcount8(sv->kanto_badges);
        c->used_backup = sv->used_backup;
        c->party_n = sv->party_count;
        for (int p = 0; p < sv->party_count; p++) {
            types_of(sv->party[p].species, &c->party[p]);
            c->party[p].shiny = sv->party[p].shiny;
            c->party[p].egg = sv->party[p].is_egg;
        }
        for (int b = 0; b < GEN2_BOXES; b++) c->boxed += sv->boxes[b].count;
    }
    free(sv);
}

static void card_gen1(app_t *a, const lib_game_t *g, card_t *c) {
    gen1_save_t *sv = malloc(sizeof *sv);
    if (!sv) { snprintf(c->err, sizeof c->err, "Out of memory."); return; }
    if (app_load_gen1_save(a, g, sv, c->err, sizeof c->err) == 0) {
        c->ok = true;
        gen1_trainer_name(sv, c->name, sizeof c->name);
        c->tid = sv->tid;
        c->hours = sv->play_hours;
        c->minutes = sv->play_minutes;
        c->owned = sv->dex_owned_count;
        c->seen = sv->dex_seen_count;
        c->layout = "R/B/Y";
        c->badges = popcount8(sv->badges);
        c->party_n = sv->party_count;
        for (int p = 0; p < sv->party_count; p++) {
            int n = sv->party[p].species;
            c->party[p].national = (uint16_t)n;
            if (n >= 1 && n <= GEN1_DEX_MAX) {
                c->party[p].t1 = gen1_species[n].types[0];
                c->party[p].t2 = gen1_species[n].types[1];
            }
        }
        for (int b = 0; b < GEN1_BOXES; b++) c->boxed += sv->boxes[b].count;
    }
    free(sv);
}

void trainer_enter(app_t *a) {
    ncards = 0;
    cur = 0;
    for (int i = 0; a->lib && i < a->lib->count && ncards < MAX_CARDS; i++) {
        const lib_game_t *g = &a->lib->games[i];
        bool g3 = game_has_gen3_saves(g), g2 = game_has_gen2_saves(g), g1 = game_has_gen1_saves(g);
        if ((!g3 && !g2 && !g1) || g->rom.entry->caps.read_trainer == CAP_UNSUPPORTED) continue;
        card_t *c = &cards[ncards++];
        memset(c, 0, sizeof *c);
        c->game = i;
        c->gen = g3 ? 3 : g2 ? 2 : 1;
        if (g3) card_gen3(a, g, c);
        else if (g2) card_gen2(a, g, c);
        else card_gen1(a, g, c);
    }
    app_ensure_home(a);
}

void trainer_key(app_t *a, int k) {
    if (k == KEY_B || k == KEY_MENU) { app_pop(a); return; }
    if (!ncards) return;
    if (k == KEY_RIGHT || k == KEY_R || k == KEY_DOWN) cur = (cur + 1) % ncards;
    if (k == KEY_LEFT || k == KEY_L || k == KEY_UP) cur = (cur + ncards - 1) % ncards;
}

void trainer_draw(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    ui_background(ui);
    ui_header(ui, "Trainer");
    char l[128];
    if (!ncards) {
        ui_panel(ui, 10, CONTENT_Y + 12, FB_W - 20, 110);
        font_draw(ui->fb, &font_body, 20, CONTENT_Y + 22, "No trainer cards yet", t->text);
        ui_wrap(ui, &font_small, 20, CONTENT_Y + 46, FB_W - 40, 13,
                "Cards appear for Red, Blue, Yellow, Gold, Silver, Crystal, Ruby, Sapphire, Emerald, FireRed and LeafGreen (international releases) once the game has saved at least once.",
                t->text_dim, 5);
    } else {
        card_t *c = &cards[cur];
        const lib_game_t *g = &a->lib->games[c->game];
        int x = 8, y = CONTENT_Y + 6, w = FB_W - 16, h = 150;
        fb_round(ui->fb, x + 2, y + 3, w, h, 10, t->shadow);
        fb_vgrad(ui->fb, x, y, w, h, t->accent, t->accent_dark);
        fb_round_outline(ui->fb, x, y, w, h, 10, t->accent_dark);
        fb_fill(ui->fb, x + 6, y + 24, w - 12, h - 30, t->panel);
        font_draw_fit(ui->fb, &font_small, x + 8, y + 6, w - 60, g->rom.entry->title, t->text_on_accent);
        snprintf(l, sizeof l, "%d/%d", cur + 1, ncards);
        font_draw_right(ui->fb, &font_small, x + w - 8, y + 6, l, t->text_on_accent);
        if (!c->ok) {
            font_draw(ui->fb, &font_body, x + 14, y + 32, "Save not readable", t->bad);
            ui_wrap(ui, &font_small, x + 14, y + 54, w - 28, 13, c->err, t->text, 6);
        } else {
            font_draw_fit(ui->fb, &font_title, x + 14, y + 28, w - 28, c->name, t->text);
            snprintf(l, sizeof l, "ID No. %05u", c->tid);
            font_draw(ui->fb, &font_small, x + 14, y + 56, l, t->text_dim);
            snprintf(l, sizeof l, "Play time %u:%02u", c->hours, c->minutes);
            font_draw(ui->fb, &font_small, x + 14, y + 70, l, t->text);
            snprintf(l, sizeof l, "Pokédex %u caught · %u seen", c->owned, c->seen);
            font_draw(ui->fb, &font_small, x + 14, y + 84, l, t->text);
            if (c->badges >= 0)
                snprintf(l, sizeof l, "%d badges · %d in PC · %s%s", c->badges, c->boxed, c->layout, c->used_backup ? " (backup copy)" : "");
            else snprintf(l, sizeof l, "%d in PC boxes · save layout %s", c->boxed, c->layout);
            font_draw_fit(ui->fb, &font_small, x + 14, y + 98, w - 28, l, t->text_dim);
            for (int p = 0; p < 6; p++) {
                int px = x + 14 + p * 34, py = y + 114;
                if (p >= c->party_n) { fb_circle(ui->fb, px + 14, py + 14, 12, t->panel_alt); continue; }
                const token_t *m = &c->party[p];
                ui_mon_token(ui, px, py, 29, m->national, m->t1, m->t2, m->shiny, m->egg, m->bad);
            }
        }
    }
    int y = CONTENT_Y + 164;
    ui_panel(ui, 8, y, FB_W - 16, 26);
    if (a->home_ok) snprintf(l, sizeof l, "PICO HOME: %d stored in %d boxes", home_count(&a->home), a->home.nboxes);
    else snprintf(l, sizeof l, "PICO HOME unavailable");
    font_draw_fit(ui->fb, &font_small, 16, y + 7, FB_W - 32, l, t->text);
    if (ncards > 1) { static const ui_hint_t h[] = {{BTN_L, "◀▶ Card"}, {BTN_B, "Back"}, {0, NULL}}; ui_footer(ui, h); }
    else { static const ui_hint_t h[] = {{BTN_B, "Back"}, {0, NULL}}; ui_footer(ui, h); }
}
