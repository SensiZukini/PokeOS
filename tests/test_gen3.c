#include <stdlib.h>
#include <string.h>

#include "core/gen3.h"
#include "core/gen3_synth.h"
#include "core/util.h"
#include "data/gen3_data.h"
#include "testlib.h"

static uint8_t boxes[GEN3_BOXES * GEN3_BOX_SLOTS][GEN3_PK3_BOX_SIZE];
static bool occ[GEN3_BOXES * GEN3_BOX_SLOTS];

static void fill_demo(void) {
    memset(occ, 0, sizeof occ);
    gen3_synth_mon_t mons[] = {
        {252, 5, 0x12345678, NULL, 0, {1, 43, 0, 0}, false},     /* Treecko */
        {255, 14, 0x9ABCDEF1, "BLAZE", 0, {10, 45, 52, 0}, false}, /* Torchic */
        {258, 30, 0x0BADF00D, NULL, 0, {33, 39, 55, 0}, false},  /* Mudkip */
        {25, 50, 0x00000007, NULL, 0, {84, 0, 0, 0}, false},     /* Pikachu */
        {384, 70, 0xCAFEBABE, NULL, 0, {0, 0, 0, 0}, false},     /* Rayquaza */
    };
    for (size_t i = 0; i < PK_ARRAY_LEN(mons); i++) {
        gen3_synth_pk3(&mons[i], 12345, 54321, boxes[i]);
        occ[i] = true;
    }
    /* one in box 3 slot 10 */
    gen3_synth_mon_t far = {151, 30, 0x11111111, NULL, 0, {0}, false};
    gen3_synth_pk3(&far, 12345, 54321, boxes[2 * 30 + 9]);
    occ[2 * 30 + 9] = true;
}

static void make_save(gen3_game_t g, uint32_t counter, int rot, uint8_t *out) {
    gen3_synth_save_t cfg = {g, "MAY", 12345, 54321, counter, true, rot};
    gen3_synth_save(&cfg, (const uint8_t(*)[GEN3_PK3_BOX_SIZE])boxes, occ, GEN3_BOXES * GEN3_BOX_SLOTS, out);
}

static void t_tables(void) {
    CHECK_EQ(gen3_species[277].national, 252);           /* Treecko internal 277 */
    CHECK_EQ(gen3_national_to_internal[252], 277);
    CHECK_EQ(gen3_national_to_internal[358], 411);       /* Chimecho */
    CHECK_EQ(gen3_species[gen3_national_to_internal[35]].types[0], 0); /* Clefairy is Normal in Gen III */
    CHECK_STR(pk_species_name_en[25], "Pikachu");
    CHECK_STR(pk_species_name_ja[25], "ピカチュウ");
    CHECK_STR(gen3_natures[3].name_en, "Adamant");
    CHECK_EQ(gen3_natures[3].up, 0);
    CHECK_EQ(gen3_natures[3].down, 3);
    for (int n = 1; n <= 386; n++) {
        int i = gen3_national_to_internal[n];
        CHECK(i > 0 && gen3_species[i].national == n);
    }
}

static void t_exp(void) {
    CHECK_EQ(gen3_exp_for_level(0, 50), 125000);
    CHECK_EQ(gen3_exp_for_level(0, 100), 1000000);
    CHECK_EQ(gen3_exp_for_level(1, 100), 600000);
    CHECK_EQ(gen3_exp_for_level(2, 100), 1640000);
    CHECK_EQ(gen3_exp_for_level(3, 100), 1059860);
    CHECK_EQ(gen3_exp_for_level(4, 100), 800000);
    CHECK_EQ(gen3_exp_for_level(5, 100), 1250000);
    CHECK_EQ(gen3_exp_for_level(3, 2), 9);
    CHECK_EQ(gen3_level_from_exp(0, 124999), 49);
    CHECK_EQ(gen3_level_from_exp(0, 125000), 50);
    CHECK_EQ(gen3_level_from_exp(5, 99999999), 100);
    CHECK_EQ(gen3_level_from_exp(3, 0), 1);
}

