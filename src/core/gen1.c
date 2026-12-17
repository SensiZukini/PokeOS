/* PokéBridge Gen I adapter (read-only). See gen1.h for the layout source. */
#include "core/gen1.h"

#include <stdio.h>
#include <string.h>

#include "core/gen2.h"
#include "data/gen1_data.h"

/* Box block layout (count, species list, structs, OT names, nicknames). */
#define BOX_SPECIES 1
#define BOX_MONS    0x16
#define BOX_OTS     0x2AA
#define BOX_NICKS   0x386
/* Party block layout. */
#define PARTY_SPECIES 1
#define PARTY_MONS    8
#define PARTY_OTS     0x110
#define PARTY_NICKS   0x152

static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }

uint8_t gen1_checksum(const uint8_t *data, size_t len) {
    uint8_t s = 0;
    for (size_t i = 0; i < len; i++) s = (uint8_t)(s + data[i]);
    return (uint8_t)~s;
}

uint32_t gen1_box_file_offset(int box) {
    if (box < 6) return 0x4000u + (uint32_t)box * GEN1_BOX_SIZE;
    return 0x6000u + (uint32_t)(box - 6) * GEN1_BOX_SIZE;
}

int gen1_internal_to_dex(uint8_t internal) {
    if (internal == 0 || internal > GEN1_NUM_INTERNAL) return 0;
    return gen1_internal_to_national[internal];
}

uint8_t gen1_dex_to_internal(int national) {
    if (national < 1 || national > GEN1_DEX_MAX) return 0;
    for (int i = 1; i <= GEN1_NUM_INTERNAL; i++)
        if (gen1_internal_to_national[i] == national) return (uint8_t)i;
    return 0;
}

uint8_t gen1_type_to_gen3(uint8_t t) {
    switch (t) {
    case 0: case 1: case 2: case 3: case 4: case 5: return t;
    case 7: return 6;   /* bug */
    case 8: return 7;   /* ghost */
    case 0x14: return 10; case 0x15: return 11; case 0x16: return 12; case 0x17: return 13;
    case 0x18: return 14; case 0x19: return 15; case 0x1A: return 16;
    default: return 9;
    }
}

void gen1_pk1_parse(const uint8_t *r, bool party, const uint8_t *nick, const uint8_t *ot,
                    gen1_pk1_t *p) {
    memset(p, 0, sizeof *p);
    p->internal = r[0];
    p->species = (uint8_t)gen1_internal_to_dex(r[0]);
    p->present = r[0] != 0;
    p->in_party = party;
    p->hp = be16(r + 1);
    p->box_level = r[3];
    p->status = r[4];
    p->type1 = r[5];
    p->type2 = r[6];
    p->catch_rate = r[7];
    for (int i = 0; i < 4; i++) {
        p->moves[i] = r[8 + i];
        p->pp[i] = r[29 + i] & 0x3F;
        p->pp_ups[i] = r[29 + i] >> 6;
    }
    p->otid = be16(r + 12);
    p->exp = (uint32_t)r[14] << 16 | (uint32_t)r[15] << 8 | r[16];
    for (int i = 0; i < 5; i++) p->stat_exp[i] = be16(r + 17 + 2 * i);
    p->dv[1] = r[27] >> 4;
    p->dv[2] = r[27] & 15;
    p->dv[3] = r[28] >> 4;
    p->dv[4] = r[28] & 15;
    p->dv[0] = (uint8_t)((p->dv[1] & 1) << 3 | (p->dv[2] & 1) << 2 | (p->dv[3] & 1) << 1 | (p->dv[4] & 1));
    p->level = p->box_level;
    if (party) {
        p->level = r[33];
        p->max_hp = be16(r + 34);
        for (int i = 0; i < 4; i++) p->stats[i] = be16(r + 36 + 2 * i);
    }
    if (nick) memcpy(p->nickname_raw, nick, GEN1_NAME_LEN);
    if (ot) memcpy(p->ot_raw, ot, GEN1_NAME_LEN);
}

