/* Settings and About. */
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "app/app.h"
#include "core/util.h"

enum { S_THEME, S_WRITES, S_JAPANESE, S_SPOILER, S_VAULT, S_DIAG, S_ABOUT, S_COUNT };
static int sel;

void settings_enter(app_t *a) { (void)a; sel = 0; }

static void write_diagnostics(app_t *a) {
    char path[700], buf[16384];
    size_t n = 0;
    time_t now = time(NULL);
#define P(...) do { if (n < sizeof buf) n += (size_t)snprintf(buf + n, sizeof buf - n, __VA_ARGS__); } while (0)
    P("PokéOS diagnostics\nversion=%s\ntime=%lld\n", POKEOS_VERSION, (long long)now);
    P("data_root=%s\nsave_writes=%d\ntheme=%s\n", a->data_root, a->cfg.experimental_writes, theme_get(a->cfg.theme)->name);
    P("games=%d skipped_unrecognised=%d skipped_archives=%d skipped_long_names=%d\n", a->lib ? a->lib->count : 0,
      a->lib ? a->lib->skipped_unrecognised : 0, a->lib ? a->lib->skipped_archives : 0,
      a->lib ? a->lib->skipped_long_names : 0);
    for (int i = 0; a->lib && i < a->lib->count; i++) {
        const lib_game_t *g = &a->lib->games[i];
        P("game id=%s file=%s header_ok=%d save=%s ambiguous=%d\n", g->rom.entry->id, g->file, g->rom.header_ok,
          g->save_path[0] ? "yes" : "no", g->save_ambiguous);
    }
    if (a->home_ok) P("home_records=%d boxes=%d recovered_txns=%d\n", home_count(&a->home), a->home.nboxes, a->home.recovered_txns);
    else P("home_error=%s\n", a->home_error);
#undef P
    snprintf(path, sizeof path, "%s/diagnostics.txt", a->data_root);
    if (pk_write_file_atomic(path, buf, n < sizeof buf ? n : sizeof buf - 1) == 0) app_toast(a, "Saved PokeOS/diagnostics.txt (no save data included).", false);
    else app_toast(a, "Could not write diagnostics file.", true);
}

void settings_dialog_result(app_t *a, int action, bool ok) {
    if (action == DLG_ENABLE_WRITES && ok) {
        a->cfg.experimental_writes = true;
        config_save(&a->cfg, a->config_path);
        app_toast(a, "Save writes enabled for supported games.", false);
    }
}

void settings_key(app_t *a, int k) {
    if (k == KEY_B || k == KEY_MENU) { config_save(&a->cfg, a->config_path); app_pop(a); return; }
    if (k == KEY_UP) sel = (sel + S_COUNT - 1) % S_COUNT;
    else if (k == KEY_DOWN) sel = (sel + 1) % S_COUNT;
    else if (sel == S_THEME && (k == KEY_LEFT || k == KEY_RIGHT || k == KEY_A)) {
        int n = theme_count();
        a->cfg.theme = (a->cfg.theme + (k == KEY_LEFT ? n - 1 : 1)) % n;
    } else if (k == KEY_A || k == KEY_LEFT || k == KEY_RIGHT) {
        switch (sel) {
        case S_WRITES:
            if (a->cfg.experimental_writes) {
                a->cfg.experimental_writes = false;
                config_save(&a->cfg, a->config_path);
                app_toast(a, "Save writes disabled. Saves are read-only.", false);
            } else {
                app_confirm(a, "Enable save writes?",
                            "PICO HOME can then move Pokémon in and out of English Ruby, Sapphire, Emerald, FireRed "
                            "and LeafGreen saves. Each transfer backs up the save and verifies the result. "
                            "Experimental: tested on synthetic saves only so far.",
                            DLG_ENABLE_WRITES, true);
            }
            break;
        case S_SPOILER: a->cfg.spoiler_free = !a->cfg.spoiler_free; break;
        case S_JAPANESE: a->cfg.japanese_names = !a->cfg.japanese_names; break;
        case S_DIAG: if (k == KEY_A) write_diagnostics(a); break;
        case S_VAULT: if (k == KEY_A) app_push(a, SCR_VAULT); break;
        case S_ABOUT: if (k == KEY_A) app_push(a, SCR_ABOUT); break;
        }
    }
}

static void toggle(ui_t *ui, int x, int y, bool on, bool focus) {
    const theme_t *t = ui->th;
    fb_round(ui->fb, x, y, 30, 14, 7, on ? t->good : t->panel_alt);
    fb_circle(ui->fb, on ? x + 23 : x + 7, y + 7, 5, focus ? t->text_on_accent : rgb(250, 250, 250));
}

