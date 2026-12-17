/* Gen I / Gen II box writes, Time Capsule conversion and PICO HOME transfers
 * for Red/Blue/Yellow and Gold/Silver/Crystal saves.  Synthetic saves only. */
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "core/convert.h"
#include "core/gen1_synth.h"
#include "core/gen2_synth.h"
#include "core/home.h"
#include "core/util.h"
#include "data/gen1_data.h"
#include "testlib.h"

static uint8_t img1[GEN1_SAVE_SIZE], img2[GEN2_SAVE_SIZE];

/* Gen I: party Pikachu + Mew; box cur (3 mons) and box 5 (2 mons). */
static void make1t(uint8_t cur_box, bool init, uint16_t tid, uint8_t *out);
static void make1(uint8_t cur_box, bool init, uint8_t *out) { make1t(cur_box, init, 4242, out); }
static void make1t(uint8_t cur_box, bool init, uint16_t tid, uint8_t *out) {
    gen1_synth_mon_t party[2] = {{25, 30, 15, 15, 15, 15, 1000, "SPARKY", {84, 0, 0, 0}},
                                 {151, 50, 1, 2, 3, 4, 0, NULL, {1, 0, 0, 0}}};
    static gen1_synth_mon_t boxes[GEN1_BOXES * GEN1_BOX_SLOTS];
    static bool occ[GEN1_BOXES * GEN1_BOX_SLOTS];
    memset(boxes, 0, sizeof boxes);
    memset(occ, 0, sizeof occ);
    gen1_synth_mon_t a = {1, 5, 1, 2, 3, 4, 0, NULL, {33, 0, 0, 0}}, b = {81, 20, 5, 6, 7, 8, 0, "MAGNET", {33, 84, 0, 0}},
                     c = {150, 70, 15, 15, 15, 15, 65535, NULL, {94, 0, 0, 0}};
    boxes[cur_box * 20 + 0] = a; occ[cur_box * 20 + 0] = true;
    boxes[cur_box * 20 + 1] = b; occ[cur_box * 20 + 1] = true;
    boxes[cur_box * 20 + 2] = c; occ[cur_box * 20 + 2] = true;
    if (init) {
        gen1_synth_mon_t d = {6, 36, 9, 9, 9, 9, 300, NULL, {52, 0, 0, 0}}, e = {143, 30, 2, 2, 2, 2, 0, NULL, {29, 0, 0, 0}};
        boxes[5 * 20 + 0] = d; occ[5 * 20 + 0] = true;
        boxes[5 * 20 + 1] = e; occ[5 * 20 + 1] = true;
    }
    gen1_synth_save_t cfg = {"RED", tid, cur_box, init, false, false};
    gen1_synth_save(&cfg, party, 2, boxes, occ, out);
}

/* Gen II: party Cyndaquil; box cur: Bulbasaur, Togepi egg, Lugia (Gen II move),
 * Spearow with Flower Mail; box 9: Dratini. */
static void make2t(gen2_game_t g, uint8_t cur_box, uint16_t tid, uint8_t *out);
static void make2(gen2_game_t g, uint8_t cur_box, uint8_t *out) { make2t(g, cur_box, 777, out); }
static void make2t(gen2_game_t g, uint8_t cur_box, uint16_t tid, uint8_t *out) {
    gen2_synth_mon_t party[1] = {{155, 12, 1, 2, 3, 4, "QUILL", 0, {33, 0, 0, 0}, false}};
    static gen2_synth_mon_t boxes[GEN2_BOXES * GEN2_BOX_SLOTS];
    static bool occ[GEN2_BOXES * GEN2_BOX_SLOTS];
    memset(boxes, 0, sizeof boxes);
    memset(occ, 0, sizeof occ);
    gen2_synth_mon_t m[4] = {{1, 10, 10, 10, 10, 10, NULL, 0x92, {33, 22, 0, 0}, false},
                             {175, 5, 1, 1, 1, 1, NULL, 0, {33, 0, 0, 0}, true},
                             {249, 45, 3, 4, 5, 6, NULL, 0, {177, 0, 0, 0}, false},
                             {21, 10, 8, 8, 8, 8, "KENYA", 0x9E, {64, 0, 0, 0}, false}};
    for (int i = 0; i < 4; i++) { boxes[cur_box * 20 + i] = m[i]; occ[cur_box * 20 + i] = true; }
    gen2_synth_mon_t d = {147, 15, 9, 9, 9, 9, NULL, 0, {35, 43, 0, 0}, false};
    boxes[9 * 20] = d; occ[9 * 20] = true;
    gen2_synth_save_t cfg = {g, "GOLD", tid, 0, cur_box, true, false};
    gen2_synth_save(&cfg, party, 1, boxes, occ, out);
}

