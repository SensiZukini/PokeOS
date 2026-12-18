/* Save backups: browse PokéVault snapshots per game and restore one. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/app.h"
#include "core/util.h"
#include "core/vault.h"

#define MAX_GAMES 64
#define MAX_SNAPS 40
static int games[MAX_GAMES], ngames, nsnaps_of[MAX_GAMES];
static vault_entry_t snaps[MAX_SNAPS];
static int nsnaps, level, gsel;   /* level 0: games, 1: snapshots */
static ui_list_t glist, slist;

static const char *base(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }

static void load_snaps(app_t *a, int gi) {
    const lib_game_t *g = &a->lib->games[games[gi]];
    nsnaps = vault_list(a->data_root, base(g->save_path), snaps, MAX_SNAPS);
    if (nsnaps < 0) nsnaps = 0;
}

void vault_enter(app_t *a) {
    ngames = 0;
    level = 0;
    for (int i = 0; a->lib && i < a->lib->count && ngames < MAX_GAMES; i++) {
        const lib_game_t *g = &a->lib->games[i];
        if (!g->save_path[0]) continue;
        vault_entry_t tmp[MAX_SNAPS];
        int n = vault_list(a->data_root, base(g->save_path), tmp, MAX_SNAPS);
        nsnaps_of[ngames] = n > 0 ? n : 0;
        games[ngames++] = i;
    }
    ui_list_set(&glist, ngames, (CONTENT_H - 4) / 30);
}

/* "000003-20261217-114500-abcdef12.sav" -> "#3  2026-12-17 11:45" (date
 * omitted when the clock was not set when the backup was made). */
static void snap_label(const char *name, char *out, size_t n) {
    unsigned long seq = strtoul(name, NULL, 10);
    const char *d = strchr(name, '-');
    if (d && strlen(d) >= 16 && strncmp(d + 1, "2024", 4) >= 0 && d[9] == '-')
        snprintf(out, n, "#%lu  %.4s-%.2s-%.2s %.2s:%.2s", seq, d + 1, d + 5, d + 7, d + 10, d + 12);
    else snprintf(out, n, "Backup #%lu", seq);
}

void vault_dialog_result(app_t *a, int action, bool ok) {
    if (!ok) return;
    const lib_game_t *g = &a->lib->games[games[gsel]];
    const vault_entry_t *s = &snaps[slist.sel];
    /* 1. snapshot must be a valid save for games PokéCore can parse */
    bool g3 = g->rom.entry->generation == 3, g2 = g->rom.entry->generation == 2 && g->rom.entry->gen2_game != GEN2_GAME_UNKNOWN;
    bool g1 = g->rom.entry->generation == 1 && g->rom.entry->gen1_save;
    if (g3 || g2 || g1) {
        uint8_t *buf; size_t len; char err[160];
        if (pk_read_file(s->path, &buf, &len, 1 << 20) != 0) { app_toast(a, "Backup unreadable; nothing changed.", true); return; }
        int r;
        if (g3) {
            gen3_save_t sv;
            r = gen3_save_load(&sv, buf, len, g->rom.entry->gen3_game, err, sizeof err);
            if (!r) gen3_save_free(&sv);
        } else if (g1) {
            gen1_save_t *sv1 = malloc(sizeof *sv1);
            r = sv1 ? gen1_save_load(sv1, buf, len, err, sizeof err) : -1;
            free(sv1);
        } else {
            gen2_save_t *sv2 = malloc(sizeof *sv2);
            r = sv2 ? gen2_save_load(sv2, buf, len, g->rom.entry->gen2_game, err, sizeof err) : -1;
            free(sv2);
        }
        free(buf);
        if (r) { app_toast(a, "Backup failed validation; nothing changed.", true); return; }
    }
    /* 2. back up the current save, 3. replace it atomically and verify */
    char cur[600];
    if (pk_file_exists(g->save_path) &&
        vault_snapshot(a->data_root, base(g->save_path), g->save_path, 30, cur, sizeof cur, NULL) != 0) {
        app_toast(a, "Could not back up the current save; nothing changed.", true);
        return;
    }
    char written[700];
    if (vault_restore(s->path, g->save_path, 1, written, sizeof written) != 0) {
        app_toast(a, "Restore failed. Your previous save is in the backups list.", true);
    } else {
        pk_log("restored %s from %s", g->save_path, s->path);
        app_toast(a, "Save restored. The replaced save was backed up too.", false);
    }
    load_snaps(a, gsel);
    ui_list_set(&slist, nsnaps, (CONTENT_H - 26) / 24);
}

