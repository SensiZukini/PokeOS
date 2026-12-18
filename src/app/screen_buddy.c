/* Pokémon Buddy: a Tamagotchi-style companion chosen from the player's own
 * stored Pokémon.  Care logic lives in core/buddy.c; this is the screen. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app/app.h"
#include "app/platform.h"
#include "core/util.h"
#include "data/gen3_data.h"

enum { M_MAIN, M_FEED, M_PLAY, M_RESULT, M_CHOOSE };
enum { ACT_FEED, ACT_PLAY, ACT_PET, ACT_SLEEP, ACT_COUNT };

static int mode, act, berry, guess;
static bool last_won;
static int cand[PK_NATIONAL_MAX];
static int n_cand;
static int pending_species;
static ui_list_t list;
#define CROW 26

static long long now_s(void) { return (long long)time(NULL); }

static void path(const app_t *a, char *out, size_t n) { snprintf(out, n, "%s/buddy.ini", a->data_root); }

buddy_t *app_buddy(app_t *a) {
    if (!a->buddy_loaded) {
        char p[700];
        path(a, p, sizeof p);
        if (buddy_load(&a->buddy, p) < 0) pk_log("buddy: %s is unreadable; starting without a buddy", p);
        a->buddy_loaded = true;
    }
    if (a->buddy.active) {
        if (plat_clock_reliable()) buddy_tick(&a->buddy, now_s());
        else buddy_touch(&a->buddy, now_s());
    }
    return &a->buddy;
}

void app_buddy_save(app_t *a) {
    if (!a->buddy_loaded || !a->buddy.active) return;
    char p[700];
    path(a, p, sizeof p);
    if (buddy_save(&a->buddy, p) != 0) pk_log("buddy: could not write %s", p);
}

static void load_candidates(app_t *a) {
    dex_enter(a);                      /* Living Dex: what the player has stored */
    n_cand = 0;
    for (int n = 1; n <= PK_NATIONAL_MAX; n++)
        if (dex_stored(n)) cand[n_cand++] = n;
    ui_list_set(&list, n_cand, (CONTENT_H - 24) / CROW);
}

static void open_choose(app_t *a) {
    load_candidates(a);
    mode = M_CHOOSE;
    list.sel = 0;
    for (int i = 0; i < n_cand; i++)
        if (cand[i] == a->buddy.species) list.sel = i;
    ui_list_set(&list, list.count, list.visible);
}

void buddy_enter(app_t *a) {
    buddy_t *b = app_buddy(a);
    mode = M_MAIN;
    act = 0;
    if (!b->active) open_choose(a);
}

void buddy_leave(app_t *a) { app_buddy_save(a); }

static void adopt(app_t *a, int species) {
    buddy_adopt(&a->buddy, species, now_s(), (uint32_t)now_s() ^ (uint32_t)species * 2654435761u);
    app_buddy_save(a);
    mode = M_MAIN;
    act = 0;
    char m[120];
    snprintf(m, sizeof m, "%s is your buddy now!", ui_species_name(a, species));
    app_toast(a, m, false);
}

void buddy_dialog_result(app_t *a, int action, bool ok) {
    if (ok && pending_species) adopt(a, pending_species);
    pending_species = 0;
}

static void say(app_t *a, buddy_result_t r, const char *done) {
    const char *nm = ui_species_name(a, a->buddy.species);
    char m[140];
    switch (r) {
    case BR_OK: snprintf(m, sizeof m, "%s", done); break;
    case BR_ASLEEP: snprintf(m, sizeof m, "%s is asleep. Let it rest or wake it up.", nm); break;
    case BR_FULL: snprintf(m, sizeof m, "%s isn't hungry right now.", nm); break;
    case BR_TIRED: snprintf(m, sizeof m, "%s is too tired to play. Let it sleep.", nm); break;
    case BR_HUNGRY: snprintf(m, sizeof m, "%s is too hungry to play.", nm); break;
    case BR_TOO_SOON: snprintf(m, sizeof m, "%s is still happy from the last pat.", nm); break;
    default: snprintf(m, sizeof m, "Choose a buddy first."); break;
    }
    app_toast(a, m, false);
}

