#include "core/gen2.h"

#include <stdio.h>
#include <string.h>

#include "data/gen3_data.h"

/* ---- layouts ---------------------------------------------------------- */
/* Offsets are derived from the symbol tables noted in gen2.h.  "data"
 * offsets are relative to the start of the logical game data block
 * (sGameData == file 0x2009 in both games). */
static const gen2_layout_t k_gs = {
    .game = GEN2_GAME_GS,
    .main_data = 0x2009, .data_len = 0xD60, .main_checksum = 0x2D69,
    .player_name = 0x002, .rival_name = 0x018, .play_time = 0x04A, .money = 0x3D2,
    .badges = 0x3DB, .cur_box = 0x71B, .box_names = 0x71E,
    .pokemon_data = 0x881,
    .active_box = 0x2D6C,
    .backup = {
        {0x15C7, 0x000, 0x226},  /* sBackupPlayerData1 */
        {0x3D96, 0x226, 0x1AA},  /* sBackupPlayerData2 */
        {0x0C6B, 0x3D0, 0x47D},  /* sBackupPlayerData3 */
        {0x7E39, 0x84D, 0x034},  /* sBackupCurMapData */
        {0x10E8, 0x881, 0x4DF},  /* sBackupPokemonData */
    },
    .backup_pieces = 5,
    .backup_check1 = 0x7E38, .backup_checksum = 0x7E6D, .backup_check2 = 0x7E6F,
    .player_gender = -1,
};

static const gen2_layout_t k_c = {
    .game = GEN2_GAME_C,
    .main_data = 0x2009, .data_len = 0xB7A, .main_checksum = 0x2D0D,
    .player_name = 0x002, .rival_name = 0x018, .play_time = 0x049, .money = 0x3D3,
    .badges = 0x3DC, .cur_box = 0x6F7, .box_names = 0x6FA,
    .pokemon_data = 0x85C,
    .active_box = 0x2D10,
    .backup = {{0x1209, 0x000, 0xB7A}},
    .backup_pieces = 1,
    .backup_check1 = 0x1208, .backup_checksum = 0x1F0D, .backup_check2 = 0x1F0F,
    .player_gender = 0x3E3D,
};

#define CHECK_VALUE_1 99
#define CHECK_VALUE_2 127
#define MAIN_CHECK1 0x2008
#define BOX_STRIDE 0x450
#define GEN2_BOX_BYTES 0x44E   /* count..nicknames; the stride has 2 spare bytes */
/* party block (relative to pokemon_data) */
#define PARTY_SPECIES 0x001
#define PARTY_MONS    0x008
#define PARTY_OTS     0x128
#define PARTY_NICKS   0x16A
#define DEX_CAUGHT    0x1C2
#define DEX_SEEN      0x1E2
/* box block */
#define BOX_SPECIES   0x001
#define BOX_MONS      0x016
#define BOX_OTS       0x296
#define BOX_NICKS     0x372

const gen2_layout_t *gen2_layout(gen2_game_t g) {
    return g == GEN2_GAME_GS ? &k_gs : g == GEN2_GAME_C ? &k_c : NULL;
}

uint32_t gen2_box_file_offset(int box) {
    return box < 7 ? 0x4000u + (uint32_t)box * BOX_STRIDE : 0x6000u + (uint32_t)(box - 7) * BOX_STRIDE;
}

const char *gen2_game_name(gen2_game_t g) {
    switch (g) {
    case GEN2_GAME_GS: return "Gold/Silver";
    case GEN2_GAME_C: return "Crystal";
    default: return "Unknown";
    }
}

uint16_t gen2_checksum(const uint8_t *data, size_t len) {
    uint16_t s = 0;
    for (size_t i = 0; i < len; i++) s = (uint16_t)(s + data[i]);
    return s;
}

static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[1] << 8 | p[0]); }

