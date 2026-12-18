/* Pokédex: National #001-386 with progress merged from all readable
 * Gen II / Gen III saves and PICO HOME. Data: tools/gen_gen3_data.py. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/app.h"
#include "data/dex_data.h"
#include "data/gen3_data.h"

/* Game progress exists only for #1-386 (Gen I-III); later entries stay 0. */
static uint8_t state[DEX_MAX + 1];   /* 0 unknown, 1 seen, 2 caught */
static int n_seen, n_caught, n_sources;
/* Living Dex: Pokémon actually stored (party, PC boxes, PICO HOME). */
static uint16_t live[DEX_MAX + 1];
static char live_where[DEX_MAX + 1][40];
static int n_live;
static bool living_mode;

static void add_live(int n, const char *title, const char *place) {
    if (n < 1 || n > PK_NATIONAL_MAX) return;
    if (!live[n]++) snprintf(live_where[n], sizeof live_where[n], "%s · %s", title, place);
}

static void live_gen3(const gen3_save_t *sv, const char *title) {
    char pl[24];
    for (int i = 0; i < sv->party_count; i++) {
        gen3_pk3_t p;
        gen3_pk3_parse(sv->party[i], &p);
        if (p.checksum_ok && !p.is_egg && !p.bad_egg) add_live(p.national, title, "Party");
    }
    for (int b = 0; b < GEN3_BOXES; b++)
        for (int s = 0; s < GEN3_BOX_SLOTS; s++) {
            const uint8_t *raw = gen3_box_raw(sv, b, s);
            if (gen3_pk3_is_empty(raw)) continue;
            gen3_pk3_t p;
            gen3_pk3_parse(raw, &p);
            snprintf(pl, sizeof pl, "Box %d", b + 1);
            if (p.checksum_ok && !p.is_egg && !p.bad_egg) add_live(p.national, title, pl);
        }
}

static void live_gen2(const gen2_save_t *sv, const char *title) {
    char pl[24];
    for (int i = 0; i < sv->party_count; i++)
        if (!sv->party[i].is_egg) add_live(sv->party[i].species, title, "Party");
    for (int b = 0; b < GEN2_BOXES; b++)
        for (int s = 0; s < sv->boxes[b].count; s++) {
            snprintf(pl, sizeof pl, "Box %d", b + 1);
            if (!sv->boxes[b].mons[s].is_egg) add_live(sv->boxes[b].mons[s].species, title, pl);
        }
}

static void live_gen1(const gen1_save_t *sv, const char *title) {
    char pl[24];
    for (int i = 0; i < sv->party_count; i++) add_live(sv->party[i].species, title, "Party");
    for (int b = 0; b < GEN1_BOXES; b++) {
        if (!sv->boxes[b].valid) continue;
        snprintf(pl, sizeof pl, "Box %d", b + 1);
        for (int s = 0; s < sv->boxes[b].count; s++) add_live(sv->boxes[b].mons[s].species, title, pl);
    }
}
typedef struct {
    int types[2], base[6], gender, catch_rate, growth, egg[2], generation;
    char ab[96];
    bool game;                     /* exists in Gen I-III games */
} dexv_t;
static void dex_view(app_t *a, int n, dexv_t *v);
static ui_list_t list;
#define DROW 24

static void merge_save(const gen3_save_t *sv) {
    const gen3_slot_info_t *si = &sv->slots[sv->active_slot];
    int phys = si->sector_for_id[0];
    if (phys < 0) return;
    const uint8_t *s0 = sv->data + sv->active_slot * GEN3_SLOT_SIZE + phys * GEN3_SECTOR_SIZE;
    for (int n = 1; n <= PK_NATIONAL_MAX; n++) {
        int bit = n - 1;
        bool own = (s0[0x28 + bit / 8] >> (bit % 8)) & 1;
        bool seen = (s0[0x5C + bit / 8] >> (bit % 8)) & 1;
        if (own) state[n] = 2;
        else if (seen && state[n] < 1) state[n] = 1;
    }
    n_sources++;
}

static void merge_gen2(const gen2_save_t *sv) {
    for (int n = 1; n <= GEN2_DEX_MAX; n++) {
        if (gen2_dex_has(sv->dex_caught, n)) state[n] = 2;
        else if (gen2_dex_has(sv->dex_seen, n) && state[n] < 1) state[n] = 1;
    }
    n_sources++;
}

