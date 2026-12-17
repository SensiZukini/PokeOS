#include <stdlib.h>
#include <string.h>

#include "core/gen1.h"
#include "core/gen1_synth.h"
#include "core/util.h"
#include "data/gen1_data.h"
#include "testlib.h"

static gen1_synth_mon_t boxes[GEN1_BOXES * GEN1_BOX_SLOTS];
static bool occ[GEN1_BOXES * GEN1_BOX_SLOTS];
static const gen1_synth_mon_t party[] = {
    {6, 36, 15, 14, 13, 12, 0, NULL, {52, 10, 0, 0}},        /* Charizard */
    {25, 22, 10, 9, 8, 7, 1000, "SPARKY", {84, 45, 86, 0}},  /* Pikachu */
    {150, 100, 15, 15, 15, 15, 65535, NULL, {94, 0, 0, 0}},  /* Mewtwo max */
};

static void fill_boxes(void) {
    memset(occ, 0, sizeof occ);
    gen1_synth_mon_t b0 = {1, 5, 8, 8, 8, 8, 0, NULL, {33, 45, 0, 0}};      /* Bulbasaur */
    gen1_synth_mon_t b1 = {7, 9, 1, 2, 3, 4, 0, "SHELLY", {33, 39, 0, 0}};  /* Squirtle */
    gen1_synth_mon_t b2 = {151, 50, 15, 15, 15, 15, 65535, NULL, {1, 0, 0, 0}}; /* Mew */
    gen1_synth_mon_t b3 = {143, 30, 0, 0, 0, 0, 0, NULL, {29, 0, 0, 0}};    /* Snorlax */
    boxes[0] = b0; occ[0] = true;
    boxes[1] = b1; occ[1] = true;
    boxes[4 * GEN1_BOX_SLOTS + 0] = b2; occ[4 * GEN1_BOX_SLOTS + 0] = true;
    boxes[11 * GEN1_BOX_SLOTS + 19] = b3; occ[11 * GEN1_BOX_SLOTS + 19] = true;
}

static void make2(uint8_t cur_box, bool init, bool corrupt, bool corrupt_list, uint8_t *out) {
    gen1_synth_save_t cfg = {"RED", 0xBEEF, cur_box, init, corrupt, corrupt_list};
    gen1_synth_save(&cfg, party, (int)PK_ARRAY_LEN(party), boxes, occ, out);
}
static void make(uint8_t cur_box, bool init, bool corrupt, uint8_t *out) {
    gen1_synth_save_t cfg = {"RED", 0xBEEF, cur_box, init, corrupt, false};
    gen1_synth_save(&cfg, party, (int)PK_ARRAY_LEN(party), boxes, occ, out);
}

static void t_tables(void) {
    CHECK_EQ(gen1_internal_to_dex(0x99), 1);     /* Bulbasaur */
    CHECK_EQ(gen1_internal_to_dex(0x54), 25);    /* Pikachu */
    CHECK_EQ(gen1_internal_to_dex(0x83), 150);   /* Mewtwo */
    CHECK_EQ(gen1_internal_to_dex(0x15), 151);   /* Mew */
    CHECK_EQ(gen1_internal_to_dex(0x01), 112);   /* Rhydon */
    CHECK_EQ(gen1_internal_to_dex(0x1F), 0);     /* MissingNo. */
    CHECK_EQ(gen1_internal_to_dex(0), 0);
    CHECK_EQ(gen1_internal_to_dex(191), 0);
    int seen[152] = {0};
    for (int i = 1; i <= GEN1_NUM_INTERNAL; i++) seen[gen1_internal_to_national[i]]++;
    int ok = 1;
    for (int n = 1; n <= 151; n++) {
        if (seen[n] != 1) ok = 0;
        if (gen1_internal_to_dex(gen1_dex_to_internal(n)) != n) ok = 0;
    }
    CHECK(ok);
    CHECK_EQ(gen1_species[150].base[4], 154);  /* Mewtwo Special */
    CHECK_EQ(gen1_species[1].types[0], 12);    /* grass */
    CHECK_EQ(gen1_species[1].types[1], 3);     /* poison */
    CHECK_EQ(gen1_type_to_gen3(0x14), 10);
    CHECK_EQ(gen1_type_to_gen3(7), 6);
    CHECK_EQ(gen1_type_to_gen3(0x09), 9);
    CHECK_EQ(gen1_box_file_offset(0), 0x4000);
    CHECK_EQ(gen1_box_file_offset(5), 0x4000 + 5 * 0x462);
    CHECK_EQ(gen1_box_file_offset(6), 0x6000);
    CHECK(gen1_box_file_offset(11) + GEN1_BOX_SIZE <= 0x6000 + GEN1_BANK_ALL_SUM);
    CHECK_EQ(GEN1_OFF_CUR_BOX + GEN1_BOX_SIZE, 0x3522);  /* data ends right before checksum */
    char b[16];
    gen1_box_name(0, b, sizeof b); CHECK_STR(b, "BOX 1");
    gen1_box_name(11, b, sizeof b); CHECK_STR(b, "BOX12");
    uint8_t z[3] = {0, 0, 0};
    CHECK_EQ(gen1_checksum(z, 3), 0xFF);
}