static void t_pk3_roundtrip(void) {
    for (uint32_t pid = 0; pid < 48; pid++) {
        gen3_synth_mon_t m = {6, 36, pid * 0x01010101u + pid, NULL, 0, {53, 0, 0, 0}, false};
        uint8_t raw[80];
        gen3_synth_pk3(&m, 100, 200, raw);
        gen3_pk3_t p;
        gen3_pk3_parse(raw, &p);
        CHECK(p.checksum_ok);
        CHECK_EQ(p.national, 6);
        CHECK_EQ(p.level, 36);
        CHECK_EQ(p.moves[0], 53);
        CHECK_EQ(p.nature, m.pid % 25);
        /* encode(parse(x)) == x */
        uint8_t again[80];
        gen3_pk3_encode(raw, p.dec, again);
        CHECK(memcmp(raw, again, 80) == 0);
    }
    gen3_synth_mon_t m = {25, 50, 0x00000007, NULL, 0, {84, 0, 0, 0}, false};
    uint8_t raw[80];
    gen3_synth_pk3(&m, 12345, 54321, raw);
    gen3_pk3_t p;
    gen3_pk3_parse(raw, &p);
    char nick[32], ot[32];
    gen3_pk3_nickname(&p, nick, sizeof nick);
    gen3_pk3_ot_name(&p, ot, sizeof ot);
    CHECK_STR(nick, "PIKACHU");
    CHECK_STR(ot, "SYNTH");
    /* shininess: tid^sid^pidhi^pidlo = 12345^54321^0^7 */
    CHECK_EQ(p.shiny, ((12345 ^ 54321 ^ 0 ^ 7) < 8));
    /* shiny construction: pid hi/lo chosen so xor < 8 */
    uint16_t tid = 1000, sid = 2000, lo = 0x1234, hi = (uint16_t)(tid ^ sid ^ lo ^ 3);
    gen3_synth_mon_t s = {25, 10, ((uint32_t)hi << 16) | lo, NULL, 0, {0}, false};
    gen3_synth_pk3(&s, tid, sid, raw);
    gen3_pk3_parse(raw, &p);
    CHECK(p.shiny);
    /* tamper -> checksum failure detected */
    raw[0x30] ^= 0x40;
    gen3_pk3_parse(raw, &p);
    CHECK(!p.checksum_ok);
    CHECK(p.present);
    /* empty slot */
    uint8_t z[80] = {0};
    gen3_pk3_parse(z, &p);
    CHECK(!p.present);
}

static void t_stats(void) {
    gen3_synth_mon_t m = {1, 100, 0, NULL, 0, {0}, false}; /* pid 0 -> Hardy */
    uint8_t raw[80];
    gen3_synth_pk3(&m, 1, 2, raw);
    gen3_pk3_t p;
    gen3_pk3_parse(raw, &p);
    for (int i = 0; i < 6; i++) p.ivs[i] = 31;
    memset(p.evs, 0, 6);
    CHECK_EQ(gen3_calc_stat(&p, 0), 231);
    CHECK_EQ(gen3_calc_stat(&p, 1), 134);
    p.evs[0] = 252;
    CHECK_EQ(gen3_calc_stat(&p, 0), 294);
    p.nature = 3; /* Adamant */
    CHECK_EQ(gen3_calc_stat(&p, 1), 147);
    CHECK_EQ(gen3_calc_stat(&p, 4), 149); /* floor(166 * 0.9): -SpA */
}

static void t_text(void) {
    uint8_t buf[10];
    CHECK(gen3_encode_text("May-1!", buf, 10, false) > 0);
    char out[32];
    gen3_decode_text(buf, 10, false, out, sizeof out);
    CHECK_STR(out, "May-1!");
    uint8_t jp[] = {0x51, 0x52, 0xFF}; /* ア イ */
    gen3_decode_text(jp, 3, true, out, sizeof out);
    CHECK_STR(out, "アイ");
    uint8_t ctl[] = {0xBB, 0xFC, 0xBB};
    gen3_decode_text(ctl, 3, false, out, sizeof out);
    CHECK_STR(out, "A");
    CHECK_EQ(gen3_encode_text("日本", buf, 10, false), -1);
}

