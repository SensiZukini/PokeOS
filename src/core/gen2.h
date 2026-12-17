/* PokéBridge Gen II adapter: Gold / Silver / Crystal (international layout).
 * Reads saves; box writes (gen2_box_remove / gen2_box_append) edit an
 * in-memory image only. Callers write it through core/home.c transactions.
 *
 * Layout (from symbol tables of pret/pokegold 5141f8d2 and pret/pokecrystal
 * 96e5274b built locally with rgbds 1.0.4; see docs/GEN2_SAVE_LAYOUT.md):
 *   32 KiB battery SRAM, 4 banks of 0x2000.  File offset = bank*0x2000 +
 *   (address - 0xA000).
 *   Main save: options @0x2000, check value 99 @0x2008, game data from
 *   0x2009 (GS 0xD60 bytes / C 0xB7A bytes), 16-bit little-endian byte-sum
 *   checksum, then check value 127.  The current PC box lives in a separate
 *   "active box" copy; boxes 1-7 in bank 2, 8-14 in bank 3 (0x450 stride).
 *   Backup save: same logical game data; Crystal keeps it contiguous in
 *   bank 0, Gold/Silver split it across banks 0, 1 and 3.
 * Japanese and Korean releases use different layouts; their saves fail the
 * check-value/checksum validation here and are reported as unrecognised.
 */
#ifndef POKEOS_GEN2_H
#define POKEOS_GEN2_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GEN2_SAVE_SIZE      0x8000
#define GEN2_BOXES          14
#define GEN2_BOX_SLOTS      20
#define GEN2_PARTY_SLOTS    6
#define GEN2_NAME_LEN       11
#define GEN2_BOX_NAME_LEN   9
#define GEN2_MON_BOX_SIZE   32
#define GEN2_MON_PARTY_SIZE 48
#define GEN2_SPECIES_EGG    0xFD
#define GEN2_DEX_MAX        251

typedef enum { GEN2_GAME_UNKNOWN = 0, GEN2_GAME_GS, GEN2_GAME_C } gen2_game_t;

const char *gen2_game_name(gen2_game_t g);

typedef struct {
    bool present;
    bool is_egg;
    bool in_party;          /* party struct: stats/HP stored */
    uint8_t species;        /* national dex number (1..251) */
    uint8_t item;
    uint8_t moves[4];
    uint8_t pp[4];          /* current PP (low 6 bits) */
    uint8_t pp_ups[4];
    uint16_t otid;
    uint32_t exp;
    uint16_t stat_exp[5];   /* HP Atk Def Spe Spc */
    uint8_t dv[5];          /* HP(derived) Atk Def Spe Spc, 0..15 */
    uint8_t happiness;      /* egg: steps-to-hatch cycles */
    uint8_t pokerus;
    uint8_t caught_time;    /* 1 morning 2 day 3 night, 0 unknown (Crystal only) */
    uint8_t caught_level;
    uint8_t caught_location;
    uint8_t ot_gender;      /* 0 male, 1 female (Crystal only) */
    uint8_t level;
    uint8_t status;
    uint16_t hp, max_hp;
    uint16_t stats[5];      /* Atk Def Spe SpA SpD (party only) */
    uint8_t nickname_raw[GEN2_NAME_LEN];
    uint8_t ot_raw[GEN2_NAME_LEN];
    /* derived */
    bool shiny;
    uint8_t gender;         /* 0 male, 1 female, 2 genderless */
    uint8_t unown_letter;   /* 'A'..'Z' for Unown, else 0 */
} gen2_pk2_t;

typedef struct {
    uint8_t count;
    gen2_pk2_t mons[GEN2_BOX_SLOTS];
    bool valid;             /* count/species list consistent */
} gen2_box_t;

typedef struct {
    gen2_game_t game;
    bool used_backup;       /* main copy invalid, backup copy used */
    char detail[96];
    uint8_t player_name_raw[GEN2_NAME_LEN];
    uint8_t rival_name_raw[GEN2_NAME_LEN];
    uint16_t tid;
    uint8_t gender;         /* Crystal: 0 boy 1 girl; GS: 0 */
    uint16_t play_hours;
    uint8_t play_minutes, play_seconds;
    uint32_t money;
    uint8_t johto_badges, kanto_badges;
    uint8_t cur_box;        /* 0-based */
    bool active_box_differs;/* active-box copy != its bank slot (unsaved PC changes) */
    uint8_t box_names_raw[GEN2_BOXES][GEN2_BOX_NAME_LEN];
    uint8_t party_count;
    gen2_pk2_t party[GEN2_PARTY_SLOTS];
    gen2_box_t boxes[GEN2_BOXES];
    uint8_t dex_caught[32], dex_seen[32];
    uint16_t dex_owned_count, dex_seen_count;
} gen2_save_t;

