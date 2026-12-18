/* Adventure Journal: save digests, diffs, journal file, pending launch
 * records and automatic save history. Synthetic saves only. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "core/gen1.h"
#include "core/gen1_synth.h"
#include "core/gen3.h"
#include "core/gen3_synth.h"
#include "core/journal.h"
#include "core/util.h"
#include "core/vault.h"
#include "testlib.h"

static void fix_gen1(uint8_t *img) {
    img[GEN1_OFF_CHECKSUM] = gen1_checksum(img + GEN1_OFF_PLAYER_NAME, GEN1_OFF_CHECKSUM - GEN1_OFF_PLAYER_NAME);
}

static void gen1_set_dex(uint8_t *img, int n) {
    img[GEN1_OFF_MAIN + GEN1_MAIN_DEX_OWNED + (n - 1) / 8] |= (uint8_t)(1 << ((n - 1) % 8));
}

/* before: Bulbasaur Lv5 in the party, Rattata Lv3 boxed, 1h02m played, no badges.
 * after:  Ivysaur Lv16 (same Pokémon), Pidgey Lv4 new, Rattata gone, 2 badges, 2h00m. */
static void make_pair(uint8_t *before, uint8_t *after) {
    gen1_synth_save_t cfg = {.trainer = "ASH", .tid = 4242, .cur_box = 0, .boxes_initialized = true};
    gen1_synth_mon_t bulba = {.species = 1, .level = 5, .dv_atk = 9, .dv_def = 8, .dv_spe = 7, .dv_spc = 6, .moves = {33}};
    gen1_synth_mon_t rattata = {.species = 19, .level = 3, .dv_atk = 1, .dv_def = 2, .dv_spe = 3, .dv_spc = 4, .moves = {33}};
    static gen1_synth_mon_t boxes[GEN1_BOXES * 20];
    static bool occ[GEN1_BOXES * 20];
    memset(boxes, 0, sizeof boxes);
    memset(occ, 0, sizeof occ);
    boxes[0] = rattata; occ[0] = true;
    gen1_synth_save(&cfg, &bulba, 1, boxes, occ, before);
    before[GEN1_OFF_MAIN + GEN1_MAIN_PLAY_TIME] = 1;
    before[GEN1_OFF_MAIN + GEN1_MAIN_PLAY_TIME + 2] = 2;
    before[GEN1_OFF_MAIN + GEN1_MAIN_PLAY_TIME + 3] = 0;
    before[GEN1_OFF_MAIN + GEN1_MAIN_BADGES] = 0;
    gen1_set_dex(before, 1);
    gen1_set_dex(before, 19);
    fix_gen1(before);

    gen1_synth_mon_t ivy = bulba;
    ivy.species = 2; ivy.level = 16;
    gen1_synth_mon_t pidgey = {.species = 16, .level = 4, .dv_atk = 15, .dv_def = 14, .dv_spe = 13, .dv_spc = 12, .moves = {33}};
    memset(occ, 0, sizeof occ);
    boxes[0] = pidgey; occ[0] = true;
    gen1_synth_save(&cfg, &ivy, 1, boxes, occ, after);
    after[GEN1_OFF_MAIN + GEN1_MAIN_PLAY_TIME] = 2;
    after[GEN1_OFF_MAIN + GEN1_MAIN_PLAY_TIME + 2] = 0;
    after[GEN1_OFF_MAIN + GEN1_MAIN_PLAY_TIME + 3] = 0;
    after[GEN1_OFF_MAIN + GEN1_MAIN_BADGES] = 0x03;
    gen1_set_dex(after, 1); gen1_set_dex(after, 2); gen1_set_dex(after, 16); gen1_set_dex(after, 19);
    fix_gen1(after);
}

static int find(const jev_t *ev, int n, int type, int a) {
    for (int i = 0; i < n; i++) if (ev[i].type == type && (a < 0 || ev[i].a == a)) return i;
    return -1;
}