static uint8_t cs1(const uint8_t *b, size_t n) { return gen1_checksum(b, n); }

static void t_gen1_box_edit(void) {
    gen1_save_t *sv = malloc(sizeof *sv), *nv = malloc(sizeof *nv);
    char err[200];
    make1(2, true, img1);
    CHECK_EQ(gen1_save_load(sv, img1, sizeof img1, err, sizeof err), 0);
    CHECK_EQ(sv->boxes[2].count, 3);
    CHECK_EQ(sv->boxes[5].count, 2);
    uint8_t p0[GEN1_PAYLOAD_LEN], p1[GEN1_PAYLOAD_LEN], p2[GEN1_PAYLOAD_LEN], q[GEN1_PAYLOAD_LEN];
    CHECK_EQ(gen1_payload_get(img1, sv, 2, 0, p0), 0);
    CHECK_EQ(gen1_payload_get(img1, sv, 2, 1, p1), 0);
    CHECK_EQ(gen1_payload_get(img1, sv, 2, 2, p2), 0);
    CHECK_EQ(gen1_payload_get(img1, sv, 2, 3, q), -1);
    CHECK(gen1_payload_valid(p1));
    gen1_pk1_t pk;
    gen1_payload_parse(p1, &pk);
    CHECK_EQ(pk.species, 81);
    char nick[32];
    gen1_pk1_nickname(&pk, nick, sizeof nick);
    CHECK_STR(nick, "MAGNET");
    CHECK_EQ(gen1_payload_get(img1, sv, GEN1_PARTY_BOX, 0, q), 0);
    CHECK_EQ(gen1_internal_to_dex(q[0]), 25);

    /* remove the middle of the current box: list shifts, main checksum fixed */
    static uint8_t w[GEN1_SAVE_SIZE];
    memcpy(w, img1, sizeof w);
    CHECK_EQ(gen1_box_remove(w, sizeof w, sv, 2, 1, err, sizeof err), 0);
    CHECK_EQ(w[GEN1_OFF_CHECKSUM], cs1(w + GEN1_OFF_PLAYER_NAME, GEN1_OFF_CHECKSUM - GEN1_OFF_PLAYER_NAME));
    CHECK_EQ(gen1_save_load(nv, w, sizeof w, err, sizeof err), 0);
    CHECK_EQ(nv->boxes[2].count, 2);
    CHECK_EQ(gen1_payload_get(w, nv, 2, 0, q), 0);
    CHECK(memcmp(q, p0, sizeof q) == 0);
    CHECK_EQ(gen1_payload_get(w, nv, 2, 1, q), 0);
    CHECK(memcmp(q, p2, sizeof q) == 0);
    CHECK_EQ(w[GEN1_OFF_CUR_BOX + 1 + 2], 0xFF);   /* terminator */
    /* append it back at the end */
    CHECK_EQ(gen1_box_append(w, sizeof w, nv, 2, p1, err, sizeof err), 0);
    CHECK_EQ(gen1_save_load(nv, w, sizeof w, err, sizeof err), 0);
    CHECK_EQ(nv->boxes[2].count, 3);
    CHECK_EQ(gen1_payload_get(w, nv, 2, 2, q), 0);
    CHECK(memcmp(q, p1, sizeof q) == 0);

    /* bank box (5): per-box and all-box checksums rewritten */
    memcpy(w, img1, sizeof w);
    CHECK_EQ(gen1_box_remove(w, sizeof w, sv, 5, 0, err, sizeof err), 0);
    uint32_t off = gen1_box_file_offset(5), bank = 0x4000;
    CHECK_EQ(w[bank + GEN1_BANK_BOX_SUMS + 5], cs1(w + off, GEN1_BOX_SIZE));
    CHECK_EQ(w[bank + GEN1_BANK_ALL_SUM], cs1(w + bank, 6 * GEN1_BOX_SIZE));
    CHECK(memcmp(w + GEN1_OFF_PLAYER_NAME, img1 + GEN1_OFF_PLAYER_NAME, 0x3524 - 0x2598) == 0);   /* bank 1 untouched */
    CHECK_EQ(gen1_save_load(nv, w, sizeof w, err, sizeof err), 0);
    CHECK_EQ(nv->boxes[5].count, 1);
    CHECK(nv->boxes[5].checksum_ok);
    /* box 8 (bank 3) */
    CHECK_EQ(gen1_box_append(w, sizeof w, nv, 8, p2, err, sizeof err), 0);
    CHECK_EQ(w[0x6000 + GEN1_BANK_BOX_SUMS + 2], cs1(w + gen1_box_file_offset(8), GEN1_BOX_SIZE));
    CHECK_EQ(w[0x6000 + GEN1_BANK_ALL_SUM], cs1(w + 0x6000, 6 * GEN1_BOX_SIZE));
    CHECK_EQ(gen1_save_load(nv, w, sizeof w, err, sizeof err), 0);
    CHECK_EQ(nv->boxes[8].count, 1);

    /* refusals */
    CHECK_EQ(gen1_box_remove(w, sizeof w, nv, 3, 0, err, sizeof err), -1);   /* empty */
    CHECK_EQ(gen1_box_remove(w, sizeof w, nv, 12, 0, err, sizeof err), -1);
    uint8_t bad[GEN1_PAYLOAD_LEN];
    memcpy(bad, p1, sizeof bad);
    bad[0] = 0x1F;   /* MissingNo. index */
    CHECK(!gen1_payload_valid(bad));
    CHECK_EQ(gen1_box_append(w, sizeof w, nv, 3, bad, err, sizeof err), -1);
    memcpy(bad, p1, sizeof bad);
    memset(bad + 44, 0x80, GEN1_NAME_LEN);   /* unterminated nickname */
    CHECK(!gen1_payload_valid(bad));
    /* full box */
    memcpy(w, img1, sizeof w);
    CHECK_EQ(gen1_save_load(nv, w, sizeof w, err, sizeof err), 0);
    for (int i = 0; i < 17; i++) {
        CHECK_EQ(gen1_box_append(w, sizeof w, nv, 2, p0, err, sizeof err), 0);
        gen1_save_load(nv, w, sizeof w, err, sizeof err);
    }
    CHECK_EQ(nv->boxes[2].count, 20);
    CHECK_EQ(gen1_box_append(w, sizeof w, nv, 2, p0, err, sizeof err), -1);

    /* boxes never switched: only the current box is writable */
    make1(0, false, img1);
    CHECK_EQ(gen1_save_load(sv, img1, sizeof img1, err, sizeof err), 0);
    CHECK(gen1_box_writable(sv, 0, err, sizeof err));
    CHECK(!gen1_box_writable(sv, 1, err, sizeof err));
    CHECK(strstr(err, "changed boxes") != NULL);
    memcpy(w, img1, sizeof w);
    CHECK_EQ(gen1_box_append(w, sizeof w, sv, 4, p0, err, sizeof err), -1);
    CHECK(memcmp(w, img1, sizeof w) == 0);
    free(sv);
    free(nv);
}

