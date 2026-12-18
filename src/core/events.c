#include "core/events.h"

#include <stdio.h>
#include <string.h>

/* Flag and item values from pret (pokeemerald, pokefirered, pokeruby;
 * include/constants/flags.h and items.h, checked with the agbcc build). */
enum {
    ITEM_EON_TICKET = 275, ITEM_MYSTIC_TICKET = 370, ITEM_AURORA_TICKET = 371, ITEM_OLD_SEA_MAP = 376,
};

#define NONE3 {-1, -1, -1}

static const ev_def_t k_events[] = {
    /* Emerald */
    {"e.old_sea_map", "Old Sea Map", "Mew", "Faraway Island",
     "Enter the Hall of Fame, then show the Old Sea Map at Lilycove City harbor.",
     3, GEN3_GAME_E, ITEM_OLD_SEA_MAP, {0x8D6, 0x13C, -1}, {0x1C7, 0x1CA, -1}, 0x864, {151, 0}},
    {"e.eon_ticket", "Eon Ticket", "Latias or Latios", "Southern Island",
     "Enter the Hall of Fame, then show the Eon Ticket at Lilycove City harbor.",
     3, GEN3_GAME_E, ITEM_EON_TICKET, {0x8B3, -1, -1}, {0x1C8, 0x1C9, -1}, 0x864, {380, 381}},
    {"e.aurora_ticket", "Aurora Ticket", "Deoxys", "Birth Island",
     "Enter the Hall of Fame, then show the Aurora Ticket at Lilycove City harbor.",
     3, GEN3_GAME_E, ITEM_AURORA_TICKET, {0x8D5, 0x13A, -1}, {0x1AC, 0x1AD, -1}, 0x864, {386, 0}},
    {"e.mystic_ticket", "Mystic Ticket", "Lugia and Ho-Oh", "Navel Rock",
     "Enter the Hall of Fame, then show the Mystic Ticket at Lilycove City harbor.",
     3, GEN3_GAME_E, ITEM_MYSTIC_TICKET, {0x8E0, 0x13B, -1}, {0x1DD, 0x1DC, -1}, 0x864, {249, 250}},
    /* FireRed / LeafGreen */
    {"frlg.aurora_ticket", "Aurora Ticket", "Deoxys", "Birth Island",
     "Once you have the Rainbow Pass, take the Seagallop from Vermilion City.",
     3, GEN3_GAME_FRLG, ITEM_AURORA_TICKET, {0x84B, 0x2A7, -1}, {0x2E4, 0x2F7, -1}, 0x82C, {386, 0}},
    {"frlg.mystic_ticket", "Mystic Ticket", "Lugia and Ho-Oh", "Navel Rock",
     "Once you have the Rainbow Pass, take the Seagallop from Vermilion City.",
     3, GEN3_GAME_FRLG, ITEM_MYSTIC_TICKET, {0x84A, 0x2A8, -1}, {0x2F2, 0x2F3, -1}, 0x82C, {249, 250}},
    /* Ruby / Sapphire: the Eon Ticket arrived by record mixing, which sets
     * FLAG_SYS_HAS_EON_TICKET together with the item. */
    {"rs.eon_ticket", "Eon Ticket", "Latios (Ruby) or Latias (Sapphire)", "Southern Island",
     "Enter the Hall of Fame, then show the Eon Ticket at Lilycove City harbor.",
     3, GEN3_GAME_RS, ITEM_EON_TICKET, {0x853, -1, -1}, {0xCE, -1, -1}, 0x804, {381, 380}},
    /* Crystal (international) */
    {"c.gs_ball", "GS Ball", "Celebi", "Ilex Forest shrine",
     "Walk into the Goldenrod City Pokémon Center: you are handed the GS Ball. Give it to Kurt in "
     "Azalea Town, talk to him again the next day, then examine the Ilex Forest shrine.",
     2, GEN3_GAME_UNKNOWN, 0, NONE3, NONE3, -1, {251, 0}},
};