static void t_digest_diff(void) {
    uint8_t *b = calloc(1, GEN1_SAVE_SIZE), *a = calloc(1, GEN1_SAVE_SIZE);
    make_pair(b, a);
    save_digest_t *d1 = calloc(1, sizeof *d1), *d2 = calloc(1, sizeof *d2);
    char err[128];
    CHECK_EQ(digest_from_image(d1, b, GEN1_SAVE_SIZE, 1, 0, err, sizeof err), 0);
    CHECK_EQ(digest_from_image(d2, a, GEN1_SAVE_SIZE, 1, 0, err, sizeof err), 0);
    CHECK_EQ(d1->gen, 1);
    CHECK_STR(d1->trainer, "ASH");
    CHECK_EQ(d1->play_secs, 3600 + 120);
    CHECK_EQ(d1->nmons, 2);
    CHECK_EQ(d1->badges, 0);
    CHECK_EQ(d2->badges, 2);
    jev_t ev[24];
    int n = digest_diff(d1, d2, ev, 24);
    CHECK(find(ev, n, JEV_PLAYTIME, -1) >= 0);
    int i = find(ev, n, JEV_BADGES, -1);
    CHECK(i >= 0 && ev[i].a == 2 && ev[i].b == 2);
    i = find(ev, n, JEV_NEW_MON, 16);
    CHECK(i >= 0 && ev[i].b == 4);
    i = find(ev, n, JEV_EVOLVED, 1);
    CHECK(i >= 0 && ev[i].b == 2);
    i = find(ev, n, JEV_LEVEL_UP, 2);
    CHECK(i >= 0 && ev[i].b == 5 && ev[i].c == 16);
    CHECK(find(ev, n, JEV_DEX_NEW, 2) >= 0);
    CHECK(find(ev, n, JEV_DEX_NEW, 16) >= 0);
    CHECK(find(ev, n, JEV_DEX_NEW, 1) < 0);
    i = find(ev, n, JEV_LEFT, 19);
    CHECK(i >= 0 && ev[i].b == 3);
    CHECK(find(ev, n, JEV_NEW_GAME, -1) < 0);
    /* no change → no events */
    CHECK_EQ(digest_diff(d1, d1, ev, 24), 0);
    /* different trainer → "new game" only */
    save_digest_t *d3 = calloc(1, sizeof *d3);
    *d3 = *d2;
    snprintf(d3->trainer, sizeof d3->trainer, "RED");
    n = digest_diff(d1, d3, ev, 24);
    CHECK_EQ(n, 1);
    CHECK_EQ(ev[0].type, JEV_NEW_GAME);
    /* invalid image → no digest */
    memset(b + GEN1_OFF_CHECKSUM, b[GEN1_OFF_CHECKSUM] ^ 0xFF, 1);
    CHECK(digest_from_image(d1, b, GEN1_SAVE_SIZE, 1, 0, err, sizeof err) != 0);
    CHECK_EQ(d1->gen, 0);
    free(d1); free(d2); free(d3); free(a); free(b);
}

static void t_gen3_digest(void) {
    static uint8_t boxes[2][GEN3_PK3_BOX_SIZE];
    bool occ[2] = {true, true};
    gen3_synth_mon_t m1 = {.national = 252, .level = 10, .pid = 0x11112222, .moves = {1}};
    gen3_synth_mon_t m2 = {.national = 25, .level = 33, .pid = 0x33334444, .moves = {1}};
    gen3_synth_pk3(&m1, 100, 200, boxes[0]);
    gen3_synth_pk3(&m2, 100, 200, boxes[1]);
    gen3_synth_save_t cfg = {.game = GEN3_GAME_E, .trainer = "MAY", .tid = 100, .sid = 200, .counter = 5};
    uint8_t *img = calloc(1, GEN3_SAVE_SIZE);
    gen3_synth_save(&cfg, (const uint8_t (*)[GEN3_PK3_BOX_SIZE])boxes, occ, 2, img);
    save_digest_t *d = calloc(1, sizeof *d);
    char err[128];
    CHECK_EQ(digest_from_image(d, img, GEN3_SAVE_SIZE, 3, GEN3_GAME_E, err, sizeof err), 0);
    CHECK_EQ(d->gen, 3);
    CHECK_STR(d->trainer, "MAY");
    CHECK_EQ(d->nmons, 2);
    CHECK_EQ(d->badges, -1);
    int seen252 = 0, seen25 = 0;
    for (int i = 0; i < d->nmons; i++) {
        if (d->mons[i].species == 252 && d->mons[i].level == 10) seen252++;
        if (d->mons[i].species == 25 && d->mons[i].level == 33) seen25++;
    }
    CHECK_EQ(seen252, 1);
    CHECK_EQ(seen25, 1);
    free(d); free(img);
}

