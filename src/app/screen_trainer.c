/* Trainer cards: one per readable Gen III save, plus HOME summary. */
#include <stdio.h>
#include <string.h>

#include "app/app.h"
#include "data/gen3_data.h"

#define MAX_CARDS 16
typedef struct {
    int game;
    bool ok;
    char err[128];
    char name[16];
    uint16_t tid;
    uint8_t gender;
    uint16_t hours;
    uint8_t minutes;
    uint16_t owned, seen;
    int party_n;
    gen3_pk3_t party[6];
    int boxed;
    gen3_game_t layout;
} card_t;
static card_t cards[MAX_CARDS];
static int ncards, cur;

void trainer_enter(app_t *a) {
    ncards = 0;
    cur = 0;
    for (int i = 0; a->lib && i < a->lib->count && ncards < MAX_CARDS; i++) {
        const lib_game_t *g = &a->lib->games[i];
        if (!game_has_gen3_saves(g) || g->rom.entry->caps.read_trainer == CAP_UNSUPPORTED) continue;
        card_t *c = &cards[ncards++];
        memset(c, 0, sizeof *c);
        c->game = i;
        gen3_save_t sv;
        if (app_load_gen3_save(a, g, &sv, c->err, sizeof c->err) != 0) continue;
        c->ok = true;
        gen3_trainer_name(&sv, c->name, sizeof c->name);
        c->tid = sv.tid;
        c->gender = sv.gender;
        c->hours = sv.play_hours;
        c->minutes = sv.play_minutes;
        c->owned = sv.dex_owned;
        c->seen = sv.dex_seen;
        c->layout = sv.game;
        c->party_n = sv.party_count;
        for (int p = 0; p < sv.party_count; p++) gen3_pk3_parse(sv.party[p], &c->party[p]);
        for (int b = 0; b < GEN3_BOXES; b++) c->boxed += gen3_box_count(&sv, b);
        gen3_save_free(&sv);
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
                "Cards appear for Ruby, Sapphire, Emerald, FireRed and LeafGreen once the game has saved at least once.",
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
            snprintf(l, sizeof l, "%d in PC boxes · save layout %s", c->boxed, gen3_game_name(c->layout));
            font_draw_fit(ui->fb, &font_small, x + 14, y + 98, w - 28, l, t->text_dim);
            for (int p = 0; p < 6; p++) {
                int px = x + 14 + p * 34, py = y + 114;
                if (p >= c->party_n) { fb_circle(ui->fb, px + 14, py + 14, 12, t->panel_alt); continue; }
                const gen3_pk3_t *m = &c->party[p];
                int sp = m->species < GEN3_NUM_SPECIES ? m->species : 0;
                ui_mon_token(ui, px, py, 29, m->national, gen3_species[sp].types[0], gen3_species[sp].types[1], m->shiny, m->is_egg, !m->checksum_ok);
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