void settings_draw(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    ui_background(ui);
    ui_header(ui, "Settings");
    static const char *labels[] = {"Theme", "Save writes", "Japanese names", "Spoiler-free Pokédex", "Save backups", "Export diagnostics", "About PokéOS"};
    static const char *help[] = {
        "◀ ▶ to change the colour theme.",
        "Off: saves are never changed. On: PICO HOME transfers (experimental).",
        "Show Pokémon, move, ability and nature names in Japanese (ポケモン).",
        "Hide species you have not seen in any save.",
        "Browse automatic save backups and restore one.",
        "Writes a text report for bug reports. Contains no save data.",
        "Version, licenses and how to add games.",
    };
    int y = CONTENT_Y + 6;
    for (int i = 0; i < S_COUNT; i++) {
        bool f = i == sel;
        int h = 20;
        fb_round(ui->fb, 6, y, FB_W - 12, h, 5, f ? t->focus : t->panel);
        uint16_t fg = f ? t->text_on_accent : t->text;
        font_draw(ui->fb, &font_body, 14, y + 2, labels[i], fg);
        if (i == S_THEME) {
            const char *nm = theme_get(a->cfg.theme)->name;
            font_draw_right(ui->fb, &font_small, FB_W - 22, y + 5, nm, fg);
            font_draw(ui->fb, &font_small, FB_W - 18, y + 5, "▶", fg);
            int sx = FB_W - 30 - font_text_width(&font_small, nm);
            font_draw(ui->fb, &font_small, sx - 4, y + 5, "◀", fg);
        } else if (i == S_WRITES) toggle(ui, FB_W - 46, y + 3, a->cfg.experimental_writes, f);
        else if (i == S_SPOILER) toggle(ui, FB_W - 46, y + 3, a->cfg.spoiler_free, f);
        else if (i == S_JAPANESE) toggle(ui, FB_W - 46, y + 3, a->cfg.japanese_names, f);
        else font_draw(ui->fb, &font_small, FB_W - 20, y + 5, "▶", fg);
        y += h + 2;
    }
    /* theme swatch + help */
    ui_panel(ui, 6, y + 2, FB_W - 12, FB_H - FOOTER_H - y - 6);
    int hy = y + 4;
    for (int i = 0; sel == S_THEME && i < 6; i++) {
        hy = y + 16;
        const theme_t *th = theme_get(a->cfg.theme);
        uint16_t c[] = {th->accent, th->accent_dark, th->focus, th->panel_alt, th->good, th->bad};
        fb_round(ui->fb, 14 + i * 14, y + 5, 10, 9, 2, c[i]);
    }
    ui_wrap(ui, &font_small, 14, hy, FB_W - 28, 13, help[sel], t->text_dim, 2);
    static const ui_hint_t h[] = {{BTN_A, "Select"}, {BTN_B, "Back"}, {0, NULL}};
    ui_footer(ui, h);
}

/* ---- About ---- */
static int about_scroll;
static const char *about_text[] = {
    "PokéOS " POKEOS_VERSION,
    "An unofficial, fan-made launcher for the Anbernic RG Nano. "
    "Not affiliated with, endorsed or sponsored by Nintendo, Game Freak, Creatures or The Pokémon Company. "
    "Pokémon and related names are trademarks of their respective owners.",
    "ADDING GAMES",
    "Copy game files you dumped yourself from cartridges you own into the \"Game Boy Advance\", "
    "\"Game Boy Color\" or \"Game Boy\" folder on the SD card. PokéOS ships no games, BIOS or "
    "copyrighted artwork.",
    "POKÉMON PICTURES",
    "When a Game Boy Advance Pokémon game is in your library, PokéOS reads the Pokémon pictures "
    "from that file on this device and keeps a copy in PokeOS/sprites. Without one, coloured "
    "type tokens are shown instead. Delete the folder to rebuild it.",
    "SAVE SAFETY",
    "Saves are read-only unless you turn on Save writes. Each transfer backs up the save into "
    "PokeOS/vault, journals every step and verifies the result. Interrupted transfers are "
    "finished or rolled back the next time PICO HOME opens.",
    "CREDITS & LICENSES",
    "Base system: FunKey-OS / RG Nano fork (GPL-2.0 components). Emulation: picoarch with gpSP and "
    "Gambatte cores. Species, move and ability data generated from the pret decompilation projects "
    "and PokeAPI (BSD-3-Clause). Fonts: Spleen by Frederic Cambus (BSD-2-Clause) and Shinonome (public domain). Full texts in "
    "/usr/share/pokeos/LICENSES.",
};

void about_key(app_t *a, int k) {
    if (k == KEY_B || k == KEY_MENU) { about_scroll = 0; app_pop(a); }
    else if (k == KEY_DOWN) about_scroll += 26;
    else if (k == KEY_UP) about_scroll = about_scroll > 26 ? about_scroll - 26 : 0;
}

void about_draw(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    ui_background(ui);
    ui_header(ui, "About");
    fb_clip(ui->fb, 0, CONTENT_Y, FB_W, CONTENT_H);
    int y = CONTENT_Y + 6 - about_scroll;
    for (size_t i = 0; i < sizeof about_text / sizeof about_text[0]; i++) {
        bool heading = i == 0 || (about_text[i][0] >= 'A' && about_text[i][0] <= 'Z' && about_text[i][1] >= 'A' && about_text[i][1] <= 'Z');
        if (heading) { font_draw(ui->fb, i == 0 ? &font_body : &font_small, 10, y, about_text[i], t->accent); y += i == 0 ? 20 : 15; }
        else y += ui_wrap(ui, &font_small, 10, y, FB_W - 20, 13, about_text[i], t->text, 40) * 13 + 8;
    }
    int total = y + about_scroll - CONTENT_Y;
    fb_noclip(ui->fb);
    if (about_scroll > total - CONTENT_H + 10) about_scroll = total - CONTENT_H + 10 > 0 ? total - CONTENT_H + 10 : 0;
    ui_scrollbar(ui, FB_W - 6, CONTENT_Y + 2, CONTENT_H - 4, about_scroll, CONTENT_H, total);
    static const ui_hint_t h[] = {{BTN_B, "Back"}, {0, NULL}};
    ui_footer(ui, h);
}
