/* PICO HOME: browse HOME storage and game boxes (Gen I Red/Blue/Yellow,
 * Gen II Gold/Silver/Crystal, Gen III Ruby/Sapphire/Emerald/FireRed/
 * LeafGreen) and move Pokémon between them through the transactional core
 * (core/home.c).  Gen I <-> Gen II withdrawals are converted the way the
 * games' Time Capsule does; Gen III never mixes with Gen I/II. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/app.h"
#include "core/util.h"
#include "data/gen1_data.h"
#include "data/gen3_data.h"

#define MAX_SRC 32
static int srcs[MAX_SRC];      /* library indices of Gen I-III games with a save */
static int src_gen[MAX_SRC];   /* 1, 2 or 3 */
static int nsrc;
static int src;                /* 0 = HOME, 1.. = srcs[src-1] */
static int target;             /* withdraw destination: index into srcs or -1 */
static int box_home, box_game[MAX_SRC], cur;
static gen3_save_t sv;
static bool sv_ok;
static char sv_err[160];
static gen3_pk3_t cells[30];
static bool cell_ok[30];
static char cell_uuid[30][HOME_UUID_LEN + 1];
static gen2_save_t *sv2;       /* heap: Gen II save of the current source */
static gen2_pk2_t cells2[30];
static gen1_save_t *sv1;       /* heap: Gen I save of the current source */
static gen1_pk1_t cells1[30];
static int cell_gen[30];       /* generation of each shown cell (0 = empty); cells / cells2 / cells1 */

static bool is_g2(void) { return src > 0 && src_gen[src - 1] == 2; }
static bool is_g1(void) { return src > 0 && src_gen[src - 1] == 1; }
static bool legacy(void) { return is_g1() || is_g2(); }
static int nslots(void) { return legacy() ? 20 : 30; }
static home_kind_t kind_of(const lib_game_t *g) {
    home_kind_t k = {g->rom.entry->generation, g->rom.entry->gen3_game, g->rom.entry->gen2_game};
    return k;
}
static int ncols(void) { return legacy() ? 5 : 6; }

static const lib_game_t *src_game(app_t *a, int s) { return &a->lib->games[srcs[s - 1]]; }

static void load_cells(app_t *a) {
    memset(cells, 0, sizeof cells);
    memset(cell_ok, 0, sizeof cell_ok);
    memset(cell_uuid, 0, sizeof cell_uuid);
    memset(cells2, 0, sizeof cells2);
    memset(cells1, 0, sizeof cells1);
    memset(cell_gen, 0, sizeof cell_gen);
    if (is_g1()) {
        if (!sv_ok) return;
        const gen1_box_t *bx = &sv1->boxes[box_game[src - 1]];
        for (int i = 0; i < bx->count; i++) { cells1[i] = bx->mons[i]; cell_ok[i] = true; cell_gen[i] = 1; }
    } else if (is_g2()) {
        if (!sv_ok) return;
        const gen2_box_t *bx = &sv2->boxes[box_game[src - 1]];
        for (int i = 0; i < bx->count; i++) { cells2[i] = bx->mons[i]; cell_ok[i] = true; cell_gen[i] = 2; }
    } else if (src == 0) {
        if (!a->home_ok) return;
        if (box_home >= a->home.nboxes) box_home = a->home.nboxes - 1;
        for (int i = 0; i < 30; i++) {
            const char *u = a->home.boxes[box_home].slot[i];
            if (!u[0]) continue;
            home_record_t r;
            snprintf(cell_uuid[i], sizeof cell_uuid[i], "%s", u);
            if (home_record_read(&a->home, u, &r) != 0) continue;
            switch (home_record_gen(&r)) {
            case 3: gen3_pk3_parse(r.payload, &cells[i]); cell_ok[i] = true; cell_gen[i] = 3; break;
            case 2: gen2_payload_parse(r.payload, home_record_gen2_game(&r), &cells2[i]); cell_ok[i] = true; cell_gen[i] = 2; break;
            case 1: gen1_payload_parse(r.payload, &cells1[i]); cell_ok[i] = true; cell_gen[i] = 1; break;
            default: break;
            }
        }
    } else if (sv_ok) {
        int b = box_game[src - 1];
        for (int i = 0; i < 30; i++) {
            const uint8_t *raw = gen3_box_raw(&sv, b, i);
            if (raw && !gen3_pk3_is_empty(raw)) { gen3_pk3_parse(raw, &cells[i]); cell_ok[i] = true; cell_gen[i] = 3; }
        }
    }
}

