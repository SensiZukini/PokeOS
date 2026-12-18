#include "app/app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "core/util.h"
#include "app/platform.h"
#include "data/gen3_data.h"

static const spk_pack_t *g_sprites;

/* Sprite source for the UI: icons for small boxes, front pictures otherwise,
 * animation frames when asked; spk_get applies the fallbacks. */
static bool sprite_lookup(int national, int form, bool shiny, int size, int frame, ui_sprite_t *out) {
    if (!g_sprites) return false;
    spk_image_t im;
    spk_kind_t kind = frame >= 0 ? SPK_ANIM : size < 40 && !shiny ? SPK_ICON : SPK_FRONT;
    if (!spk_get(g_sprites, national, kind, form, shiny, frame, &im)) return false;
    out->tiles = im.tiles;
    out->w = im.w;
    out->h = im.h;
    memcpy(out->pal, im.pal, sizeof out->pal);
    out->fixed = im.animated;
    out->nframes = im.nframes;
    out->delay_ms = im.delay_ms;
    return true;
}

/* First readable pack: $POKEOS_SPRITES, <data>/sprites.pak (SD card), then
 * the copy installed in the firmware. */
void app_load_sprites(app_t *a) {
    if (a->sprites || a->sprites_tried) return;
    a->sprites_tried = true;
    char sd[700];
    snprintf(sd, sizeof sd, "%s/sprites.pak", a->data_root);
    const char *paths[] = {getenv("POKEOS_SPRITES"), sd, POKEOS_SPRITE_PACK};
    for (size_t i = 0; i < sizeof paths / sizeof paths[0]; i++) {
        if (!paths[i] || !paths[i][0] || !pk_file_exists(paths[i])) continue;
        spk_pack_t *p = calloc(1, sizeof *p);
        char err[160];
        if (!p) return;
        if (spk_load(p, paths[i], err, sizeof err) != 0) {
            pk_log("sprites: %s: %s", paths[i], err);
            free(p);
            continue;
        }
        pk_log("sprites: %s (%s): %d images, %d rejected", paths[i], p->source, p->n, p->dropped);
        a->sprites = p;
        g_sprites = p;
        ui_set_sprite_source(sprite_lookup);
        return;
    }
    pk_log("sprites: no sprite pack found; using placeholders");
}

void app_rescan(app_t *a) {
    if (!a->lib) a->lib = calloc(1, sizeof *a->lib);
    if (a->lib) library_scan(a->lib, &a->lpaths);
    app_load_sprites(a);
}

void app_init(app_t *a, const char *data_root, const char *const *rom_dirs, int n, const char *picoarch_home) {
    memset(a, 0, sizeof *a);
    snprintf(a->data_root, sizeof a->data_root, "%s", data_root);
    pk_mkdirs(a->data_root);
    snprintf(a->config_path, sizeof a->config_path, "%s/config.ini", data_root);
    snprintf(a->log_path, sizeof a->log_path, "%s/pokeos.log", data_root);
    pk_log_set_file(a->log_path);
    config_load(&a->cfg, a->config_path);
    if (n > 4) n = 4;
    for (int i = 0; i < n; i++) {
        snprintf(a->rom_dir_store[i], sizeof a->rom_dir_store[i], "%s", rom_dirs[i]);
        a->lpaths.rom_dirs[i] = a->rom_dir_store[i];
    }
    a->lpaths.n_rom_dirs = n;
    snprintf(a->picoarch_home, sizeof a->picoarch_home, "%s", picoarch_home);
    a->lpaths.picoarch_home = a->picoarch_home;
    a->ui.fb = &a->fb;
    a->ui.th = theme_get(a->cfg.theme);
    a->ui.animations = a->cfg.animations;
    a->ui.battery_pct = -1;
    app_rescan(a);
    a->depth = 0;
    app_push(a, SCR_HOME);
    pk_log("PokéOS %s started; data=%s games=%d", POKEOS_VERSION, data_root, a->lib ? a->lib->count : 0);
}

