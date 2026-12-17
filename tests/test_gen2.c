#include <stdlib.h>
#include <string.h>

#include "core/gen2.h"
#include "core/gen2_synth.h"
#include "core/util.h"
#include "data/gen2_data.h"
#include "testlib.h"

static gen2_synth_mon_t boxes[GEN2_BOXES * GEN2_BOX_SLOTS];
static bool occ[GEN2_BOXES * GEN2_BOX_SLOTS];
static const gen2_synth_mon_t party[] = {
    {155, 5, 15, 14, 13, 12, NULL, 0, {33, 43, 0, 0}, false},          /* Cyndaquil */
    {25, 22, 10, 10, 10, 10, "SPARKY", 0x92, {84, 45, 86, 0}, false},  /* shiny Pikachu, Leftovers? */
    {201, 10, 0, 0, 0, 0, NULL, 0, {237, 0, 0, 0}, false},             /* Unown A */
    {175, 5, 3, 3, 3, 3, NULL, 0, {0}, true},                          /* Togepi egg */
};

static void fill_boxes(void) {
    memset(occ, 0, sizeof occ);
    gen2_synth_mon_t b0 = {152, 7, 8, 8, 8, 8, NULL, 0, {33, 45, 0, 0}, false};   /* Chikorita */
    gen2_synth_mon_t b1 = {158, 9, 1, 2, 3, 4, "CROCO", 0, {10, 43, 0, 0}, false};/* Totodile */
    gen2_synth_mon_t b2 = {249, 45, 15, 15, 15, 15, NULL, 0, {16, 0, 0, 0}, false};/* Lugia */
    gen2_synth_mon_t b3 = {150, 70, 15, 15, 15, 15, NULL, 0, {94, 0, 0, 0}, false};/* Mewtwo */
    boxes[0] = b0; occ[0] = true;
    boxes[1] = b1; occ[1] = true;
    boxes[3 * GEN2_BOX_SLOTS + 0] = b2; occ[3 * GEN2_BOX_SLOTS + 0] = true;
    boxes[13 * GEN2_BOX_SLOTS + 19] = b3; occ[13 * GEN2_BOX_SLOTS + 19] = true;
}

static void make(gen2_game_t g, uint8_t cur_box, bool backup, bool corrupt, uint8_t *out) {
    gen2_synth_save_t cfg = {g, "GOLD", 4321, 1, cur_box, backup, corrupt};
    gen2_synth_save(&cfg, party, (int)PK_ARRAY_LEN(party), boxes, occ, out);
}

static void t_layout(void) {
    for (int gi = 1; gi <= 2; gi++) {
        const gen2_layout_t *L = gen2_layout((gen2_game_t)gi);
        CHECK(L != NULL);
        /* backup pieces exactly tile the logical game data */
        int total = 0;
        for (int i = 0; i < L->backup_pieces; i++) total += L->backup[i].len;
        CHECK_EQ(total, L->data_len);
        uint8_t cover[0xD60] = {0};
        for (int i = 0; i < L->backup_pieces; i++)
            for (int k = 0; k < L->backup[i].len; k++) cover[L->backup[i].data_off + k]++;
        int ok = 1;
        for (int k = 0; k < L->data_len; k++) ok &= cover[k] == 1;
        CHECK(ok);
        CHECK(L->main_data + L->data_len <= L->main_checksum);
    }
    /* well-known file offsets (party / dex) */
    CHECK_EQ(gen2_layout(GEN2_GAME_GS)->main_data + gen2_layout(GEN2_GAME_GS)->pokemon_data, 0x288A);
    CHECK_EQ(gen2_layout(GEN2_GAME_C)->main_data + gen2_layout(GEN2_GAME_C)->pokemon_data, 0x2865);
    CHECK_EQ(gen2_box_file_offset(0), 0x4000);
    CHECK_EQ(gen2_box_file_offset(6), 0x59E0);
    CHECK_EQ(gen2_box_file_offset(7), 0x6000);
    CHECK_EQ(gen2_box_file_offset(13), 0x79E0);
}

