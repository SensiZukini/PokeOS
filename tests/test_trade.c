/* Link Trade Station: trade evolutions per pret rules, on synthetic data. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/gen1_synth.h"
#include "core/gen2_synth.h"
#include "core/gen3_synth.h"
#include "core/home.h"
#include "core/trade.h"
#include "core/util.h"
#include "testlib.h"

static void t_table(void) {
    bool uses; int need;
    CHECK_EQ(trade_target(1, 64, 0, &uses, &need), 65);
    CHECK(!uses);
    CHECK_EQ(trade_target(1, 93, 0, NULL, NULL), 94);
    CHECK_EQ(trade_target(1, 61, 0, NULL, &need), 0);           /* no item trades in Gen I */
    CHECK_EQ(trade_target(2, 61, 0, &uses, &need), 0);
    CHECK_EQ(need, 0x52);
    CHECK_EQ(trade_target(2, 61, 0x52, &uses, &need), 186);
    CHECK(uses);
    CHECK_EQ(trade_target(2, 64, 0x70, NULL, NULL), 0);         /* Everstone */
    CHECK_EQ(trade_target(2, 137, 0xAC, NULL, NULL), 233);
    CHECK_EQ(trade_target(2, 366, 192, NULL, NULL), 0);         /* Clamperl is Gen III */
    CHECK_EQ(trade_target(3, 366, 192, &uses, NULL), 367);
    CHECK_EQ(trade_target(3, 366, 193, &uses, NULL), 368);
    CHECK_EQ(trade_target(3, 366, 0, NULL, &need), 0);
    CHECK_EQ(need, 192);
    CHECK_EQ(trade_target(3, 95, 199, NULL, NULL), 208);
    CHECK_EQ(trade_target(3, 117, 201, NULL, NULL), 230);
    CHECK_EQ(trade_target(3, 64, 195, NULL, NULL), 0);
    CHECK_EQ(trade_target(3, 25, 0, NULL, &need), 0);
    CHECK_EQ(need, 0);
}

static void t_pk3(void) {
    uint8_t p[GEN3_PK3_BOX_SIZE], orig[GEN3_PK3_BOX_SIZE];
    char why[120];
    gen3_synth_mon_t m = {64, 30, 0xCAFEBABE, NULL, 0, {93, 100, 0, 0}, false};
    gen3_synth_pk3(&m, 111, 222, p);
    gen3_pk3_t a, b;
    gen3_pk3_parse(p, &a);
    CHECK_EQ(trade_evolve_payload(REC_FMT_PK3, p, sizeof p, why, sizeof why), 65);
    gen3_pk3_parse(p, &b);
    CHECK(b.checksum_ok);
    CHECK_EQ(b.national, 65);
    CHECK_EQ(b.pid, a.pid);
    CHECK_EQ(b.exp, a.exp);
    CHECK_EQ(b.level, a.level);
    CHECK(memcmp(b.ivs, a.ivs, 6) == 0);
    char nick[32];
    gen3_pk3_nickname(&b, nick, sizeof nick);
    CHECK_STR(nick, "ALAKAZAM");
    /* nicknamed: kept */
    gen3_synth_mon_t m2 = {67, 40, 0x01020304, "BUFF", 0, {2, 0, 0, 0}, false};
    gen3_synth_pk3(&m2, 111, 222, p);
    CHECK_EQ(trade_evolve_payload(REC_FMT_PK3, p, sizeof p, why, sizeof why), 68);
    gen3_pk3_parse(p, &b);
    gen3_pk3_nickname(&b, nick, sizeof nick);
    CHECK_STR(nick, "BUFF");
    /* item evolution consumes the item */
    gen3_synth_mon_t m3 = {117, 35, 0x11112222, NULL, 201, {55, 0, 0, 0}, false};
    gen3_synth_pk3(&m3, 111, 222, p);
    CHECK_EQ(trade_evolve_payload(REC_FMT_PK3, p, sizeof p, why, sizeof why), 230);
    gen3_pk3_parse(p, &b);
    CHECK_EQ(b.item, 0);
    gen3_pk3_nickname(&b, nick, sizeof nick);
    CHECK_STR(nick, "KINGDRA");
    /* refusals leave the payload untouched */
    gen3_synth_mon_t bad[] = {{64, 30, 0x5, NULL, 195, {93, 0, 0, 0}, false},   /* Everstone */
                              {117, 30, 0x6, NULL, 0, {55, 0, 0, 0}, false},    /* no Dragon Scale */
                              {25, 30, 0x7, NULL, 0, {84, 0, 0, 0}, false},     /* Pikachu */
                              {64, 5, 0x8, NULL, 0, {93, 0, 0, 0}, true}};      /* egg */
    const char *want[] = {"Everstone", "Dragon Scale", "Does not", "Eggs"};
    for (int i = 0; i < 4; i++) {
        gen3_synth_pk3(&bad[i], 111, 222, p);
        memcpy(orig, p, sizeof p);
        CHECK_EQ(trade_evolve_payload(REC_FMT_PK3, p, sizeof p, why, sizeof why), 0);
        CHECK(strstr(why, want[i]) != NULL);
        CHECK(memcmp(orig, p, sizeof p) == 0);
    }
}

