/* PokéBridge Gen I adapter: Red / Blue / Yellow (international layout).
 * Reads saves; box writes (gen1_box_remove / gen1_box_append) edit an
 * in-memory image only. Callers write it through core/home.c transactions.
 *
 * Layout (from symbol tables of pret/pokered 1982c0c7 (Red, Blue) and
 * pret/pokeyellow b452f2ab built locally with rgbds 1.0.4; the three games
 * share it; see docs/GEN1_SAVE_LAYOUT.md):
 *   32 KiB battery SRAM, 4 banks of 0x2000.  File offset = bank*0x2000 +
 *   (address - 0xA000).
 *   Bank 1: player name 0x2598, main data 0x25A3 (0x789 bytes), sprite data
 *   0x2D2C, party 0x2F2C, current box 0x30C0, checksum 0x3523 = complement
 *   of the 8-bit sum of 0x2598..0x3522.  Boxes 1-6 in bank 2, 7-12 in bank 3
 *   (0x462 stride) with per-box complemented checksums.  The game writes
 *   those box checksums but never checks them when loading (pret
 *   engine/menus/save.asm), so save editors often leave them stale; PokéOS
 *   validates boxes structurally instead and only reports the checksum.
 *   There is a single copy of the game data (no backup).
 * Japanese releases use a different layout; their saves fail validation.
 */
#ifndef POKEOS_GEN1_H
#define POKEOS_GEN1_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GEN1_SAVE_SIZE      0x8000
#define GEN1_BOXES          12
#define GEN1_BOX_SLOTS      20
#define GEN1_PARTY_SLOTS    6
#define GEN1_NAME_LEN       11
#define GEN1_MON_BOX_SIZE   33
#define GEN1_MON_PARTY_SIZE 44
#define GEN1_BOX_SIZE       0x462
#define GEN1_DEX_COUNT      151

/* File offsets (exposed for the synthetic builder and tests). */
#define GEN1_OFF_PLAYER_NAME 0x2598
#define GEN1_OFF_MAIN        0x25A3
#define GEN1_OFF_PARTY       0x2F2C
#define GEN1_OFF_CUR_BOX     0x30C0
#define GEN1_OFF_CHECKSUM    0x3523
#define GEN1_BANK_ALL_SUM    0x1A4C   /* + bank base (0x4000 / 0x6000) */
#define GEN1_BANK_BOX_SUMS   0x1A4D
/* Offsets inside main data. */
#define GEN1_MAIN_DEX_OWNED  0x000
#define GEN1_MAIN_DEX_SEEN   0x013
#define GEN1_MAIN_MONEY      0x050
#define GEN1_MAIN_RIVAL      0x053
#define GEN1_MAIN_BADGES     0x05F
#define GEN1_MAIN_PLAYER_ID  0x062
#define GEN1_MAIN_CUR_BOX    0x2A9
#define GEN1_MAIN_PLAY_TIME  0x74A   /* hours, maxed, minutes, seconds */

typedef struct {
    bool present;
    bool in_party;
    uint8_t internal;       /* species index as stored */
    uint8_t species;        /* national dex number (1..151), 0 if unknown */
    uint16_t hp;
    uint8_t box_level;
    uint8_t status;
    uint8_t type1, type2;   /* as stored (Gen I type ids) */
    uint8_t catch_rate;     /* also the held item when traded to Gen II */
    uint8_t moves[4];
    uint8_t pp[4];          /* current PP (low 6 bits) */
    uint8_t pp_ups[4];
    uint16_t otid;
    uint32_t exp;
    uint16_t stat_exp[5];   /* HP Atk Def Spe Spc */
    uint8_t dv[5];          /* HP(derived) Atk Def Spe Spc, 0..15 */
    uint8_t level;          /* party level, else box level */
    uint16_t max_hp;
    uint16_t stats[4];      /* Atk Def Spe Spc (party only) */
    uint8_t nickname_raw[GEN1_NAME_LEN];
    uint8_t ot_raw[GEN1_NAME_LEN];
} gen1_pk1_t;

