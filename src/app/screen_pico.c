/* PICO HOME: browse HOME storage and Gen III game boxes, move Pokémon
 * between them through the transactional core (core/home.c). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/app.h"
#include "core/util.h"
#include "data/gen3_data.h"

#define MAX_SRC 32
static int srcs[MAX_SRC];      /* library indices of Gen III games with a save */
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

static const lib_game_t *src_game(app_t *a, int s) { return &a->lib->games[srcs[s - 1]]; }

static void load_cells(app_t *a) {
    memset(cells, 0, sizeof cells);
    memset(cell_ok, 0, sizeof cell_ok);
    memset(cell_uuid, 0, sizeof cell_uuid);
    if (src == 0) {
        if (!a->home_ok) return;
        if (box_home >= a->home.nboxes) box_home = a->home.nboxes - 1;
        for (int i = 0; i < 30; i++) {
            const char *u = a->home.boxes[box_home].slot[i];
            if (!u[0]) continue;
            home_record_t r;
            snprintf(cell_uuid[i], sizeof cell_uuid[i], "%s", u);
            if (home_record_read(&a->home, u, &r) == 0 && r.payload_len >= GEN3_PK3_BOX_SIZE) {
                gen3_pk3_parse(r.payload, &cells[i]);
                cell_ok[i] = true;
            }
        }
    } else if (sv_ok) {
        int b = box_game[src - 1];
        for (int i = 0; i < 30; i++) {
            const uint8_t *raw = gen3_box_raw(&sv, b, i);
            if (raw && !gen3_pk3_is_empty(raw)) { gen3_pk3_parse(raw, &cells[i]); cell_ok[i] = true; }
        }
    }
}