static void t_legacy(void) {
    char err[160], why[120];
    /* Gen I: Haunter in box 1 */
    static gen1_synth_mon_t b1[GEN1_BOXES * GEN1_BOX_SLOTS];
    static bool o1[GEN1_BOXES * GEN1_BOX_SLOTS];
    b1[0] = (gen1_synth_mon_t){93, 30, 10, 11, 12, 13, 500, NULL, {95, 0, 0, 0}};
    b1[1] = (gen1_synth_mon_t){93, 30, 10, 11, 12, 13, 500, "SPOOKY", {95, 0, 0, 0}};
    o1[0] = o1[1] = true;
    static uint8_t img1[GEN1_SAVE_SIZE];
    gen1_synth_save_t c1 = {"RED", 1111, 0, true, false, false};
    gen1_synth_save(&c1, NULL, 0, b1, o1, img1);
    static gen1_save_t s1;
    CHECK_EQ(gen1_save_load(&s1, img1, sizeof img1, err, sizeof err), 0);
    uint8_t p[GEN1_PAYLOAD_LEN];
    CHECK_EQ(gen1_payload_get(img1, &s1, 0, 0, p), 0);
    CHECK_EQ(trade_evolve_payload(REC_FMT_PK1, p, sizeof p, why, sizeof why), 94);
    gen1_pk1_t k;
    gen1_payload_parse(p, &k);
    CHECK_EQ(k.species, 94);
    CHECK_EQ(gen1_type_to_gen3(k.type1), 7);  /* Ghost */
    CHECK_EQ(gen1_type_to_gen3(k.type2), 3);  /* Poison */
    char nm[32];
    gen2_decode_text(p + 44, 11, nm, sizeof nm);
    CHECK_STR(nm, "GENGAR");
    CHECK_EQ(gen1_payload_get(img1, &s1, 0, 1, p), 0);
    CHECK_EQ(trade_evolve_payload(REC_FMT_PK1, p, sizeof p, why, sizeof why), 94);
    gen2_decode_text(p + 44, 11, nm, sizeof nm);
    CHECK_STR(nm, "SPOOKY");

    /* Gen II: Onix holding Metal Coat; Poliwhirl without King's Rock */
    static gen2_synth_mon_t b2[GEN2_BOXES * GEN2_BOX_SLOTS];
    static bool o2[GEN2_BOXES * GEN2_BOX_SLOTS];
    b2[0] = (gen2_synth_mon_t){95, 30, 10, 10, 10, 10, NULL, 0x8F, {33, 0, 0, 0}, false};
    b2[1] = (gen2_synth_mon_t){61, 30, 10, 10, 10, 10, NULL, 0, {33, 0, 0, 0}, false};
    o2[0] = o2[1] = true;
    static uint8_t img2[GEN2_SAVE_SIZE];
    gen2_synth_save_t c2 = {GEN2_GAME_C, "KRIS", 2222, 1, 0, true, false};
    gen2_synth_save(&c2, NULL, 0, b2, o2, img2);
    static gen2_save_t s2;
    CHECK_EQ(gen2_save_load(&s2, img2, sizeof img2, GEN2_GAME_C, err, sizeof err), 0);
    uint8_t q[GEN2_PAYLOAD_LEN], q0[GEN2_PAYLOAD_LEN];
    CHECK_EQ(gen2_payload_get(img2, &s2, 0, 0, q), 0);
    CHECK_EQ(trade_evolve_payload(REC_FMT_PK2, q, sizeof q, why, sizeof why), 208);
    CHECK_EQ(q[0], 208);
    CHECK_EQ(q[54], 208);
    CHECK_EQ(q[1], 0);
    gen2_decode_text(q + 43, 11, nm, sizeof nm);
    CHECK_STR(nm, "STEELIX");
    CHECK_EQ(gen2_payload_get(img2, &s2, 0, 1, q), 0);
    memcpy(q0, q, sizeof q);
    CHECK_EQ(trade_evolve_payload(REC_FMT_PK2, q, sizeof q, why, sizeof why), 0);
    CHECK(strstr(why, "King") != NULL);
    CHECK(memcmp(q, q0, sizeof q) == 0);
}