static void merge_gen1(const gen1_save_t *sv) {
    for (int n = 1; n <= GEN1_DEX_COUNT; n++) {
        if (gen1_dex_has(sv->dex_owned, n)) state[n] = 2;
        else if (gen1_dex_has(sv->dex_seen, n) && state[n] < 1) state[n] = 1;
    }
    n_sources++;
}

void dex_enter(app_t *a) {
    memset(state, 0, sizeof state);
    memset(live, 0, sizeof live);
    n_sources = 0;
    for (int i = 0; a->lib && i < a->lib->count; i++) {
        const lib_game_t *g = &a->lib->games[i];
        if (!g->rom.entry || g->rom.entry->caps.read_dex == CAP_UNSUPPORTED) continue;
        char err[160];
        if (game_has_gen3_saves(g)) {
            gen3_save_t sv;
            if (app_load_gen3_save(a, g, &sv, err, sizeof err) == 0) {
                merge_save(&sv);
                live_gen3(&sv, g->rom.entry->title);
                gen3_save_free(&sv);
            }
        } else if (game_has_gen2_saves(g)) {
            gen2_save_t *sv2 = malloc(sizeof *sv2);
            if (sv2 && app_load_gen2_save(a, g, sv2, err, sizeof err) == 0) { merge_gen2(sv2); live_gen2(sv2, g->rom.entry->title); }
            free(sv2);
        } else if (game_has_gen1_saves(g)) {
            gen1_save_t *sv1 = malloc(sizeof *sv1);
            if (sv1 && app_load_gen1_save(a, g, sv1, err, sizeof err) == 0) { merge_gen1(sv1); live_gen1(sv1, g->rom.entry->title); }
            free(sv1);
        }
    }
    if (app_ensure_home(a)) {
        for (int b = 0; b < a->home.nboxes; b++)
            for (int s = 0; s < HOME_BOX_SLOTS; s++) {
                if (!a->home.boxes[b].slot[s][0]) continue;
                home_record_t r;
                if (home_record_read(&a->home, a->home.boxes[b].slot[s], &r) != 0) continue;
                int sp = home_record_species(&r), gen = home_record_gen(&r);
                bool ok = gen != 0, egg = gen == 2 && r.payload[54] == GEN2_SPECIES_EGG;
                if (gen == 3) {
                    gen3_pk3_t p;
                    gen3_pk3_parse(r.payload, &p);
                    ok = p.checksum_ok;
                    egg = p.is_egg;
                }
                if (ok && !egg && sp >= 1 && sp <= PK_NATIONAL_MAX) {
                    state[sp] = 2;
                    char pl[24];
                    snprintf(pl, sizeof pl, "Box %d", b + 1);
                    add_live(sp, "PICO HOME", pl);
                }
            }
        n_sources++;
    }
    n_seen = n_caught = n_live = 0;
    for (int n = 1; n <= PK_NATIONAL_MAX; n++) {
        if (state[n]) n_seen++;
        if (state[n] == 2) n_caught++;
        if (live[n]) n_live++;
    }
    ui_list_set(&list, DEX_MAX, (CONTENT_H - 22) / DROW);
}

int dex_stored(int n) { return n >= 1 && n <= PK_NATIONAL_MAX ? live[n] : 0; }
int dex_living_total(void) { return n_live; }
int list_count_dex(void) { return list.count; }

/* What the Pokédex shows for a species: Gen III data for #1-386 (what the
 * games use), PokeAPI data for later species. */