static void t_save_detect(void) {
    static uint8_t img[GEN3_SAVE_SIZE];
    gen3_game_t games[] = {GEN3_GAME_E, GEN3_GAME_FRLG, GEN3_GAME_RS};
    for (int gi = 0; gi < 3; gi++) {
        for (int rot = 0; rot < 14; rot += 5) {
            make_save(games[gi], 41, rot, img);
            gen3_save_t sv;
            char err[200];
            int r = gen3_save_load(&sv, img, sizeof img, GEN3_GAME_UNKNOWN, err, sizeof err);
            CHECK_EQ(r, 0);
            if (r) { fprintf(stderr, "    %s\n", err); continue; }
            CHECK_EQ(sv.game, games[gi]);
            CHECK_EQ(sv.active_slot, 1);         /* counter 41 is odd -> slot B */
            CHECK_EQ(sv.slots[0].status, 1);
            CHECK_EQ(sv.slots[1].counter, 41);
            CHECK_EQ(sv.tid, 12345);
            CHECK_EQ(sv.sid, 54321);
            char name[32];
            gen3_trainer_name(&sv, name, sizeof name);
            CHECK_STR(name, "MAY");
            gen3_box_name(&sv, 0, name, sizeof name);
            CHECK_STR(name, "BOX 1");
            CHECK_EQ(gen3_box_count(&sv, 0), 5);
            CHECK_EQ(gen3_box_count(&sv, 2), 1);
            gen3_pk3_t p;
            gen3_pk3_parse(gen3_box_raw(&sv, 0, 4), &p);
            CHECK_EQ(p.national, 384);
            CHECK(p.checksum_ok);
            gen3_save_free(&sv);
            /* matching hint accepted, wrong hint refused */
            CHECK_EQ(gen3_save_load(&sv, img, sizeof img, games[gi], err, sizeof err), 0);
            gen3_save_free(&sv);
            gen3_game_t wrong = games[(gi + 1) % 3];
            if (games[gi] == GEN3_GAME_E) CHECK_EQ(gen3_save_load(&sv, img, sizeof img, wrong, err, sizeof err), -1);
        }
    }
}

static void t_save_corruption(void) {
    static uint8_t img[GEN3_SAVE_SIZE];
    make_save(GEN3_GAME_E, 10, 3, img); /* counter even -> newest in slot A */
    gen3_save_t sv;
    char err[200];
    CHECK_EQ(gen3_save_load(&sv, img, sizeof img, GEN3_GAME_UNKNOWN, err, sizeof err), 0);
    CHECK_EQ(sv.active_slot, 0);
    CHECK_EQ(gen3_box_count(&sv, 0), 5);
    gen3_save_free(&sv);
    /* corrupt a storage sector of newest slot -> older slot used */
    img[5 * GEN3_SECTOR_SIZE + 100] ^= 0xFF;
    CHECK_EQ(gen3_save_load(&sv, img, sizeof img, GEN3_GAME_UNKNOWN, err, sizeof err), 0);
    CHECK_EQ(sv.active_slot, 1);
    CHECK_EQ(sv.slots[0].status, 2);
    CHECK_EQ(sv.slots[1].counter, 9);
    CHECK_EQ(gen3_box_count(&sv, 0), 4);        /* older slot lacks box1 slot1 */
    gen3_save_free(&sv);
    /* corrupt the older one too -> refuse */
    img[GEN3_SLOT_SIZE + 7 * GEN3_SECTOR_SIZE + 8] ^= 0x01;
    CHECK_EQ(gen3_save_load(&sv, img, sizeof img, GEN3_GAME_UNKNOWN, err, sizeof err), -1);
    /* truncated */
    CHECK_EQ(gen3_save_load(&sv, img, 0x10000, GEN3_GAME_UNKNOWN, err, sizeof err), -1);
    /* blank flash */
    memset(img, 0xFF, sizeof img);
    CHECK_EQ(gen3_save_load(&sv, img, sizeof img, GEN3_GAME_UNKNOWN, err, sizeof err), -1);
}

