/* PokéBridge Gen III adapter: Ruby/Sapphire, FireRed/LeafGreen, Emerald.
 *
 * Save layout (verified against pret/pokeemerald, pokefirered, pokeruby):
 *   128 KiB flash. Two 14-sector save slots at 0x0000 and 0xE000, then
 *   Hall of Fame / misc sectors from 0x1C000 (never touched here).
 *   Sector = 3968 data bytes + footer: id u16 @0xFF4, checksum u16 @0xFF6,
 *   signature 0x08012025 u32 @0xFF8, save counter u32 @0xFFC.
 *   Sections 5..13 form struct PokemonStorage (0x83D0 bytes, same layout in
 *   all Gen III titles): currentBox u8 @0, 14x30 BoxPokemon (80 B) @4,
 *   box names 14x9 @0x8344, wallpapers 14 @0x83C2.
 */
#ifndef POKEOS_GEN3_H
#define POKEOS_GEN3_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GEN3_SAVE_SIZE       0x20000
#define GEN3_RTC_FOOTER      16       /* optional emulator RTC footer */
#define GEN3_SLOT_SIZE       0xE000
#define GEN3_SECTOR_SIZE     0x1000
#define GEN3_SECTOR_DATA     3968
#define GEN3_SECTORS         14
#define GEN3_SIGNATURE       0x08012025u
#define GEN3_STORAGE_SIZE    0x83D0
#define GEN3_BOXES           14
#define GEN3_BOX_SLOTS       30
#define GEN3_PK3_BOX_SIZE    80
#define GEN3_PK3_PARTY_SIZE  100

typedef enum {
    GEN3_GAME_UNKNOWN = 0,
    GEN3_GAME_RS,
    GEN3_GAME_E,
    GEN3_GAME_FRLG,
} gen3_game_t;

const char *gen3_game_name(gen3_game_t g);

typedef struct {
    uint8_t raw[GEN3_PK3_BOX_SIZE];   /* original stored (encrypted) bytes */
    uint8_t dec[48];                  /* decrypted substructs in canonical G,A,E,M order */
    bool present;                     /* slot not empty */
    bool checksum_ok;
    bool bad_egg;
    bool has_species;
    bool is_egg;
    uint32_t pid, otid;
    uint16_t species;                 /* Gen III internal index */
    uint16_t national;                /* 0 if unmapped */
    uint16_t item;
    uint32_t exp;
    uint8_t pp_bonuses, friendship;
    uint16_t moves[4];
    uint8_t pp[4];
    uint8_t evs[6];                   /* HP Atk Def Spe SpA SpD */
    uint8_t contest[6];               /* Cool Beauty Cute Smart Tough Sheen */
    uint8_t pokerus, met_location, met_level, origin_game, ball, ot_gender;
    uint8_t ivs[6];                   /* HP Atk Def Spe SpA SpD */
    uint8_t ability_slot;
    uint32_t ribbons_raw;
    bool fateful;
    uint8_t language, markings, flags_byte;
    uint16_t stored_checksum, computed_checksum;
    /* derived */
    uint8_t level;
    uint8_t nature;
    bool shiny;
    uint8_t gender;                   /* 0 male, 1 female, 2 genderless */
} gen3_pk3_t;

/* Decode an 80-byte stored Pokémon. Returns 0 always; check fields. */
int gen3_pk3_parse(const uint8_t raw[GEN3_PK3_BOX_SIZE], gen3_pk3_t *out);
/* Encode from fields (pid, otid, nickname/ot raw already in out->raw header
 * bytes, dec[] substructs) -- recomputes checksum and encryption. Used by
 * fixtures and by verified edit paths. */
void gen3_pk3_encode(const uint8_t header[32], const uint8_t dec[48], uint8_t raw_out[GEN3_PK3_BOX_SIZE]);
bool gen3_pk3_is_empty(const uint8_t raw[GEN3_PK3_BOX_SIZE]);

/* Gen III text -> UTF-8.  japanese selects the kana table. */
size_t gen3_decode_text(const uint8_t *src, size_t max, bool japanese, char *out, size_t outlen);
/* UTF-8 -> Gen III text (western table only for now). Returns bytes written
 * (terminated with 0xFF if room) or -1 on unrepresentable characters. */