static void dex_view(app_t *a, int n, dexv_t *v) {
    memset(v, 0, sizeof *v);
    if (n <= PK_NATIONAL_MAX) {
        const gen3_species_info_t *si = &gen3_species[gen3_national_to_internal[n]];
        v->game = true;
        v->types[0] = si->types[0]; v->types[1] = si->types[1];
        for (int i = 0; i < 6; i++) v->base[i] = si->base[i];
        if (si->abilities[1] && si->abilities[1] != si->abilities[0])
            snprintf(v->ab, sizeof v->ab, "%s / %s", ui_ability_name(a, si->abilities[0]), ui_ability_name(a, si->abilities[1]));
        else snprintf(v->ab, sizeof v->ab, "%s", ui_ability_name(a, si->abilities[0]));
        v->gender = si->gender_ratio; v->catch_rate = si->catch_rate; v->growth = si->growth_rate;
        v->egg[0] = si->egg_groups[0]; v->egg[1] = si->egg_groups[1];
        return;
    }
    const dex_ext_info_t *x = &dex_ext[n - DEX_EXT_FIRST];
    const char *const *an = a->cfg.japanese_names ? dex_ability_ja : dex_ability_en;
    v->types[0] = x->types[0]; v->types[1] = x->types[1];
    for (int i = 0; i < 6; i++) v->base[i] = x->base[i];
    int a0 = x->abilities[0], a1 = x->abilities[1];
    if (a1 && a1 != a0) snprintf(v->ab, sizeof v->ab, "%s / %s", an[a0], an[a1]);
    else snprintf(v->ab, sizeof v->ab, "%s", an[a0]);
    v->gender = x->gender_ratio; v->catch_rate = x->catch_rate; v->growth = x->growth_rate;
    v->egg[0] = x->egg_groups[0]; v->egg[1] = x->egg_groups[1];
    v->generation = x->generation;
}

static bool hidden(app_t *a, int n) { return a->cfg.spoiler_free && state[n] == 0; }

void dex_key(app_t *a, int k) {
    if (k == KEY_B || k == KEY_MENU) { app_pop(a); return; }
    if (k == KEY_LEFT) k = KEY_L;
    if (k == KEY_RIGHT) k = KEY_R;
    if (k == KEY_Y && n_sources) {
        living_mode = !living_mode;
        return;
    }
    if (k == KEY_X && living_mode) {
        for (int i = 1; i <= PK_NATIONAL_MAX; i++) {
            int n = (list.sel + i) % PK_NATIONAL_MAX + 1;
            if (!live[n]) {
                list.sel = n - 1;
                ui_list_set(&list, list.count, list.visible);
                return;
            }
        }
        app_toast(a, "Living Dex complete!", false);
        return;
    }
    ui_list_key(&list, k);
    if (k == KEY_A) {
        int n = list.sel + 1;
        if (hidden(a, n)) { app_toast(a, "Not seen yet. Spoiler-free mode is on.", false); return; }
        a->dex_selected = n;
        app_push(a, SCR_DEXENTRY);
    }
}