void buddy_key(app_t *a, int k) {
    buddy_t *b = &a->buddy;
    if (b->active && plat_clock_reliable()) buddy_tick(b, now_s());
    const char *nm = ui_species_name(a, b->species);
    char m[140];
    switch (mode) {
    case M_CHOOSE:
        if (k == KEY_B || k == KEY_MENU) {
            if (b->active) mode = M_MAIN;
            else app_pop(a);
            return;
        }
        if (k == KEY_LEFT) k = KEY_L;
        if (k == KEY_RIGHT) k = KEY_R;
        ui_list_key(&list, k);
        if (k == KEY_A && n_cand) {
            int sp = cand[list.sel];
            if (b->active && sp == b->species) { mode = M_MAIN; return; }
            if (b->active) {
                pending_species = sp;
                snprintf(m, sizeof m, "%s goes back to resting in its box and %s becomes your buddy. "
                         "Care stats and friendship start over.", nm, ui_species_name(a, sp));
                app_confirm(a, "Change buddy?", m, DLG_BUDDY, false);
            } else adopt(a, sp);
        }
        return;
    case M_FEED:
        if (k == KEY_B || k == KEY_MENU) { mode = M_MAIN; return; }
        if (k == KEY_UP) berry = (berry + BERRY_COUNT - 1) % BERRY_COUNT;
        else if (k == KEY_DOWN) berry = (berry + 1) % BERRY_COUNT;
        else if (k == KEY_A) {
            snprintf(m, sizeof m, "%s ate the %s. Yum!", nm, buddy_berry_name(berry));
            buddy_result_t r = buddy_feed(b, berry);
            say(a, r, m);
            app_buddy_save(a);
            mode = M_MAIN;
        }
        return;
    case M_PLAY:
        if (k == KEY_B || k == KEY_MENU) { mode = M_MAIN; return; }
        if (k == KEY_LEFT || k == KEY_RIGHT) {
            guess = k == KEY_RIGHT;
            buddy_result_t r = buddy_play(b, guess, &last_won);
            if (r != BR_OK) { say(a, r, ""); mode = M_MAIN; return; }
            app_buddy_save(a);
            mode = M_RESULT;
        }
        return;
    case M_RESULT:
        mode = k == KEY_A && b->energy >= 15 && b->fullness >= 10 ? M_PLAY : M_MAIN;
        return;
    default:
        break;
    }
    if (k == KEY_B || k == KEY_MENU) { app_pop(a); return; }
    if (k == KEY_LEFT) act = (act + ACT_COUNT - 1) % ACT_COUNT;
    else if (k == KEY_RIGHT) act = (act + 1) % ACT_COUNT;
    else if (k == KEY_X) open_choose(a);
    else if (k == KEY_A) {
        switch (act) {
        case ACT_FEED:
            if (b->asleep) say(a, BR_ASLEEP, "");
            else { mode = M_FEED; berry = 0; }
            break;
        case ACT_PLAY: {
            buddy_result_t r = b->asleep ? BR_ASLEEP : b->energy < 15 ? BR_TIRED : b->fullness < 10 ? BR_HUNGRY : BR_OK;
            if (r != BR_OK) say(a, r, "");
            else mode = M_PLAY;
            break;
        }
        case ACT_PET:
            snprintf(m, sizeof m, "%s looks very pleased!", nm);
            say(a, buddy_pet(b, now_s()), m);
            app_buddy_save(a);
            break;
        case ACT_SLEEP:
            buddy_sleep(b, !b->asleep);
            snprintf(m, sizeof m, b->asleep ? "%s curled up and fell asleep." : "%s woke up!", nm);
            app_toast(a, m, false);
            app_buddy_save(a);
            break;
        }
    }
}

static void heart(fb_t *fb, int x, int y, uint16_t c) {
    static const char *p[] = {".##.##.", "#######", "#######", ".#####.", "..###..", "...#..."};
    fb_pattern(fb, x, y, p, 6, 1, c);
}

/* The buddy itself: an animation frame from the sprite pack while awake
 * (frame times from the pack), the still picture, or the placeholder token.
 * Returns true when a real animation is playing. */