typedef struct {
    uint8_t count;
    gen1_pk1_t mons[GEN1_BOX_SLOTS];
    bool valid;             /* count/species list/structures consistent */
    bool checksum_ok;       /* stored per-box checksum matches (informational) */
} gen1_box_t;

typedef struct {
    char detail[96];
    uint8_t player_name_raw[GEN1_NAME_LEN];
    uint8_t rival_name_raw[GEN1_NAME_LEN];
    uint16_t tid;
    uint8_t play_hours, play_minutes, play_seconds;
    bool play_maxed;
    uint32_t money;
    uint8_t badges;
    uint8_t cur_box;        /* 0-based */
    bool boxes_initialized; /* player has switched boxes at least once */
    uint8_t party_count;
    gen1_pk1_t party[GEN1_PARTY_SLOTS];
    gen1_box_t boxes[GEN1_BOXES];
    uint8_t dex_owned[19], dex_seen[19];
    uint16_t dex_owned_count, dex_seen_count;
} gen1_save_t;

/* Parses a 32 KiB (or larger) .sav image. 0 on success, -1 with err. */
int gen1_save_load(gen1_save_t *sv, const uint8_t *buf, size_t len, char *err, size_t errlen);

void gen1_pk1_parse(const uint8_t *raw, bool party, const uint8_t *nick, const uint8_t *ot,
                    gen1_pk1_t *out);

uint8_t gen1_checksum(const uint8_t *data, size_t len);   /* complemented 8-bit sum */
uint32_t gen1_box_file_offset(int box);                   /* stored copy of box 0..11 */
int gen1_internal_to_dex(uint8_t internal);              /* 0 if not a valid species */
uint8_t gen1_dex_to_internal(int national);              /* 0 if out of range */
/* Gen I type id -> Gen III type id (src/data/gen3_data.h), 9 ("???") if unknown. */
uint8_t gen1_type_to_gen3(uint8_t t);

void gen1_trainer_name(const gen1_save_t *sv, char *out, size_t outlen);
void gen1_box_name(int box, char *out, size_t outlen);    /* "BOX 1".."BOX12" as in-game */
void gen1_pk1_nickname(const gen1_pk1_t *p, char *out, size_t outlen);
void gen1_pk1_ot_name(const gen1_pk1_t *p, char *out, size_t outlen);
bool gen1_dex_has(const uint8_t bits[19], int national);
/* Gen I stat formula. stat: 0 HP 1 Atk 2 Def 3 Spe 4 Special. */
int gen1_calc_stat(const gen1_pk1_t *p, int stat);

/* ---- box writes --------------------------------------------------------
 * Boxes are lists (no gaps).  The current box is the copy in bank 1 (main
 * checksum); other boxes are their bank 2/3 copies (per-box and all-box
 * checksums are rewritten like the game does).  Until the player first
 * changes boxes the game wipes banks 2/3 on that first change, so only the
 * current box is writable then.
 * HOME payload: 33-byte box structure, OT name (11), nickname (11). */
#define GEN1_PAYLOAD_LEN 55
#define GEN1_PARTY_BOX   GEN1_BOXES   /* "box" index meaning the party */

/* Payload of box/slot (or party slot with GEN1_PARTY_BOX). 0, or -1 if empty. */
int gen1_payload_get(const uint8_t *img, const gen1_save_t *sv, int box, int slot,
                     uint8_t out[GEN1_PAYLOAD_LEN]);
void gen1_payload_parse(const uint8_t p[GEN1_PAYLOAD_LEN], gen1_pk1_t *out);
/* Structural sanity of a payload (species, level, names terminated). */
bool gen1_payload_valid(const uint8_t p[GEN1_PAYLOAD_LEN]);
bool gen1_box_writable(const gen1_save_t *sv, int box, char *why, size_t n);
/* Edit img (the bytes sv was loaded from).  0 on success. */
int gen1_box_remove(uint8_t *img, size_t len, const gen1_save_t *sv, int box, int slot, char *err, size_t n);
int gen1_box_append(uint8_t *img, size_t len, const gen1_save_t *sv, int box,
                    const uint8_t payload[GEN1_PAYLOAD_LEN], char *err, size_t n);

#endif