int ev_list(int gen, gen3_game_t g3, bool crystal, const ev_def_t **out, int max) {
    int n = 0;
    for (size_t i = 0; i < sizeof k_events / sizeof k_events[0] && n < max; i++) {
        const ev_def_t *e = &k_events[i];
        if (gen == 3 && e->gen == 3 && e->game == g3 && g3 != GEN3_GAME_UNKNOWN) out[n++] = e;
        else if (gen == 2 && e->gen == 2 && crystal) out[n++] = e;
    }
    return n;
}

const ev_def_t *ev_find(const char *id) {
    for (size_t i = 0; i < sizeof k_events / sizeof k_events[0]; i++)
        if (strcmp(k_events[i].id, id) == 0) return &k_events[i];
    return NULL;
}

ev_status_t ev_status_gen3(const gen3_save_t *sv, const ev_def_t *e) {
    if (e->gen != 3 || sv->game != e->game) return EV_DONE;
    for (int i = 0; i < 3; i++)
        if (e->done_flags[i] >= 0 && gen3_flag_get(sv, e->done_flags[i])) return EV_DONE;
    bool all = gen3_has_key_item(sv, e->item_id);
    for (int i = 0; i < 3 && all; i++)
        if (e->set_flags[i] >= 0 && !gen3_flag_get(sv, e->set_flags[i])) all = false;
    return all ? EV_UNLOCKED : EV_READY;
}

bool ev_cleared_gen3(const gen3_save_t *sv, const ev_def_t *e) {
    return e->clear_flag < 0 || gen3_flag_get(sv, e->clear_flag);
}

int ev_apply_gen3(gen3_save_t *sv, const ev_def_t *e, char *err, size_t n) {
    if (e->gen != 3 || sv->game != e->game) { snprintf(err, n, "This event is for a different game."); return -1; }
    ev_status_t st = ev_status_gen3(sv, e);
    if (st == EV_DONE) { snprintf(err, n, "%s was already met in this save.", e->pokemon); return -1; }
    if (st == EV_UNLOCKED) { snprintf(err, n, "Already unlocked in this save."); return -1; }
    if (gen3_add_key_item(sv, e->item_id) != 0) { snprintf(err, n, "The Key Items pocket is full."); return -1; }
    for (int i = 0; i < 3; i++)
        if (e->set_flags[i] >= 0) gen3_flag_set(sv, e->set_flags[i]);
    return 0;
}

/* Crystal: wEventFlags is saved at 0x2600 (sPlayerData 1:a009 holds
 * wPlayerData d47b..; wEventFlags d a72). EVENT_GOT_GS_BALL_FROM_GOLDENROD_
 * POKEMON_CENTER = 832 (pret constants/event_flags.asm). */
#define CRYSTAL_EVENT_FLAGS 0x2600
#define EVENT_GOT_GS_BALL 832

ev_status_t ev_status_crystal(const uint8_t *s, size_t len) {
    if (len < 0x8000) return EV_DONE;
    if ((s[CRYSTAL_EVENT_FLAGS + EVENT_GOT_GS_BALL / 8] >> (EVENT_GOT_GS_BALL % 8)) & 1) return EV_DONE;
    if (s[EV_CRYSTAL_GSBALL_OFF] == EV_CRYSTAL_GSBALL_AVAILABLE && s[EV_CRYSTAL_GSBALL_BACKUP_OFF] == EV_CRYSTAL_GSBALL_AVAILABLE)
        return EV_UNLOCKED;
    return EV_READY;
}

int ev_apply_crystal(uint8_t *s, size_t len, char *err, size_t n) {
    ev_status_t st = ev_status_crystal(s, len);
    if (len < 0x8000) { snprintf(err, n, "Not a Crystal save."); return -1; }
    if (st == EV_DONE) { snprintf(err, n, "The GS Ball was already received in this save."); return -1; }
    if (st == EV_UNLOCKED) { snprintf(err, n, "Already unlocked in this save."); return -1; }
    /* What the Virtual Console release does on entering the Hall of Fame:
     * both bytes lie outside the checksummed save data. */
    s[EV_CRYSTAL_GSBALL_OFF] = EV_CRYSTAL_GSBALL_AVAILABLE;
    s[EV_CRYSTAL_GSBALL_BACKUP_OFF] = EV_CRYSTAL_GSBALL_AVAILABLE;
    return 0;
}