bool app_ensure_home(app_t *a) {
    if (a->home_ok) return true;
    char root[600];
    snprintf(root, sizeof root, "%s", a->data_root);
    if (home_open(&a->home, root) == 0) {
        a->home_ok = true;
        if (a->home.recovered_txns > 0) {
            char m[96];
            snprintf(m, sizeof m, "Recovered %d interrupted transfer(s) safely.", a->home.recovered_txns);
            app_toast(a, m, false);
        }
        return true;
    }
    snprintf(a->home_error, sizeof a->home_error, "%s", a->home.last_error);
    if (a->home.needs_attention) home_close(&a->home);
    return false;
}

void app_shutdown(app_t *a) {
    if (a->home_ok) home_close(&a->home);
    a->home_ok = false;
    config_save(&a->cfg, a->config_path);
    free(a->lib);
    a->lib = NULL;
    if (a->sprites && g_sprites == a->sprites) { g_sprites = NULL; ui_set_sprite_source(NULL); }
    if (a->sprites) spk_free(a->sprites);
    free(a->sprites);
    a->sprites = NULL;
}

void app_toast(app_t *a, const char *msg, bool err) {
    snprintf(a->toast, sizeof a->toast, "%s", msg);
    a->toast_err = err;
    a->toast_until = a->now_ms + (err ? 4000 : 2500);
    a->dirty = true;
    if (err) pk_log("UI error: %s", msg);
}

void app_confirm(app_t *a, const char *title, const char *body, int action, bool danger) {
    snprintf(a->dlg_title, sizeof a->dlg_title, "%s", title);
    snprintf(a->dlg_body, sizeof a->dlg_body, "%s", body);
    a->dlg_action = action;
    a->dlg_danger = danger;
    a->dlg_open = true;
    a->toast[0] = 0;
    a->dirty = true;
}

static void enter(app_t *a, int s) {
    switch (s) {
    case SCR_HOME: home_enter(a); break;
    case SCR_WORLDS: worlds_enter(a); break;
    case SCR_PICO: pico_enter(a); break;
    case SCR_DEX: dex_enter(a); break;
    case SCR_TRAINER: trainer_enter(a); break;
    case SCR_SETTINGS: settings_enter(a); break;
    case SCR_VAULT: vault_enter(a); break;
    case SCR_JOURNAL: journal_enter(a); break;
    case SCR_EVENTS: events_enter(a); break;
    case SCR_BUDDY: buddy_enter(a); break;
    default: break;
    }
}

void app_push(app_t *a, int s) {
    if (a->depth < (int)(sizeof a->stack / sizeof a->stack[0])) a->stack[a->depth++] = s;
    enter(a, s);
    a->dirty = true;
}

void app_pop(app_t *a) {
    if (a->stack[a->depth - 1] == SCR_BUDDY) buddy_leave(a);
    if (a->depth > 1) a->depth--;
    int s = a->stack[a->depth - 1];
    if (s == SCR_HOME) home_enter(a);
    a->dirty = true;
}