static bool loaded_g2;         /* sv_ok refers to sv1/sv2 rather than sv */

static void free_source(void) {
    if (sv_ok && !loaded_g2) gen3_save_free(&sv);
    sv_ok = false;
    loaded_g2 = false;
}

static void load_source(app_t *a) {
    free_source();
    sv_err[0] = 0;
    if (is_g1()) {
        if (!sv1) sv1 = calloc(1, sizeof *sv1);
        const lib_game_t *g = src_game(a, src);
        if (!sv1) snprintf(sv_err, sizeof sv_err, "Out of memory.");
        else if (app_load_gen1_save(a, g, sv1, sv_err, sizeof sv_err) == 0) {
            sv_ok = true;
            loaded_g2 = true;
            if (box_game[src - 1] < 0) box_game[src - 1] = sv1->cur_box;
        }
        target = src - 1;
    } else if (is_g2()) {
        if (!sv2) sv2 = calloc(1, sizeof *sv2);
        const lib_game_t *g = src_game(a, src);
        if (!sv2) snprintf(sv_err, sizeof sv_err, "Out of memory.");
        else if (app_load_gen2_save(a, g, sv2, sv_err, sizeof sv_err) == 0) {
            sv_ok = true;
            loaded_g2 = true;
            if (box_game[src - 1] < 0) box_game[src - 1] = sv2->cur_box;
        }
        target = src - 1;
    } else if (src > 0) {
        const lib_game_t *g = src_game(a, src);
        if (app_load_gen3_save(a, g, &sv, sv_err, sizeof sv_err) == 0) {
            sv_ok = true;
            if (box_game[src - 1] < 0) box_game[src - 1] = gen3_current_box(&sv);
        }
        target = src - 1;
    }
    load_cells(a);
}

void pico_enter(app_t *a) {
    app_ensure_home(a);
    app_rescan(a);
    nsrc = 0;
    for (int i = 0; a->lib && i < a->lib->count && nsrc < MAX_SRC; i++) {
        const lib_game_t *g = &a->lib->games[i];
        bool g3 = game_has_gen3_saves(g), g2 = game_has_gen2_saves(g) && g->rom.entry->caps.read_boxes != CAP_UNSUPPORTED;
        bool g1 = game_has_gen1_saves(g) && g->rom.entry->caps.read_boxes != CAP_UNSUPPORTED;
        if (!g3 && !g2 && !g1) continue;
        src_gen[nsrc] = g3 ? 3 : g2 ? 2 : 1;
        srcs[nsrc++] = i;
    }
    for (int i = 0; i < MAX_SRC; i++) box_game[i] = -1;
    src = 0;
    cur = 0;
    target = nsrc == 1 ? 0 : -1;   /* a single game save is the obvious destination */
    load_source(a);
}

static void fill_summary(app_t *a, int i) {
    mon_view_t *m = &a->summary;
    memset(m, 0, sizeof *m);
    m->present = true;
    m->gen = cell_gen[i];
    m->from_home = src == 0;
    if (src == 0) {
        home_record_read(&a->home, cell_uuid[i], &m->rec);
        snprintf(m->source_label, sizeof m->source_label, "PICO HOME · Box %d", box_home + 1);
    } else {
        snprintf(m->source_label, sizeof m->source_label, "%s · Box %d", src_game(a, src)->rom.entry->title, box_game[src - 1] + 1);
    }
    if (m->gen == 1) m->pk1 = cells1[i];
    else if (m->gen == 2) {
        m->pk2 = cells2[i];
        m->gen2_game = src == 0 ? home_record_gen2_game(&m->rec) : sv2->game;
    } else m->pk = cells[i];
    a->summary_page = 0;
}