static void t_gen2_box_edit(void) {
    gen2_save_t *sv = malloc(sizeof *sv), *nv = malloc(sizeof *nv);
    char err[200];
    for (int gi = 1; gi <= 2; gi++) {
        gen2_game_t g = (gen2_game_t)gi;
        const gen2_layout_t *L = gen2_layout(g);
        make2(g, 1, img2);
        CHECK_EQ(gen2_save_load(sv, img2, sizeof img2, g, err, sizeof err), 0);
        CHECK_EQ(sv->boxes[1].count, 4);
        uint8_t p[4][GEN2_PAYLOAD_LEN], q[GEN2_PAYLOAD_LEN];
        for (int i = 0; i < 4; i++) CHECK_EQ(gen2_payload_get(img2, sv, 1, i, p[i]), 0);
        CHECK_EQ(p[1][54], GEN2_SPECIES_EGG);
        CHECK_EQ(p[1][0], 175);
        CHECK(gen2_payload_valid(p[1]));
        gen2_pk2_t pk;
        gen2_payload_parse(p[1], g, &pk);
        CHECK(pk.is_egg);
        static uint8_t w[GEN2_SAVE_SIZE];
        memcpy(w, img2, sizeof w);
        /* current box: bank slot and active copy both updated */
        CHECK_EQ(gen2_box_remove(w, sizeof w, sv, 1, 0, err, sizeof err), 0);
        CHECK(memcmp(w + L->active_box, w + gen2_box_file_offset(1), 0x44E) == 0);
        CHECK_EQ(w[gen2_box_file_offset(1)], 3);
        /* nothing outside the two box copies changed (no checksums) */
        for (size_t i = 0; i < sizeof w; i++) {
            bool in_bank = i >= gen2_box_file_offset(1) && i < gen2_box_file_offset(1) + 0x44E;
            bool in_act = i >= L->active_box && i < (size_t)L->active_box + 0x44E;
            if (!in_bank && !in_act && w[i] != img2[i]) { CHECK(!"unexpected byte changed"); break; }
        }
        CHECK_EQ(gen2_save_load(nv, w, sizeof w, g, err, sizeof err), 0);
        CHECK_EQ(nv->boxes[1].count, 3);
        CHECK(!nv->active_box_differs);
        CHECK_EQ(gen2_payload_get(w, nv, 1, 0, q), 0);
        CHECK(memcmp(q, p[1], sizeof q) == 0);   /* egg shifted up, list byte kept */
        CHECK_EQ(gen2_box_append(w, sizeof w, nv, 1, p[0], err, sizeof err), 0);
        CHECK_EQ(gen2_save_load(nv, w, sizeof w, g, err, sizeof err), 0);
        CHECK_EQ(gen2_payload_get(w, nv, 1, 3, q), 0);
        CHECK(memcmp(q, p[0], sizeof q) == 0);
        /* other box: only its bank copy */
        memcpy(w, img2, sizeof w);
        CHECK_EQ(gen2_box_append(w, sizeof w, sv, 12, p[1], err, sizeof err), 0);
        CHECK(memcmp(w + L->active_box, img2 + L->active_box, 0x44E) == 0);
        CHECK_EQ(gen2_save_load(nv, w, sizeof w, g, err, sizeof err), 0);
        CHECK_EQ(nv->boxes[12].count, 1);
        CHECK(nv->boxes[12].mons[0].is_egg);
        /* backup-only saves are not written */
        gen2_synth_save_t cfg = {g, "GOLD", 777, 0, 1, true, true};
        gen2_synth_save(&cfg, NULL, 0, NULL, NULL, w);
        CHECK_EQ(gen2_save_load(nv, w, sizeof w, g, err, sizeof err), 0);
        CHECK(nv->used_backup);
        CHECK(!gen2_box_writable(nv, 0, err, sizeof err));
        CHECK_EQ(gen2_box_append(w, sizeof w, nv, 0, p[0], err, sizeof err), -1);
    }
    free(sv);
    free(nv);
}

