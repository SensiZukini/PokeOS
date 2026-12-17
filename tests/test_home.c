#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "core/home.h"
#include "core/vault.h"
#include "fixture.h"
#include "testlib.h"

static void t_deposit_withdraw(void) {
    const char *root = t_tmpdir("home");
    char save[600];
    snprintf(save, sizeof save, "%s/emerald.sav", root);
    fx_write_save(save, GEN3_GAME_E, 7);
    gen3_save_t before;
    CHECK_EQ(fx_load(save, &before), 0);
    uint8_t mon[80];
    memcpy(mon, gen3_box_raw(&before, 0, 1), 80);

    home_t h;
    CHECK_EQ(home_open(&h, root), 0);
    CHECK_EQ(home_count(&h), 0);
    char uuid[33];
    CHECK_EQ(home_deposit_gen3(&h, save, GEN3_GAME_E, "gba.pokemon.BPEE", 0, 1, -1, -1, uuid), 0);
    CHECK_EQ(home_count(&h), 1);
    CHECK_STR(h.boxes[0].slot[0], uuid);
    home_record_t r;
    CHECK_EQ(home_record_read(&h, uuid, &r), 0);
    CHECK_EQ(r.state, REC_COMMITTED);
    CHECK_EQ(r.provenance, PROV_GAME_SAVE);
    CHECK(memcmp(r.payload, mon, 80) == 0);   /* original bytes preserved */
    CHECK_STR(r.source_game, "gba.pokemon.BPEE");

    gen3_save_t after;
    CHECK_EQ(fx_load(save, &after), 0);
    CHECK(gen3_pk3_is_empty(gen3_box_raw(&after, 0, 1)));
    CHECK(memcmp(gen3_box_raw(&after, 0, 0), gen3_box_raw(&before, 0, 0), 80) == 0);
    CHECK(memcmp(gen3_box_raw(&after, 0, 2), gen3_box_raw(&before, 0, 2), 80) == 0);
    CHECK_EQ(after.slots[after.active_slot].counter, before.slots[before.active_slot].counter + 1);
    gen3_save_free(&after);

    vault_entry_t v[4];
    CHECK_EQ(vault_list(root, "emerald.sav", v, 4), 1);
    uint8_t s1[20], s2[20];
    pk_sha1(before.data, before.size, s1);
    pk_file_sha1(v[0].path, s2);
    CHECK(memcmp(s1, s2, 20) == 0);             /* backup == pre-transfer save */

    /* withdraw into a different slot */
    CHECK_EQ(home_withdraw_gen3(&h, uuid, save, GEN3_GAME_E, 13, 29), 0);
    CHECK_EQ(home_count(&h), 0);
    CHECK(home_record_read(&h, uuid, &r) != 0);
    char hist[700];
    snprintf(hist, sizeof hist, "%s/home/history/%s.pkr", root, uuid);
    CHECK(pk_file_exists(hist));
    CHECK_EQ(fx_load(save, &after), 0);
    CHECK(memcmp(gen3_box_raw(&after, 13, 29), mon, 80) == 0);
    gen3_save_free(&after);
    snprintf(hist, sizeof hist, "%s/home/history.log", root);
    CHECK(pk_file_size(hist) > 0);

    /* no recovery work pending */
    char jp[700];
    snprintf(jp, sizeof jp, "%s/journal/txn.journal", root);
    CHECK(!pk_file_exists(jp));
    home_close(&h);
    gen3_save_free(&before);
}