static bool draw_mon(app_t *a, int x, int y, int size, bool dim, bool animate) {
    const gen3_species_info_t *si = &gen3_species[gen3_national_to_internal[a->buddy.species]];
    ui_sprite_t spr;
    if (animate && ui_sprite_anim(a->buddy.species, 0, size, &spr) && spr.nframes > 1) {
        int total = 0, delay[16];
        int nf = spr.nframes < 16 ? spr.nframes : 16;
        for (int f = 0; f < nf; f++) {
            ui_sprite_t fr;
            delay[f] = ui_sprite_anim(a->buddy.species, f, size, &fr) && fr.delay_ms > 0 ? fr.delay_ms : 100;
            total += delay[f];
        }
        int t = (int)(a->now_ms % (unsigned)total), f = 0;
        while (f < nf - 1 && t >= delay[f]) t -= delay[f++];
        if (ui_sprite_anim(a->buddy.species, f, size, &spr)) {
            ui_sprite_draw(&a->ui, &spr, x, y, size, size, dim);
            return true;
        }
    }
    if (ui_sprite_for(a->buddy.species, false, size, &spr)) ui_sprite_draw(&a->ui, &spr, x, y, size, size, dim);
    else ui_mon_token(&a->ui, x + size / 8, y + size / 8, size * 3 / 4, a->buddy.species, si->types[0], si->types[1], false, false, dim);
    return false;
}

static void draw_choose(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    ui_header(ui, "Choose a buddy");
    if (!n_cand) {
        ui_panel(ui, 8, CONTENT_Y + 10, FB_W - 16, 110);
        ui_wrap(ui, &font_small, 16, CONTENT_Y + 18, FB_W - 32, 13,
                "Your buddy is one of your own Pokémon. None were found yet: catch one in a game, "
                "or deposit one into PICO HOME, then come back.", t->text, 7);
        static const ui_hint_t h[] = {{BTN_B, "Back"}, {0, NULL}};
        ui_footer(ui, h);
        return;
    }
    char l[96];
    fb_fill(ui->fb, 0, CONTENT_Y, FB_W, 20, t->panel_alt);
    snprintf(l, sizeof l, "Your Pokémon · %d species", n_cand);
    font_draw_fit(ui->fb, &font_small, 8, CONTENT_Y + 4, FB_W - 16, l, t->text);
    int y0 = CONTENT_Y + 22;
    for (int i = 0; i < list.visible && list.top + i < list.count; i++) {
        int n = cand[list.top + i], y = y0 + i * CROW;
        bool f = list.top + i == list.sel;
        fb_round(ui->fb, 4, y + 1, FB_W - 16, CROW - 2, 4, f ? t->focus : t->panel);
        const gen3_species_info_t *si = &gen3_species[gen3_national_to_internal[n]];
        fb_clip(ui->fb, 4, y + 1, FB_W - 16, CROW - 2);
        ui_mon_token(ui, 10, y + 2, 22, n, si->types[0], si->types[1], false, false, false);
        fb_noclip(ui->fb);
        font_draw_fit(ui->fb, &font_body, 40, y + 5, 130, ui_species_name(a, n), f ? t->text_on_accent : t->text);
        if (n == a->buddy.species && a->buddy.active)
            font_draw_right(ui->fb, &font_small, FB_W - 18, y + 7, "Buddy", f ? t->text_on_accent : t->good);
    }
    ui_scrollbar(ui, FB_W - 8, y0, list.visible * CROW, list.top, list.visible, list.count);
    static const ui_hint_t h[] = {{BTN_A, "Choose"}, {BTN_L, "Page"}, {BTN_B, "Back"}, {0, NULL}};
    ui_footer(ui, h);
}