static void t_save_build(void) {
    static uint8_t img[GEN3_SAVE_SIZE];
    make_save(GEN3_GAME_FRLG, 20, 7, img);
    gen3_save_t sv;
    char err[200];
    CHECK_EQ(gen3_save_load(&sv, img, sizeof img, GEN3_GAME_UNKNOWN, err, sizeof err), 0);
    uint8_t moved[80];
    memcpy(moved, gen3_box_raw(&sv, 0, 1), 80);
    gen3_box_set(&sv, 0, 1, NULL);
    gen3_box_set(&sv, 13, 29, moved);
    CHECK(gen3_storage_dirty(&sv));
    uint8_t *out; size_t len;
    CHECK_EQ(gen3_save_build(&sv, &out, &len, err, sizeof err), 0);
    gen3_save_t s2;
    CHECK_EQ(gen3_save_load(&s2, out, len, GEN3_GAME_FRLG, err, sizeof err), 0);
    CHECK_EQ(s2.active_slot, 1);
    CHECK_EQ(s2.slots[1].counter, 21);
    CHECK_EQ(s2.slots[0].counter, 20);          /* previous save preserved */
    CHECK(gen3_pk3_is_empty(gen3_box_raw(&s2, 0, 1)));
    CHECK(memcmp(gen3_box_raw(&s2, 13, 29), moved, 80) == 0);
    CHECK(memcmp(out, img, GEN3_SLOT_SIZE) == 0); /* slot A byte-identical */
    CHECK(memcmp(out + 2 * GEN3_SLOT_SIZE, img + 2 * GEN3_SLOT_SIZE, GEN3_SAVE_SIZE - 2 * GEN3_SLOT_SIZE) == 0);
    gen3_save_free(&s2);
    free(out);
    gen3_save_free(&sv);
}

static void t_fuzz(void) {
    static uint8_t img[GEN3_SAVE_SIZE], mut[GEN3_SAVE_SIZE];
    make_save(GEN3_GAME_E, 5, 0, img);
    uint32_t seed = 1234567;
    int loaded = 0;
    for (int it = 0; it < 400; it++) {
        memcpy(mut, img, sizeof img);
        int flips = 1 + it % 16;
        for (int k = 0; k < flips; k++) {
            seed = seed * 1664525u + 1013904223u;
            mut[(seed >> 8) % GEN3_SAVE_SIZE] ^= (uint8_t)(seed >> 3);
        }
        gen3_save_t sv;
        char err[200];
        if (gen3_save_load(&sv, mut, sizeof mut, GEN3_GAME_UNKNOWN, err, sizeof err) == 0) {
            loaded++;
            for (int b = 0; b < GEN3_BOXES; b++)
                for (int s = 0; s < GEN3_BOX_SLOTS; s++) {
                    gen3_pk3_t p;
                    gen3_pk3_parse(gen3_box_raw(&sv, b, s), &p);
                    char n[64];
                    gen3_pk3_nickname(&p, n, sizeof n);
                    (void)gen3_calc_stat(&p, 1);
                }
            gen3_save_free(&sv);
        }
    }
    for (int it = 0; it < 2000; it++) {
        uint8_t raw[80];
        for (int i = 0; i < 80; i++) { seed = seed * 1664525u + 1013904223u; raw[i] = (uint8_t)(seed >> 24); }
        gen3_pk3_t p;
        gen3_pk3_parse(raw, &p);
        char n[64];
        gen3_pk3_nickname(&p, n, sizeof n);
        gen3_pk3_ot_name(&p, n, sizeof n);
        (void)gen3_calc_stat(&p, 0);
    }
    CHECK(loaded > 0);
}

int main(void) {
    fill_demo();
    RUN(t_tables);
    RUN(t_exp);
    RUN(t_pk3_roundtrip);
    RUN(t_stats);
    RUN(t_text);
    RUN(t_save_detect);
    RUN(t_save_corruption);
    RUN(t_save_build);
    RUN(t_fuzz);
    return t_report("test_gen3");
}