static bool writes_allowed(app_t *a, const lib_game_t *g) {
    if (!a->cfg.experimental_writes) {
        app_toast(a, "Save writes are off. Turn on Save writes in Settings to transfer.", true);
        return false;
    }
    if (g->rom.entry->caps.write_boxes == CAP_UNSUPPORTED) {
        app_toast(a, "Transfers are not supported for this game version yet.", true);
        return false;
    }
    if (g->save_ambiguous) {
        app_toast(a, "Two save files (.sav and .srm) exist for this game. Keep one, then retry.", true);
        return false;
    }
    if (!a->home_ok) { app_toast(a, "PICO HOME storage is unavailable.", true); return false; }
    return true;
}

static char pend_uuid[HOME_UUID_LEN + 1];
static int pend_box, pend_slot, pend_hbox, pend_hslot, pend_target;

static void mon_label(int i, char *out, size_t n) {
    char nick[32];
    int lv = 0;
    if (cell_gen[i] == 1) { gen1_pk1_nickname(&cells1[i], nick, sizeof nick); lv = cells1[i].level; }
    else if (cell_gen[i] == 2) {
        if (cells2[i].is_egg) { snprintf(out, n, "the Egg"); return; }
        gen2_pk2_nickname(&cells2[i], nick, sizeof nick); lv = cells2[i].level;
    } else { gen3_pk3_nickname(&cells[i], nick, sizeof nick); lv = cells[i].level; }
    snprintf(out, n, "%s (Lv %d)", nick, lv);
}

static void start_deposit(app_t *a) {
    const lib_game_t *g = src_game(a, src);
    if (!writes_allowed(a, g)) return;
    home_preflight_t pf;
    home_check_deposit(&a->home, g->save_path, kind_of(g), box_game[src - 1], cur, &pf);
    if (!pf.ok) { app_toast(a, pf.reason, true); return; }
    int hb, hs;
    if (home_find_free(&a->home, &hb, &hs) != 0) { app_toast(a, "PICO HOME is full.", true); return; }
    pend_box = box_game[src - 1]; pend_slot = cur; pend_hbox = hb; pend_hslot = hs; pend_target = src - 1;
    char lab[48], body[320];
    mon_label(cur, lab, sizeof lab);
    snprintf(body, sizeof body,
             "Move %s from %s Box %d to PICO HOME Box %d?\n\nYour save is backed up first. The Pokémon leaves the "
             "save only after HOME has verified its copy. Old save states will not include this change.",
             lab, g->rom.entry->title, pend_box + 1, hb + 1);
    app_confirm(a, "Deposit to PICO HOME", body, DLG_DEPOSIT, false);
}

static void start_withdraw(app_t *a) {
    if (target < 0) { app_toast(a, "Press Y to open a game save first; it becomes the destination.", true); return; }
    const lib_game_t *g = &a->lib->games[srcs[target]];
    if (!writes_allowed(a, g)) return;
    int b = -1, s = -1;
    home_preflight_t pf;
    home_check_withdraw(&a->home, cell_uuid[cur], g->save_path, kind_of(g), &b, &s, &pf);
    if (!pf.ok) { app_toast(a, pf.reason, true); return; }
    snprintf(pend_uuid, sizeof pend_uuid, "%s", cell_uuid[cur]);
    pend_box = b; pend_slot = s; pend_target = target;
    char lab[48], body[360];
    mon_label(cur, lab, sizeof lab);
    if (pf.converted)
        snprintf(body, sizeof body,
                 "Move %s from PICO HOME into %s Box %d, slot %d?\n\nTime Capsule rules: %s\nThe save is backed up "
                 "and verified. Old save states won't include this.",
                 lab, g->rom.entry->title, b + 1, s + 1,
                 src_gen[target] == 2 ? "its catch rate becomes a held item." : "its held item is kept as catch rate.");
    else
        snprintf(body, sizeof body,
                 "Move %s from PICO HOME into %s Box %d, slot %d?\n\nYour save is backed up first and verified after "
                 "writing. Old save states will not include this change.",
                 lab, g->rom.entry->title, b + 1, s + 1);
    app_confirm(a, "Withdraw to game", body, DLG_WITHDRAW, false);
}