void vault_key(app_t *a, int k) {
    if (level == 0) {
        if (k == KEY_B || k == KEY_MENU) { app_pop(a); return; }
        ui_list_key(&glist, k);
        if (k == KEY_A && ngames) {
            gsel = glist.sel;
            load_snaps(a, gsel);
            slist.sel = slist.top = 0;
            ui_list_set(&slist, nsnaps, (CONTENT_H - 26) / 24);
            level = 1;
        }
        return;
    }
    if (k == KEY_B || k == KEY_MENU) { level = 0; vault_enter(a); glist.sel = gsel; ui_list_set(&glist, ngames, glist.visible); return; }
    ui_list_key(&slist, k);
    if (k == KEY_A && nsnaps) {
        if (!app_ensure_home(a) && a->home.needs_attention) { app_toast(a, "Resolve the PICO HOME storage problem first.", true); return; }
        char when[40], body[320];
        snap_label(snaps[slist.sel].name, when, sizeof when);
        snprintf(body, sizeof body,
                 "Replace the current %s save with the backup from %s?\n\nThe current save is backed up first. "
                 "Pokémon moved to PICO HOME after this backup was made will exist in both places.",
                 a->lib->games[games[gsel]].rom.entry->title, when);
        app_confirm(a, "Restore backup", body, DLG_RESTORE, true);
    }
}

void vault_draw(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    ui_background(ui);
    char l[160];
    if (level == 0) {
        ui_header(ui, "Save backups");
        if (!ngames) {
            ui_panel(ui, 10, CONTENT_Y + 12, FB_W - 20, 90);
            ui_wrap(ui, &font_small, 20, CONTENT_Y + 22, FB_W - 40, 13,
                    "No game saves found yet. Backups are made automatically before and after every game you play from PokéOS, before every PICO HOME transfer and before every restore.",
                    t->text_dim, 6);
        }
        for (int i = 0; i < glist.visible && glist.top + i < ngames; i++) {
            int gi = glist.top + i, y = CONTENT_Y + 2 + i * 30;
            bool f = gi == glist.sel;
            const lib_game_t *g = &a->lib->games[games[gi]];
            fb_round(ui->fb, 6, y, FB_W - 18, 27, 5, f ? t->focus : t->panel);
            font_draw_fit(ui->fb, &font_body, 12, y + 1, FB_W - 30, g->rom.entry->title, f ? t->text_on_accent : t->text);
            snprintf(l, sizeof l, "%d backup%s", nsnaps_of[gi], nsnaps_of[gi] == 1 ? "" : "s");
            font_draw(ui->fb, &font_small, 12, y + 15, l, f ? t->text_on_accent : t->text_dim);
        }
        ui_scrollbar(ui, FB_W - 8, CONTENT_Y + 2, CONTENT_H - 4, glist.top, glist.visible, ngames);
        static const ui_hint_t h[] = {{BTN_A, "Open"}, {BTN_B, "Back"}, {0, NULL}};
        ui_footer(ui, h);
        return;
    }
    const lib_game_t *g = &a->lib->games[games[gsel]];
    ui_header(ui, g->rom.entry->title);
    fb_fill(ui->fb, 0, CONTENT_Y, FB_W, 20, t->panel_alt);
    snprintf(l, sizeof l, "%d backup%s · newest first", nsnaps, nsnaps == 1 ? "" : "s");
    font_draw(ui->fb, &font_small, 8, CONTENT_Y + 4, l, t->text);
    if (!nsnaps) {
        ui_wrap(ui, &font_small, 12, CONTENT_Y + 30, FB_W - 24, 13, "No backups for this game yet.", t->text_dim, 2);
    }
    for (int i = 0; i < slist.visible && slist.top + i < nsnaps; i++) {
        int si = slist.top + i, y = CONTENT_Y + 22 + i * 24;
        bool f = si == slist.sel;
        fb_round(ui->fb, 6, y + 1, FB_W - 18, 22, 4, f ? t->focus : t->panel);
        snap_label(snaps[si].name, l, sizeof l);
        font_draw(ui->fb, &font_body, 12, y + 4, l, f ? t->text_on_accent : t->text);
        snprintf(l, sizeof l, "%lldK", snaps[si].size / 1024);
        font_draw_right(ui->fb, &font_small, FB_W - 18, y + 7, l, f ? t->text_on_accent : t->text_dim);
    }
    ui_scrollbar(ui, FB_W - 8, CONTENT_Y + 22, slist.visible * 24, slist.top, slist.visible, nsnaps);
    static const ui_hint_t h[] = {{BTN_A, "Restore"}, {BTN_B, "Back"}, {0, NULL}};
    ui_footer(ui, h);
}