void buddy_draw(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    buddy_t *b = &a->buddy;
    ui_background(ui);
    if (mode == M_CHOOSE || !b->active) { draw_choose(a); return; }
    const char *nm = ui_species_name(a, b->species);
    ui_header(ui, "Buddy");
    char l[160];
    unsigned phase = a->cfg.animations ? a->now_ms / 400 : 0;
    a->anim = a->cfg.animations;

    /* stage */
    int sx = 8, sy = CONTENT_Y + 4, sw = FB_W - 16, sh = 88;
    uint16_t sky = b->asleep ? rgb(40, 48, 88) : rgb(170, 214, 240), grass = b->asleep ? rgb(36, 70, 52) : rgb(120, 190, 110);
    fb_round(ui->fb, sx, sy, sw, sh, 8, sky);
    fb_fill(ui->fb, sx, sy + sh - 22, sw, 14, grass);
    fb_round(ui->fb, sx, sy + sh - 16, sw, 16, 8, grass);
    fb_blend(ui->fb, FB_W / 2 - 28, sy + sh - 18, 56, 6, rgb(0, 0, 0), 60);
    buddy_mood_t md = buddy_mood(b);
    bool animate = a->cfg.animations && !b->asleep;
    ui_sprite_t probe;
    bool has_anim = animate && ui_sprite_anim(b->species, 0, 64, &probe) && probe.nframes > 1;
    int bob = b->asleep || has_anim ? 0 : (md >= BMOOD_HAPPY ? (int)(phase % 2) * 3 : (int)(phase / 2 % 2));
    draw_mon(a, FB_W / 2 - 32, sy + 12 - bob, 64, b->asleep, animate);
    if (b->asleep) {
        int z = (int)(phase % 3);
        font_draw(ui->fb, &font_body, FB_W / 2 + 30, sy + 22 - z * 4, "z", rgb(240, 240, 255));
        font_draw(ui->fb, &font_small, FB_W / 2 + 42, sy + 10 - z * 2, "z", rgb(240, 240, 255));
        static const char *moon[] = {".###", "##..", "#...", "##..", ".###"};
        fb_pattern(ui->fb, sx + 14, sy + 10, moon, 5, 2, rgb(250, 240, 180));
    } else {
        if (md >= BMOOD_HAPPY) {
            heart(ui->fb, FB_W / 2 + 34, sy + 14 - (int)(phase % 3), rgb(236, 80, 110));
            if (md == BMOOD_DELIGHTED) heart(ui->fb, FB_W / 2 - 44, sy + 22 - (int)((phase + 1) % 3), rgb(236, 80, 110));
        } else if (md == BMOOD_HUNGRY || md == BMOOD_STARVING || md == BMOOD_LONELY || md == BMOOD_TIRED) {
            fb_round(ui->fb, FB_W / 2 + 32, sy + 8, 16, 16, 4, rgb(250, 250, 250));
            font_draw(ui->fb, &font_body, FB_W / 2 + 37, sy + 8, md == BMOOD_TIRED ? "." : "!", t->bad);
        }
        fb_circle(ui->fb, sx + sw - 20, sy + 14, 7, rgb(255, 214, 90));
    }

    /* name, mood, stats */
    int y = sy + sh + 4;
    ui_panel(ui, 6, y, FB_W - 12, 66);
    snprintf(l, sizeof l, "%s %s", nm, buddy_mood_text(md));
    font_draw_fit(ui->fb, &font_body, 12, y + 2, FB_W - 24, l, t->text);
    static const char *lab[] = {"Food", "Joy", "Energy"};
    int val[] = {b->fullness, b->happiness, b->energy};
    for (int i = 0; i < 3; i++) {
        int yy = y + 20 + i * 11;
        font_draw(ui->fb, &font_small, 12, yy, lab[i], t->text_dim);
        uint16_t c = val[i] >= 60 ? t->good : val[i] >= 25 ? t->warn : t->bad;
        ui_stat_bar(ui, 56, yy + 3, 90, 6, val[i], 100, c);
    }
    for (int h = 0; h < 5; h++)
        heart(ui->fb, 156 + h * 14, y + 22, h < buddy_hearts(b->friendship) ? rgb(236, 80, 110) : t->panel_alt);
    font_draw_fit(ui->fb, &font_small, 154, y + 32, FB_W - 166, buddy_friend_label(b->friendship), t->text_dim);
    if (!plat_clock_reliable()) font_draw_fit(ui->fb, &font_small, 12, y + 53, FB_W - 24, "Clock not set: time is paused", t->warn);
    else {
        snprintf(l, sizeof l, "%u min of adventures together", b->minutes_together);
        font_draw_fit(ui->fb, &font_small, 12, y + 53, FB_W - 24, l, t->text_dim);
    }

    /* actions */
    y += 70;
    static const char *names[] = {"Feed", "Play", "Pet", NULL};
    int bw = (FB_W - 16 - 3 * 4) / 4;
    for (int i = 0; i < ACT_COUNT; i++) {
        bool f = i == act && mode == M_MAIN;
        int bx = 8 + i * (bw + 4);
        fb_round(ui->fb, bx, y, bw, 22, 6, f ? t->focus : t->panel);
        const char *s = i == ACT_SLEEP ? (b->asleep ? "Wake" : "Sleep") : names[i];
        int tw = font_text_width(&font_body, s);
        font_draw(ui->fb, &font_body, bx + (bw - tw) / 2, y + 3, s, f ? t->text_on_accent : t->text);
    }

    if (mode == M_FEED) {
        ui_dim(ui);
        int px = 20, py = 50, pw = FB_W - 40, ph = 30 + BERRY_COUNT * 28;
        fb_round(ui->fb, px, py, pw, ph, 8, t->panel);
        font_draw(ui->fb, &font_body, px + 10, py + 4, "Pick a berry", t->text);
        static const uint16_t bc[] = {0x2A9F, 0xFB2F, 0xD8A6, 0xFF20};
        for (int i = 0; i < BERRY_COUNT; i++) {
            int yy = py + 24 + i * 28;
            bool f = i == berry;
            fb_round(ui->fb, px + 4, yy, pw - 8, 26, 5, f ? t->focus : t->panel_alt);
            fb_circle(ui->fb, px + 16, yy + 13, 7, bc[i]);
            fb_circle(ui->fb, px + 14, yy + 10, 2, rgb(250, 250, 250));
            font_draw(ui->fb, &font_small, px + 28, yy + 2, buddy_berry_name(i), f ? t->text_on_accent : t->text);
            font_draw_fit(ui->fb, &font_small, px + 28, yy + 14, pw - 36, buddy_berry_effect(i), f ? t->text_on_accent : t->text_dim);
        }
        static const ui_hint_t h[] = {{BTN_A, "Give"}, {BTN_B, "Cancel"}, {0, NULL}};
        ui_footer(ui, h);
        return;
    }
    if (mode == M_PLAY || mode == M_RESULT) {
        ui_dim(ui);
        int px = 14, py = 40, pw = FB_W - 28, ph = 140;
        fb_round(ui->fb, px, py, pw, ph, 8, t->panel);
        if (mode == M_PLAY) {
            snprintf(l, sizeof l, "%s hid a berry. Which hand?", nm);
            ui_wrap(ui, &font_small, px + 10, py + 8, pw - 20, 13, l, t->text, 2);
            for (int i = 0; i < 2; i++) {
                int cx = px + pw / 4 + i * pw / 2;
                fb_circle(ui->fb, cx, py + 72, 22, rgb(232, 196, 150));
                fb_circle(ui->fb, cx, py + 72, 16, rgb(214, 176, 130));
            }
            font_draw(ui->fb, &font_body, px + pw / 4 - 18, py + 100, "< Left", t->text);
            font_draw(ui->fb, &font_body, px + 3 * pw / 4 - 22, py + 100, "Right >", t->text);
            static const ui_hint_t h[] = {{BTN_B, "Stop"}, {0, NULL}};
            ui_footer(ui, h);
        } else {
            snprintf(l, sizeof l, last_won ? "You found it! %s is thrilled." : "Not that one! %s giggles.", nm);
            ui_wrap(ui, &font_small, px + 10, py + 8, pw - 20, 13, l, t->text, 2);
            for (int i = 0; i < 2; i++) {
                int cx = px + pw / 4 + i * pw / 2;
                bool has = (i == guess) == last_won;
                fb_circle(ui->fb, cx, py + 72, 22, rgb(232, 196, 150));
                if (has) { fb_circle(ui->fb, cx, py + 72, 9, 0x2A9F); fb_circle(ui->fb, cx - 3, py + 68, 2, rgb(250, 250, 250)); }
                if (i == guess) fb_round_outline(ui->fb, cx - 26, py + 46, 52, 52, 8, last_won ? t->good : t->bad);
            }
            snprintf(l, sizeof l, "Won %u of %u games", b->wins, b->games);
            font_draw(ui->fb, &font_small, px + 10, py + ph - 18, l, t->text_dim);
            static const ui_hint_t h[] = {{BTN_A, "Again"}, {BTN_B, "Done"}, {0, NULL}};
            ui_footer(ui, h);
        }
        return;
    }
    static const ui_hint_t h[] = {{BTN_A, "Do"}, {BTN_X, "Change"}, {BTN_B, "Back"}, {0, NULL}};
    ui_footer(ui, h);
}