static void t_load(void) {
    uint8_t *img = malloc(GEN1_SAVE_SIZE);
    gen1_save_t *sv = malloc(sizeof *sv);
    char err[160], s[32];
    for (int cur = 0; cur < GEN1_BOXES; cur += 4) {
        make((uint8_t)cur, true, false, img);
        CHECK_EQ(gen1_save_load(sv, img, GEN1_SAVE_SIZE, err, sizeof err), 0);
        gen1_trainer_name(sv, s, sizeof s); CHECK_STR(s, "RED");
        CHECK_EQ(sv->tid, 0xBEEF);
        CHECK_EQ(sv->money, 12345);
        CHECK_EQ(sv->badges, 0x0F);
        CHECK_EQ(sv->cur_box, cur);
        CHECK(sv->boxes_initialized);
        CHECK_EQ(sv->play_hours, 21); CHECK_EQ(sv->play_minutes, 43); CHECK_EQ(sv->play_seconds, 5);
        CHECK_EQ(sv->party_count, 3);
        CHECK_EQ(sv->party[0].species, 6);
        CHECK_EQ(sv->party[0].level, 36);
        CHECK_EQ(sv->party[0].type1, 0x14);   /* fire */
        CHECK_EQ(sv->party[0].type2, 2);      /* flying */
        gen1_pk1_nickname(&sv->party[1], s, sizeof s); CHECK_STR(s, "SPARKY");
        gen1_pk1_ot_name(&sv->party[1], s, sizeof s); CHECK_STR(s, "SYNTH");
        gen1_pk1_nickname(&sv->party[0], s, sizeof s); CHECK_STR(s, "CHARIZARD");
        CHECK_EQ(sv->party[1].dv[0], 0 << 3 | 1 << 2 | 0 << 1 | 1);  /* 10 9 8 7 -> 0101 */
        const gen1_pk1_t *mt = &sv->party[2];
        CHECK_EQ(mt->max_hp, 415);
        CHECK_EQ(mt->stats[0], 318);
        CHECK_EQ(mt->stats[2], 358);
        CHECK_EQ(mt->stats[3], 406);
        for (int st = 0; st < 5; st++) CHECK_EQ(gen1_calc_stat(mt, st), st == 0 ? mt->max_hp : mt->stats[st - 1]);
        CHECK_EQ(sv->boxes[0].count, 2);
        CHECK(sv->boxes[0].valid);
        CHECK_EQ(sv->boxes[0].mons[0].species, 1);
        CHECK_EQ(sv->boxes[0].mons[0].level, 5);
        CHECK(!sv->boxes[0].mons[0].in_party);
        gen1_pk1_nickname(&sv->boxes[0].mons[1], s, sizeof s); CHECK_STR(s, "SHELLY");
        CHECK_EQ(sv->boxes[4].count, 1);
        const gen1_pk1_t *mew = &sv->boxes[4].mons[0];
        CHECK_EQ(mew->species, 151);
        CHECK_EQ(gen1_calc_stat(mew, 0), (100 * 2 + 30 + 63) * 50 / 100 + 60);
        CHECK_EQ(sv->boxes[11].count, 1);
        CHECK_EQ(sv->boxes[11].mons[0].species, 143);
        int total = 0;
        for (int b = 0; b < GEN1_BOXES; b++) { CHECK(sv->boxes[b].valid); total += sv->boxes[b].count; }
        CHECK_EQ(total, 4);
        CHECK(gen1_dex_has(sv->dex_owned, 151));
        CHECK(!gen1_dex_has(sv->dex_owned, 16));
        CHECK(gen1_dex_has(sv->dex_seen, 16));
        CHECK_EQ(sv->dex_owned_count, 7);
        CHECK_EQ(sv->dex_seen_count, 8);
    }
    /* banks never initialised: only the current box holds Pokémon */
    make(0, false, false, img);
    CHECK_EQ(gen1_save_load(sv, img, GEN1_SAVE_SIZE, err, sizeof err), 0);
    CHECK(!sv->boxes_initialized);
    CHECK_EQ(sv->boxes[0].count, 2);
    CHECK_EQ(sv->boxes[4].count, 0);
    CHECK(sv->boxes[4].valid);
    /* stale per-box checksum (save editors; the game never checks it):
     * box still readable, mismatch only reported */
    make(0, true, true, img);
    CHECK_EQ(gen1_save_load(sv, img, GEN1_SAVE_SIZE, err, sizeof err), 0);
    CHECK(sv->boxes[1].valid);
    CHECK(!sv->boxes[1].checksum_ok);
    CHECK(sv->boxes[4].valid && sv->boxes[4].checksum_ok);
    CHECK_EQ(sv->boxes[4].count, 1);
    /* inconsistent species list: that box invalid, the rest still loads */
    make2(0, true, false, true, img);
    CHECK_EQ(gen1_save_load(sv, img, GEN1_SAVE_SIZE, err, sizeof err), 0);
    CHECK(!sv->boxes[1].valid);
    CHECK(sv->boxes[4].valid);
    CHECK_EQ(sv->boxes[4].count, 1);
    /* main checksum broken -> rejected */
    make(0, true, false, img);
    img[GEN1_OFF_PARTY + 20] ^= 1;
    CHECK_EQ(gen1_save_load(sv, img, GEN1_SAVE_SIZE, err, sizeof err), -1);
    CHECK(strstr(err, "checksum") != NULL);
    /* checksum valid but party inconsistent */
    make(0, true, false, img);
    img[GEN1_OFF_PARTY + 1] = 0x1F;   /* MissingNo. in species list */
    img[GEN1_OFF_CHECKSUM] = gen1_checksum(img + GEN1_OFF_PLAYER_NAME, GEN1_OFF_CHECKSUM - GEN1_OFF_PLAYER_NAME);
    CHECK_EQ(gen1_save_load(sv, img, GEN1_SAVE_SIZE, err, sizeof err), -1);
    CHECK(strstr(err, "party") != NULL);
    /* blank SRAM (zeros / 0xFF) and short files */
    memset(img, 0, GEN1_SAVE_SIZE);
    img[GEN1_OFF_CHECKSUM] = gen1_checksum(img + GEN1_OFF_PLAYER_NAME, GEN1_OFF_CHECKSUM - GEN1_OFF_PLAYER_NAME);
    CHECK_EQ(gen1_save_load(sv, img, GEN1_SAVE_SIZE, err, sizeof err), -1);
    memset(img, 0xFF, GEN1_SAVE_SIZE);
    CHECK_EQ(gen1_save_load(sv, img, GEN1_SAVE_SIZE, err, sizeof err), -1);
    CHECK_EQ(gen1_save_load(sv, img, 8192, err, sizeof err), -1);
    CHECK(strstr(err, "32 KiB") != NULL);
    free(img);
    free(sv);
}