static int isqrt_ceil(int v) {
    int n = 0;
    while (n * n < v && n < 255) n++;
    return n;
}

int gen1_calc_stat(const gen1_pk1_t *p, int stat) {
    if (p->species == 0 || p->species > GEN1_DEX_MAX || stat < 0 || stat > 4) return 0;
    int base = gen1_species[p->species].base[stat];
    int se = isqrt_ceil(p->stat_exp[stat]) / 4;
    int v = ((base + p->dv[stat]) * 2 + se) * p->level / 100;
    return stat == 0 ? v + p->level + 10 : v + 5;
}

void gen1_pk1_nickname(const gen1_pk1_t *p, char *out, size_t outlen) {
    gen2_decode_text(p->nickname_raw, GEN1_NAME_LEN, out, outlen);
}
void gen1_pk1_ot_name(const gen1_pk1_t *p, char *out, size_t outlen) {
    gen2_decode_text(p->ot_raw, GEN1_NAME_LEN, out, outlen);
}
void gen1_trainer_name(const gen1_save_t *sv, char *out, size_t outlen) {
    gen2_decode_text(sv->player_name_raw, GEN1_NAME_LEN, out, outlen);
}
void gen1_box_name(int box, char *out, size_t outlen) {
    if (box < 0 || box >= GEN1_BOXES) { if (outlen) out[0] = 0; return; }
    snprintf(out, outlen, box < 9 ? "BOX %d" : "BOX%d", box + 1);
}
bool gen1_dex_has(const uint8_t bits[19], int n) {
    if (n < 1 || n > GEN1_DEX_COUNT) return false;
    return (bits[(n - 1) >> 3] >> ((n - 1) & 7)) & 1;
}

/* Count/species-list/struct consistency for a party or box block. */
static bool list_ok(const uint8_t *b, int max, int mons_off, int mon_size) {
    uint8_t n = b[0];
    if (n > max || b[1 + n] != 0xFF) return false;
    for (int i = 0; i < n; i++) {
        uint8_t ls = b[1 + i];
        if (!gen1_internal_to_dex(ls) || b[mons_off + i * mon_size] != ls) return false;
    }
    return true;
}

static void parse_box(const uint8_t *b, gen1_box_t *box) {
    memset(box, 0, sizeof *box);
    if (!list_ok(b, GEN1_BOX_SLOTS, BOX_MONS, GEN1_MON_BOX_SIZE)) return;
    box->count = b[0];
    for (int i = 0; i < box->count; i++)
        gen1_pk1_parse(b + BOX_MONS + i * GEN1_MON_BOX_SIZE, false, b + BOX_NICKS + i * GEN1_NAME_LEN,
                       b + BOX_OTS + i * GEN1_NAME_LEN, &box->mons[i]);
    box->valid = true;
}