/* ---- applying to a save file ---- */
#include <stdlib.h>
#include "core/gen2.h"
#include "core/home.h"
#include "core/util.h"

int ev_unlock(home_t *h, const char *save_path, const ev_def_t *e, char *err, size_t n) {
    uint8_t *buf = NULL, *img = NULL;
    size_t len = 0, img_len = 0;
    int rc = -1;
    if (pk_read_file(save_path, &buf, &len, 1 << 20) != 0) { snprintf(err, n, "Cannot read the save file."); return -1; }
    if (e->gen == 3) {
        gen3_save_t *sv = malloc(sizeof *sv), *chk = malloc(sizeof *chk);
        char e2[160];
        if (!sv || !chk) { snprintf(err, n, "Out of memory."); goto g3_out; }
        if (gen3_save_load(sv, buf, len, e->game, e2, sizeof e2) != 0) { snprintf(err, n, "Save not readable: %s", e2); goto g3_free; }
        if (ev_apply_gen3(sv, e, err, n) != 0) goto g3_loaded;
        if (gen3_save_build(sv, &img, &img_len, e2, sizeof e2) != 0) { snprintf(err, n, "Not written: %s", e2); goto g3_loaded; }
        /* independent re-read: the new save must show the unlock, keep
         * every Pokémon and differ only in SaveBlock1 */
        if (gen3_save_load(chk, img, img_len, e->game, e2, sizeof e2) != 0) { snprintf(err, n, "Verification failed: %s", e2); goto g3_loaded; }
        bool ok = ev_status_gen3(chk, e) == EV_UNLOCKED && memcmp(chk->storage, sv->storage_orig, GEN3_STORAGE_SIZE) == 0 &&
                  chk->party_count == sv->party_count && chk->tid == sv->tid && chk->sid == sv->sid;
        gen3_save_free(chk);
        if (!ok) { snprintf(err, n, "Verification failed: rebuilt save differs."); goto g3_loaded; }
        if (home_patch_save(h, save_path, img, img_len, e->id) != 0) { snprintf(err, n, "%s", h->last_error); goto g3_loaded; }
        rc = 0;
    g3_loaded:
        gen3_save_free(sv);
    g3_free:
    g3_out:
        free(sv);
        free(chk);
    } else {
        gen2_save_t *sv = malloc(sizeof *sv);
        char e2[160];
        if (!sv) { snprintf(err, n, "Out of memory."); goto out; }
        if (gen2_save_load(sv, buf, len, GEN2_GAME_C, e2, sizeof e2) != 0) { snprintf(err, n, "Save not readable as Crystal: %s", e2); free(sv); goto out; }
        img = malloc(len);
        img_len = len;
        if (img) memcpy(img, buf, len);
        if (!img || ev_apply_crystal(img, len, err, n) != 0) { free(sv); goto out; }
        bool ok = gen2_save_load(sv, img, len, GEN2_GAME_C, e2, sizeof e2) == 0 && ev_status_crystal(img, len) == EV_UNLOCKED;
        for (size_t i = 0; i < len && ok; i++)
            if (img[i] != buf[i] && i != EV_CRYSTAL_GSBALL_OFF && i != EV_CRYSTAL_GSBALL_BACKUP_OFF) ok = false;
        free(sv);
        if (!ok) { snprintf(err, n, "Verification failed."); goto out; }
        if (home_patch_save(h, save_path, img, img_len, e->id) != 0) { snprintf(err, n, "%s", h->last_error); goto out; }
        rc = 0;
    }
out:
    free(img);
    free(buf);
    return rc;
}