void dex_draw(app_t *a) {
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    ui_background(ui);
    ui_header(ui, "Pokédex");
    char l[96];
    fb_fill(ui->fb, 0, CONTENT_Y, FB_W, 20, t->panel_alt);
    if (n_sources && living_mode) snprintf(l, sizeof l, "Living Dex · %d of %d stored", n_live, PK_NATIONAL_MAX);
    else if (n_sources) snprintf(l, sizeof l, "Seen %d · Caught %d · Living %d", n_seen, n_caught, n_live);
    else snprintf(l, sizeof l, "National Pokédex · %d species", DEX_MAX);
    font_draw_fit(ui->fb, &font_small, 8, CONTENT_Y + 4, FB_W - 16, l, t->text);
    int y0 = CONTENT_Y + 22;
    for (int i = 0; i < list.visible && list.top + i < list.count; i++) {
        int n = list.top + i + 1, y = y0 + i * DROW;
        bool f = list.top + i == list.sel;
        fb_round(ui->fb, 4, y + 1, FB_W - 16, DROW - 2, 4, f ? t->focus : t->panel);
        uint16_t fg = f ? t->text_on_accent : t->text;
        dexv_t v;
        dex_view(a, n, &v);
        int t1 = v.types[0], t2 = v.types[1];
        bool hid = hidden(a, n);
        snprintf(l, sizeof l, "%03d", n);
        font_draw(ui->fb, &font_small, 10, y + 6, l, f ? t->text_on_accent : t->text_dim);
        if (hid) {
            fb_circle(ui->fb, 48, y + DROW / 2, 9, t->panel_alt);
            font_draw(ui->fb, &font_body, 62, y + 4, "?????", fg);
        } else {
            ui_sprite_t spr;
            if (ui_sprite_for(n, false, 24, &spr)) {
                fb_clip(ui->fb, 4, y + 1, FB_W - 16, DROW - 2);
                ui_sprite_draw(ui, &spr, 34, y - 1, 28, DROW, false);
                fb_noclip(ui->fb);
            } else {
                uint16_t c1 = type_color(t1), c2 = type_color(t2);
                fb_circle(ui->fb, 48, y + DROW / 2, 9, c1);
                if (t2 != t1) { fb_clip(ui->fb, 48, y, 10, DROW); fb_circle(ui->fb, 48, y + DROW / 2, 9, c2); fb_noclip(ui->fb); }
            }
            font_draw_fit(ui->fb, &font_body, 62, y + 4, 110, ui_species_name(a, n), fg);
        }
        if (living_mode && n > PK_NATIONAL_MAX) {
            /* not obtainable in Game Boy / GBA games: no Living Dex marker */
        } else if (living_mode) {
            if (live[n] > 1) {
                snprintf(l, sizeof l, "x%d", live[n]);
                font_draw_right(ui->fb, &font_small, FB_W - 34, y + 6, l, f ? t->text_on_accent : t->text_dim);
            }
            if (live[n]) ui_pokeball(ui, FB_W - 26, y + DROW / 2, 6, t->good, rgb(250, 250, 250), rgb(30, 30, 30));
            else font_draw_right(ui->fb, &font_small, FB_W - 18, y + 6, "Missing", f ? t->text_on_accent : t->warn);
        } else if (state[n] == 2) ui_pokeball(ui, FB_W - 26, y + DROW / 2, 6, t->bad, rgb(250, 250, 250), rgb(30, 30, 30));
        else if (state[n] == 1) fb_circle(ui->fb, FB_W - 26, y + DROW / 2, 3, f ? t->text_on_accent : t->text_dim);
    }
    ui_scrollbar(ui, FB_W - 8, y0, list.visible * DROW, list.top, list.visible, list.count);
    static const ui_hint_t h0[] = {{BTN_A, "Entry"}, {BTN_L, "Page"}, {BTN_B, "Back"}, {0, NULL}};
    static const ui_hint_t h1[] = {{BTN_A, "Entry"}, {BTN_Y, "Living"}, {BTN_B, "Back"}, {0, NULL}};
    static const ui_hint_t h2[] = {{BTN_A, "Entry"}, {BTN_X, "Missing"}, {BTN_Y, "All"}, {BTN_B, "Back"}, {0, NULL}};
    ui_footer(ui, !n_sources ? h0 : living_mode ? h2 : h1);
}

/* ---- Entry ---- */
void dexentry_key(app_t *a, int k) {
    if (k == KEY_B || k == KEY_MENU) { app_pop(a); return; }
    int n = a->dex_selected;
    for (int tries = 0; tries < DEX_MAX; tries++) {
        if (k == KEY_RIGHT || k == KEY_DOWN) n = n % DEX_MAX + 1;
        else if (k == KEY_LEFT || k == KEY_UP) n = n == 1 ? DEX_MAX : n - 1;
        else return;
        if (!hidden(a, n)) break;
    }
    a->dex_selected = n;
    list.sel = n - 1;
    ui_list_set(&list, list.count, list.visible);
}

