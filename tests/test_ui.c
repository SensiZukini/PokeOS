/* UI flow tests: drive the real app state machine with scripted keys via
 * the headless platform, on a synthetic demo environment. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/app.h"
#include "app/platform.h"
#include "core/gen1_synth.h"
#include "core/gen2_synth.h"
#include "core/gen3_synth.h"
#include "core/sprites_synth.h"
#include "data/dex_data.h"
#include "core/events.h"
#include "core/trade.h"
#include "core/config.h"
#include "core/journal.h"
#include "core/library.h"
#include "core/vault.h"
#include "core/util.h"
#include "testlib.h"
#include "ui/font.h"
#include "data/gen2_data.h"
#include "data/gen3_data.h"
#include "core/rom.h"

static char dir[512], roms[3][600], home[600], data[600];

static void make_env(void) {
    snprintf(dir, sizeof dir, "%s", t_tmpdir("ui"));
    snprintf(roms[0], 600, "%s/Game Boy Advance", dir);
    snprintf(roms[1], 600, "%s/Game Boy Color", dir);
    snprintf(roms[2], 600, "%s/Game Boy", dir);
    snprintf(home, sizeof home, "%s/fkhome", dir);
    snprintf(data, sizeof data, "%s/PokeOS", dir);
    for (int i = 0; i < 3; i++) pk_mkdirs(roms[i]);
    uint8_t rom[0x200] = {0};
    const uint8_t logo4[4] = {0x24, 0xFF, 0xAE, 0x51};
    memcpy(rom + 4, logo4, 4);
    memcpy(rom + 0xA0, "POKEMON EMER", 12);
    memcpy(rom + 0xAC, "BPEE", 4);
    rom[0xB2] = 0x96;
    uint8_t c = 0;
    for (int i = 0xA0; i <= 0xBC; i++) c = (uint8_t)(c - rom[i]);
    rom[0xBD] = (uint8_t)(c - 0x19);
    char p[700];
    snprintf(p, sizeof p, "%s/Emerald.gba", roms[0]);
    pk_write_file_atomic(p, rom, sizeof rom);
    /* synthetic save where picoarch would keep it */
    snprintf(p, sizeof p, "%s/.picoarch/data/gpsp", home);
    pk_mkdirs(p);
    snprintf(p, sizeof p, "%s/.picoarch/data/gpsp/Emerald.sav", home);
    static uint8_t boxes[GEN3_BOXES * GEN3_BOX_SLOTS][GEN3_PK3_BOX_SIZE];
    static bool occ[GEN3_BOXES * GEN3_BOX_SLOTS];
    gen3_synth_mon_t m1 = {252, 5, 0x12345678, NULL, 0, {1, 43, 0, 0}, false};
    gen3_synth_mon_t m2 = {255, 14, 0x9ABCDEF1, "BLAZE", 0, {10, 45, 52, 0}, false};
    gen3_synth_pk3(&m1, 12345, 54321, boxes[0]); occ[0] = true;
    gen3_synth_pk3(&m2, 12345, 54321, boxes[1]); occ[1] = true;
    static uint8_t img[GEN3_SAVE_SIZE];
    gen3_synth_save_t cfg = {GEN3_GAME_E, "MAY", 12345, 54321, 10, true, 3};
    gen3_synth_save(&cfg, (const uint8_t(*)[GEN3_PK3_BOX_SIZE])boxes, occ, GEN3_BOXES * GEN3_BOX_SLOTS, img);
    pk_write_file_atomic(p, img, sizeof img);
}