/* ---- text ------------------------------------------------------------- */
static const char *k_charmap[256] = {
    [0x7F] = " ",
    [0x80] = "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
    "(", ")", ":", ";", "[", "]",
    [0xA0] = "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m",
    "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z",
    [0xC0] = "Ä", "Ö", "Ü", "ä", "ö", "ü",
    [0xD0] = "'d", "'l", "'m", "'r", "'s", "'t", "'v",
    [0xE0] = "'", "PK", "MN", "-", [0xE6] = "?", "!", ".", "&", "é",
    [0xEF] = "♂", [0xF1] = "×", ".", "/", ",", "♀",
    [0xF6] = "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
    [0x54] = "POKé",
};

size_t gen2_decode_text(const uint8_t *src, size_t max, char *out, size_t outlen) {
    size_t o = 0;
    if (!outlen) return 0;
    for (size_t i = 0; i < max; i++) {
        uint8_t c = src[i];
        if (c == 0x50 || c == 0x00) break;
        const char *s = k_charmap[c] ? k_charmap[c] : "?";
        size_t l = strlen(s);
        if (o + l >= outlen) break;
        memcpy(out + o, s, l);
        o += l;
    }
    out[o] = 0;
    return o;
}

int gen2_encode_text(const char *utf8, uint8_t *dst, size_t max) {
    size_t o = 0;
    const char *p = utf8;
    while (*p) {
        int best = -1;
        size_t best_len = 0;
        for (int c = 0; c < 256; c++) {
            const char *s = k_charmap[c];
            if (!s || c == 0x54) continue;
            size_t l = strlen(s);
            if (l > best_len && strncmp(p, s, l) == 0) { best = c; best_len = l; }
        }
        if (best < 0 || o >= max) return -1;
        dst[o++] = (uint8_t)best;
        p += best_len;
    }
    size_t n = o;
    while (o < max) dst[o++] = 0x50;
    return (int)n;
}

/* ---- Pokémon ---------------------------------------------------------- */
static uint8_t gender_ratio(uint8_t species) {
    if (species == 0 || species > GEN2_DEX_MAX) return GEN3_GENDERLESS;
    uint16_t internal = gen3_national_to_internal[species];
    return gen3_species[internal].gender_ratio;
}

void gen2_pk2_parse(const uint8_t *r, bool party, const uint8_t *nick, const uint8_t *ot,
                    gen2_game_t game, gen2_pk2_t *p) {
    memset(p, 0, sizeof *p);
    p->species = r[0];
    p->present = r[0] != 0;
    p->in_party = party;
    p->item = r[1];
    for (int i = 0; i < 4; i++) {
        p->moves[i] = r[2 + i];
        p->pp[i] = r[23 + i] & 0x3F;
        p->pp_ups[i] = r[23 + i] >> 6;
    }
    p->otid = be16(r + 6);
    p->exp = (uint32_t)r[8] << 16 | (uint32_t)r[9] << 8 | r[10];
    for (int i = 0; i < 5; i++) p->stat_exp[i] = be16(r + 11 + 2 * i);
    p->dv[1] = r[21] >> 4;
    p->dv[2] = r[21] & 15;
    p->dv[3] = r[22] >> 4;
    p->dv[4] = r[22] & 15;
    p->dv[0] = (uint8_t)((p->dv[1] & 1) << 3 | (p->dv[2] & 1) << 2 | (p->dv[3] & 1) << 1 | (p->dv[4] & 1));
    p->happiness = r[27];
    p->pokerus = r[28];
    if (game == GEN2_GAME_C) {
        p->caught_time = r[29] >> 6;
        p->caught_level = r[29] & 0x3F;
        p->ot_gender = r[30] >> 7;
        p->caught_location = r[30] & 0x7F;
    }
    p->level = r[31];
    if (party) {
        p->status = r[32];
        p->hp = be16(r + 34);
        p->max_hp = be16(r + 36);
        for (int i = 0; i < 5; i++) p->stats[i] = be16(r + 38 + 2 * i);
    }
    if (nick) memcpy(p->nickname_raw, nick, GEN2_NAME_LEN);
    if (ot) memcpy(p->ot_raw, ot, GEN2_NAME_LEN);
    /* derived */
    uint8_t a = p->dv[1];
    p->shiny = p->dv[2] == 10 && p->dv[3] == 10 && p->dv[4] == 10 && (a & 2);
    uint8_t ratio = gender_ratio(p->species);
    uint8_t b = (uint8_t)(a << 4 | p->dv[3]);
    if (ratio == GEN3_GENDERLESS) p->gender = 2;
    else if (ratio == GEN3_GENDER_MALE_ONLY) p->gender = 0;
    else if (ratio == GEN3_GENDER_FEMALE_ONLY) p->gender = 1;
    else p->gender = ratio < b ? 0 : 1;   /* pret GetGender: male iff ratio < b */
    if (p->species == 201) {
        uint8_t v = (uint8_t)(((p->dv[1] >> 1) & 3) << 6 | ((p->dv[2] >> 1) & 3) << 4 |
                              ((p->dv[3] >> 1) & 3) << 2 | ((p->dv[4] >> 1) & 3));
        p->unown_letter = (uint8_t)('A' + v / 10);
    }
}