/* Random mutations must never crash, and every accepted save must hold
 * only in-range species/levels. */
static void t_fuzz(void) {
    uint8_t *img = malloc(GEN1_SAVE_SIZE);
    gen1_save_t *sv = malloc(sizeof *sv);
    char err[160];
    uint32_t seed = 12345;
    int accepted = 0, bad = 0;
    for (int it = 0; it < 2000; it++) {
        make((uint8_t)(it % GEN1_BOXES), it & 1, false, img);
        int nmut = 1 + (int)(seed % 8);
        for (int k = 0; k < nmut; k++) {
            seed = seed * 1103515245u + 12345u;
            uint32_t off = (seed >> 8) % GEN1_SAVE_SIZE;
            img[off] = (uint8_t)(seed >> 3);
        }
        if (it % 3 == 0)
            img[GEN1_OFF_CHECKSUM] = gen1_checksum(img + GEN1_OFF_PLAYER_NAME, GEN1_OFF_CHECKSUM - GEN1_OFF_PLAYER_NAME);
        if (gen1_save_load(sv, img, GEN1_SAVE_SIZE, err, sizeof err) == 0) {
            accepted++;
            if (sv->party_count > 6) bad++;
            for (int i = 0; i < sv->party_count; i++)
                if (sv->party[i].species < 1 || sv->party[i].species > 151) bad++;
            for (int b = 0; b < GEN1_BOXES; b++) {
                if (sv->boxes[b].count > 20) bad++;
                for (int i = 0; i < sv->boxes[b].count; i++)
                    if (sv->boxes[b].mons[i].species < 1 || sv->boxes[b].mons[i].species > 151) bad++;
            }
        }
    }
    CHECK(accepted > 0);
    CHECK_EQ(bad, 0);
    free(img);
    free(sv);
}

int main(void) {
    fill_boxes();
    RUN(t_tables);
    RUN(t_load);
    RUN(t_fuzz);
    return t_report("test_gen1");
}