void pico_dialog_result(app_t *a, int action, bool ok) {
    if (!ok) return;
    char msg[320];
    if (action == DLG_DEPOSIT) {
        const lib_game_t *g = &a->lib->games[srcs[pend_target]];
        char uuid[HOME_UUID_LEN + 1];
        if (home_deposit(&a->home, g->save_path, kind_of(g), g->rom.entry->id, pend_box, pend_slot, pend_hbox, pend_hslot,
                         uuid) == 0) {
            snprintf(msg, sizeof msg, "Deposited to HOME Box %d. Backup saved in vault.", pend_hbox + 1);
            app_toast(a, msg, false);
        } else {
            snprintf(msg, sizeof msg, "Transfer cancelled: %s", a->home.last_error);
            app_toast(a, msg, true);
        }
    } else if (action == DLG_WITHDRAW) {
        const lib_game_t *g = &a->lib->games[srcs[pend_target]];
        if (home_withdraw(&a->home, pend_uuid, g->save_path, kind_of(g), pend_box, pend_slot) == 0) {
            snprintf(msg, sizeof msg, "Sent to %s Box %d.", g->rom.entry->title, pend_box + 1);
            app_toast(a, msg, false);
        } else {
            snprintf(msg, sizeof msg, "Transfer cancelled: %s", a->home.last_error);
            app_toast(a, msg, true);
        }
    }
    app_rescan(a);
    load_source(a);
}

void pico_key(app_t *a, int k) {
    if (k == KEY_B || k == KEY_MENU) {
        free_source();
        free(sv2);
        sv2 = NULL;
        free(sv1);
        sv1 = NULL;
        app_pop(a);
        return;
    }
    int nboxes = src == 0 ? (a->home_ok ? a->home.nboxes : 1) : is_g1() ? GEN1_BOXES : is_g2() ? GEN2_BOXES : GEN3_BOXES;
    int *box = src == 0 ? &box_home : &box_game[src - 1];
    int cols = ncols(), n = nslots();
    switch (k) {
    case KEY_LEFT: cur = (cur % cols == 0) ? cur + cols - 1 : cur - 1; break;
    case KEY_RIGHT: cur = (cur % cols == cols - 1) ? cur - cols + 1 : cur + 1; break;
    case KEY_UP: cur = (cur + n - cols) % n; break;
    case KEY_DOWN: cur = (cur + cols) % n; break;
    case KEY_L: if (*box >= 0) { *box = (*box + nboxes - 1) % nboxes; load_cells(a); } break;
    case KEY_R: if (*box >= 0) { *box = (*box + 1) % nboxes; load_cells(a); } break;
    case KEY_Y:
        if (nsrc == 0) { app_toast(a, "No readable game saves found.", true); break; }
        src = (src + 1) % (nsrc + 1);
        if (cur >= nslots()) cur = 0;
        load_source(a);
        break;
    case KEY_A:
        if (cell_ok[cur]) { fill_summary(a, cur); app_push(a, SCR_SUMMARY); }
        break;
    case KEY_START:
        /* Back to HOME with this game as the withdraw destination. */
        if (src > 0 && sv_ok) {
            char msg[96];
            target = src - 1;
            snprintf(msg, sizeof msg, "Destination: %s", src_game(a, src)->rom.entry->title);
            src = 0;
            cur = 0;
            load_source(a);
            app_toast(a, msg, false);
        }
        break;
    case KEY_X:
        if (!cell_ok[cur]) break;
        if (src == 0) start_withdraw(a);
        else if (sv_ok) start_deposit(a);
        break;
    }
}