/* Deposit → trade in HOME → withdraw back into the save. */
static void t_home_roundtrip(void) {
    const char *root = t_tmpdir("trade");
    char save[600], why[120];
    snprintf(save, sizeof save, "%s/game.sav", root);
    static uint8_t boxes[GEN3_BOXES * GEN3_BOX_SLOTS][GEN3_PK3_BOX_SIZE];
    static bool occ[GEN3_BOXES * GEN3_BOX_SLOTS];
    gen3_synth_mon_t m = {75, 33, 0x77778888, NULL, 0, {88, 0, 0, 0}, false};
    gen3_synth_pk3(&m, 12345, 54321, boxes[0]);
    occ[0] = true;
    static uint8_t img[GEN3_SAVE_SIZE];
    gen3_synth_save_t cfg = {GEN3_GAME_E, "MAY", 12345, 54321, 10, true, 3};
    gen3_synth_save(&cfg, (const uint8_t(*)[GEN3_PK3_BOX_SIZE])boxes, occ, GEN3_BOXES * GEN3_BOX_SLOTS, img);
    pk_write_file_atomic(save, img, sizeof img);
    home_t h;
    CHECK_EQ(home_open(&h, root), 0);
    char uuid[HOME_UUID_LEN + 1];
    CHECK_EQ(home_deposit_gen3(&h, save, GEN3_GAME_E, NULL, 0, 0, -1, -1, uuid), 0);
    CHECK_EQ(home_trade_evolve(&h, uuid, why, sizeof why), 76);
    CHECK_EQ(home_trade_evolve(&h, uuid, why, sizeof why), 0);   /* Golem does not trade-evolve */
    home_record_t r;
    CHECK_EQ(home_record_read(&h, uuid, &r), 0);
    CHECK_EQ(home_record_species(&r), 76);
    CHECK(r.flags & RECF_EDITED);
    CHECK_EQ(home_withdraw_gen3(&h, uuid, save, GEN3_GAME_E, 0, 5), 0);
    uint8_t *b; size_t n; char err[160];
    gen3_save_t *sv = malloc(sizeof *sv);
    CHECK_EQ(pk_read_file(save, &b, &n, 1 << 20), 0);
    CHECK_EQ(gen3_save_load(sv, b, n, GEN3_GAME_E, err, sizeof err), 0);
    gen3_pk3_t pk;
    gen3_pk3_parse(gen3_box_raw(sv, 0, 5), &pk);
    CHECK_EQ(pk.national, 76);
    CHECK_EQ(pk.pid, 0x77778888u);
    CHECK(pk.checksum_ok);
    gen3_save_free(sv);
    free(sv);
    free(b);
    char hl[700];
    snprintf(hl, sizeof hl, "%s/home/history.log", root);
    uint8_t *log; size_t ln;
    CHECK_EQ(pk_read_file(hl, &log, &ln, 1 << 20), 0);
    CHECK(memmem(log, ln, " trade ", 7) != NULL);
    free(log);
    home_close(&h);
}

int main(void) {
    RUN(t_table);
    RUN(t_pk3);
    RUN(t_legacy);
    RUN(t_home_roundtrip);
    return t_report("test_trade");
}