static void t_text(void) {
    uint8_t buf[11];
    CHECK_EQ(gen2_encode_text("GOLD", buf, 11), 4);
    CHECK_EQ(buf[0], 0x86);
    CHECK_EQ(buf[4], 0x50);
    CHECK_EQ(buf[10], 0x50);
    char out[64];
    gen2_decode_text(buf, 11, out, sizeof out);
    CHECK_STR(out, "GOLD");
    CHECK_EQ(gen2_encode_text("Mr.Mime ♂", buf, 11), 9);
    gen2_decode_text(buf, 11, out, sizeof out);
    CHECK_STR(out, "Mr.Mime ♂");
    CHECK_EQ(gen2_encode_text("ポケ", buf, 11), -1);
    uint8_t odd[3] = {0x54, 0x01, 0x50};
    gen2_decode_text(odd, 3, out, sizeof out);
    CHECK_STR(out, "POKé?");
    CHECK_STR(gen2_item_name[146], "Leftovers");
    CHECK_STR(gen2_item_name[173], "Berry");
    CHECK_STR(gen2_item_name[191], "TM01");
    CHECK_STR(gen2_item_name[196], "TM05");
    CHECK(gen2_item_name[195] == NULL);
    CHECK(gen2_item_name[0] == NULL);
}

static void t_mon_rules(void) {
    gen2_pk2_t p;
    memset(&p, 0, sizeof p);
    p.species = 150; p.level = 100;
    for (int i = 1; i < 5; i++) p.dv[i] = 15;
    p.dv[0] = 15;
    for (int i = 0; i < 5; i++) p.stat_exp[i] = 65535;
    CHECK_EQ(gen2_calc_stat(&p, 0), 415);    /* max Mewtwo HP */
    CHECK_EQ(gen2_calc_stat(&p, 1), 318);    /* max Mewtwo Attack */
    CHECK_EQ(gen2_calc_stat(&p, 4), 406);    /* Special Attack (base 154) */
    CHECK_EQ(gen2_calc_stat(&p, 5), 278);    /* Special Defense (base 90) */

    uint8_t raw[GEN2_MON_PARTY_SIZE] = {0};
    raw[0] = 25; raw[31] = 5;
    raw[21] = 0xAA; raw[22] = 0xAA;            /* all DVs 10 -> shiny */
    gen2_pk2_parse(raw, false, NULL, NULL, GEN2_GAME_GS, &p);
    CHECK(p.shiny);
    CHECK_EQ(p.dv[0], 0);
    raw[21] = 0x1A;                            /* atk 1 -> not shiny */
    gen2_pk2_parse(raw, false, NULL, NULL, GEN2_GAME_GS, &p);
    CHECK(!p.shiny);
    /* gender: Pikachu 50% (ratio 127): b = atk<<4|spe; male iff 127 < b */
    raw[21] = 0x70; raw[22] = 0xF0;            /* b = 0x7F -> female */
    gen2_pk2_parse(raw, false, NULL, NULL, GEN2_GAME_GS, &p);
    CHECK_EQ(p.gender, 1);
    raw[21] = 0x80; raw[22] = 0x00;            /* b = 0x80 -> male */
    gen2_pk2_parse(raw, false, NULL, NULL, GEN2_GAME_GS, &p);
    CHECK_EQ(p.gender, 0);
    raw[0] = 81;                               /* Magnemite: genderless */
    gen2_pk2_parse(raw, false, NULL, NULL, GEN2_GAME_GS, &p);
    CHECK_EQ(p.gender, 2);
    raw[0] = 201; raw[21] = 0x00; raw[22] = 0x00;
    gen2_pk2_parse(raw, false, NULL, NULL, GEN2_GAME_GS, &p);
    CHECK_EQ(p.unown_letter, 'A');
    raw[21] = 0xFF; raw[22] = 0xFF;
    gen2_pk2_parse(raw, false, NULL, NULL, GEN2_GAME_GS, &p);
    CHECK_EQ(p.unown_letter, 'Z');
    /* Crystal caught data */
    raw[29] = (uint8_t)(2 << 6 | 7); raw[30] = (uint8_t)(0x80 | 33);
    gen2_pk2_parse(raw, false, NULL, NULL, GEN2_GAME_C, &p);
    CHECK_EQ(p.caught_time, 2);
    CHECK_EQ(p.caught_level, 7);
    CHECK_EQ(p.ot_gender, 1);
    CHECK_EQ(p.caught_location, 33);
    gen2_pk2_parse(raw, false, NULL, NULL, GEN2_GAME_GS, &p);
    CHECK_EQ(p.caught_level, 0);
}