int gen3_encode_text(const char *utf8, uint8_t *dst, size_t max, bool japanese);
void gen3_pk3_nickname(const gen3_pk3_t *p, char *out, size_t outlen);
void gen3_pk3_ot_name(const gen3_pk3_t *p, char *out, size_t outlen);

uint32_t gen3_exp_for_level(uint8_t growth_rate, int level);
uint8_t gen3_level_from_exp(uint8_t growth_rate, uint32_t exp);
/* Box stat calculation (Gen III formula), index 0..5 = HP Atk Def Spe SpA SpD */
int gen3_calc_stat(const gen3_pk3_t *p, int stat);

typedef struct {
    int status;              /* 0 empty, 1 ok, 2 corrupt */
    uint32_t counter;
    int sector_for_id[GEN3_SECTORS];  /* physical sector within slot */
    uint16_t valid_len[GEN3_SECTORS];
    char detail[96];
} gen3_slot_info_t;

typedef struct {
    uint8_t *data;           /* full copy of save file */
    size_t size;
    int active_slot;         /* 0 or 1 */
    gen3_slot_info_t slots[2];
    gen3_game_t game;
    bool game_from_hint;
    bool japanese;           /* text decoding hint for trainer/box names */
    /* decoded trainer data (section 0) */
    uint8_t trainer_name_raw[8];
    uint8_t gender;
    uint16_t tid, sid;
    uint16_t play_hours;
    uint8_t play_minutes, play_seconds;
    uint32_t security_key;
    uint16_t dex_owned, dex_seen;
    uint8_t dex_owned_bits[49];       /* national dex 1..386, bit (n-1) */
    /* section 1 (party) */
    uint8_t party_count;
    uint8_t party[6][GEN3_PK3_PARTY_SIZE];
    /* staged SaveBlock1 (sections 1..4): flags, bag, ... */
    uint8_t sb1[4 * GEN3_SECTOR_DATA];
    uint8_t sb1_orig[4 * GEN3_SECTOR_DATA];
    /* staged storage (sections 5..13) */
    uint8_t storage[GEN3_STORAGE_SIZE];
    uint8_t storage_orig[GEN3_STORAGE_SIZE];
} gen3_save_t;

/* game_hint: from ROM registry, or GEN3_GAME_UNKNOWN for auto-detect. */
int gen3_save_load(gen3_save_t *sv, const uint8_t *buf, size_t len, gen3_game_t game_hint,
                   char *err, size_t errlen);
void gen3_save_free(gen3_save_t *sv);

const uint8_t *gen3_box_raw(const gen3_save_t *sv, int box, int slot);
void gen3_box_set(gen3_save_t *sv, int box, int slot, const uint8_t *raw80_or_null);
void gen3_box_name(const gen3_save_t *sv, int box, char *out, size_t outlen);
int gen3_box_count(const gen3_save_t *sv, int box);
int gen3_current_box(const gen3_save_t *sv);
void gen3_trainer_name(const gen3_save_t *sv, char *out, size_t outlen);
bool gen3_storage_dirty(const gen3_save_t *sv);

/* SaveBlock1 helpers (offsets from pret: struct SaveBlock1.flags and
 * bagPocket_KeyItems per game; key item quantities are XOR-ed with the low
 * half of the security key in Emerald and FireRed/LeafGreen). */
size_t gen3_sb1_len(gen3_game_t g);
bool gen3_flag_get(const gen3_save_t *sv, int flag);
void gen3_flag_set(gen3_save_t *sv, int flag);
bool gen3_has_key_item(const gen3_save_t *sv, uint16_t item);
int gen3_add_key_item(gen3_save_t *sv, uint16_t item);   /* -1 if the pocket is full */

/* Builds the new save image: all 14 sections are written into the
 * INACTIVE slot with counter+1 (the same thing the game does), so the
 * previously active slot remains intact as an in-file fallback. Storage
 * sector checksums are recomputed over their exact lengths; SaveBlock1
 * sections are rewritten (exact lengths) only when sb1 was changed; every
 * other section is copied verbatim. Caller frees *out. */
int gen3_save_build(const gen3_save_t *sv, uint8_t **out, size_t *out_len, char *err, size_t errlen);

uint16_t gen3_sector_checksum(const uint8_t *data, size_t len);

#endif
