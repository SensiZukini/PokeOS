/* PICO HOME: universal Pokémon storage independent of game saves.
 *
 * On-disk layout under <root>/home/:
 *   records/<uuid>.pkr   one file per stored Pokémon (original payload +
 *                        provenance, CRC32-protected)
 *   boxes.bin            box names + slot -> uuid layout (CRC32-protected)
 *   history/<uuid>.pkr   records that were withdrawn into a game save
 *   history.log          human-readable transfer receipts
 * plus <root>/journal/ (write-ahead journal) and <root>/vault/ (backups).
 */
#ifndef POKEOS_HOME_H
#define POKEOS_HOME_H

#include <stdbool.h>
#include <stdint.h>
#include "core/gen1.h"
#include "core/gen2.h"
#include "core/gen3.h"

#define HOME_BOX_SLOTS 30
#define HOME_MAX_BOXES 200
#define HOME_UUID_LEN 32

enum { REC_COMMITTED = 0, REC_PENDING_DEPOSIT = 1, REC_PENDING_WITHDRAW = 2, REC_WITHDRAWN = 3 };
/* Payload formats: PK3 = 80-byte Gen III box structure; PK1 / PK2 = Gen I /
 * Gen II box structure + OT name + nickname (gen1.h / gen2.h *_PAYLOAD_LEN). */
enum { REC_FMT_PK3 = 1, REC_FMT_PK1 = 2, REC_FMT_PK2 = 3 };
enum { PROV_GAME_SAVE = 1, PROV_IMPORTED_FILE = 2, PROV_SYNTHETIC = 3 };
enum { RECF_PROTECTED = 1, RECF_EDITED = 2, RECF_CONVERTED = 4 };

typedef struct {
    char uuid[HOME_UUID_LEN + 1];
    uint8_t state, flags, provenance, format;
    uint64_t created;
    char source_game[48];        /* registry id or gen3 layout name */
    uint8_t source_save_sha1[20];
    uint8_t source_box, source_slot;
    /* Identical copies (same 80-byte payload) in the source save plus HOME
     * when this record was deposited, this one included; 0 = unknown (records
     * from before this field existed).  Used by the duplication guard. */
    uint8_t copies_at_deposit;
    uint16_t payload_len;
    uint8_t payload[GEN3_PK3_PARTY_SIZE];
} home_record_t;

typedef struct {
    char name[24];
    uint8_t wallpaper;
    char slot[HOME_BOX_SLOTS][HOME_UUID_LEN + 1];  /* "" = empty */
} home_box_t;

typedef struct home {
    char root[512];
    int nboxes;
    home_box_t *boxes;
    int lock_fd;
    char last_error[256];
    int recovered_txns;          /* transactions completed/rolled back at open */
    bool needs_attention;        /* unrecoverable journal left for the user */
} home_t;

int home_open(home_t *h, const char *root);   /* creates dirs, runs recovery */
void home_close(home_t *h);
int home_save_boxes(home_t *h);
int home_count(const home_t *h);
int home_box_count(const home_t *h, int box);

int home_record_read(const home_t *h, const char *uuid, home_record_t *r);
int home_record_write(const home_t *h, const home_record_t *r);   /* atomic */

/* Finds the first free slot (adds a box when all are full). */
int home_find_free(home_t *h, int *box, int *slot);

typedef struct {
    bool ok;
    bool converted;          /* withdraw: Gen I <-> Gen II conversion applies */
    char reason[160];
} home_preflight_t;

/* Which save layout a game save uses. */
typedef struct {
    int gen;                 /* 1, 2 or 3 */
    gen3_game_t g3;          /* hint for gen 3 */
    gen2_game_t g2;          /* hint for gen 2 */
} home_kind_t;

/* Deposit / withdraw for any generation.  Gen I/II boxes are lists: a
 * withdrawal appends to the box (slot is ignored); box < 0 picks the first
 * box with room, starting at the save's current box.  Cross-generation
 * withdrawals convert Gen I <-> Gen II (core/convert.h); Gen III records
 * only go to Gen III saves and Gen I/II records never do. */
int home_deposit(home_t *h, const char *save_path, home_kind_t k, const char *source_id, int box, int slot,
                 int home_box, int home_slot, char out_uuid[HOME_UUID_LEN + 1]);
int home_withdraw(home_t *h, const char *uuid, const char *save_path, home_kind_t k, int box, int slot);
/* Same checks without changing anything (for the UI).  check_withdraw
 * reports the destination it would use in *box / *slot. */
void home_check_deposit(home_t *h, const char *save_path, home_kind_t k, int box, int slot, home_preflight_t *pf);
void home_check_withdraw(home_t *h, const char *uuid, const char *save_path, home_kind_t k, int *box, int *slot,
                         home_preflight_t *pf);

/* Record helpers (any format). */
int home_record_species(const home_record_t *r);          /* national dex, 0 if unknown */
gen2_game_t home_record_gen2_game(const home_record_t *r);  /* layout a PK2 came from */
int home_record_gen(const home_record_t *r);               /* 1, 2, 3 or 0 */

/* Deposit a boxed Pokémon from a Gen III save into HOME (move semantics).
 * game_hint and source_id describe the save; out_uuid receives the new id. */
int home_deposit_gen3(home_t *h, const char *save_path, gen3_game_t game_hint, const char *source_id,
                      int box, int slot, int home_box, int home_slot, char out_uuid[HOME_UUID_LEN + 1]);
/* Withdraw a HOME record into an empty box slot of a Gen III save. */
int home_withdraw_gen3(home_t *h, const char *uuid, const char *save_path, gen3_game_t game_hint, int box, int slot);
/* Move inside HOME (no save involved). */
int home_move(home_t *h, int from_box, int from_slot, int to_box, int to_slot);

/* Replaces a save with img through the same journaled path as transfers:
 * backup → journal → atomic write → SHA-1 verify; recovery restores the
 * backup if interrupted mid-write. The caller has already verified img. */
int home_patch_save(home_t *h, const char *save_path, const uint8_t *img, size_t len, const char *what);
/* Link Trade Station: evolves the committed record uuid by trade (trade.h),
 * rewriting the record atomically; receipt in home/history.log. Returns the
 * new national dex number, or 0 with why filled. */
int home_trade_evolve(home_t *h, const char *uuid, char *why, size_t n);
/* Runs journal recovery (also called by home_open). */
int home_recover(home_t *h);

/* Gen III pre-flight checks on an already-loaded save. */
void home_preflight_deposit(const gen3_save_t *sv, int box, int slot, home_preflight_t *pf);
/* home_identical: committed HOME records with the same payload, r included
 * (home_count_identical). */
void home_preflight_withdraw(const home_record_t *r, const gen3_save_t *sv, int box, int slot, int home_identical,
                             home_preflight_t *pf);
int home_count_identical(const home_t *h, const uint8_t payload[GEN3_PK3_BOX_SIZE]);
int home_count_identical_fmt(const home_t *h, int format, const uint8_t *payload, uint16_t len);

#endif