static void t_convert(void) {
    /* Time Capsule substitution table */
    CHECK_EQ(pk_capsule_item_from_catch_rate(0), 0);
    CHECK_EQ(pk_capsule_item_from_catch_rate(0x19), 0x92);   /* Leftovers */
    CHECK_EQ(pk_capsule_item_from_catch_rate(0x2D), 0x53);   /* Bitter Berry */
    CHECK_EQ(pk_capsule_item_from_catch_rate(0x32), 0xAE);   /* Gold Berry */
    CHECK_EQ(pk_capsule_item_from_catch_rate(0xFF), 0xAD);   /* Berry */
    CHECK_EQ(pk_capsule_item_from_catch_rate(0xBE), 0xAD);
    CHECK_EQ(pk_capsule_item_from_catch_rate(0xEB), 0xEB);   /* not in the table: kept */

    gen1_save_t *s1 = malloc(sizeof *s1);
    gen2_save_t *s2 = malloc(sizeof *s2);
    char err[200];
    make1(0, true, img1);
    CHECK_EQ(gen1_save_load(s1, img1, sizeof img1, err, sizeof err), 0);
    uint8_t a[GEN1_PAYLOAD_LEN], b2[GEN2_PAYLOAD_LEN], back[GEN1_PAYLOAD_LEN];
    for (int i = 0; i < 3; i++) {
        CHECK_EQ(gen1_payload_get(img1, s1, 0, i, a), 0);
        a[7] = (uint8_t)(i == 0 ? 0x19 : i == 1 ? 46 : 0);   /* catch-rate byte */
        CHECK_EQ(pk_convert_1to2(a, b2, err, sizeof err), 0);
        gen1_pk1_t p1;
        gen2_pk2_t p2;
        gen1_payload_parse(a, &p1);
        gen2_payload_parse(b2, GEN2_GAME_GS, &p2);
        CHECK_EQ(p2.species, p1.species);
        CHECK_EQ(b2[54], p1.species);
        CHECK_EQ(p2.level, p1.level);
        CHECK_EQ(p2.exp, p1.exp);
        CHECK_EQ(p2.otid, p1.otid);
        CHECK(memcmp(p2.dv, p1.dv, 5) == 0);
        CHECK(memcmp(p2.stat_exp, p1.stat_exp, sizeof p1.stat_exp) == 0);
        CHECK(memcmp(p2.moves, p1.moves, 4) == 0);
        CHECK(memcmp(p2.pp, p1.pp, 4) == 0);
        CHECK(memcmp(p2.nickname_raw, p1.nickname_raw, 11) == 0);
        CHECK(memcmp(p2.ot_raw, p1.ot_raw, 11) == 0);
        CHECK_EQ(p2.happiness, 70);
        CHECK_EQ(p2.pokerus, 0);
        CHECK_EQ(p2.item, i == 0 ? 0x92 : i == 1 ? 46 : 0);
        /* and back: catch rate = held item, types from the species, HP = max */
        CHECK_EQ(pk_convert_2to1(b2, back, err, sizeof err), 0);
        CHECK_EQ(back[0], a[0]);
        CHECK(memcmp(back + 8, a + 8, 25) == 0);     /* moves..PP */
        CHECK(memcmp(back + 33, a + 33, 22) == 0);   /* names */
        CHECK_EQ(back[3], a[3]);
        CHECK_EQ(back[7], b2[1]);
        gen1_pk1_t pb;
        gen1_payload_parse(back, &pb);
        CHECK_EQ(pb.hp, gen1_calc_stat(&pb, 0));
        CHECK_EQ(pb.status, 0);
    }
    /* Magnemite (box slot 1) is pure Electric in Gen I */
    CHECK_EQ(gen1_payload_get(img1, s1, 0, 1, a), 0);
    CHECK_EQ(pk_convert_1to2(a, b2, err, sizeof err), 0);
    CHECK_EQ(pk_convert_2to1(b2, back, err, sizeof err), 0);
    CHECK_EQ(back[5], 0x17);
    CHECK_EQ(back[6], 0x17);
    /* Bulbasaur Grass/Poison */
    CHECK_EQ(gen1_payload_get(img1, s1, 0, 0, a), 0);
    CHECK_EQ(pk_convert_1to2(a, b2, err, sizeof err), 0);
    CHECK_EQ(pk_convert_2to1(b2, back, err, sizeof err), 0);
    CHECK_EQ(back[5], 0x16);
    CHECK_EQ(back[6], 0x03);

    /* Gen II -> Gen I refusals: egg, Gen II species, Gen II move, mail */
    make2(GEN2_GAME_C, 0, img2);
    CHECK_EQ(gen2_save_load(s2, img2, sizeof img2, GEN2_GAME_C, err, sizeof err), 0);
    uint8_t p[GEN2_PAYLOAD_LEN];
    CHECK_EQ(gen2_payload_get(img2, s2, 0, 0, p), 0);
    CHECK_EQ(pk_convert_2to1(p, back, err, sizeof err), 0);   /* Bulbasaur holding Leftovers */
    CHECK_EQ(back[7], 0x92);
    CHECK_EQ(gen2_payload_get(img2, s2, 0, 1, p), 0);
    CHECK_EQ(pk_convert_2to1(p, back, err, sizeof err), -1);
    CHECK(strstr(err, "Egg") != NULL);
    CHECK_EQ(gen2_payload_get(img2, s2, 0, 2, p), 0);
    CHECK_EQ(pk_convert_2to1(p, back, err, sizeof err), -1);
    CHECK(strstr(err, "does not exist") != NULL);
    p[0] = p[54] = 25;   /* Pikachu, still with move 177 */
    CHECK_EQ(pk_convert_2to1(p, back, err, sizeof err), -1);
    CHECK(strstr(err, "move") != NULL);
    CHECK_EQ(gen2_payload_get(img2, s2, 0, 3, p), 0);
    CHECK_EQ(pk_convert_2to1(p, back, err, sizeof err), -1);
    CHECK(strstr(err, "Mail") != NULL);
    free(s1);
    free(s2);
}