static int isqrt_ceil(int v) {
    int n = 0;
    while (n * n < v && n < 255) n++;
    return n;
}

int gen2_calc_stat(const gen2_pk2_t *p, int stat) {
    if (p->species == 0 || p->species > GEN2_DEX_MAX) return 0;
    const gen3_species_info_t *si = &gen3_species[gen3_national_to_internal[p->species]];
    /* gen3 base order: HP Atk Def Spe SpA SpD */
    static const int dv_idx[6] = {0, 1, 2, 3, 4, 4};
    static const int se_idx[6] = {0, 1, 2, 3, 4, 4};
    int base = si->base[stat];
    int dv = p->dv[dv_idx[stat]];
    int se = isqrt_ceil(p->stat_exp[se_idx[stat]]) / 4;
    int v = ((base + dv) * 2 + se) * p->level / 100;
    return stat == 0 ? v + p->level + 10 : v + 5;
}

void gen2_pk2_nickname(const gen2_pk2_t *p, char *out, size_t outlen) {
    gen2_decode_text(p->nickname_raw, GEN2_NAME_LEN, out, outlen);
}
void gen2_pk2_ot_name(const gen2_pk2_t *p, char *out, size_t outlen) {
    gen2_decode_text(p->ot_raw, GEN2_NAME_LEN, out, outlen);
}
void gen2_trainer_name(const gen2_save_t *sv, char *out, size_t outlen) {
    gen2_decode_text(sv->player_name_raw, GEN2_NAME_LEN, out, outlen);
}
void gen2_box_name(const gen2_save_t *sv, int box, char *out, size_t outlen) {
    if (box < 0 || box >= GEN2_BOXES) { if (outlen) out[0] = 0; return; }
    gen2_decode_text(sv->box_names_raw[box], GEN2_BOX_NAME_LEN, out, outlen);
    if (!out[0]) snprintf(out, outlen, "BOX%d", box + 1);
}
bool gen2_dex_has(const uint8_t bits[32], int n) {
    if (n < 1 || n > GEN2_DEX_MAX) return false;
    return (bits[(n - 1) >> 3] >> ((n - 1) & 7)) & 1;
}

/* ---- save ------------------------------------------------------------- */
static bool copy_valid(const uint8_t *buf, const gen2_layout_t *L, bool backup, uint8_t *data) {
    if (!backup) {
        if (buf[MAIN_CHECK1] != CHECK_VALUE_1 || buf[L->main_checksum + 2] != CHECK_VALUE_2) return false;
        memcpy(data, buf + L->main_data, L->data_len);
        return gen2_checksum(data, L->data_len) == le16(buf + L->main_checksum);
    }
    if (buf[L->backup_check1] != CHECK_VALUE_1 || buf[L->backup_check2] != CHECK_VALUE_2) return false;
    for (int i = 0; i < L->backup_pieces; i++)
        memcpy(data + L->backup[i].data_off, buf + L->backup[i].file_off, L->backup[i].len);
    return gen2_checksum(data, L->data_len) == le16(buf + L->backup_checksum);
}

/* Parses one box block (count, species list, structs, OT names, nicknames).
 * The species list must be consistent with the structures. */