void pico_draw(app_t *a) {
    if (a->pico_reload) { a->pico_reload = false; load_cells(a); }
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    ui_background(ui);
    ui_header(ui, "PICO HOME");
    char title[96], info[96];
    bool usable = true;
    if (src == 0) {
        if (!a->home_ok) { usable = false; snprintf(title, sizeof title, "HOME unavailable"); }
        else {
            snprintf(title, sizeof title, "HOME · %s", a->home.boxes[box_home].name);
            snprintf(info, sizeof info, "%d/30", home_box_count(&a->home, box_home));
        }
    } else if (is_g1()) {
        const lib_game_t *g = src_game(a, src);
        if (!sv_ok) { usable = false; snprintf(title, sizeof title, "%s", g->rom.entry->title); }
        else {
            char bn[24];
            int b = box_game[src - 1];
            gen1_box_name(b, bn, sizeof bn);
            snprintf(title, sizeof title, "%s · %s", g->rom.entry->title, bn);
            if (sv1->boxes[b].valid) snprintf(info, sizeof info, "%d/20", sv1->boxes[b].count);
            else snprintf(info, sizeof info, "damaged");
        }
    } else if (is_g2()) {
        const lib_game_t *g = src_game(a, src);
        if (!sv_ok) { usable = false; snprintf(title, sizeof title, "%s", g->rom.entry->title); }
        else {
            char bn[24];
            int b = box_game[src - 1];
            gen2_box_name(sv2, b, bn, sizeof bn);
            snprintf(title, sizeof title, "%s · %s", g->rom.entry->title, bn);
            if (sv2->boxes[b].valid) snprintf(info, sizeof info, "%d/20", sv2->boxes[b].count);
            else snprintf(info, sizeof info, "damaged");
        }
    } else {
        const lib_game_t *g = src_game(a, src);
        if (!sv_ok) { usable = false; snprintf(title, sizeof title, "%s", g->rom.entry->title); }
        else {
            char bn[24];
            gen3_box_name(&sv, box_game[src - 1], bn, sizeof bn);
            snprintf(title, sizeof title, "%s · %s", g->rom.entry->title, bn);
            snprintf(info, sizeof info, "%d/30", gen3_box_count(&sv, box_game[src - 1]));
        }
    }
    /* box name bar with L/R hints */
    int by = CONTENT_Y + 3;
    fb_round(ui->fb, 4, by, FB_W - 8, 20, 5, src == 0 ? t->accent_dark : rgb_mix(t->accent_dark, rgb(60, 60, 180), 110));
    if (usable) { ui_button_glyph(ui, 8, by + 4, BTN_L); ui_button_glyph(ui, FB_W - 22, by + 4, BTN_R); }
    font_draw_fit(ui->fb, &font_small, 26, by + 4, FB_W - 90, title, t->text_on_accent);
    if (usable) font_draw_right(ui->fb, &font_small, FB_W - 28, by + 4, info, t->text_on_accent);

    int cols = ncols(), rows = nslots() / cols;
    int gy = by + 24, cw = 38, ch = legacy() ? 37 : 30, gx = (FB_W - cols * cw) / 2;
    if (!usable) {
        ui_panel(ui, 10, gy + 10, FB_W - 20, 120);
        const char *why = src == 0 ? a->home_error : (sv_err[0] ? sv_err : "Save unreadable");
        font_draw(ui->fb, &font_body, 20, gy + 18, src == 0 ? "Storage problem" : "Save not readable", t->bad);
        ui_wrap(ui, &font_small, 20, gy + 40, FB_W - 40, 13, why, t->text, 6);
    } else {
        fb_round(ui->fb, gx - 3, gy - 2, cols * cw + 6, rows * ch + 4, 6, t->panel);
        for (int i = 0; i < nslots(); i++) {
            int x = gx + (i % cols) * cw, y = gy + (i / cols) * ch;
            bool f = i == cur;
            if (f) fb_round(ui->fb, x, y, cw, ch, 5, t->focus);
            else fb_round(ui->fb, x + 2, y + 2, cw - 4, ch - 4, 4, t->panel_alt);
            if (cell_ok[i] && cell_gen[i] == 1) {
                const gen1_pk1_t *q = &cells1[i];
                int t1 = 0, t2 = 0;
                if (q->species >= 1 && q->species <= GEN1_DEX_MAX) {
                    t1 = gen1_species[q->species].types[0]; t2 = gen1_species[q->species].types[1];
                }
                ui_mon_token(ui, x + (cw - 26) / 2, y + (ch - 26) / 2, 26, q->species, t1, t2, false, false, false);
                continue;
            }
            if (cell_ok[i] && cell_gen[i] == 2) {
                const gen2_pk2_t *q = &cells2[i];
                int t1 = 0, t2 = 0;
                if (q->species >= 1 && q->species <= GEN2_DEX_MAX) {
                    const gen3_species_info_t *si = &gen3_species[gen3_national_to_internal[q->species]];
                    t1 = si->types[0]; t2 = si->types[1];
                }
                ui_mon_token(ui, x + (cw - 26) / 2, y + (ch - 26) / 2, 26, q->species, t1, t2, q->shiny, q->is_egg, false);
                continue;
            }
            if (!cell_ok[i]) {
                if (cell_uuid[i][0]) font_draw_center(ui->fb, &font_small, x, y + 9, cw, "?", t->bad);
                continue;
            }
            const gen3_pk3_t *p = &cells[i];
            int t1 = 0, t2 = 0;
            if (p->species < GEN3_NUM_SPECIES) { t1 = gen3_species[p->species].types[0]; t2 = gen3_species[p->species].types[1]; }
            ui_mon_token(ui, x + (cw - 26) / 2, y + 2, 26, p->national, t1, t2, p->shiny, p->is_egg, !p->checksum_ok);
        }
    }
    /* status line: selected mon */
    int sy = gy + rows * ch + 3;
    fb_fill(ui->fb, 0, sy - 1, FB_W, FB_H - FOOTER_H - sy + 1, t->panel_alt);
    if (usable && cell_ok[cur] && cell_gen[cur] == 1) {
        const gen1_pk1_t *q = &cells1[cur];
        char nick[32], l[96];
        gen1_pk1_nickname(q, nick, sizeof nick);
        snprintf(l, sizeof l, "%s  Lv%d  %s", nick, q->level, ui_species_name(a, q->species));
        font_draw_fit(ui->fb, &font_small, 8, sy, FB_W - 16, l, t->text);
    } else if (usable && cell_ok[cur] && cell_gen[cur] == 2) {
        const gen2_pk2_t *q = &cells2[cur];
        char nick[32], l[96];
        gen2_pk2_nickname(q, nick, sizeof nick);
        if (q->is_egg) snprintf(l, sizeof l, "Egg");
        else snprintf(l, sizeof l, "%s  Lv%d  %s", nick, q->level, ui_species_name(a, q->species));
        font_draw_fit(ui->fb, &font_small, 8, sy, FB_W - 16, l, t->text);
    } else if (usable && cell_ok[cur]) {
        const gen3_pk3_t *p = &cells[cur];
        char nick[32], l[96];
        gen3_pk3_nickname(p, nick, sizeof nick);
        if (p->bad_egg || !p->checksum_ok) snprintf(l, sizeof l, "Damaged data (protected)");
        else if (p->is_egg) snprintf(l, sizeof l, "Egg");
        else snprintf(l, sizeof l, "%s  Lv%d  %s", nick, p->level, p->national ? ui_species_name(a, p->national) : "");
        font_draw_fit(ui->fb, &font_small, 8, sy, FB_W - 16, l, t->text);
    } else if (usable && src == 0 && target >= 0) {
        char l[96];
        snprintf(l, sizeof l, "Destination: %s", a->lib->games[srcs[target]].rom.entry->title);
        font_draw_fit(ui->fb, &font_small, 8, sy, FB_W - 16, l, t->text_dim);
    }
    if (src == 0) {
        static const ui_hint_t h[] = {{BTN_A, "View"}, {BTN_X, "To game"}, {BTN_Y, "Source"}, {BTN_B, "Back"}, {0, NULL}};
        ui_footer(ui, h);
    } else {
        static const ui_hint_t h[] = {{BTN_A, "View"}, {BTN_X, "To HOME"}, {BTN_Y, "Next"}, {BTN_START, "Target"}, {0, NULL}};
        ui_footer(ui, h);
    }
}
