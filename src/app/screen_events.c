/* Event Pokémon: unlock the long-ended distributions in the player's own
 * save (key item + the flags the official gift set). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/app.h"
#include "core/events.h"
#include "core/util.h"
#include "data/gen3_data.h"

static const ev_def_t *evs[8];
static ev_status_t st[8];
static int nev, sel;
static char trainer[32], why[160];

static bool writable(const lib_game_t *g) {
    pk_cap_status_t c = g->rom.entry->caps.write_boxes;
    return c == CAP_EXPERIMENTAL || c == CAP_VERIFIED;
}

int app_game_events(const lib_game_t *g, const ev_def_t **out, int max) {
    const pk_game_entry_t *e = g->rom.entry;
    if (!e || !g->save_path[0] || g->save_ambiguous || !writable(g)) return 0;
    return ev_list(e->generation, e->gen3_game, e->generation == 2 && e->gen2_game == GEN2_GAME_C, out, max);
}

static void refresh(app_t *a) {
    const lib_game_t *g = &a->lib->games[a->events_game];
    nev = app_game_events(g, evs, 8);
    why[0] = trainer[0] = 0;
    if (g->rom.entry->generation == 3) {
        gen3_save_t *sv = malloc(sizeof *sv);
        if (sv && app_load_gen3_save(a, g, sv, why, sizeof why) == 0) {
            gen3_trainer_name(sv, trainer, sizeof trainer);
            for (int i = 0; i < nev; i++) { st[i] = ev_status_gen3(sv, evs[i]); }
            gen3_save_free(sv);
        } else nev = 0;
        free(sv);
    } else {
        uint8_t *b = NULL;
        size_t n = 0;
        gen2_save_t *sv = malloc(sizeof *sv);
        if (sv && app_load_gen2_save(a, g, sv, why, sizeof why) == 0 && pk_read_file(g->save_path, &b, &n, 1 << 20) == 0) {
            gen2_trainer_name(sv, trainer, sizeof trainer);
            for (int i = 0; i < nev; i++) { st[i] = ev_status_crystal(b, n); }
        } else nev = 0;
        free(b);
        free(sv);
    }
    if (sel >= nev) sel = nev ? nev - 1 : 0;
}

void events_enter(app_t *a) { sel = 0; refresh(a); }

void events_key(app_t *a, int k) {
    if (k == KEY_B || k == KEY_MENU) { app_pop(a); return; }
    if (!nev) return;
    if (k == KEY_UP) sel = (sel + nev - 1) % nev;
    else if (k == KEY_DOWN) sel = (sel + 1) % nev;
    else if (k == KEY_A) {
        const ev_def_t *e = evs[sel];
        if (st[sel] == EV_DONE) { app_toast(a, "Already met in this save.", false); return; }
        if (st[sel] == EV_UNLOCKED) { app_toast(a, "Already unlocked. Follow the steps below in the game.", false); return; }
        if (!a->cfg.experimental_writes) { app_toast(a, "Save writes are off. Turn on Save writes in Settings first.", true); return; }
        char body[320];
        snprintf(body, sizeof body,
                 "Gives %s the %s, as the original event did. The save is backed up first and checked after "
                 "writing. Close the game before doing this.",
                 trainer[0] ? trainer : "your trainer", e->item);
        app_confirm(a, "Unlock event?", body, DLG_EVENT, false);
    }
}

void events_dialog_result(app_t *a, int action, bool ok) {
    if (action != DLG_EVENT || !ok || sel >= nev) return;
    if (!app_ensure_home(a)) { app_toast(a, a->home_error[0] ? a->home_error : "PICO HOME storage unavailable.", true); return; }
    const lib_game_t *g = &a->lib->games[a->events_game];
    char err[200];
    if (ev_unlock(&a->home, g->save_path, evs[sel], err, sizeof err) != 0) { app_toast(a, err, true); return; }
    char m[120];
    snprintf(m, sizeof m, "%s added. Follow the steps below.", evs[sel]->item);
    app_toast(a, m, false);
    refresh(a);
}

void events_draw(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    ui_background(ui);
    ui_header(ui, "Event Pokémon");
    const lib_game_t *g = &a->lib->games[a->events_game];
    char l[160];
    fb_fill(ui->fb, 0, CONTENT_Y, FB_W, 18, t->panel_alt);
    snprintf(l, sizeof l, "%s%s%s", g->rom.entry->title, trainer[0] ? " · " : "", trainer);
    font_draw_fit(ui->fb, &font_small, 8, CONTENT_Y + 3, FB_W - 16, l, t->text);
    if (!nev) {
        ui_panel(ui, 8, CONTENT_Y + 26, FB_W - 16, 60);
        ui_wrap(ui, &font_small, 16, CONTENT_Y + 32, FB_W - 32, 13, why[0] ? why : "No events for this save.", t->text_dim, 4);
        static const ui_hint_t h[] = {{BTN_B, "Back"}, {0, NULL}};
        ui_footer(ui, h);
        return;
    }
    const int RH = 32;
    int y0 = CONTENT_Y + 20;
    for (int i = 0; i < nev; i++) {
        const ev_def_t *e = evs[i];
        int y = y0 + i * RH;
        bool f = i == sel;
        fb_round(ui->fb, 4, y + 1, FB_W - 8, RH - 2, 5, f ? t->focus : t->panel);
        uint16_t fg = f ? t->text_on_accent : t->text, dim = f ? t->text_on_accent : t->text_dim;
        int x = 7;
        for (int s = 0; s < 2 && e->species[s]; s++, x += 24) {
            int sp = e->species[s];
            const gen3_species_info_t *si = &gen3_species[gen3_national_to_internal[sp]];
            ui_mon_token(ui, x, y + 3, 26, sp, si->types[0], si->types[1], false, false, st[i] == EV_DONE);
        }
        int tx = e->species[1] ? 62 : 38;
        font_draw_fit(ui->fb, &font_body, tx, y + 2, FB_W - tx - 70, e->item, fg);
        snprintf(l, sizeof l, "%s · %s", e->pokemon, e->place);
        font_draw_fit(ui->fb, &font_small, tx, y + 17, FB_W - tx - 12, l, dim);
        const char *badge = st[i] == EV_READY ? "Unlock" : st[i] == EV_UNLOCKED ? "Ready" : "Met";
        uint16_t bc = st[i] == EV_READY ? t->accent : st[i] == EV_UNLOCKED ? t->good : t->text_dim;
        int bw = font_text_width(&font_small, badge) + 10;
        fb_round(ui->fb, FB_W - 10 - bw, y + 4, bw, 13, 4, bc);
        font_draw(ui->fb, &font_small, FB_W - 5 - bw, y + 5, badge, rgb(255, 255, 255));
    }
    int py = y0 + nev * RH + 2, ph = CONTENT_Y + CONTENT_H - py - 2;
    if (ph > 24) {
        ui_panel(ui, 4, py, FB_W - 8, ph);
        const ev_def_t *e = evs[sel];
        const char *txt = e->how;
        char buf[260];
        if (st[sel] == EV_DONE) txt = "This save already met it. Each save gets one encounter, as in the original event.";
        else if (st[sel] == EV_UNLOCKED) {
            snprintf(buf, sizeof buf, "Unlocked. %s", e->how);
            txt = buf;
        }
        ui_wrap(ui, &font_small, 10, py + 4, FB_W - 20, 12, txt, t->text, (ph - 6) / 12);
    }
    static const ui_hint_t h[] = {{BTN_A, "Unlock"}, {BTN_B, "Back"}, {0, NULL}};
    ui_footer(ui, h);
}