static void parse_box(const uint8_t *b, gen2_game_t game, gen2_box_t *box) {
    memset(box, 0, sizeof *box);
    uint8_t n = b[0];
    if (n > GEN2_BOX_SLOTS) return;
    if (b[BOX_SPECIES + n] != 0xFF) return;
    for (int i = 0; i < n; i++) {
        uint8_t ls = b[BOX_SPECIES + i];
        const uint8_t *m = b + BOX_MONS + i * GEN2_MON_BOX_SIZE;
        if (ls == 0 || (ls != GEN2_SPECIES_EGG && ls > GEN2_DEX_MAX)) return;
        if (m[0] == 0 || m[0] > GEN2_DEX_MAX) return;
        if (ls != GEN2_SPECIES_EGG && ls != m[0]) return;
    }
    box->count = n;
    for (int i = 0; i < n; i++) {
        gen2_pk2_parse(b + BOX_MONS + i * GEN2_MON_BOX_SIZE, false, b + BOX_NICKS + i * GEN2_NAME_LEN,
                       b + BOX_OTS + i * GEN2_NAME_LEN, game, &box->mons[i]);
        box->mons[i].is_egg = b[BOX_SPECIES + i] == GEN2_SPECIES_EGG;
    }
    box->valid = true;
}

static int try_layout(gen2_save_t *sv, const uint8_t *buf, const gen2_layout_t *L) {
    uint8_t data[0xD60];
    bool backup = false;
    if (!copy_valid(buf, L, false, data)) {
        if (!copy_valid(buf, L, true, data)) return -1;
        backup = true;
    }
    memset(sv, 0, sizeof *sv);
    sv->game = L->game;
    sv->used_backup = backup;
    sv->tid = be16(data);
    memcpy(sv->player_name_raw, data + L->player_name, GEN2_NAME_LEN);
    memcpy(sv->rival_name_raw, data + L->rival_name, GEN2_NAME_LEN);
    sv->play_hours = be16(data + L->play_time);
    sv->play_minutes = data[L->play_time + 2];
    sv->play_seconds = data[L->play_time + 3];
    sv->money = (uint32_t)data[L->money] << 16 | (uint32_t)data[L->money + 1] << 8 | data[L->money + 2];
    sv->johto_badges = data[L->badges];
    sv->kanto_badges = data[L->badges + 1];
    sv->cur_box = data[L->cur_box] & 0x0F;
    if (sv->cur_box >= GEN2_BOXES) sv->cur_box = 0;
    for (int i = 0; i < GEN2_BOXES; i++)
        memcpy(sv->box_names_raw[i], data + L->box_names + i * GEN2_BOX_NAME_LEN, GEN2_BOX_NAME_LEN);
    if (L->player_gender >= 0) sv->gender = buf[L->player_gender] & 1;

    const uint8_t *pd = data + L->pokemon_data;
    uint8_t pc = pd[0];
    if (pc > GEN2_PARTY_SLOTS || pd[PARTY_SPECIES + pc] != 0xFF) return -2;
    sv->party_count = pc;
    for (int i = 0; i < pc; i++) {
        gen2_pk2_parse(pd + PARTY_MONS + i * GEN2_MON_PARTY_SIZE, true, pd + PARTY_NICKS + i * GEN2_NAME_LEN,
                       pd + PARTY_OTS + i * GEN2_NAME_LEN, L->game, &sv->party[i]);
        sv->party[i].is_egg = pd[PARTY_SPECIES + i] == GEN2_SPECIES_EGG;
    }
    memcpy(sv->dex_caught, pd + DEX_CAUGHT, 32);
    memcpy(sv->dex_seen, pd + DEX_SEEN, 32);
    for (int n = 1; n <= GEN2_DEX_MAX; n++) {
        sv->dex_owned_count += gen2_dex_has(sv->dex_caught, n);
        sv->dex_seen_count += gen2_dex_has(sv->dex_seen, n);
    }
    /* The game loads the current box from its bank 2/3 slot into the active
     * box (and saves it back there), so read every box from its bank slot.
     * A different active copy means PC changes that were never saved. */
    for (int b = 0; b < GEN2_BOXES; b++)
        parse_box(buf + gen2_box_file_offset(b), L->game, &sv->boxes[b]);
    sv->active_box_differs = memcmp(buf + L->active_box, buf + gen2_box_file_offset(sv->cur_box), GEN2_BOX_BYTES) != 0;
    snprintf(sv->detail, sizeof sv->detail, "%s layout, %s copy", gen2_game_name(L->game),
             backup ? "backup" : "main");
    return 0;
}