static void t_refusals(void) {
    const char *root = t_tmpdir("homeref");
    char save[600];
    snprintf(save, sizeof save, "%s/fr.sav", root);
    fx_write_save(save, GEN3_GAME_FRLG, 3);
    uint8_t pre[20], post[20];
    pk_file_sha1(save, pre);
    home_t h;
    CHECK_EQ(home_open(&h, root), 0);
    char uuid[33];
    CHECK_EQ(home_deposit_gen3(&h, save, GEN3_GAME_FRLG, NULL, 0, 10, -1, -1, uuid), -1); /* empty slot */
    CHECK_EQ(home_deposit_gen3(&h, save, GEN3_GAME_E, NULL, 0, 0, -1, -1, uuid), -1);     /* layout mismatch */
    pk_file_sha1(save, post);
    CHECK(memcmp(pre, post, 20) == 0);
    CHECK_EQ(home_count(&h), 0);

    /* second open while locked -> refused */
    home_t h2;
    CHECK_EQ(home_open(&h2, root), -1);

    CHECK_EQ(home_deposit_gen3(&h, save, GEN3_GAME_FRLG, NULL, 0, 0, -1, -1, uuid), 0);
    /* withdraw into occupied slot refused */
    CHECK_EQ(home_withdraw_gen3(&h, uuid, save, GEN3_GAME_FRLG, 0, 1), -1);
    /* duplicate detection: put the same bytes back via another save copy */
    home_record_t r;
    home_record_read(&h, uuid, &r);
    gen3_save_t sv;
    fx_load(save, &sv);
    gen3_box_set(&sv, 5, 5, r.payload);
    home_preflight_t pf;
    home_preflight_withdraw(&r, &sv, 6, 6, home_count_identical(&h, r.payload), &pf);
    CHECK(!pf.ok);
    CHECK(strstr(pf.reason, "identical") != NULL);
    /* corrupted checksum mon refused on deposit */
    uint8_t bad[80];
    memcpy(bad, gen3_box_raw(&sv, 0, 1), 80);
    bad[0x40] ^= 1;
    gen3_box_set(&sv, 0, 1, bad);
    home_preflight_deposit(&sv, 0, 1, &pf);
    CHECK(!pf.ok);
    gen3_save_free(&sv);
    home_close(&h);
}

static void t_boxes_corruption(void) {
    const char *root = t_tmpdir("homebox");
    char save[600], bp[700];
    snprintf(save, sizeof save, "%s/r.sav", root);
    fx_write_save(save, GEN3_GAME_RS, 9);
    home_t h;
    CHECK_EQ(home_open(&h, root), 0);
    char u1[33], u2[33];
    CHECK_EQ(home_deposit_gen3(&h, save, GEN3_GAME_RS, NULL, 0, 0, 3, 7, u1), 0);
    CHECK_EQ(home_deposit_gen3(&h, save, GEN3_GAME_RS, NULL, 0, 2, -1, -1, u2), 0);
    CHECK_STR(h.boxes[3].slot[7], u1);
    home_close(&h);
    snprintf(bp, sizeof bp, "%s/home/boxes.bin", root);
    FILE *f = fopen(bp, "r+b");
    fseek(f, 40, SEEK_SET);
    fputc(0x7A, f);
    fclose(f);
    CHECK_EQ(home_open(&h, root), 0);
    CHECK_EQ(home_count(&h), 2);               /* rebuilt from records */
    home_close(&h);
    unlink(bp);
    CHECK_EQ(home_open(&h, root), 0);
    CHECK_EQ(home_count(&h), 2);
    /* move within HOME */
    int b = -1, s = -1;
    for (int i = 0; i < h.nboxes && b < 0; i++)
        for (int k = 0; k < 30; k++) if (h.boxes[i].slot[k][0]) { b = i; s = k; break; }
    CHECK_EQ(home_move(&h, b, s, 5, 29), 0);
    CHECK(h.boxes[5].slot[29][0] != 0);
    home_close(&h);
}

/* Writes sv back to path (rebuilt image with valid checksums). */
static void put_save(const char *path, gen3_save_t *sv) {
    uint8_t *img; size_t n; char err[128];
    CHECK_EQ(gen3_save_build(sv, &img, &n, err, sizeof err), 0);
    CHECK_EQ(pk_write_file_atomic(path, img, n), 0);
    free(img);
}

/* Saves can hold identical copies made before PokéOS (cloning glitches,
 * found in a real user save).  Returning such a Pokémon must work; raising
 * the number of copies (save-state trick) must not. */