static void check_loaded(const gen2_save_t *sv, gen2_game_t g, uint8_t cur_box) {
    char s[64];
    CHECK_EQ(sv->game, g);
    gen2_trainer_name(sv, s, sizeof s);
    CHECK_STR(s, "GOLD");
    CHECK_EQ(sv->tid, 4321);
    CHECK_EQ(sv->play_hours, 12);
    CHECK_EQ(sv->play_minutes, 34);
    CHECK_EQ(sv->play_seconds, 56);
    CHECK_EQ(sv->money, 3000);
    CHECK_EQ(sv->johto_badges, 7);
    CHECK_EQ(sv->cur_box, cur_box);
    CHECK_EQ(sv->gender, g == GEN2_GAME_C ? 1 : 0);
    CHECK_EQ(sv->party_count, 4);
    CHECK_EQ(sv->party[0].species, 155);
    gen2_pk2_nickname(&sv->party[0], s, sizeof s);
    CHECK_STR(s, "CYNDAQUIL");
    gen2_pk2_ot_name(&sv->party[0], s, sizeof s);
    CHECK_STR(s, "SYNTH");
    CHECK_EQ(sv->party[0].level, 5);
    CHECK_EQ(sv->party[0].otid, 4321);
    CHECK_EQ(sv->party[0].moves[1], 43);
    CHECK_EQ(sv->party[0].max_hp, gen2_calc_stat(&sv->party[0], 0));
    CHECK_EQ(sv->party[0].stats[3], gen2_calc_stat(&sv->party[0], 4));
    CHECK(sv->party[1].shiny);
    gen2_pk2_nickname(&sv->party[1], s, sizeof s);
    CHECK_STR(s, "SPARKY");
    CHECK_EQ(sv->party[1].item, 0x92);
    CHECK_EQ(sv->party[2].unown_letter, 'A');
    CHECK(sv->party[3].is_egg);
    CHECK_EQ(sv->party[3].species, 175);
    CHECK(sv->boxes[0].valid);
    CHECK_EQ(sv->boxes[0].count, 2);
    CHECK_EQ(sv->boxes[0].mons[1].species, 158);
    gen2_pk2_nickname(&sv->boxes[0].mons[1], s, sizeof s);
    CHECK_STR(s, "CROCO");
    CHECK_EQ(sv->boxes[3].count, 1);
    CHECK_EQ(sv->boxes[3].mons[0].species, 249);
    CHECK_EQ(sv->boxes[3].mons[0].level, 45);
    CHECK_EQ(sv->boxes[13].count, 1);
    CHECK_EQ(sv->boxes[13].mons[0].species, 150);
    CHECK_EQ(sv->boxes[5].count, 0);
    CHECK(sv->boxes[5].valid);
    gen2_box_name(sv, 13, s, sizeof s);
    CHECK_STR(s, "BOX14");
    /* dex: 3 party species (egg excluded) + 4 box species; seen adds Pidgey */
    CHECK_EQ(sv->dex_owned_count, 7);
    CHECK_EQ(sv->dex_seen_count, 8);
    CHECK(gen2_dex_has(sv->dex_caught, 249));
    CHECK(!gen2_dex_has(sv->dex_caught, 175));
    CHECK(gen2_dex_has(sv->dex_seen, 16));
    CHECK(!gen2_dex_has(sv->dex_caught, 16));
}

static uint8_t img[GEN2_SAVE_SIZE + 0x30];