int gen2_save_load(gen2_save_t *sv, const uint8_t *buf, size_t len, gen2_game_t hint,
                   char *err, size_t errlen) {
    memset(sv, 0, sizeof *sv);
    if (len < GEN2_SAVE_SIZE) {
        snprintf(err, errlen, "Save is %zu bytes; Gen II saves are 32 KiB.", len);
        return -1;
    }
    gen2_game_t order[2] = {GEN2_GAME_GS, GEN2_GAME_C};
    if (hint == GEN2_GAME_C) { order[0] = GEN2_GAME_C; order[1] = GEN2_GAME_GS; }
    int tries = hint == GEN2_GAME_UNKNOWN ? 2 : 1;
    int last = -1;
    for (int i = 0; i < tries; i++) {
        last = try_layout(sv, buf, gen2_layout(order[i]));
        if (last == 0) return 0;
    }
    if (last == -2)
        snprintf(err, errlen, "Save checksum is valid but the party data is inconsistent.");
    else
        snprintf(err, errlen, "No valid %s save found (checksums/markers do not match; "
                 "Japanese and Korean saves are not supported).",
                 hint == GEN2_GAME_UNKNOWN ? "Gen II" : gen2_game_name(hint));
    memset(sv, 0, sizeof *sv);
    return -1;
}

/* ---- box writes ---- */
static bool name_ok(const uint8_t *n) {
    for (int i = 0; i < GEN2_NAME_LEN; i++)
        if (n[i] == 0x50) return i > 0;
    return false;
}

bool gen2_payload_valid(const uint8_t p[GEN2_PAYLOAD_LEN]) {
    if (p[0] == 0 || p[0] > GEN2_DEX_MAX || p[31] < 1 || p[31] > 100) return false;
    if (p[54] != GEN2_SPECIES_EGG && p[54] != p[0]) return false;
    return name_ok(p + 32) && name_ok(p + 43);
}

void gen2_payload_parse(const uint8_t p[GEN2_PAYLOAD_LEN], gen2_game_t game, gen2_pk2_t *out) {
    gen2_pk2_parse(p, false, p + 43, p + 32, game, out);
    out->is_egg = p[54] == GEN2_SPECIES_EGG;
}

int gen2_payload_get(const uint8_t *img, const gen2_save_t *sv, int box, int slot, uint8_t out[GEN2_PAYLOAD_LEN]) {
    if (box == GEN2_PARTY_BOX) {
        /* Party lives in the (main or backup) game data: compare via the parsed copy. */
        if (slot < 0 || slot >= sv->party_count) return -1;
        const gen2_layout_t *L = gen2_layout(sv->game);
        if (!L || sv->used_backup) return -1;
        const uint8_t *pd = img + L->main_data + L->pokemon_data;
        memcpy(out, pd + PARTY_MONS + slot * GEN2_MON_PARTY_SIZE, GEN2_MON_BOX_SIZE);
        memcpy(out + 32, pd + PARTY_OTS + slot * GEN2_NAME_LEN, GEN2_NAME_LEN);
        memcpy(out + 43, pd + PARTY_NICKS + slot * GEN2_NAME_LEN, GEN2_NAME_LEN);
        out[54] = pd[PARTY_SPECIES + slot];
        return 0;
    }
    if (box < 0 || box >= GEN2_BOXES || !sv->boxes[box].valid || slot < 0 || slot >= sv->boxes[box].count) return -1;
    const uint8_t *b = img + gen2_box_file_offset(box);
    memcpy(out, b + BOX_MONS + slot * GEN2_MON_BOX_SIZE, GEN2_MON_BOX_SIZE);
    memcpy(out + 32, b + BOX_OTS + slot * GEN2_NAME_LEN, GEN2_NAME_LEN);
    memcpy(out + 43, b + BOX_NICKS + slot * GEN2_NAME_LEN, GEN2_NAME_LEN);
    out[54] = b[BOX_SPECIES + slot];
    return 0;
}