void app_key(app_t *a, int k) {
    a->dirty = true;
    if (k == KEY_QUIT) { a->quit = true; return; }
    if (a->toast[0] && a->toast_err) { a->toast[0] = 0; if (k == KEY_A || k == KEY_B) return; }
    if (a->dlg_open) {
        if (k == KEY_A || k == KEY_B) {
            bool ok = k == KEY_A;
            int act = a->dlg_action;
            a->dlg_open = false;
            if (act == DLG_DEPOSIT || act == DLG_WITHDRAW) pico_dialog_result(a, act, ok);
            else if (act == DLG_ENABLE_WRITES) settings_dialog_result(a, act, ok);
            else if (act == DLG_RESTORE) vault_dialog_result(a, act, ok);
            else if (act == DLG_EVENT) events_dialog_result(a, act, ok);
            else if (act == DLG_TRADE) summary_dialog_result(a, act, ok);
            else if (act == DLG_BUDDY) buddy_dialog_result(a, act, ok);
        }
        return;
    }
    switch (a->stack[a->depth - 1]) {
    case SCR_HOME: home_key(a, k); break;
    case SCR_WORLDS: worlds_key(a, k); break;
    case SCR_GAMEINFO: gameinfo_key(a, k); break;
    case SCR_PICO: pico_key(a, k); break;
    case SCR_SUMMARY: summary_key(a, k); break;
    case SCR_DEX: dex_key(a, k); break;
    case SCR_DEXENTRY: dexentry_key(a, k); break;
    case SCR_TRAINER: trainer_key(a, k); break;
    case SCR_SETTINGS: settings_key(a, k); break;
    case SCR_ABOUT: about_key(a, k); break;
    case SCR_VAULT: vault_key(a, k); break;
    case SCR_JOURNAL: journal_key(a, k); break;
    case SCR_EVENTS: events_key(a, k); break;
    case SCR_BUDDY: buddy_key(a, k); break;
    }
}

static void draw_dialog(app_t *a) {
    ui_t *ui = &a->ui;
    ui_dim(ui);
    int x = 8, w = FB_W - 16, h = 180, y = (FB_H - h) / 2;
    fb_round(ui->fb, x + 2, y + 3, w, h, 8, ui->th->shadow);
    fb_round(ui->fb, x, y, w, h, 8, ui->th->panel);
    fb_round(ui->fb, x, y, w, 24, 8, a->dlg_danger ? ui->th->bad : ui->th->accent);
    fb_fill(ui->fb, x, y + 16, w, 8, a->dlg_danger ? ui->th->bad : ui->th->accent);
    font_draw_fit(ui->fb, &font_body, x + 8, y + 4, w - 16, a->dlg_title, ui->th->text_on_accent);
    ui_wrap(ui, &font_small, x + 8, y + 30, w - 16, 13, a->dlg_body, ui->th->text, 9);
    int by = y + h - 22;
    ui_button_glyph(ui, x + 10, by + 2, BTN_A);
    font_draw(ui->fb, &font_body, x + 28, by, "Confirm", ui->th->text);
    ui_button_glyph(ui, x + 120, by + 2, BTN_B);
    font_draw(ui->fb, &font_body, x + 138, by, "Cancel", ui->th->text);
}

void app_draw(app_t *a) {
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    if (plat_clock_reliable()) snprintf(a->ui.clock, sizeof a->ui.clock, "%02d:%02d", tm.tm_hour, tm.tm_min);
    else a->ui.clock[0] = 0;
    a->ui.battery_pct = plat_battery(&a->ui.charging);
    a->ui.th = theme_get(a->cfg.theme);
    a->anim = false;
    switch (a->stack[a->depth - 1]) {
    case SCR_HOME: home_draw(a); break;
    case SCR_WORLDS: worlds_draw(a); break;
    case SCR_GAMEINFO: gameinfo_draw(a); break;
    case SCR_PICO: pico_draw(a); break;
    case SCR_SUMMARY: summary_draw(a); break;
    case SCR_DEX: dex_draw(a); break;
    case SCR_DEXENTRY: dexentry_draw(a); break;
    case SCR_TRAINER: trainer_draw(a); break;
    case SCR_SETTINGS: settings_draw(a); break;
    case SCR_ABOUT: about_draw(a); break;
    case SCR_VAULT: vault_draw(a); break;
    case SCR_JOURNAL: journal_draw(a); break;
    case SCR_EVENTS: events_draw(a); break;
    case SCR_BUDDY: buddy_draw(a); break;
    }
    if (a->dlg_open) draw_dialog(a);
    if (a->toast[0]) ui_toast(&a->ui, a->toast, a->toast_err);
    a->dirty = false;
}

void app_tick(app_t *a, unsigned now) {
    a->now_ms = now;
    a->ui.frame++;
    if (a->toast[0] && !a->toast_err && now >= a->toast_until) { a->toast[0] = 0; a->dirty = true; }
}