static int write_img(const char *path, const uint8_t *b, size_t n) { return pk_write_file_atomic(path, b, n); }

static int load1(const char *path, gen1_save_t *sv, uint8_t **buf) {
    size_t n; char err[200];
    if (pk_read_file(path, buf, &n, 1 << 20) != 0) return -1;
    return gen1_save_load(sv, *buf, n, err, sizeof err);
}
static int load2(const char *path, gen2_save_t *sv, uint8_t **buf) {
    size_t n; char err[200];
    if (pk_read_file(path, buf, &n, 1 << 20) != 0) return -1;
    return gen2_save_load(sv, *buf, n, GEN2_GAME_UNKNOWN, err, sizeof err);
}

static void t_home(void) {
    const char *root = t_tmpdir("legacy");
    char red[600], blue[600], gold[600], crys[600];
    snprintf(red, sizeof red, "%s/red.sav", root);
    snprintf(blue, sizeof blue, "%s/blue.sav", root);
    snprintf(gold, sizeof gold, "%s/gold.sav", root);
    snprintf(crys, sizeof crys, "%s/crystal.sav", root);
    make1(2, true, img1);
    write_img(red, img1, sizeof img1);
    make1t(0, false, 5151, img1);
    write_img(blue, img1, sizeof img1);
    make2(GEN2_GAME_GS, 1, img2);
    write_img(gold, img2, sizeof img2);
    make2t(GEN2_GAME_C, 0, 3131, img2);
    write_img(crys, img2, sizeof img2);
    home_kind_t k1 = {1, GEN3_GAME_UNKNOWN, GEN2_GAME_UNKNOWN}, k2 = {2, GEN3_GAME_UNKNOWN, GEN2_GAME_UNKNOWN},
                k3 = {3, GEN3_GAME_E, GEN2_GAME_UNKNOWN};
    gen1_save_t *s1 = malloc(sizeof *s1);
    gen2_save_t *s2 = malloc(sizeof *s2);
    uint8_t *buf;
    home_t h;
    CHECK_EQ(home_open(&h, root), 0);

    /* Red box 3 slot 2 (Magnemite) -> HOME */
    CHECK_EQ(load1(red, s1, &buf), 0);
    uint8_t mag[GEN1_PAYLOAD_LEN];
    CHECK_EQ(gen1_payload_get(buf, s1, 2, 1, mag), 0);
    free(buf);
    home_preflight_t pf;
    home_check_deposit(&h, red, k1, 2, 1, &pf);
    CHECK(pf.ok);
    home_check_deposit(&h, red, k1, 2, 7, &pf);
    CHECK(!pf.ok);
    char u1[33], u2[33], u3[33];
    CHECK_EQ(home_deposit(&h, red, k1, "gb.pokemon.red", 2, 1, -1, -1, u1), 0);
    home_record_t r;
    CHECK_EQ(home_record_read(&h, u1, &r), 0);
    CHECK_EQ(r.format, REC_FMT_PK1);
    CHECK_EQ(r.payload_len, GEN1_PAYLOAD_LEN);
    CHECK(memcmp(r.payload, mag, GEN1_PAYLOAD_LEN) == 0);
    CHECK_EQ(home_record_gen(&r), 1);
    CHECK_EQ(home_record_species(&r), 81);
    CHECK_EQ(r.copies_at_deposit, 1);
    CHECK_EQ(load1(red, s1, &buf), 0);
    CHECK_EQ(s1->boxes[2].count, 2);
    free(buf);

    /* Gen I record cannot go to Gen III; nothing changes */
    home_check_withdraw(&h, u1, red, k3, &(int){-1}, &(int){-1}, &pf);
    CHECK(!pf.ok);
    /* Blue never switched boxes: auto destination is its current box 1 */
    int b = -1, s = -1;
    home_check_withdraw(&h, u1, blue, k1, &b, &s, &pf);
    CHECK(pf.ok);
    CHECK(!pf.converted);
    CHECK_EQ(b, 0);
    CHECK_EQ(s, 3);
    CHECK_EQ(home_withdraw(&h, u1, blue, k1, 4, 0) == 0, 0);   /* explicit box 5 refused */
    CHECK(strstr(h.last_error, "changed boxes") != NULL);
    CHECK_EQ(home_withdraw(&h, u1, blue, k1, -1, -1), 0);
    CHECK_EQ(load1(blue, s1, &buf), 0);
    CHECK_EQ(s1->boxes[0].count, 4);
    uint8_t q[GEN1_PAYLOAD_LEN];
    CHECK_EQ(gen1_payload_get(buf, s1, 0, 3, q), 0);
    CHECK(memcmp(q, mag, sizeof q) == 0);
    free(buf);
    CHECK_EQ(home_count(&h), 0);

    /* Blue -> HOME -> Gold (Gen I -> Gen II conversion) -> HOME -> Red */
    CHECK_EQ(home_deposit(&h, blue, k1, NULL, 0, 3, -1, -1, u2), 0);
    b = -1;
    home_check_withdraw(&h, u2, gold, k2, &b, &s, &pf);
    CHECK(pf.ok);
    CHECK(pf.converted);
    CHECK_EQ(b, 1);   /* Gold's current box has room */
    CHECK_EQ(home_withdraw(&h, u2, gold, k2, -1, -1), 0);
    CHECK_EQ(load2(gold, s2, &buf), 0);
    CHECK_EQ(s2->boxes[1].count, 5);
    gen2_pk2_t g2 = s2->boxes[1].mons[4];
    CHECK_EQ(g2.species, 81);
    CHECK_EQ(g2.happiness, 70);
    CHECK(!s2->active_box_differs);
    free(buf);
    CHECK_EQ(home_deposit(&h, gold, k2, "gbc.pokemon.gold", 1, 4, -1, -1, u3), 0);
    CHECK_EQ(home_record_read(&h, u3, &r), 0);
    CHECK_EQ(r.format, REC_FMT_PK2);
    CHECK_EQ(home_record_gen2_game(&r), GEN2_GAME_GS);
    CHECK_EQ(home_withdraw(&h, u3, red, k1, 2, 0), 0);
    CHECK_EQ(load1(red, s1, &buf), 0);
    CHECK_EQ(s1->boxes[2].count, 3);
    CHECK_EQ(gen1_payload_get(buf, s1, 2, 2, q), 0);
    CHECK(memcmp(q + 8, mag + 8, 25) == 0);   /* moves, IDs, EXP, stat EXP, DVs, PP */
    CHECK(memcmp(q + 33, mag + 33, 22) == 0);
    CHECK_EQ(q[5], 0x17);
    free(buf);

    /* Gen II only: Lugia and the egg stay in Gen II games; Mail Spearow moves GS -> Crystal */
    char ul[33], ue[33], um[33];
    CHECK_EQ(home_deposit(&h, gold, k2, NULL, 1, 2, -1, -1, ul), 0);   /* Lugia */
    CHECK_EQ(home_deposit(&h, gold, k2, NULL, 1, 1, -1, -1, ue), 0);   /* egg */
    CHECK_EQ(home_deposit(&h, gold, k2, NULL, 1, 1, -1, -1, um), 0);   /* Spearow with Mail (shifted up) */
    CHECK(home_withdraw(&h, ul, red, k1, -1, -1) != 0);
    CHECK(strstr(h.last_error, "does not exist") != NULL);
    CHECK(home_withdraw(&h, ue, red, k1, -1, -1) != 0);
    CHECK(home_withdraw(&h, um, red, k1, -1, -1) != 0);
    CHECK(strstr(h.last_error, "Mail") != NULL);
    CHECK_EQ(home_withdraw(&h, um, crys, k2, -1, -1), 0);
    CHECK_EQ(home_withdraw(&h, ue, crys, k2, 5, 0), 0);
    CHECK_EQ(load2(crys, s2, &buf), 0);
    CHECK_EQ(s2->boxes[5].count, 1);
    CHECK(s2->boxes[5].mons[0].is_egg);
    CHECK_EQ(s2->boxes[0].mons[4].item, 0x9E);
    free(buf);

    /* duplication guard: a copy put back by an old save makes withdraw refuse */
    CHECK_EQ(load2(crys, s2, &buf), 0);
    size_t n = GEN2_SAVE_SIZE;
    static uint8_t keep[GEN2_SAVE_SIZE];
    memcpy(keep, buf, n);
    free(buf);
    char ud[33];
    CHECK_EQ(home_deposit(&h, crys, k2, NULL, 5, 0, -1, -1, ud), 0);
    write_img(crys, keep, n);   /* "old save state" still holds the egg */
    CHECK(home_withdraw(&h, ud, crys, k2, -1, -1) != 0);
    CHECK(strstr(h.last_error, "duplicate") != NULL);
    CHECK_EQ(home_withdraw(&h, ul, crys, k2, -1, -1), 0);   /* Lugia is fine */
    home_close(&h);
    free(s1);
    free(s2);
}

