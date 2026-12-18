/* Event unlocks: Gen III key items + flags, Crystal GS Ball bytes, written
 * through the journaled patch path. Synthetic saves only. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "core/events.h"
#include "core/gen2.h"
#include "core/gen2_synth.h"
#include "core/gen3_synth.h"
#include "core/home.h"
#include "core/util.h"
#include "core/vault.h"
#include "testlib.h"

static void write_gen3(const char *path, gen3_game_t g) {
    static uint8_t boxes[GEN3_BOXES * GEN3_BOX_SLOTS][GEN3_PK3_BOX_SIZE];
    static bool occ[GEN3_BOXES * GEN3_BOX_SLOTS];
    memset(occ, 0, sizeof occ);
    gen3_synth_mon_t m = {252, 5, 0x12345678, NULL, 0, {1, 43, 0, 0}, false};
    gen3_synth_pk3(&m, 12345, 54321, boxes[0]);
    occ[0] = true;
    static uint8_t img[GEN3_SAVE_SIZE];
    gen3_synth_save_t cfg = {g, "MAY", 12345, 54321, 10, true, 3};
    gen3_synth_save(&cfg, (const uint8_t(*)[GEN3_PK3_BOX_SIZE])boxes, occ, GEN3_BOXES * GEN3_BOX_SLOTS, img);
    pk_write_file_atomic(path, img, sizeof img);
}

static int load3(const char *path, gen3_game_t g, gen3_save_t *sv) {
    uint8_t *b; size_t n; char err[160];
    if (pk_read_file(path, &b, &n, 1 << 20)) return -1;
    int r = gen3_save_load(sv, b, n, g, err, sizeof err);
    free(b);
    return r;
}

/* Rewrites a save with extra flags set (as the game would after events). */
static void set_flags3(const char *path, gen3_game_t g, int f1, int clear) {
    gen3_save_t *sv = malloc(sizeof *sv);
    CHECK_EQ(load3(path, g, sv), 0);
    if (f1 >= 0) gen3_flag_set(sv, f1);
    if (clear >= 0) gen3_flag_set(sv, clear);
    uint8_t *img; size_t n; char err[160];
    CHECK_EQ(gen3_save_build(sv, &img, &n, err, sizeof err), 0);
    pk_write_file_atomic(path, img, n);
    free(img);
    gen3_save_free(sv);
    free(sv);
}

static void t_lists(void) {
    const ev_def_t *l[8];
    CHECK_EQ(ev_list(3, GEN3_GAME_E, false, l, 8), 4);
    CHECK_EQ(ev_list(3, GEN3_GAME_FRLG, false, l, 8), 2);
    CHECK_EQ(ev_list(3, GEN3_GAME_RS, false, l, 8), 1);
    CHECK_EQ(ev_list(2, GEN3_GAME_UNKNOWN, true, l, 8), 1);
    CHECK_EQ(ev_list(2, GEN3_GAME_UNKNOWN, false, l, 8), 0);
    CHECK_EQ(ev_list(1, GEN3_GAME_UNKNOWN, false, l, 8), 0);
    CHECK(ev_find("e.old_sea_map") != NULL);
    CHECK(ev_find("nope") == NULL);
}

static void t_gen3_game(gen3_game_t g) {
    const char *root = t_tmpdir("events");
    char save[600];
    snprintf(save, sizeof save, "%s/game.sav", root);
    write_gen3(save, g);
    home_t h;
    CHECK_EQ(home_open(&h, root), 0);
    const ev_def_t *l[8];
    int n = ev_list(3, g, false, l, 8);
    gen3_save_t *before = malloc(sizeof *before), *after = malloc(sizeof *after);
    CHECK_EQ(load3(save, g, before), 0);
    for (int i = 0; i < n; i++) {
        CHECK_EQ(ev_status_gen3(before, l[i]), EV_READY);
        CHECK(!ev_cleared_gen3(before, l[i]));
    }
    char err[200];
    for (int i = 0; i < n; i++) {
        CHECK_EQ(ev_unlock(&h, save, l[i], err, sizeof err), 0);
        CHECK_EQ(load3(save, g, after), 0);
        CHECK_EQ(ev_status_gen3(after, l[i]), EV_UNLOCKED);
        CHECK(gen3_has_key_item(after, l[i]->item_id));
        /* quantity 1, stored XOR the low half of the security key */
        gen3_save_free(after);
        CHECK(ev_unlock(&h, save, l[i], err, sizeof err) != 0);   /* second time refused */
        CHECK(strstr(err, "Already") != NULL);
    }
    CHECK_EQ(load3(save, g, after), 0);
    CHECK(memcmp(after->storage, before->storage, GEN3_STORAGE_SIZE) == 0);  /* Pokémon untouched */
    CHECK_EQ(after->tid, before->tid);
    for (int i = 0; i < n; i++) CHECK_EQ(ev_status_gen3(after, l[i]), EV_UNLOCKED);
    /* raw check of the first key slot (E 0x5D8, FRLG 0x3B8, RS 0x5B0) */
    size_t ko = g == GEN3_GAME_E ? 0x5D8 : g == GEN3_GAME_FRLG ? 0x3B8 : 0x5B0;
    CHECK_EQ(rd16(after->sb1 + ko), l[0]->item_id);
    CHECK_EQ((uint16_t)(rd16(after->sb1 + ko + 2) ^ (uint16_t)after->security_key), 1);
    if (g == GEN3_GAME_RS) CHECK_EQ(rd16(after->sb1 + ko + 2), 1);
    gen3_save_free(after);
    vault_entry_t ve[40];
    CHECK(vault_list(root, "game.sav", ve, 40) >= n);
    gen3_save_free(before);
    free(before);
    free(after);
    home_close(&h);
}