/* Adds an international Crystal header stub and a synthetic Crystal save. */
static void add_crystal(char *save_path, size_t n) {
    uint8_t rom[0x200] = {0};
    static const uint8_t logo[4] = {0xCE, 0xED, 0x66, 0x66};
    memcpy(rom + 0x104, logo, 4);
    memcpy(rom + 0x134, "PM_CRYSTAL", 10);
    rom[0x143] = 0xC0;
    rom[0x14A] = 1;
    uint8_t x = 0;
    for (int i = 0x134; i <= 0x14C; i++) x = (uint8_t)(x - rom[i] - 1);
    rom[0x14D] = x;
    char p[700];
    snprintf(p, sizeof p, "%s/Crystal.gbc", roms[1]);
    pk_write_file_atomic(p, rom, sizeof rom);
    snprintf(p, sizeof p, "%s/.picoarch/data/gambatte", home);
    pk_mkdirs(p);
    snprintf(save_path, n, "%s/.picoarch/data/gambatte/Crystal.sav", home);
    static gen2_synth_mon_t boxes[GEN2_BOXES * GEN2_BOX_SLOTS];
    static bool occ[GEN2_BOXES * GEN2_BOX_SLOTS];
    boxes[0] = (gen2_synth_mon_t){152, 7, 8, 8, 8, 8, NULL, 0x92, {33, 45, 0, 0}, false};
    boxes[1] = (gen2_synth_mon_t){249, 45, 10, 10, 10, 10, "SILVER", 0, {16, 0, 0, 0}, false};
    occ[0] = occ[1] = true;
    const gen2_synth_mon_t party[] = {{155, 12, 15, 14, 13, 12, NULL, 0, {33, 43, 52, 0}, false},
                                      {175, 5, 3, 3, 3, 3, NULL, 0, {0}, true}};
    static uint8_t img[GEN2_SAVE_SIZE];
    gen2_synth_save_t cfg = {GEN2_GAME_C, "KRIS", 2468, 1, 0, true, false};
    gen2_synth_save(&cfg, party, 2, boxes, occ, img);
    pk_write_file_atomic(save_path, img, sizeof img);
}

/* Adds an international Red header stub and a synthetic Red save. */
static void add_red(char *save_path, size_t n) {
    uint8_t rom[0x200] = {0};
    static const uint8_t logo[4] = {0xCE, 0xED, 0x66, 0x66};
    memcpy(rom + 0x104, logo, 4);
    memcpy(rom + 0x134, "POKEMON RED", 11);
    rom[0x14A] = 1;
    uint8_t x = 0;
    for (int i = 0x134; i <= 0x14C; i++) x = (uint8_t)(x - rom[i] - 1);
    rom[0x14D] = x;
    char p[700];
    snprintf(p, sizeof p, "%s/Red.gb", roms[2]);
    pk_write_file_atomic(p, rom, sizeof rom);
    snprintf(p, sizeof p, "%s/.picoarch/data/gambatte", home);
    pk_mkdirs(p);
    snprintf(save_path, n, "%s/.picoarch/data/gambatte/Red.sav", home);
    static gen1_synth_mon_t boxes[GEN1_BOXES * GEN1_BOX_SLOTS];
    static bool occ[GEN1_BOXES * GEN1_BOX_SLOTS];
    boxes[0] = (gen1_synth_mon_t){81, 21, 9, 8, 7, 6, 500, NULL, {33, 84, 0, 0}};      /* Magnemite */
    boxes[1] = (gen1_synth_mon_t){143, 30, 15, 15, 15, 15, 0, "LAX", {29, 0, 0, 0}};   /* Snorlax */
    occ[0] = occ[1] = true;
    const gen1_synth_mon_t party[] = {{6, 40, 15, 14, 13, 12, 9000, NULL, {52, 163, 0, 0}},
                                      {25, 18, 10, 10, 10, 10, 0, "SPARKY", {84, 45, 0, 0}}};
    static uint8_t img[GEN1_SAVE_SIZE];
    gen1_synth_save_t cfg = {"RED", 13579, 0, true, false};
    gen1_synth_save(&cfg, party, 2, boxes, occ, img);
    pk_write_file_atomic(save_path, img, sizeof img);
}

static app_t app;

static int crystal_box_count(const char *path, int box) {
    gen2_save_t *sv = malloc(sizeof *sv);
    uint8_t *b; size_t n; char err[160];
    int r = -1;
    if (sv && pk_read_file(path, &b, &n, 1 << 20) == 0) {
        if (gen2_save_load(sv, b, n, GEN2_GAME_C, err, sizeof err) == 0) r = sv->boxes[box].count;
        free(b);
    }
    free(sv);
    return r;
}

static void run(const char *script) {
    setenv("POKEOS_SCRIPT", script, 1);
    const char *dirs[3] = {roms[0], roms[1], roms[2]};
    plat_init(1);
    app_init(&app, data, dirs, 3, home);
    while (!app.quit && !app.launch_rom[0]) {
        app_tick(&app, plat_ticks());
        if (app.dirty) { app_draw(&app); plat_present(&app.fb); }
        int k = plat_wait_key(100);
        if (k != KEY_NONE) app_key(&app, k);
    }
}