void dexentry_draw(app_t *a) {
    static const char *growth[] = {"Medium Fast", "Erratic", "Fluctuating", "Medium Slow", "Fast", "Slow"};
    static const char *egg[] = {"-", "Monster", "Water 1", "Bug", "Flying", "Field", "Fairy", "Grass", "Human-Like",
                                "Water 3", "Mineral", "Amorphous", "Water 2", "Ditto", "Dragon", "Undiscovered"};
    ui_t *ui = &a->ui;
    const theme_t *t = ui->th;
    int n = a->dex_selected;
    dexv_t vv, *si = &vv;
    dex_view(a, n, si);
    char l[128];
    ui_background(ui);
    snprintf(l, sizeof l, "#%03d %s", n, ui_species_name(a, n));
    ui_header(ui, l);
    int y = CONTENT_Y + 4;
    ui_panel(ui, 6, y, FB_W - 12, 52);
    ui_mon_token(ui, 12, y + 4, 44, n, si->types[0], si->types[1], false, false, false);
    int bx = 64;
    bx += ui_type_badge(ui, bx, y + 6, si->types[0], false) + 4;
    if (si->types[1] != si->types[0]) ui_type_badge(ui, bx, y + 6, si->types[1], false);
    char gl[48];
    snprintf(gl, sizeof gl, "Gen %d · not in GB/GBA games", si->generation);
    const char *st = !si->game ? gl : state[n] == 2 ? "Caught" : state[n] == 1 ? "Seen" : n_sources ? "Not seen yet" : "";
    font_draw(ui->fb, &font_small, 64, y + 26, st, state[n] == 2 ? t->good : t->text_dim);
    if (si->gender == GEN3_GENDERLESS) snprintf(l, sizeof l, "Genderless");
    else if (si->gender == GEN3_GENDER_MALE_ONLY) snprintf(l, sizeof l, "♂ only");
    else if (si->gender == GEN3_GENDER_FEMALE_ONLY) snprintf(l, sizeof l, "♀ only");
    else snprintf(l, sizeof l, "♀ %d%%", (si->gender * 100 + 128) / 256);
    font_draw(ui->fb, &font_small, 64, y + 38, l, t->text_dim);
    snprintf(l, sizeof l, "Catch %d", si->catch_rate);
    font_draw_right(ui->fb, &font_small, FB_W - 14, y + 38, l, t->text_dim);

    y += 56;
    ui_panel(ui, 6, y, FB_W - 12, 74);
    static const char *names[] = {"HP", "Atk", "Def", "Spe", "SpA", "SpD"};
    static const int order[] = {0, 1, 2, 4, 5, 3};
    int total = 0;
    for (int r = 0; r < 6; r++) {
        int s = order[r], v = si->base[s], yy = y + 4 + r * 11;
        total += v;
        font_draw(ui->fb, &font_small, 12, yy, names[s], t->text_dim);
        snprintf(l, sizeof l, "%d", v);
        font_draw_right(ui->fb, &font_small, 62, yy, l, t->text);
        uint16_t c = v >= 100 ? t->good : v >= 60 ? t->warn : t->bad;
        ui_stat_bar(ui, 66, yy + 3, FB_W - 84, 6, v, 255, c);
    }

    y += 78;
    ui_panel(ui, 6, y, FB_W - 12, FB_H - FOOTER_H - y - 4);
    snprintf(l, sizeof l, "%s", si->ab);
    int r0 = n_sources ? 2 : 4, rs = n_sources ? 11 : 13;
    font_draw(ui->fb, &font_small, 12, y + r0, "Ability", t->text_dim);
    font_draw_fit(ui->fb, &font_small, 70, y + r0, FB_W - 84, l, t->text);
    font_draw(ui->fb, &font_small, 12, y + r0 + rs, "Growth", t->text_dim);
    font_draw(ui->fb, &font_small, 70, y + r0 + rs, si->growth < 6 ? growth[si->growth] : "?", t->text);
    snprintf(l, sizeof l, "Total %d", total);
    font_draw_right(ui->fb, &font_small, FB_W - 14, y + r0 + rs, l, t->text_dim);
    if (si->egg[1] != si->egg[0] && si->egg[1] < 16)
        snprintf(l, sizeof l, "%s / %s", egg[si->egg[0] % 16], egg[si->egg[1]]);
    else snprintf(l, sizeof l, "%s", egg[si->egg[0] % 16]);
    font_draw(ui->fb, &font_small, 12, y + r0 + 2 * rs, "Eggs", t->text_dim);
    font_draw_fit(ui->fb, &font_small, 70, y + r0 + 2 * rs, FB_W - 84, l, t->text);
    if (n_sources && si->game) {
        font_draw(ui->fb, &font_small, 12, y + r0 + 3 * rs, "Stored", t->text_dim);
        if (live[n] > 1) snprintf(l, sizeof l, "%s (+%d)", live_where[n], live[n] - 1);
        else if (live[n]) snprintf(l, sizeof l, "%s", live_where[n]);
        else snprintf(l, sizeof l, "None in your saves or PICO HOME");
        font_draw_fit(ui->fb, &font_small, 70, y + r0 + 3 * rs, FB_W - 84, l, live[n] ? t->text : t->text_dim);
    }
    static const ui_hint_t h[] = {{BTN_B, "Back"}, {0, NULL}};
    ui_footer(ui, h);
}