static void t_journal_file(void) {
    char root[] = "/tmp/pokeos-journal-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    journal_session_t s[4];
    CHECK_EQ(journal_read(root, s, 4), 0);
    for (int k = 0; k < 6; k++) {
        jev_t ev[2] = {{JEV_PLAYTIME, (uint16_t)(10 + k), 0, 0}, {JEV_NEW_MON, 25, (uint16_t)k, 0}};
        char t[32];
        snprintf(t, sizeof t, "Game %d", k);
        CHECK_EQ(journal_append(root, 1000 + k, t, ev, 2), 0);
    }
    int n = journal_read(root, s, 4);
    CHECK_EQ(n, 4);
    CHECK_STR(s[0].title, "Game 5");
    CHECK_EQ(s[0].when, 1005);
    CHECK_STR(s[3].title, "Game 2");
    CHECK_EQ(s[0].nev, 2);
    CHECK_EQ(s[0].ev[0].a, 15);
    CHECK_EQ(s[3].ev[1].b, 2);
    char cmd[300];
    snprintf(cmd, sizeof cmd, "rm -rf %s", root);
    CHECK_EQ(system(cmd), 0);
}

static void t_begin_finish(void) {
    char root[] = "/tmp/pokeos-journal-XXXXXX";
    CHECK(mkdtemp(root) != NULL);
    char save[600];
    snprintf(save, sizeof save, "%s/red.sav", root);
    uint8_t *b = calloc(1, GEN1_SAVE_SIZE), *a = calloc(1, GEN1_SAVE_SIZE);
    make_pair(b, a);
    CHECK_EQ(pk_write_file_atomic(save, b, GEN1_SAVE_SIZE), 0);
    char title[64];
    /* no pending record: nothing happens */
    CHECK_EQ(journal_finish(root, 50, title, sizeof title), 0);
    CHECK_EQ(journal_begin(root, "/roms/red.gb", save, "Pokémon Red", 1, 0), 0);
    vault_entry_t e[8];
    CHECK_EQ(vault_list(root, "red.sav", e, 8), 1);          /* pre-launch backup */
    CHECK_EQ(pk_write_file_atomic(save, a, GEN1_SAVE_SIZE), 0);   /* "played" */
    int n = journal_finish(root, 2000, title, sizeof title);
    CHECK(n >= 5);
    CHECK_STR(title, "Pokémon Red");
    CHECK_EQ(vault_list(root, "red.sav", e, 8), 2);          /* post-play backup */
    journal_session_t s[2];
    CHECK_EQ(journal_read(root, s, 2), 1);
    CHECK_EQ(s[0].when, 2000);
    CHECK_STR(s[0].title, "Pokémon Red");
    int pt = -1;
    for (int i = 0; i < s[0].nev; i++) if (s[0].ev[i].type == JEV_PLAYTIME) pt = i;
    CHECK(pt >= 0 && s[0].ev[pt].a == 58 && s[0].ev[pt].b == 0);   /* 1h02m -> 2h00m */
    /* pending record is consumed */
    CHECK_EQ(journal_finish(root, 3000, title, sizeof title), 0);
    /* launch without playing: no entry, no duplicate backup */
    CHECK_EQ(journal_begin(root, "/roms/red.gb", save, "Pokémon Red", 1, 0), 0);
    CHECK_EQ(journal_finish(root, 4000, title, sizeof title), 0);
    CHECK_EQ(vault_list(root, "red.sav", e, 8), 2);
    CHECK_EQ(journal_read(root, s, 2), 1);
    /* game without a save yet: journal_begin works, first save is backed up after */
    char save2[600];
    snprintf(save2, sizeof save2, "%s/blue.sav", root);
    CHECK_EQ(journal_begin(root, "/roms/blue.gb", save2, "Pokémon Blue", 1, 0), 0);
    CHECK_EQ(pk_write_file_atomic(save2, a, GEN1_SAVE_SIZE), 0);
    n = journal_finish(root, 5000, title, sizeof title);
    CHECK_EQ(n, 1);                                           /* "new adventure" */
    CHECK_EQ(vault_list(root, "blue.sav", e, 8), 1);
    /* a corrupted pending record is discarded */
    char pend[700];
    snprintf(pend, sizeof pend, "%s/journal/pending.bin", root);
    CHECK_EQ(pk_write_file_atomic(pend, "junk", 4), 0);
    CHECK_EQ(journal_finish(root, 6000, title, sizeof title), -1);
    CHECK(!pk_file_exists(pend));
    char cmd[300];
    snprintf(cmd, sizeof cmd, "rm -rf %s", root);
    CHECK_EQ(system(cmd), 0);
    free(a); free(b);
}

int main(void) {
    RUN(t_digest_diff);
    RUN(t_gen3_digest);
    RUN(t_journal_file);
    RUN(t_begin_finish);
    return t_report("test_journal");
}