static void t_done_and_full(void) {
    const char *root = t_tmpdir("events2");
    char save[600], err[200];
    snprintf(save, sizeof save, "%s/game.sav", root);
    home_t h;
    CHECK_EQ(home_open(&h, root), 0);
    /* Mew already defeated, Hall of Fame entered */
    write_gen3(save, GEN3_GAME_E);
    const ev_def_t *mew = ev_find("e.old_sea_map");
    set_flags3(save, GEN3_GAME_E, 0x1C7, 0x864);
    gen3_save_t *sv = malloc(sizeof *sv);
    CHECK_EQ(load3(save, GEN3_GAME_E, sv), 0);
    CHECK_EQ(ev_status_gen3(sv, mew), EV_DONE);
    CHECK(ev_cleared_gen3(sv, mew));
    CHECK_EQ(ev_status_gen3(sv, ev_find("e.eon_ticket")), EV_READY);
    gen3_save_free(sv);
    uint8_t s1[20], s2[20];
    pk_file_sha1(save, s1);
    CHECK(ev_unlock(&h, save, mew, err, sizeof err) != 0);
    pk_file_sha1(save, s2);
    CHECK(memcmp(s1, s2, 20) == 0);
    /* full Key Items pocket: refused, file unchanged */
    CHECK_EQ(load3(save, GEN3_GAME_E, sv), 0);
    for (int i = 0; i < 30; i++) { wr16(sv->sb1 + 0x5D8 + i * 4, (uint16_t)(300 + i)); wr16(sv->sb1 + 0x5D8 + i * 4 + 2, (uint16_t)(1 ^ (uint16_t)sv->security_key)); }
    uint8_t *img; size_t n;
    CHECK_EQ(gen3_save_build(sv, &img, &n, err, sizeof err), 0);
    pk_write_file_atomic(save, img, n);
    free(img);
    gen3_save_free(sv);
    pk_file_sha1(save, s1);
    CHECK(ev_unlock(&h, save, ev_find("e.eon_ticket"), err, sizeof err) != 0);
    CHECK(strstr(err, "full") != NULL);
    pk_file_sha1(save, s2);
    CHECK(memcmp(s1, s2, 20) == 0);
    /* wrong game layout refused */
    write_gen3(save, GEN3_GAME_FRLG);
    CHECK(ev_unlock(&h, save, ev_find("e.eon_ticket"), err, sizeof err) != 0);
    free(sv);
    home_close(&h);
}