static void t_load(void) {
    gen2_save_t *sv = malloc(sizeof *sv);
    char err[160];
    for (int gi = 1; gi <= 2; gi++) {
        gen2_game_t g = (gen2_game_t)gi;
        make(g, 0, true, false, img);
        CHECK_EQ(gen2_save_load(sv, img, GEN2_SAVE_SIZE, GEN2_GAME_UNKNOWN, err, sizeof err), 0);
        check_loaded(sv, g, 0);
        CHECK(!sv->active_box_differs);
        /* The game loads the current box from its bank slot (pret
         * TryLoadSaveFile -> LoadBox), so unsaved changes in the active copy
         * are ignored. */
        {
            const gen2_layout_t *L = gen2_layout(g);
            img[L->active_box] = 0;   /* active copy claims an empty box */
            img[L->active_box + 1] = 0xFF;
            CHECK_EQ(gen2_save_load(sv, img, GEN2_SAVE_SIZE, g, err, sizeof err), 0);
            check_loaded(sv, g, 0);
            CHECK(sv->active_box_differs);
            make(g, 0, true, false, img);
        }
        CHECK(!sv->used_backup);
        CHECK_EQ(gen2_save_load(sv, img, GEN2_SAVE_SIZE, g, err, sizeof err), 0);
        /* wrong hint: the other layout is not accepted */
        gen2_game_t other = g == GEN2_GAME_GS ? GEN2_GAME_C : GEN2_GAME_GS;
        CHECK_EQ(gen2_save_load(sv, img, GEN2_SAVE_SIZE, other, err, sizeof err), -1);
        /* current box 3 */
        make(g, 3, false, false, img);
        CHECK_EQ(gen2_save_load(sv, img, GEN2_SAVE_SIZE, g, err, sizeof err), 0);
        check_loaded(sv, g, 3);
        /* RTC footer appended by some emulators */
        CHECK_EQ(gen2_save_load(sv, img, sizeof img, g, err, sizeof err), 0);
        CHECK_EQ(gen2_save_load(sv, img, 0x2000, g, err, sizeof err), -1);
        /* main corrupt -> backup used */
        make(g, 0, true, true, img);
        CHECK_EQ(gen2_save_load(sv, img, GEN2_SAVE_SIZE, g, err, sizeof err), 0);
        CHECK(sv->used_backup);
        check_loaded(sv, g, 0);
        /* main corrupt, no backup -> rejected */
        make(g, 0, false, true, img);
        CHECK_EQ(gen2_save_load(sv, img, GEN2_SAVE_SIZE, g, err, sizeof err), -1);
        CHECK(strstr(err, "No valid") != NULL);
        /* broken species list in a box -> that box invalid, save still loads */
        make(g, 0, false, false, img);
        img[gen2_box_file_offset(3) + 2] = 0x07;   /* terminator overwritten */
        CHECK_EQ(gen2_save_load(sv, img, GEN2_SAVE_SIZE, g, err, sizeof err), 0);
        CHECK(!sv->boxes[3].valid);
        CHECK_EQ(sv->boxes[3].count, 0);
        CHECK(sv->boxes[0].valid);
    }
    /* an all-0xFF / all-zero SRAM (new game) is rejected */
    memset(img, 0xFF, sizeof img);
    CHECK_EQ(gen2_save_load(sv, img, GEN2_SAVE_SIZE, GEN2_GAME_UNKNOWN, err, sizeof err), -1);
    memset(img, 0, sizeof img);
    CHECK_EQ(gen2_save_load(sv, img, GEN2_SAVE_SIZE, GEN2_GAME_UNKNOWN, err, sizeof err), -1);
    free(sv);
}

static void t_fuzz(void) {
    gen2_save_t *sv = malloc(sizeof *sv);
    char err[160];
    uint32_t seed = 0x2BAD5EED;
    int loaded = 0;
    for (int it = 0; it < 400; it++) {
        gen2_game_t g = (it & 1) ? GEN2_GAME_C : GEN2_GAME_GS;
        make(g, (uint8_t)(it % 14), it & 2, false, img);
        for (int k = 0; k < 1 + it % 40; k++) {
            seed = seed * 1103515245u + 12345u;
            img[(seed >> 8) % GEN2_SAVE_SIZE] ^= (uint8_t)(1u << ((seed >> 4) & 7));
        }
        if (gen2_save_load(sv, img, GEN2_SAVE_SIZE, GEN2_GAME_UNKNOWN, err, sizeof err) == 0) {
            loaded++;
            CHECK(sv->party_count <= 6);
            for (int b = 0; b < GEN2_BOXES; b++) CHECK(sv->boxes[b].count <= 20);
            char s[64];
            gen2_trainer_name(sv, s, sizeof s);
        }
    }
    CHECK(loaded > 0);
    free(sv);
}


int main(void) {
    fill_boxes();
    RUN(t_layout);
    RUN(t_text);
    RUN(t_mon_rules);
    RUN(t_load);
    RUN(t_fuzz);
    return t_report("test_gen2");
}