static int save_box_count(void) {
    char p[700];
    snprintf(p, sizeof p, "%s/.picoarch/data/gpsp/Emerald.sav", home);
    uint8_t *b; size_t n; char err[128];
    gen3_save_t sv;
    if (pk_read_file(p, &b, &n, 1 << 20)) return -1;
    int r = gen3_save_load(&sv, b, n, GEN3_GAME_E, err, sizeof err);
    free(b);
    if (r) return -1;
    int c = gen3_box_count(&sv, 0);
    gen3_save_free(&sv);
    return c;
}

static int all_glyphs(const pk_font_t *f, const char *s) {
    uint32_t cp;
    while ((cp = utf8_next(&s)))
        if (!font_has(f, cp)) return 0;
    return 1;
}

static void t_fonts(void) {
    const pk_font_t *fonts[] = {&font_small, &font_body, &font_title};
    int missing = 0;
    for (int fi = 0; fi < 3; fi++) {
        for (int n = 1; n <= PK_NATIONAL_MAX; n++) missing += !all_glyphs(fonts[fi], pk_species_name_ja[n]) + !all_glyphs(fonts[fi], pk_species_name_en[n]);
        for (int i = 0; i < DEX_EXT_COUNT; i++) {
            int m = !all_glyphs(fonts[fi], dex_name_ja[i]) + !all_glyphs(fonts[fi], dex_name_en[i]);
            if (m) fprintf(stderr, "  missing glyph in #%d %s / %s\n", DEX_EXT_FIRST + i, dex_name_en[i], dex_name_ja[i]);
            missing += m;
        }
        for (int i = 1; i < DEX_NUM_ABILITIES; i++) missing += !all_glyphs(fonts[fi], dex_ability_ja[i]) + !all_glyphs(fonts[fi], dex_ability_en[i]);
        for (int m = 1; m < GEN3_NUM_MOVES; m++) missing += !all_glyphs(fonts[fi], gen3_move_name_ja[m]) + !all_glyphs(fonts[fi], gen3_move_name_en[m]);
        for (int a = 1; a < GEN3_NUM_ABILITIES; a++) missing += !all_glyphs(fonts[fi], gen3_ability_name_ja[a]) + !all_glyphs(fonts[fi], gen3_ability_name_en[a]);
        for (int k = 0; k < 25; k++) missing += !all_glyphs(fonts[fi], gen3_natures[k].name_ja);
        for (int c = 0; c < 256; c++) if (gen3_charmap_jp[c]) missing += !all_glyphs(fonts[fi], gen3_charmap_jp[c]);
        for (int c = 0; c < 256; c++) if (gen3_charmap_west[c]) missing += !all_glyphs(fonts[fi], gen3_charmap_west[c]);
        for (int i = 1; i < GEN3_NUM_ITEMS; i++) if (gen3_item_name[i]) missing += !all_glyphs(fonts[fi], gen3_item_name[i]);
        for (int i = 1; i < 256; i++) if (gen2_item_name[i]) missing += !all_glyphs(fonts[fi], gen2_item_name[i]);
        for (int c = 0; c < 256; c++) {
            uint8_t raw[2] = {(uint8_t)c, 0x50};
            char s[16];
            gen2_decode_text(raw, 2, s, sizeof s);
            missing += !all_glyphs(fonts[fi], s);
        }
        int nreg;
        const pk_game_entry_t *reg = pk_registry(&nreg);
        for (int i = 0; i < nreg; i++) {
            int m = !all_glyphs(fonts[fi], reg[i].title);
            if (m) fprintf(stderr, "  missing glyph in title: %s\n", reg[i].title);
            missing += m;
        }
    }
    CHECK_EQ(missing, 0);
    CHECK_EQ(font_text_width(&font_small, "ヒトカゲ"), 4 * 12);
    CHECK_EQ(font_text_width(&font_body, "Aア"), 8 + 16);
}