int gen1_save_load(gen1_save_t *sv, const uint8_t *buf, size_t len, char *err, size_t errlen) {
    memset(sv, 0, sizeof *sv);
    if (len < GEN1_SAVE_SIZE) {
        snprintf(err, errlen, "Save is %zu bytes; Gen I saves are 32 KiB.", len);
        return -1;
    }
    size_t span = GEN1_OFF_CHECKSUM - GEN1_OFF_PLAYER_NAME;
    uint8_t name0 = buf[GEN1_OFF_PLAYER_NAME];
    /* A blank (all 0x00 / 0xFF) region checksums to 0xFF / some value; the
     * player name must also start with a printable character. */
    if (gen1_checksum(buf + GEN1_OFF_PLAYER_NAME, span) != buf[GEN1_OFF_CHECKSUM] ||
        name0 == 0x00 || name0 == 0x50 || name0 == 0xFF) {
        snprintf(err, errlen, "No valid Gen I save found (checksum does not match; "
                 "Japanese saves are not supported).");
        memset(sv, 0, sizeof *sv);
        return -1;
    }
    const uint8_t *md = buf + GEN1_OFF_MAIN;
    memcpy(sv->player_name_raw, buf + GEN1_OFF_PLAYER_NAME, GEN1_NAME_LEN);
    memcpy(sv->rival_name_raw, md + GEN1_MAIN_RIVAL, GEN1_NAME_LEN);
    sv->tid = be16(md + GEN1_MAIN_PLAYER_ID);
    sv->money = 0;
    for (int i = 0; i < 3; i++) {
        uint8_t b = md[GEN1_MAIN_MONEY + i];
        sv->money = sv->money * 100 + (uint32_t)((b >> 4) % 10 * 10 + (b & 15) % 10);
    }
    sv->badges = md[GEN1_MAIN_BADGES];
    uint8_t cb = md[GEN1_MAIN_CUR_BOX];
    sv->boxes_initialized = (cb & 0x80) != 0;
    sv->cur_box = cb & 0x7F;
    if (sv->cur_box >= GEN1_BOXES) sv->cur_box = 0;
    sv->play_hours = md[GEN1_MAIN_PLAY_TIME];
    sv->play_maxed = md[GEN1_MAIN_PLAY_TIME + 1] != 0;
    sv->play_minutes = md[GEN1_MAIN_PLAY_TIME + 2];
    sv->play_seconds = md[GEN1_MAIN_PLAY_TIME + 3];
    memcpy(sv->dex_owned, md + GEN1_MAIN_DEX_OWNED, 19);
    memcpy(sv->dex_seen, md + GEN1_MAIN_DEX_SEEN, 19);
    for (int n = 1; n <= GEN1_DEX_COUNT; n++) {
        sv->dex_owned_count += gen1_dex_has(sv->dex_owned, n);
        sv->dex_seen_count += gen1_dex_has(sv->dex_seen, n);
    }

    const uint8_t *pd = buf + GEN1_OFF_PARTY;
    if (!list_ok(pd, GEN1_PARTY_SLOTS, PARTY_MONS, GEN1_MON_PARTY_SIZE)) {
        snprintf(err, errlen, "Save checksum is valid but the party data is inconsistent.");
        memset(sv, 0, sizeof *sv);
        return -1;
    }
    sv->party_count = pd[0];
    for (int i = 0; i < sv->party_count; i++)
        gen1_pk1_parse(pd + PARTY_MONS + i * GEN1_MON_PARTY_SIZE, true, pd + PARTY_NICKS + i * GEN1_NAME_LEN,
                       pd + PARTY_OTS + i * GEN1_NAME_LEN, &sv->party[i]);

    /* The current box lives in bank 1 (covered by the main checksum); its
     * slot in bank 2/3 holds what it contained when the player last switched
     * away.  Until the first box switch the banks are uninitialised and every
     * other box is empty in-game. */
    for (int b = 0; b < GEN1_BOXES; b++) {
        gen1_box_t *box = &sv->boxes[b];
        if (b == sv->cur_box) {
            parse_box(buf + GEN1_OFF_CUR_BOX, box);
            box->checksum_ok = true;   /* covered by the main checksum */
        } else if (!sv->boxes_initialized) {
            memset(box, 0, sizeof *box);
            box->valid = true;
            box->checksum_ok = true;
        } else {
            uint32_t bank = b < 6 ? 0x4000u : 0x6000u;
            uint32_t off = gen1_box_file_offset(b);
            parse_box(buf + off, box);
            box->checksum_ok = gen1_checksum(buf + off, GEN1_BOX_SIZE) == buf[bank + GEN1_BANK_BOX_SUMS + (uint32_t)(b % 6)];
        }
    }
    snprintf(sv->detail, sizeof sv->detail, "Red/Blue/Yellow layout");
    return 0;
}