bool gen2_box_writable(const gen2_save_t *sv, int box, char *why, size_t n) {
    if (box < 0 || box >= GEN2_BOXES) { snprintf(why, n, "Invalid box."); return false; }
    if (sv->used_backup) {
        snprintf(why, n, "The main save copy is damaged (the backup was read). Load and save in-game once first.");
        return false;
    }
    if (!sv->boxes[box].valid) { snprintf(why, n, "This box's data is damaged; it is left untouched."); return false; }
    return true;
}

static void sync_active(uint8_t *img, const gen2_save_t *sv, int box) {
    if (box == sv->cur_box)
        memcpy(img + gen2_layout(sv->game)->active_box, img + gen2_box_file_offset(box), GEN2_BOX_BYTES);
}

int gen2_box_remove(uint8_t *img, size_t len, const gen2_save_t *sv, int box, int slot, char *err, size_t n) {
    if (len < GEN2_SAVE_SIZE) { snprintf(err, n, "Save too small."); return -1; }
    if (!gen2_box_writable(sv, box, err, n)) return -1;
    uint8_t *b = img + gen2_box_file_offset(box);
    int c = b[0];
    if (c != sv->boxes[box].count || slot < 0 || slot >= c) { snprintf(err, n, "That slot is empty."); return -1; }
    for (int i = slot; i < c - 1; i++) {
        b[BOX_SPECIES + i] = b[BOX_SPECIES + i + 1];
        memcpy(b + BOX_MONS + i * GEN2_MON_BOX_SIZE, b + BOX_MONS + (i + 1) * GEN2_MON_BOX_SIZE, GEN2_MON_BOX_SIZE);
        memcpy(b + BOX_OTS + i * GEN2_NAME_LEN, b + BOX_OTS + (i + 1) * GEN2_NAME_LEN, GEN2_NAME_LEN);
        memcpy(b + BOX_NICKS + i * GEN2_NAME_LEN, b + BOX_NICKS + (i + 1) * GEN2_NAME_LEN, GEN2_NAME_LEN);
    }
    b[BOX_SPECIES + c - 1] = 0xFF;
    memset(b + BOX_MONS + (c - 1) * GEN2_MON_BOX_SIZE, 0, GEN2_MON_BOX_SIZE);
    memset(b + BOX_OTS + (c - 1) * GEN2_NAME_LEN, 0, GEN2_NAME_LEN);
    memset(b + BOX_NICKS + (c - 1) * GEN2_NAME_LEN, 0, GEN2_NAME_LEN);
    b[0] = (uint8_t)(c - 1);
    sync_active(img, sv, box);
    return 0;
}

int gen2_box_append(uint8_t *img, size_t len, const gen2_save_t *sv, int box, const uint8_t payload[GEN2_PAYLOAD_LEN],
                    char *err, size_t n) {
    if (len < GEN2_SAVE_SIZE) { snprintf(err, n, "Save too small."); return -1; }
    if (!gen2_box_writable(sv, box, err, n)) return -1;
    if (!gen2_payload_valid(payload)) { snprintf(err, n, "Pokémon data failed validation."); return -1; }
    uint8_t *b = img + gen2_box_file_offset(box);
    int c = b[0];
    if (c != sv->boxes[box].count) { snprintf(err, n, "Box changed unexpectedly."); return -1; }
    if (c >= GEN2_BOX_SLOTS) { snprintf(err, n, "That box is full."); return -1; }
    b[BOX_SPECIES + c] = payload[54];
    b[BOX_SPECIES + c + 1] = 0xFF;
    memcpy(b + BOX_MONS + c * GEN2_MON_BOX_SIZE, payload, GEN2_MON_BOX_SIZE);
    memcpy(b + BOX_OTS + c * GEN2_NAME_LEN, payload + 32, GEN2_NAME_LEN);
    memcpy(b + BOX_NICKS + c * GEN2_NAME_LEN, payload + 43, GEN2_NAME_LEN);
    b[0] = (uint8_t)(c + 1);
    sync_active(img, sv, box);
    return 0;
}