static void load_source(app_t *a) {
    if (sv_ok) { gen3_save_free(&sv); sv_ok = false; }
    sv_err[0] = 0;
    if (src > 0) {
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
    for (int i = 0; a->lib && i < a->lib->count && nsrc < MAX_SRC; i++)
        if (game_has_gen3_saves(&a->lib->games[i])) srcs[nsrc++] = i;
    for (int i = 0; i < MAX_SRC; i++) box_game[i] = -1;
    src = 0;
    cur = 0;
    target = nsrc == 1 ? 0 : -1;
    load_source(a);
}

static void fill_summary(app_t *a, int i) {
    mon_view_t *m = &a->summary;
    memset(m, 0, sizeof *m);
    m->present = true;
    m->pk = cells[i];
    m->from_home = src == 0;
    if (src == 0) {
        home_record_read(&a->home, cell_uuid[i], &m->rec);
        snprintf(m->source_label, sizeof m->source_label, "PICO HOME · Box %d", box_home + 1);
    } else {
        snprintf(m->source_label, sizeof m->source_label, "%s · Box %d", src_game(a, src)->rom.entry->title, box_game[src - 1] + 1);
    }
    a->summary_page = 0;
}

static bool writes_allowed(app_t *a, const lib_game_t *g) {
    if (!a->cfg.experimental_writes) {
        app_toast(a, "Save writes are off. Turn on Settings › Save writes to transfer.", true);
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

static void mon_label(const gen3_pk3_t *p, char *out, size_t n) {
    char nick[32];
    gen3_pk3_nickname(p, nick, sizeof nick);
    snprintf(out, n, "%s (Lv %d)", nick, p->level);
}

static void start_deposit(app_t *a) {
    const lib_game_t *g = src_game(a, src);
    if (!writes_allowed(a, g)) return;
    home_preflight_t pf;
    home_preflight_deposit(&sv, box_game[src - 1], cur, &pf);
    if (!pf.ok) { app_toast(a, pf.reason, true); return; }
    int hb, hs;
    if (home_find_free(&a->home, &hb, &hs) != 0) { app_toast(a, "PICO HOME is full.", true); return; }
    pend_box = box_game[src - 1]; pend_slot = cur; pend_hbox = hb; pend_hslot = hs;
    char lab[48], body[320];
    mon_label(&cells[cur], lab, sizeof lab);
    snprintf(body, sizeof body,
             "Move %s from %s Box %d to PICO HOME Box %d?\n\nYour save is backed up first. The Pokémon leaves the "
             "save only after HOME has verified its copy. Old save states will not include this change.",
             lab, g->rom.entry->title, pend_box + 1, hb + 1);
    app_confirm(a, "Deposit to PICO HOME", body, DLG_DEPOSIT, false);
}

static int find_empty_game_slot(int *box, int *slot, int prefer) {
    for (int n = 0; n < GEN3_BOXES; n++) {
        int b = (prefer + n) % GEN3_BOXES;
        for (int s = 0; s < 30; s++)
            if (gen3_pk3_is_empty(gen3_box_raw(&sv, b, s))) { *box = b; *slot = s; return 0; }
    }
    return -1;
}

static void start_withdraw(app_t *a) {
    if (target < 0) { app_toast(a, "Press Y to open a game save first; it becomes the destination.", true); return; }
    const lib_game_t *g = &a->lib->games[srcs[target]];
    if (!writes_allowed(a, g)) return;
    home_record_t r;
    if (home_record_read(&a->home, cell_uuid[cur], &r) != 0) { app_toast(a, "This HOME record cannot be read.", true); return; }
    /* Load the destination save to pick an empty slot and run preflight. */
    int keep_src = src;
    src = target + 1;
    load_source(a);
    src = keep_src;
    if (!sv_ok) { app_toast(a, sv_err[0] ? sv_err : "Destination save unreadable.", true); load_source(a); return; }
    int b, s;
    if (find_empty_game_slot(&b, &s, gen3_current_box(&sv)) != 0) { app_toast(a, "The destination boxes are full.", true); load_source(a); return; }
    home_preflight_t pf;
    home_preflight_withdraw(&r, &sv, b, s, &pf);
    load_source(a);
    if (!pf.ok) { app_toast(a, pf.reason, true); return; }
    snprintf(pend_uuid, sizeof pend_uuid, "%s", r.uuid);
    pend_box = b; pend_slot = s; pend_target = target;
    char lab[48], body[320];
    mon_label(&cells[cur], lab, sizeof lab);
    snprintf(body, sizeof body,
             "Move %s from PICO HOME into %s Box %d, slot %d?\n\nYour save is backed up first and verified after "
             "writing. Old save states will not include this change.",
             lab, g->rom.entry->title, b + 1, s + 1);
    app_confirm(a, "Withdraw to game", body, DLG_WITHDRAW, false);
}

void pico_dialog_result(app_t *a, int action, bool ok) {
    if (!ok) return;
    char msg[200];
    if (action == DLG_DEPOSIT) {
        const lib_game_t *g = src_game(a, src);
        char uuid[HOME_UUID_LEN + 1];
        if (home_deposit_gen3(&a->home, g->save_path, g->rom.entry->gen3_game, g->rom.entry->id, pend_box, pend_slot,
                              pend_hbox, pend_hslot, uuid) == 0) {
            snprintf(msg, sizeof msg, "Deposited to HOME Box %d. Backup saved in vault.", pend_hbox + 1);
            app_toast(a, msg, false);
        } else {
            snprintf(msg, sizeof msg, "Transfer cancelled: %s", a->home.last_error);
            app_toast(a, msg, true);
        }
    } else if (action == DLG_WITHDRAW) {
        const lib_game_t *g = &a->lib->games[srcs[pend_target]];
        if (home_withdraw_gen3(&a->home, pend_uuid, g->save_path, g->rom.entry->gen3_game, pend_box, pend_slot) == 0) {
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
        if (sv_ok) { gen3_save_free(&sv); sv_ok = false; }
        app_pop(a);
        return;
    }
    int nboxes = src == 0 ? (a->home_ok ? a->home.nboxes : 1) : GEN3_BOXES;
    int *box = src == 0 ? &box_home : &box_game[src - 1];
    switch (k) {
    case KEY_LEFT: cur = (cur % 6 == 0) ? cur + 5 : cur - 1; break;
    case KEY_RIGHT: cur = (cur % 6 == 5) ? cur - 5 : cur + 1; break;
    case KEY_UP: cur = (cur + 24) % 30; break;
    case KEY_DOWN: cur = (cur + 6) % 30; break;
    case KEY_L: if (*box >= 0) { *box = (*box + nboxes - 1) % nboxes; load_cells(a); } break;
    case KEY_R: if (*box >= 0) { *box = (*box + 1) % nboxes; load_cells(a); } break;
    case KEY_Y:
        if (nsrc == 0) { app_toast(a, "No Gen III game saves found.", true); break; }
        src = (src + 1) % (nsrc + 1);
        load_source(a);
        break;
    case KEY_A:
        if (cell_ok[cur]) { fill_summary(a, cur); app_push(a, SCR_SUMMARY); }
        break;
    case KEY_X:
        if (!cell_ok[cur]) break;
        if (src == 0) start_withdraw(a);
        else if (sv_ok) start_deposit(a);
        break;
    }
}

void pico_draw(app_t *a) {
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

    int gy = by + 24, cw = 38, ch = 30, gx = (FB_W - 6 * cw) / 2;
    if (!usable) {
        ui_panel(ui, 10, gy + 10, FB_W - 20, 120);
        const char *why = src == 0 ? a->home_error : (sv_err[0] ? sv_err : "Save unreadable");
        font_draw(ui->fb, &font_body, 20, gy + 18, src == 0 ? "Storage problem" : "Save not readable", t->bad);
        ui_wrap(ui, &font_small, 20, gy + 40, FB_W - 40, 13, why, t->text, 6);
    } else {
        fb_round(ui->fb, gx - 3, gy - 2, 6 * cw + 6, 5 * ch + 4, 6, t->panel);
        for (int i = 0; i < 30; i++) {
            int x = gx + (i % 6) * cw, y = gy + (i / 6) * ch;
            bool f = i == cur;
            if (f) fb_round(ui->fb, x, y, cw, ch, 5, t->focus);
            else fb_round(ui->fb, x + 2, y + 2, cw - 4, ch - 4, 4, t->panel_alt);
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
    int sy = gy + 5 * ch + 3;
    fb_fill(ui->fb, 0, sy - 1, FB_W, FB_H - FOOTER_H - sy + 1, t->panel_alt);
    if (usable && cell_ok[cur]) {
        const gen3_pk3_t *p = &cells[cur];
        char nick[32], l[96];
        gen3_pk3_nickname(p, nick, sizeof nick);
        if (p->bad_egg || !p->checksum_ok) snprintf(l, sizeof l, "Damaged data (protected)");
        else if (p->is_egg) snprintf(l, sizeof l, "Egg");
        else snprintf(l, sizeof l, "%s  Lv%d  %s", nick, p->level, p->national ? pk_species_name_en[p->national] : "");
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
        static const ui_hint_t h[] = {{BTN_A, "View"}, {BTN_X, "To HOME"}, {BTN_Y, "Source"}, {BTN_B, "Back"}, {0, NULL}};
        ui_footer(ui, h);
    }
}