static void t_existing_clones(void) {
    const char *root = t_tmpdir("homeclone");
    char save[600], state[600];
    snprintf(save, sizeof save, "%s/emerald.sav", root);
    snprintf(state, sizeof state, "%s/state.sav", root);
    fx_write_save(save, GEN3_GAME_E, 7);
    gen3_save_t sv;
    CHECK_EQ(fx_load(save, &sv), 0);
    uint8_t mon[80];
    memcpy(mon, gen3_box_raw(&sv, 0, 1), 80);
    gen3_box_set(&sv, 9, 3, mon);      /* two pre-existing clones */
    gen3_box_set(&sv, 9, 4, mon);
    put_save(save, &sv);
    gen3_save_free(&sv);

    home_t h;
    CHECK_EQ(home_open(&h, root), 0);
    char a[33], b[33];
    CHECK_EQ(home_deposit_gen3(&h, save, GEN3_GAME_E, NULL, 0, 1, -1, -1, a), 0);
    home_record_t r;
    CHECK_EQ(home_record_read(&h, a, &r), 0);
    CHECK_EQ(r.copies_at_deposit, 3);
    CHECK_EQ(home_count_identical(&h, mon), 1);
    /* keep a copy of the save as it is now ("save state" with 2 in save) */
    uint8_t *st; size_t stn;
    CHECK_EQ(pk_read_file(save, &st, &stn, 1 << 20), 0);
    CHECK_EQ(home_deposit_gen3(&h, save, GEN3_GAME_E, NULL, 9, 3, -1, -1, b), 0);
    CHECK_EQ(home_record_read(&h, b, &r), 0);
    CHECK_EQ(r.copies_at_deposit, 3);   /* 2 left in save + 1 in HOME */
    /* save-state trick: restore the older save (2 copies) while HOME holds 2 */
    CHECK_EQ(pk_write_file_atomic(state, st, stn), 0);
    CHECK_EQ(home_withdraw_gen3(&h, a, state, GEN3_GAME_E, 5, 5), -1);
    CHECK(strstr(h.last_error, "identical") != NULL);
    free(st);
    /* the real save: both come back (1 + 2 in HOME = 3, then 2 + 1 = 3) */
    CHECK_EQ(home_withdraw_gen3(&h, a, save, GEN3_GAME_E, 0, 1), 0);
    CHECK_EQ(home_withdraw_gen3(&h, b, save, GEN3_GAME_E, 9, 3), 0);
    CHECK_EQ(home_count(&h), 0);
    CHECK_EQ(fx_load(save, &sv), 0);
    CHECK(memcmp(gen3_box_raw(&sv, 0, 1), mon, 80) == 0);
    CHECK(memcmp(gen3_box_raw(&sv, 9, 3), mon, 80) == 0);
    CHECK(memcmp(gen3_box_raw(&sv, 9, 4), mon, 80) == 0);
    /* a record from before copies_at_deposit existed keeps the strict rule */
    home_record_t old;
    memset(&old, 0, sizeof old);
    old.format = REC_FMT_PK3;
    old.state = REC_COMMITTED;
    old.payload_len = 80;
    memcpy(old.payload, mon, 80);
    home_preflight_t pf;
    home_preflight_withdraw(&old, &sv, 1, 1, 1, &pf);
    CHECK(!pf.ok);
    gen3_save_free(&sv);
    home_close(&h);
}

/* mGBA appends a 16-byte RTC footer to Ruby/Sapphire/Emerald saves; it must
 * survive a transfer unchanged. */
static void t_rtc_footer(void) {
    const char *root = t_tmpdir("home-rtc");
    char save[600];
    snprintf(save, sizeof save, "%s/sapphire.sav", root);
    fx_write_save(save, GEN3_GAME_RS, 5);
    uint8_t *b; size_t n;
    CHECK_EQ(pk_read_file(save, &b, &n, 1 << 20), 0);
    uint8_t *big = malloc(n + GEN3_RTC_FOOTER);
    memcpy(big, b, n);
    for (int i = 0; i < GEN3_RTC_FOOTER; i++) big[n + i] = (uint8_t)(0xA0 + i);
    CHECK_EQ(pk_write_file_atomic(save, big, n + GEN3_RTC_FOOTER), 0);
    free(b);
    home_t h;
    CHECK_EQ(home_open(&h, root), 0);
    char uuid[33];
    CHECK_EQ(home_deposit_gen3(&h, save, GEN3_GAME_UNKNOWN, NULL, 0, 1, -1, -1, uuid), 0);
    CHECK_EQ(home_withdraw_gen3(&h, uuid, save, GEN3_GAME_UNKNOWN, 2, 3), 0);
    CHECK_EQ(pk_read_file(save, &b, &n, 1 << 20), 0);
    CHECK_EQ(n, GEN3_SAVE_SIZE + GEN3_RTC_FOOTER);
    CHECK(memcmp(b + GEN3_SAVE_SIZE, big + GEN3_SAVE_SIZE, GEN3_RTC_FOOTER) == 0);
    gen3_save_t sv;
    char err[200];
    CHECK_EQ(gen3_save_load(&sv, b, n, GEN3_GAME_UNKNOWN, err, sizeof err), 0);
    gen3_save_free(&sv);
    CHECK_EQ(gen3_save_load(&sv, b, n - 1, GEN3_GAME_UNKNOWN, err, sizeof err), -1);   /* other sizes still rejected */
    free(b);
    free(big);
    home_close(&h);
}

int main(void) {
    RUN(t_deposit_withdraw);
    RUN(t_rtc_footer);
    RUN(t_existing_clones);
    RUN(t_refusals);
    RUN(t_boxes_corruption);
    return t_report("test_home");
}