/* Power loss during a Gen I deposit / withdraw: exactly one copy survives. */
static int count_payload1(const char *save, const uint8_t *p) {
    gen1_save_t *sv = malloc(sizeof *sv);
    uint8_t *buf;
    int n = -1;
    if (load1(save, sv, &buf) == 0) {
        n = 0;
        for (int b = 0; b < GEN1_BOXES; b++)
            for (int s = 0; s < sv->boxes[b].count; s++) {
                uint8_t q[GEN1_PAYLOAD_LEN];
                if (gen1_payload_get(buf, sv, b, s, q) == 0 && memcmp(q, p, sizeof q) == 0) n++;
            }
        free(buf);
    }
    free(sv);
    return n;
}

static int fault_op(const char *root, const char *save, bool wd, const char *fault) {
    pid_t pid = fork();
    if (pid == 0) {
        if (fault) { setenv("PK_FAULT", fault, 1); setenv("PK_FAULT_NTH", "1", 1); }
        home_t h;
        if (home_open(&h, root) != 0) _exit(1);
        home_kind_t k = {1, GEN3_GAME_UNKNOWN, GEN2_GAME_UNKNOWN};
        char u[33];
        int r = wd ? home_withdraw(&h, h.boxes[0].slot[0], save, k, 5, 0) : home_deposit(&h, save, k, NULL, 5, 0, -1, -1, u);
        home_close(&h);
        _exit(r == 0 ? 0 : 2);
    }
    int st = 0;
    waitpid(pid, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static void t_faults(void) {
    const char *faults[] = {"deposit_after_begin", "deposit_after_backup", "deposit_after_record", "deposit_after_stage",
                            "deposit_after_commit", "withdraw_after_begin", "withdraw_after_backup",
                            "withdraw_after_record", "withdraw_after_stage", "withdraw_after_commit",
                            "atomic_before_rename"};
    for (size_t i = 0; i < sizeof faults / sizeof *faults; i++) {
        for (int wd = 0; wd < 2; wd++) {
            if ((wd && faults[i][0] == 'd') || (!wd && faults[i][0] == 'w')) continue;
            const char *root = t_tmpdir("legacy-txn");
            char save[600];
            snprintf(save, sizeof save, "%s/red.sav", root);
            make1(2, true, img1);
            write_img(save, img1, sizeof img1);
            gen1_save_t *sv = malloc(sizeof *sv);
            uint8_t *buf, mon[GEN1_PAYLOAD_LEN];
            load1(save, sv, &buf);
            gen1_payload_get(buf, sv, 5, 0, mon);
            free(buf);
            free(sv);
            if (wd) CHECK_EQ(fault_op(root, save, false, NULL), 0);
            int code = fault_op(root, save, wd, faults[i]);
            home_t h;
            CHECK_EQ(home_open(&h, root), 0);
            int in_home = home_count_identical_fmt(&h, REC_FMT_PK1, mon, GEN1_PAYLOAD_LEN);
            int in_save = count_payload1(save, mon);
            fprintf(stderr, "    %-8s fault=%-22s exit=%d -> save=%d home=%d\n", wd ? "withdraw" : "deposit", faults[i], code,
                    in_save, in_home);
            CHECK(in_save >= 0);
            CHECK_EQ(in_save + in_home, 1);
            CHECK(!h.needs_attention);
            home_close(&h);
        }
    }
}

int main(void) {
    RUN(t_gen1_box_edit);
    RUN(t_gen2_box_edit);
    RUN(t_convert);
    RUN(t_home);
    RUN(t_faults);
    return t_report("test_legacy");
}