/* Parses a 32 KiB (or larger, e.g. with an RTC footer) .sav image.
 * game_hint narrows detection; GEN2_GAME_UNKNOWN tries both layouts.
 * Returns 0 on success, -1 with err filled otherwise. */
int gen2_save_load(gen2_save_t *sv, const uint8_t *buf, size_t len, gen2_game_t game_hint,
                   char *err, size_t errlen);

/* Box / party structure decoding (exposed for fixtures and tests). */
void gen2_pk2_parse(const uint8_t *raw, bool party, const uint8_t *nick, const uint8_t *ot,
                    gen2_game_t game, gen2_pk2_t *out);

/* Gen II (international English) text -> UTF-8, stops at 0x50. */
size_t gen2_decode_text(const uint8_t *src, size_t max, char *out, size_t outlen);
/* UTF-8 -> Gen II text, 0x50-terminated/padded. -1 on unrepresentable. */
int gen2_encode_text(const char *utf8, uint8_t *dst, size_t max);

void gen2_trainer_name(const gen2_save_t *sv, char *out, size_t outlen);
void gen2_box_name(const gen2_save_t *sv, int box, char *out, size_t outlen);
void gen2_pk2_nickname(const gen2_pk2_t *p, char *out, size_t outlen);
void gen2_pk2_ot_name(const gen2_pk2_t *p, char *out, size_t outlen);
bool gen2_dex_has(const uint8_t bits[32], int national);
/* Gen II stat formula. stat: 0 HP 1 Atk 2 Def 3 Spe 4 SpA 5 SpD. */
int gen2_calc_stat(const gen2_pk2_t *p, int stat);
uint16_t gen2_checksum(const uint8_t *data, size_t len);

/* Layout description (exposed so the synthetic builder and tests share it). */
typedef struct {
    gen2_game_t game;
    uint16_t main_data, data_len, main_checksum;
    uint16_t player_name, rival_name, play_time, money, badges, cur_box, box_names;
    uint16_t pokemon_data;      /* offset inside logical game data */
    uint16_t active_box;        /* file offset of the active-box copy */
    /* backup: pieces (file offset, logical offset, length) */
    struct { uint16_t file_off, data_off, len; } backup[5];
    int backup_pieces;
    uint16_t backup_check1, backup_checksum, backup_check2;
    int16_t player_gender;      /* file offset, -1 if none */
} gen2_layout_t;

const gen2_layout_t *gen2_layout(gen2_game_t g);
uint32_t gen2_box_file_offset(int box);   /* stored copy of box 0..13 */

/* ---- box writes --------------------------------------------------------
 * The game copies the current box from its bank 2/3 slot into the active
 * box when loading and back when saving (pret engine/menus/save.asm
 * TryLoadSaveFile / _SaveGameData), so the bank copy is authoritative; a
 * write updates it and, for the current box, the active copy too.  Boxes
 * have no checksums.  Saves that only loaded from the backup copy are not
 * written (load and save in-game once first).
 * HOME payload: 32-byte box structure, OT name (11), nickname (11), and the
 * species-list byte (0xFD for an egg). */
#define GEN2_PAYLOAD_LEN 55
#define GEN2_PARTY_BOX   GEN2_BOXES
#define GEN2_ITEM_IS_MAIL(i) ((i) == 0x9E || ((i) >= 0xB5 && (i) <= 0xBD))

int gen2_payload_get(const uint8_t *img, const gen2_save_t *sv, int box, int slot,
                     uint8_t out[GEN2_PAYLOAD_LEN]);
void gen2_payload_parse(const uint8_t p[GEN2_PAYLOAD_LEN], gen2_game_t game, gen2_pk2_t *out);
bool gen2_payload_valid(const uint8_t p[GEN2_PAYLOAD_LEN]);
bool gen2_box_writable(const gen2_save_t *sv, int box, char *why, size_t n);
int gen2_box_remove(uint8_t *img, size_t len, const gen2_save_t *sv, int box, int slot, char *err, size_t n);
int gen2_box_append(uint8_t *img, size_t len, const gen2_save_t *sv, int box,
                    const uint8_t payload[GEN2_PAYLOAD_LEN], char *err, size_t n);

#endif