int main(void) {
    t_fonts();
    make_env();
    uint8_t before[20], after[20];
    char sp[700];
    snprintf(sp, sizeof sp, "%s/.picoarch/data/gpsp/Emerald.sav", home);
    pk_file_sha1(sp, before);

    /* 1. writes are off by default: an attempted deposit must not touch the save */
    run("down right a y x b b");
    CHECK(!app.cfg.experimental_writes);
    pk_file_sha1(sp, after);
    CHECK(memcmp(before, after, 20) == 0);
    CHECK_EQ(save_box_count(), 2);
    CHECK(app.sprites == NULL); /* header-only ROM stub: tokens, no sprites */
    app_shutdown(&app); plat_quit();

    /* 2. library + launch request */
    run("down a a");
    CHECK_STR(app.launch_core, "gpsp");
    CHECK(strstr(app.launch_rom, "Emerald.gba") != NULL);
    app_shutdown(&app); plat_quit();

    /* 3. enable writes (with confirmation), deposit slot 1 */
    run("down down down a down a a b up up right a y x a");
    CHECK(app.cfg.experimental_writes);
    CHECK(app.home_ok);
    CHECK_EQ(home_count(&app.home), 1);
    app_shutdown(&app); plat_quit();
    CHECK_EQ(save_box_count(), 1);

    /* 4. cancelling a dialog changes nothing */
    run("down right a y x b");
    CHECK_EQ(home_count(&app.home), 1);
    app_shutdown(&app); plat_quit();
    CHECK_EQ(save_box_count(), 1);

    /* 5. withdraw back: open the game first (destination), return to HOME, X, confirm */
    run("down right a y y x a");
    CHECK_EQ(home_count(&app.home), 0);
    app_shutdown(&app); plat_quit();
    CHECK_EQ(save_box_count(), 2);

    /* 6. restore the newest backup (taken just before the withdraw) */
    run("down down down a down down down down a a a a");
    app_shutdown(&app); plat_quit();
    CHECK_EQ(save_box_count(), 1);

    /* 7. every screen renders without crashing */
    run("down down a down a b b right a b down a right right b b down a down down down a down down down down a a b b b b");
    CHECK(!app.dlg_open);
    app_shutdown(&app); plat_quit();

    /* 8. Gen II (Crystal): browse the save read-only from PICO HOME.  The
     * library sorts Gen II first, so Y selects the Crystal save first. */
    char csav[700];
    uint8_t cb[20], ca[20];
    add_crystal(csav, sizeof csav);
    pk_file_sha1(csav, cb);
    run("down right a y a right right");
    CHECK_EQ(app.summary.gen, 2);
    CHECK_EQ(app.summary.pk2.species, 152);
    CHECK_EQ(app.summary.pk2.item, 0x92);
    CHECK_EQ(app.summary.gen2_game, GEN2_GAME_C);
    CHECK(strstr(app.summary.source_label, "Crystal") != NULL);
    app_shutdown(&app); plat_quit();

    /* 9. Gen II transfers (writes are on since flow 3).  Sources cycle HOME ->
     * Crystal -> Emerald.  Deposit Lugia (Crystal box 1, slot 2). */
    run("down right a y right x a");
    CHECK_EQ(home_count(&app.home), 1);
    CHECK(strstr(app.toast, "Deposited") != NULL);
    app_shutdown(&app); plat_quit();
    CHECK_EQ(crystal_box_count(csav, 0), 1);
    /* Emerald as destination (START on its view): Gen II -> Gen III refused */
    run("down right a y y start x");
    CHECK(strstr(app.toast, "cannot go into Gen III") != NULL);
    CHECK_EQ(home_count(&app.home), 1);
    app_shutdown(&app); plat_quit();
    CHECK_EQ(save_box_count(), 1);
    /* Crystal as destination: withdraw back (appended to its current box) */
    run("down right a y start x a");
    CHECK_EQ(home_count(&app.home), 0);
    CHECK(strstr(app.toast, "Sent to") != NULL);
    app_shutdown(&app); plat_quit();
    CHECK_EQ(crystal_box_count(csav, 0), 2);
    pk_file_sha1(csav, cb);

    /* 10. trainer cards, Pokédex and game info render with the Gen II save */
    run("down down a right b b down down right a right left b down down down a a b b b");
    CHECK(!app.dlg_open);
    app_shutdown(&app); plat_quit();
    pk_file_sha1(csav, ca);
    CHECK(memcmp(cb, ca, 20) == 0);

    /* 11. Gen I (Red): read-only browse.  Gen I sorts first in the library,
     * so Y selects the Red save first. */
    char rsav[700];
    uint8_t rb[20], ra[20];
    add_red(rsav, sizeof rsav);
    pk_file_sha1(rsav, rb);
    run("down right a y a right right");
    CHECK_EQ(app.summary.gen, 1);
    CHECK_EQ(app.summary.pk1.species, 81);
    CHECK_EQ(app.summary.pk1.level, 21);
    CHECK_EQ(app.summary.pk1.type1, 0x17);   /* stored Gen I type: Electric only */
    CHECK_EQ(app.summary.pk1.type2, 0x17);
    CHECK(strstr(app.summary.source_label, "Red") != NULL);
    app_shutdown(&app); plat_quit();

    /* 12. Gen I transfers: sources cycle HOME -> Red -> Crystal -> Emerald.
     * Deposit Red's Magnemite, then withdraw it into Crystal (Time Capsule
     * conversion), and send Crystal's Lugia nowhere in Gen I. */
    run("down right a y x a");
    CHECK_EQ(home_count(&app.home), 1);
    app_shutdown(&app); plat_quit();
    run("down right a y y start x a");
    CHECK_EQ(home_count(&app.home), 0);
    app_shutdown(&app); plat_quit();
    CHECK_EQ(crystal_box_count(csav, 0), 3);
    {
        gen2_save_t *sv = malloc(sizeof *sv);
        uint8_t *b; size_t n; char err[160];
        CHECK_EQ(pk_read_file(csav, &b, &n, 1 << 20), 0);
        CHECK_EQ(gen2_save_load(sv, b, n, GEN2_GAME_C, err, sizeof err), 0);
        CHECK_EQ(sv->boxes[0].mons[2].species, 81);
        CHECK_EQ(sv->boxes[0].mons[2].happiness, 70);
        free(b);
        free(sv);
    }
    run("down right a y y right x a");          /* Lugia from Crystal to HOME */
    CHECK_EQ(home_count(&app.home), 1);
    app_shutdown(&app); plat_quit();
    run("down right a y start x");               /* Red as destination: refused */
    CHECK(strstr(app.toast, "does not exist") != NULL);
    CHECK_EQ(home_count(&app.home), 1);
    app_shutdown(&app); plat_quit();
    pk_file_sha1(rsav, rb);

    /* 13. trainer cards, Pokédex and game info render with the Gen I save */
    run("down down a right right b b down down right a right left b down down down a a b b b");
    CHECK(!app.dlg_open);
    app_shutdown(&app); plat_quit();
    pk_file_sha1(rsav, ra);
    CHECK(memcmp(rb, ra, 20) == 0);

    /* 14. Adventure Journal: launch Red, "play" (Charizard levels up, a
     * Pidgey is caught), come back: entry recorded, save backed up twice. */
    run("");
    int ri = -1;
    for (int i = 0; i < app.lib->count; i++) if (strstr(app.lib->games[i].path, "Red.gb")) ri = i;
    CHECK(ri >= 0);
    launch_game(&app, ri);
    CHECK(strstr(app.launch_rom, "Red.gb") != NULL);
    app_shutdown(&app); plat_quit();
    {
        static gen1_synth_mon_t boxes[GEN1_BOXES * GEN1_BOX_SLOTS];
        static bool occ[GEN1_BOXES * GEN1_BOX_SLOTS];
        memset(occ, 0, sizeof occ);
        /* same box Pokémon as add_red minus the transfers above, plus Pidgey */
        gen1_save_t *sv = calloc(1, sizeof *sv);
        uint8_t *b; size_t n; char err[160];
        CHECK_EQ(pk_read_file(rsav, &b, &n, 1 << 20), 0);
        CHECK_EQ(gen1_save_load(sv, b, n, err, sizeof err), 0);
        int k = 0;
        for (int s2 = 0; s2 < sv->boxes[0].count; s2++, k++) {
            const gen1_pk1_t *m = &sv->boxes[0].mons[s2];
            boxes[k] = (gen1_synth_mon_t){m->species, m->level, m->dv[1], m->dv[2], m->dv[3], m->dv[4], 0, NULL, {33, 0, 0, 0}};
            occ[k] = true;
        }
        boxes[k] = (gen1_synth_mon_t){16, 4, 1, 2, 3, 4, 0, NULL, {33, 0, 0, 0}};
        occ[k] = true;
        const gen1_synth_mon_t party[] = {{6, 41, 15, 14, 13, 12, 9000, NULL, {52, 163, 0, 0}},
                                          {25, 18, 10, 10, 10, 10, 0, "SPARKY", {84, 45, 0, 0}}};
        static uint8_t img[GEN1_SAVE_SIZE];
        gen1_synth_save_t cfg = {"RED", 13579, 0, true, false};
        gen1_synth_save(&cfg, party, 2, boxes, occ, img);
        CHECK_EQ(pk_write_file_atomic(rsav, img, sizeof img), 0);
        free(b);
        free(sv);
    }
    run("");
    app_after_play(&app);
    CHECK(strstr(app.toast, "Journal updated") != NULL);
    {
        journal_session_t s1[2];
        CHECK_EQ(journal_read(data, s1, 2), 1);
        int lv = 0, nw = 0;
        for (int i = 0; i < s1[0].nev; i++) {
            if (s1[0].ev[i].type == JEV_LEVEL_UP && s1[0].ev[i].a == 6 && s1[0].ev[i].c == 41) lv++;
            if (s1[0].ev[i].type == JEV_NEW_MON && s1[0].ev[i].a == 16) nw++;
        }
        CHECK_EQ(lv, 1);
        CHECK_EQ(nw, 1);
        vault_entry_t ve[40];
        CHECK(vault_list(data, "Red.sav", ve, 40) >= 2);
    }
    app_shutdown(&app); plat_quit();
    run("down down down right a down");          /* Journal tile */
    CHECK_EQ(app.stack[app.depth - 1], SCR_JOURNAL);
    app_shutdown(&app); plat_quit();

    /* 15. sprites come from the sprite pack (synthetic; SD-card location) */
    {
        size_t len;
        uint8_t *pk = spk_synth_pack(386, 0, &len);
        char pp[700];
        snprintf(pp, sizeof pp, "%s/sprites.pak", data);
        CHECK_EQ(pk_write_file_atomic(pp, pk, len), 0);
        free(pk);
        run("down down a");                      /* Pokédex list: icons */
        CHECK(app.sprites != NULL);
        CHECK(ui_has_sprites());
        int green = 0;
        for (int i = 0; i < FB_W * FB_H; i++) green += app.fb.px[i] == SPK_SYNTH_BODY;
        CHECK(green > 50);
        ui_sprite_t spr;
        CHECK(!ui_sprite_for(7, false, 64, &spr));   /* not in the pack: placeholder */
        CHECK(ui_sprite_anim(3, 1, 64, &spr) && spr.fixed && spr.nframes == 3);
        CHECK(ui_sprite_anim(4, 1, 64, &spr) && !spr.fixed);   /* still front */
        app_shutdown(&app); plat_quit();
        CHECK(!ui_has_sprites());
        uint8_t junk[100] = "PKSPAK1";               /* corrupt pack: placeholders, no crash */
        CHECK_EQ(pk_write_file_atomic(pp, junk, sizeof junk), 0);
        run("down down a");
        CHECK(app.sprites == NULL);
        CHECK(!ui_has_sprites());
        app_shutdown(&app); plat_quit();
        pk = spk_synth_pack(1025, 0, &len);           /* full National Pokédex */
        CHECK_EQ(pk_write_file_atomic(pp, pk, len), 0);
        free(pk);
        run("down down a");
        CHECK_EQ(list_count_dex(), 1025);
        CHECK(ui_sprite_for(1025, false, 64, &spr));
        CHECK(ui_sprite_for(906, true, 24, &spr));
        CHECK_STR(ui_species_name(&app, 1025), "Pecharunt");
        CHECK_STR(ui_species_name(&app, 387), "Turtwig");
        CHECK_EQ(dex_stored(1025), 0);
        for (int n = 387; n <= 1025; n += 97) {    /* entries for later species render */
            app.dex_selected = n;
            app_push(&app, SCR_DEXENTRY);
            app_draw(&app);
            app_key(&app, KEY_B);
        }
        app.dex_selected = 1025;
        app_push(&app, SCR_DEXENTRY);
        app_key(&app, KEY_RIGHT);                     /* wraps to #001 */
        CHECK_EQ(app.dex_selected, 1);
        app_key(&app, KEY_LEFT);
        CHECK_EQ(app.dex_selected, 1025);
        app_shutdown(&app); plat_quit();
    }

    /* 16. Event Pokémon: writes off → refused, save unchanged; on → Aurora Ticket unlocked */
    {
        char cfgp[700];
        snprintf(cfgp, sizeof cfgp, "%s/config.ini", data);
        pk_config_t c;
        config_load(&c, cfgp);
        c.experimental_writes = false;
        config_save(&c, cfgp);
        uint8_t s1[20], s2[20];
        pk_file_sha1(sp, s1);
        run("down a down down y down down a");
        CHECK_EQ(app.stack[app.depth - 1], SCR_EVENTS);
        CHECK(app.toast_err && strstr(app.toast, "Save writes") != NULL);
        pk_file_sha1(sp, s2);
        CHECK(memcmp(s1, s2, 20) == 0);
        app_shutdown(&app); plat_quit();
        config_load(&c, cfgp);
        c.experimental_writes = true;
        config_save(&c, cfgp);
        run("down a down down y down down a a");
        CHECK(strstr(app.toast, "Aurora Ticket added") != NULL);
        app_shutdown(&app); plat_quit();
        uint8_t *b; size_t n; char err[160];
        gen3_save_t *sv = malloc(sizeof *sv);
        CHECK_EQ(pk_read_file(sp, &b, &n, 1 << 20), 0);
        CHECK_EQ(gen3_save_load(sv, b, n, GEN3_GAME_E, err, sizeof err), 0);
        CHECK_EQ(ev_status_gen3(sv, ev_find("e.aurora_ticket")), EV_UNLOCKED);
        CHECK_EQ(ev_status_gen3(sv, ev_find("e.old_sea_map")), EV_READY);
        gen3_save_free(sv);
        free(sv);
        free(b);
    }
    /* 17. Link trade from the Summary of a HOME Pokémon */
    {
        char tsave[700], uuid[HOME_UUID_LEN + 1];
        snprintf(tsave, sizeof tsave, "%s/trade_src.sav", dir);
        static uint8_t boxes[GEN3_BOXES * GEN3_BOX_SLOTS][GEN3_PK3_BOX_SIZE];
        static bool occ[GEN3_BOXES * GEN3_BOX_SLOTS];
        gen3_synth_mon_t km = {64, 30, 0x0BADF00D, NULL, 0, {93, 0, 0, 0}, false};
        gen3_synth_pk3(&km, 1, 2, boxes[0]);
        occ[0] = true;
        static uint8_t img[GEN3_SAVE_SIZE];
        gen3_synth_save_t cfg = {GEN3_GAME_E, "TRADER", 1, 2, 10, true, 0};
        gen3_synth_save(&cfg, (const uint8_t(*)[GEN3_PK3_BOX_SIZE])boxes, occ, GEN3_BOXES * GEN3_BOX_SLOTS, img);
        pk_write_file_atomic(tsave, img, sizeof img);
        run("");
        CHECK(app_ensure_home(&app));
        CHECK_EQ(home_deposit_gen3(&app.home, tsave, GEN3_GAME_E, NULL, 0, 0, -1, -1, uuid), 0);
        mon_view_t *m = &app.summary;
        memset(m, 0, sizeof *m);
        m->present = true; m->gen = 3; m->from_home = true;
        CHECK_EQ(home_record_read(&app.home, uuid, &m->rec), 0);
        gen3_pk3_parse(m->rec.payload, &m->pk);
        app_push(&app, SCR_SUMMARY);
        app_key(&app, KEY_A);
        CHECK(app.dlg_open);
        app_key(&app, KEY_A);
        CHECK(strstr(app.toast, "Kadabra evolved into Alakazam") != NULL);
        CHECK_EQ(app.summary.pk.national, 65);
        home_record_t r;
        CHECK_EQ(home_record_read(&app.home, uuid, &r), 0);
        CHECK_EQ(home_record_species(&r), 65);
        app_key(&app, KEY_A);                    /* Alakazam: no further trade */
        CHECK(!app.dlg_open);
        app_draw(&app);
        app_shutdown(&app); plat_quit();
    }
    /* 18. Living Dex counts stored Pokémon (saves + PICO HOME) */
    {
        run("down down a y");
        app_draw(&app);
        CHECK(dex_stored(65) >= 1);              /* Alakazam in PICO HOME */
        CHECK(dex_living_total() > 0);
        CHECK(dex_living_total() <= 386);
        int miss = 0;
        for (int i = 1; i <= 386; i++) if (!dex_stored(i % 386 + 1)) { miss = i % 386 + 1; break; }  /* after #001 */
        CHECK(miss > 0);
        app_key(&app, KEY_X);                    /* jump to the next missing species */
        app_key(&app, KEY_A);
        CHECK_EQ(app.stack[app.depth - 1], SCR_DEXENTRY);
        CHECK_EQ(dex_stored(app.dex_selected), 0);  /* landed on a missing one */
        app_draw(&app);
        app_shutdown(&app); plat_quit();
    }
    /* 19. Pokémon Buddy: choose from stored Pokémon, pet, feed, play, change */
    {
        char bp[700];
        snprintf(bp, sizeof bp, "%s/buddy.ini", data);
        remove(bp);
        run("right a");
        CHECK_EQ(app.stack[app.depth - 1], SCR_BUDDY);
        CHECK(!app.buddy.active);
        app_draw(&app);                          /* choose list */
        app_key(&app, KEY_A);
        CHECK(app.buddy.active);
        CHECK(dex_stored(app.buddy.species) > 0);
        CHECK(strstr(app.toast, "is your buddy now") != NULL);
        CHECK(pk_file_exists(bp));
        int first = app.buddy.species;
        app_key(&app, KEY_RIGHT); app_key(&app, KEY_RIGHT);   /* Pet */
        app_key(&app, KEY_A);
        CHECK(strstr(app.toast, "looks very pleased") != NULL);
        CHECK_EQ(app.buddy.pets, 1);
        app_key(&app, KEY_A);
        CHECK(strstr(app.toast, "still happy") != NULL);
        app_key(&app, KEY_LEFT); app_key(&app, KEY_LEFT);     /* Feed */
        app.buddy.fullness = 40;
        app_key(&app, KEY_A);
        app_draw(&app);                          /* berry picker */
        app_key(&app, KEY_A);                    /* Oran Berry */
        CHECK_EQ(app.buddy.fullness, 70);
        CHECK(strstr(app.toast, "Oran Berry") != NULL);
        app_key(&app, KEY_RIGHT);                /* Play */
        app_key(&app, KEY_A);
        app_draw(&app);
        app_key(&app, KEY_LEFT);
        CHECK_EQ(app.buddy.games, 1);
        app_draw(&app);                          /* result */
        app_key(&app, KEY_B);
        app_key(&app, KEY_RIGHT); app_key(&app, KEY_RIGHT);   /* Sleep */
        app_key(&app, KEY_A);
        CHECK(app.buddy.asleep);
        app_key(&app, KEY_LEFT); app_key(&app, KEY_LEFT); app_key(&app, KEY_LEFT);
        app_key(&app, KEY_A);                    /* Feed while asleep: refused */
        CHECK(strstr(app.toast, "asleep") != NULL);
        app_draw(&app);
        app_key(&app, KEY_B);                    /* back to Home: saved */
        CHECK_EQ(app.stack[app.depth - 1], SCR_HOME);
        app_draw(&app);
        app_shutdown(&app); plat_quit();
        buddy_t b;
        CHECK_EQ(buddy_load(&b, bp), 0);
        CHECK_EQ(b.species, first);
        CHECK(b.asleep);
        CHECK_EQ(b.berries, 1);
        run("right a x down a");                 /* change buddy: confirm dialog */
        CHECK(app.dlg_open);
        app_key(&app, KEY_A);
        CHECK(app.buddy.active);
        CHECK(app.buddy.species != first);
        CHECK_EQ(app.buddy.pets, 0);
        app_shutdown(&app); plat_quit();
    }
    return t_report("test_ui");
}