static void t_crystal(void) {
    const char *root = t_tmpdir("events3");
    char save[600], err[200];
    snprintf(save, sizeof save, "%s/crystal.sav", root);
    static uint8_t img[GEN2_SAVE_SIZE];
    static gen2_synth_mon_t box[GEN2_BOXES * GEN2_BOX_SLOTS];
    static bool occ[GEN2_BOXES * GEN2_BOX_SLOTS];
    box[0] = (gen2_synth_mon_t){155, 5, 10, 10, 10, 10, NULL, 0, {33, 0, 0, 0}, false};
    occ[0] = true;
    gen2_synth_save_t cfg = {GEN2_GAME_C, "KRIS", 4321, 1, 0, true, false};
    gen2_synth_save(&cfg, NULL, 0, box, occ, img);
    CHECK_EQ(pk_write_file_atomic(save, img, sizeof img), 0);
    CHECK_EQ(ev_status_crystal(img, sizeof img), EV_READY);
    home_t h;
    CHECK_EQ(home_open(&h, root), 0);
    const ev_def_t *gs = ev_find("c.gs_ball");
    CHECK_EQ(ev_unlock(&h, save, gs, err, sizeof err), 0);
    uint8_t *b; size_t n;
    CHECK_EQ(pk_read_file(save, &b, &n, 1 << 20), 0);
    CHECK_EQ(n, sizeof img);
    CHECK_EQ(b[EV_CRYSTAL_GSBALL_OFF], 0x0B);
    CHECK_EQ(b[EV_CRYSTAL_GSBALL_BACKUP_OFF], 0x0B);
    int diff = 0;
    for (size_t i = 0; i < n; i++) diff += b[i] != img[i];
    CHECK_EQ(diff, 2);
    gen2_save_t *sv = malloc(sizeof *sv);
    CHECK_EQ(gen2_save_load(sv, b, n, GEN2_GAME_C, err, sizeof err), 0);
    CHECK_EQ(ev_status_crystal(b, n), EV_UNLOCKED);
    CHECK(ev_unlock(&h, save, gs, err, sizeof err) != 0);
    /* GS Ball already received (event flag 832 at 0x2600) */
    b[0x2600 + 832 / 8] |= 1;
    CHECK_EQ(ev_status_crystal(b, n), EV_DONE);
    free(b);
    /* a Gold/Silver save is refused */
    cfg.game = GEN2_GAME_GS;
    gen2_synth_save(&cfg, NULL, 0, box, occ, img);
    CHECK_EQ(pk_write_file_atomic(save, img, sizeof img), 0);
    CHECK(ev_unlock(&h, save, gs, err, sizeof err) != 0);
    free(sv);
    home_close(&h);
}

/* Power loss inside the patch: the save must end up either unchanged or
 * fully unlocked, never torn, and the journal must be cleared. */
static void t_power_loss(void) {
    const char *faults[] = {"patch_after_stage", "atomic_before_rename", "patch_after_commit", "patch_after_stage"};
    for (size_t f = 0; f < sizeof faults / sizeof faults[0]; f++) {
        const char *root = t_tmpdir("events4");
        char save[600], err[200];
        snprintf(save, sizeof save, "%s/game.sav", root);
        write_gen3(save, GEN3_GAME_E);
        uint8_t pre[20];
        pk_file_sha1(save, pre);
        pid_t pid = fork();
        if (pid == 0) {
            setenv("PK_FAULT", faults[f], 1);
            home_t h;
            if (home_open(&h, root) != 0) _exit(1);
            _exit(ev_unlock(&h, save, ev_find("e.aurora_ticket"), err, sizeof err) == 0 ? 0 : 2);
        }
        int st = 0;
        waitpid(pid, &st, 0);
        CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 99);
        if (f == 3) { /* torn write: half the file is garbage */
            uint8_t *b; size_t n;
            pk_read_file(save, &b, &n, 1 << 20);
            memset(b + n / 2, 0xA5, n / 2);
            pk_write_file_atomic(save, b, n);
            free(b);
        }
        home_t h;
        CHECK_EQ(home_open(&h, root), 0);
        CHECK(!h.needs_attention);
        gen3_save_t *sv = malloc(sizeof *sv);
        CHECK_EQ(load3(save, GEN3_GAME_E, sv), 0);
        ev_status_t s = ev_status_gen3(sv, ev_find("e.aurora_ticket"));
        uint8_t cur[20];
        pk_file_sha1(save, cur);
        CHECK(s == EV_UNLOCKED || memcmp(cur, pre, 20) == 0);
        if (f == 0 || f == 3) CHECK(memcmp(cur, pre, 20) == 0);
        if (f == 2) CHECK_EQ(s, EV_UNLOCKED);
        char jp[700];
        snprintf(jp, sizeof jp, "%s/journal/txn.journal", root);
        CHECK(!pk_file_exists(jp));
        gen3_save_free(sv);
        free(sv);
        home_close(&h);
    }
}

int main(void) {
    RUN(t_lists);
    t_gen3_game(GEN3_GAME_E);
    t_gen3_game(GEN3_GAME_FRLG);
    t_gen3_game(GEN3_GAME_RS);
    RUN(t_done_and_full);
    RUN(t_crystal);
    RUN(t_power_loss);
    return t_report("test_events");
}
