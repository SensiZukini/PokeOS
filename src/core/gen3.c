#include "core/gen3.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/util.h"
#include "data/gen3_data.h"

const char *gen3_game_name(gen3_game_t g) {
    switch (g) {
    case GEN3_GAME_RS: return "Ruby/Sapphire";
    case GEN3_GAME_E: return "Emerald";
    case GEN3_GAME_FRLG: return "FireRed/LeafGreen";
    default: return "Unknown Gen III";
    }
}

/* Substructure order for personality % 24.  G=0 A=1 E=2 M=3. */
static const char *const k_orders[24] = {
    "GAEM", "GAME", "GEAM", "GEMA", "GMAE", "GMEA", "AGEM", "AGME", "AEGM", "AEMG", "AMGE", "AMEG",
    "EGAM", "EGMA", "EAGM", "EAMG", "EMGA", "EMAG", "MGAE", "MGEA", "MAGE", "MAEG", "MEGA", "MEAG",
};
static int sub_index(char c) { return c == 'G' ? 0 : c == 'A' ? 1 : c == 'E' ? 2 : 3; }

bool gen3_pk3_is_empty(const uint8_t raw[GEN3_PK3_BOX_SIZE]) {
    /* The game treats a slot as empty when species (decrypted) is 0; an
     * all-zero slot is the canonical empty encoding. PID 0 + OTID 0 with
     * nonzero data is still decoded so corrupt slots are never hidden. */
    for (int i = 0; i < GEN3_PK3_BOX_SIZE; i++)
        if (raw[i]) return false;
    return true;
}

static uint16_t pk3_checksum(const uint8_t dec[48]) {
    uint16_t s = 0;
    for (int i = 0; i < 48; i += 2) s = (uint16_t)(s + rd16(dec + i));
    return s;
}

uint32_t gen3_exp_for_level(uint8_t gr, int n) {
    if (n <= 1) return n == 1 ? 1 : 0;
    long long c = (long long)n * n * n, v;
    switch (gr) {
    case 0: v = c; break;                                            /* medium fast */
    case 1:                                                          /* erratic */
        if (n <= 50) v = (100 - n) * c / 50;
        else if (n <= 68) v = (150 - n) * c / 100;
        else if (n <= 98) v = ((1911 - 10 * n) / 3) * c / 500;
        else v = (160 - n) * c / 100;
        break;
    case 2:                                                          /* fluctuating */
        if (n <= 15) v = ((n + 1) / 3 + 24) * c / 50;
        else if (n <= 36) v = (n + 14) * c / 50;
        else v = ((n / 2) + 32) * c / 50;
        break;
    case 3: v = (6 * c) / 5 - 15LL * n * n + 100LL * n - 140; break;  /* medium slow */
    case 4: v = (4 * c) / 5; break;                                   /* fast */
    case 5: v = (5 * c) / 4; break;                                   /* slow */
    default: v = c;
    }
    return v < 0 ? 0 : (uint32_t)v;
}

uint8_t gen3_level_from_exp(uint8_t gr, uint32_t exp) {
    int lv = 1;
    while (lv < 100 && gen3_exp_for_level(gr, lv + 1) <= exp) lv++;
    return (uint8_t)lv;
}

int gen3_pk3_parse(const uint8_t raw[GEN3_PK3_BOX_SIZE], gen3_pk3_t *p) {
    memset(p, 0, sizeof *p);
    memcpy(p->raw, raw, GEN3_PK3_BOX_SIZE);
    if (gen3_pk3_is_empty(raw)) return 0;
    p->pid = rd32(raw);
    p->otid = rd32(raw + 4);
    p->language = raw[0x12];
    p->flags_byte = raw[0x13];
    p->bad_egg = raw[0x13] & 1;
    p->has_species = (raw[0x13] >> 1) & 1;
    p->markings = raw[0x1B];
    p->stored_checksum = rd16(raw + 0x1C);

    uint32_t key = p->pid ^ p->otid;
    uint8_t blocks[48];
    for (int i = 0; i < 48; i += 4) wr32(blocks + i, rd32(raw + 0x20 + i) ^ key);
    const char *ord = k_orders[p->pid % 24];
    for (int i = 0; i < 4; i++) memcpy(p->dec + 12 * sub_index(ord[i]), blocks + 12 * i, 12);
    p->computed_checksum = pk3_checksum(p->dec);
    p->checksum_ok = p->computed_checksum == p->stored_checksum;

    const uint8_t *g = p->dec, *a = p->dec + 12, *e = p->dec + 24, *m = p->dec + 36;
    p->species = rd16(g);
    p->item = rd16(g + 2);
    p->exp = rd32(g + 4);
    p->pp_bonuses = g[8];
    p->friendship = g[9];
    for (int i = 0; i < 4; i++) { p->moves[i] = rd16(a + 2 * i); p->pp[i] = a[8 + i]; }
    for (int i = 0; i < 6; i++) { p->evs[i] = e[i]; p->contest[i] = e[6 + i]; }
    p->pokerus = m[0];
    p->met_location = m[1];
    uint16_t origins = rd16(m + 2);
    p->met_level = origins & 0x7F;
    p->origin_game = (origins >> 7) & 0xF;
    p->ball = (origins >> 11) & 0xF;
    p->ot_gender = (origins >> 15) & 1;
    uint32_t iv = rd32(m + 4);
    for (int i = 0; i < 6; i++) p->ivs[i] = (iv >> (5 * i)) & 31;
    /* IV packing order in Gen III: HP Atk Def Spe SpA SpD */
    p->is_egg = (iv >> 30) & 1;
    p->ability_slot = (iv >> 31) & 1;
    p->ribbons_raw = rd32(m + 8);
    p->fateful = (p->ribbons_raw >> 31) & 1;

    p->present = p->species != 0 || !p->checksum_ok;
    if (p->species > 0 && p->species < GEN3_NUM_SPECIES) p->national = gen3_species[p->species].national;
    p->nature = (uint8_t)(p->pid % 25);
    uint16_t tid = p->otid & 0xFFFF, sid = p->otid >> 16;
    p->shiny = ((tid ^ sid ^ (p->pid >> 16) ^ (p->pid & 0xFFFF)) < 8);
    if (p->national) {
        const gen3_species_info_t *si = &gen3_species[p->species];
        p->level = gen3_level_from_exp(si->growth_rate, p->exp);
        uint8_t r = si->gender_ratio, low = p->pid & 0xFF;
        p->gender = r == 255 ? 2 : r == 254 ? 1 : r == 0 ? 0 : (low < r ? 1 : 0);
    } else {
        p->level = 0;
        p->gender = 2;
    }
    return 0;
}

void gen3_pk3_encode(const uint8_t header[32], const uint8_t dec[48], uint8_t raw[GEN3_PK3_BOX_SIZE]) {
    memcpy(raw, header, 32);
    uint32_t pid = rd32(header), key = pid ^ rd32(header + 4);
    wr16(raw + 0x1C, pk3_checksum(dec));
    const char *ord = k_orders[pid % 24];
    uint8_t blocks[48];
    for (int i = 0; i < 4; i++) memcpy(blocks + 12 * i, dec + 12 * sub_index(ord[i]), 12);
    for (int i = 0; i < 48; i += 4) wr32(raw + 0x20 + i, rd32(blocks + i) ^ key);
}

int gen3_calc_stat(const gen3_pk3_t *p, int stat) {
    if (!p->national || stat < 0 || stat > 5) return 0;
    const gen3_species_info_t *si = &gen3_species[p->species];
    int b = si->base[stat], L = p->level, iv = p->ivs[stat], ev = p->evs[stat];
    int core = (2 * b + iv + ev / 4) * L / 100;
    if (stat == 0) return p->national == 292 ? 1 : core + L + 10; /* Shedinja */
    int v = core + 5;
    const gen3_nature_t *n = &gen3_natures[p->nature];
    if (n->up >= 0 && n->up + 1 == stat) v = v * 110 / 100;
    if (n->down >= 0 && n->down + 1 == stat) v = v * 90 / 100;
    return v;
}

/* ---- text ---- */
size_t gen3_decode_text(const uint8_t *src, size_t max, bool jp, char *out, size_t outlen) {
    const char *const *tbl = jp ? gen3_charmap_jp : gen3_charmap_west;
    size_t o = 0;
    if (!outlen) return 0;
    for (size_t i = 0; i < max; i++) {
        uint8_t c = src[i];
        if (c == 0xFF) break;
        const char *s = (c == 0xFE) ? " " : tbl[c];
        if (c >= 0xF7 && c <= 0xFD) break; /* control codes: stop safely */
        if (!s) s = "?";
        size_t l = strlen(s);
        if (o + l >= outlen) break;
        memcpy(out + o, s, l);
        o += l;
    }
    out[o] = 0;
    return o;
}

int gen3_encode_text(const char *utf8, uint8_t *dst, size_t max, bool jp) {
    const char *const *tbl = jp ? gen3_charmap_jp : gen3_charmap_west;
    size_t n = 0;
    const char *p = utf8;
    while (*p) {
        int best = -1;
        size_t bestlen = 0;
        for (int c = 0; c < 0xF7; c++) {
            const char *s = tbl[c];
            if (!s) continue;
            size_t l = strlen(s);
            if (l > bestlen && strncmp(p, s, l) == 0) { best = c; bestlen = l; }
        }
        if (best < 0 || n >= max) return -1;
        dst[n++] = (uint8_t)best;
        p += bestlen;
    }
    if (n < max) dst[n++] = 0xFF;
    for (size_t i = n; i < max; i++) dst[i] = 0xFF;
    return (int)n;
}

void gen3_pk3_nickname(const gen3_pk3_t *p, char *out, size_t outlen) {
    gen3_decode_text(p->raw + 8, 10, p->language == 1, out, outlen);
}
void gen3_pk3_ot_name(const gen3_pk3_t *p, char *out, size_t outlen) {
    gen3_decode_text(p->raw + 0x14, 7, p->language == 1, out, outlen);
}

/* ---- save ---- */
uint16_t gen3_sector_checksum(const uint8_t *data, size_t len) {
    uint32_t sum = 0;
    for (size_t i = 0; i + 4 <= len; i += 4) sum += rd32(data + i);
    return (uint16_t)((sum >> 16) + (sum & 0xFFFF));
}

static size_t storage_chunk_len(int id) {
    if (id < 5 || id > 13) return 0;
    size_t off = (size_t)(id - 5) * GEN3_SECTOR_DATA;
    size_t rem = GEN3_STORAGE_SIZE - off;
    return rem < GEN3_SECTOR_DATA ? rem : GEN3_SECTOR_DATA;
}

/* Section 0 lengths: sizeof(struct SaveBlock2) per game. */
#define SB2_LEN_RS   0x890
#define SB2_LEN_FRLG 0xF24
#define SB2_LEN_E    0xF2C

/* Variable-length sections (0 and 4): the games zero-fill the sector buffer
 * before copying the save block in, so every byte past the true length is
 * zero. The checksum must therefore match at the length that covers the
 * last nonzero byte; trailing zeros do not change the sum. */
static bool checksum_any_len(const uint8_t *sec, uint16_t want, uint16_t *len_out) {
    int last = -1;
    for (int i = GEN3_SECTOR_DATA - 1; i >= 0; i--)
        if (sec[i]) { last = i; break; }
    size_t len = last < 0 ? 4 : (size_t)((last + 4) & ~3);
    if (gen3_sector_checksum(sec, len) != want) return false;
    *len_out = (uint16_t)len;
    return true;
}

/* sizeof(struct SaveBlock1) per game (pret, agbcc build). */
size_t gen3_sb1_len(gen3_game_t g) {
    return g == GEN3_GAME_E ? 0x3D88 : g == GEN3_GAME_FRLG ? 0x3D68 : g == GEN3_GAME_RS ? 0x3AC0 : 0;
}

static size_t sb1_chunk_len(gen3_game_t g, int id) {
    size_t total = gen3_sb1_len(g), off = (size_t)(id - 1) * GEN3_SECTOR_DATA;
    if (id < 1 || id > 4 || total <= off) return 0;
    return total - off < GEN3_SECTOR_DATA ? total - off : GEN3_SECTOR_DATA;
}

static size_t flags_off(gen3_game_t g) { return g == GEN3_GAME_E ? 0x1270 : g == GEN3_GAME_FRLG ? 0xEE0 : 0x1220; }
static size_t keys_off(gen3_game_t g) { return g == GEN3_GAME_E ? 0x5D8 : g == GEN3_GAME_FRLG ? 0x3B8 : 0x5B0; }
static int keys_count(gen3_game_t g) { return g == GEN3_GAME_RS ? 20 : 30; }

bool gen3_flag_get(const gen3_save_t *sv, int flag) {
    if (sv->game == GEN3_GAME_UNKNOWN || flag < 0 || flag >= 0x900) return false;
    return (sv->sb1[flags_off(sv->game) + flag / 8] >> (flag % 8)) & 1;
}

void gen3_flag_set(gen3_save_t *sv, int flag) {
    if (sv->game == GEN3_GAME_UNKNOWN || flag < 0 || flag >= 0x900) return;
    sv->sb1[flags_off(sv->game) + flag / 8] |= (uint8_t)(1 << (flag % 8));
}

bool gen3_has_key_item(const gen3_save_t *sv, uint16_t item) {
    if (sv->game == GEN3_GAME_UNKNOWN) return false;
    const uint8_t *p = sv->sb1 + keys_off(sv->game);
    uint16_t k = (uint16_t)sv->security_key;
    for (int i = 0; i < keys_count(sv->game); i++)
        if (rd16(p + i * 4) == item && (uint16_t)(rd16(p + i * 4 + 2) ^ k) > 0) return true;
    return false;
}

int gen3_add_key_item(gen3_save_t *sv, uint16_t item) {
    if (sv->game == GEN3_GAME_UNKNOWN) return -1;
    if (gen3_has_key_item(sv, item)) return 0;
    uint8_t *p = sv->sb1 + keys_off(sv->game);
    uint16_t k = (uint16_t)sv->security_key;
    for (int i = 0; i < keys_count(sv->game); i++) {
        if (rd16(p + i * 4) != 0) continue;
        wr16(p + i * 4, item);
        wr16(p + i * 4 + 2, (uint16_t)(1 ^ k));
        return 0;
    }
    return -1;
}

static void inspect_slot(const uint8_t *slot, gen3_slot_info_t *si) {
    memset(si, 0, sizeof *si);
    for (int i = 0; i < GEN3_SECTORS; i++) si->sector_for_id[i] = -1;
    int sig_count = 0, blank = 0;
    for (int pos = 0; pos < GEN3_SECTORS; pos++) {
        const uint8_t *s = slot + pos * GEN3_SECTOR_SIZE;
        uint32_t sig = rd32(s + 0xFF8);
        if (sig == GEN3_SIGNATURE) sig_count++;
        else if (sig == 0 || sig == 0xFFFFFFFFu) blank++;
    }
    if (sig_count == 0) { si->status = 0; snprintf(si->detail, sizeof si->detail, "empty"); return; }
    si->status = 2;
    uint32_t counter = 0;
    for (int pos = 0; pos < GEN3_SECTORS; pos++) {
        const uint8_t *s = slot + pos * GEN3_SECTOR_SIZE;
        if (rd32(s + 0xFF8) != GEN3_SIGNATURE) { snprintf(si->detail, sizeof si->detail, "sector %d bad signature", pos); return; }
        uint16_t id = rd16(s + 0xFF4);
        if (id >= GEN3_SECTORS || si->sector_for_id[id] >= 0) { snprintf(si->detail, sizeof si->detail, "sector %d bad id %u", pos, id); return; }
        uint32_t c = rd32(s + 0xFFC);
        if (pos == 0) counter = c;
        else if (c != counter) { snprintf(si->detail, sizeof si->detail, "sector %d counter mismatch", pos); return; }
        si->sector_for_id[id] = pos;
        uint16_t want = rd16(s + 0xFF6);
        /* Sections 1-3 are full chunks of SaveBlock1 in every Gen III game;
         * 5-13 are PokemonStorage (identical layout). 0 and 4 vary by game. */
        size_t exact = (id >= 1 && id <= 3) ? GEN3_SECTOR_DATA : storage_chunk_len(id);
        if (exact) {
            if (gen3_sector_checksum(s, exact) != want) { snprintf(si->detail, sizeof si->detail, "section %u checksum mismatch", id); return; }
            si->valid_len[id] = (uint16_t)exact;
        } else {
            uint16_t l;
            if (!checksum_any_len(s, want, &l)) { snprintf(si->detail, sizeof si->detail, "section %u checksum mismatch", id); return; }
            si->valid_len[id] = l;
        }
    }
    si->status = 1;
    si->counter = counter;
    snprintf(si->detail, sizeof si->detail, "ok (counter %u)", counter);
}

int gen3_save_load(gen3_save_t *sv, const uint8_t *buf, size_t len, gen3_game_t hint, char *err, size_t errlen) {
    memset(sv, 0, sizeof *sv);
    /* 128 KiB flash; emulators such as mGBA append a 16-byte real-time-clock
     * footer for Ruby/Sapphire/Emerald.  The footer is kept unchanged. */
    if (len != GEN3_SAVE_SIZE && len != GEN3_SAVE_SIZE + GEN3_RTC_FOOTER) {
        snprintf(err, errlen, "unexpected Gen III save size %zu (expected 131072 or 131088)", len);
        return -1;
    }
    sv->data = malloc(len);
    if (!sv->data) { snprintf(err, errlen, "out of memory"); return -1; }
    memcpy(sv->data, buf, len);
    sv->size = len;
    for (int s = 0; s < 2; s++) inspect_slot(sv->data + s * GEN3_SLOT_SIZE, &sv->slots[s]);
    int a = -1;
    if (sv->slots[0].status == 1 && sv->slots[1].status == 1)
        a = ((int32_t)(sv->slots[1].counter - sv->slots[0].counter) > 0) ? 1 : 0;
    else if (sv->slots[0].status == 1) a = 0;
    else if (sv->slots[1].status == 1) a = 1;
    if (a < 0) {
        snprintf(err, errlen, "no valid save slot (A: %s; B: %s)", sv->slots[0].detail, sv->slots[1].detail);
        gen3_save_free(sv);
        return -1;
    }
    sv->active_slot = a;
    const gen3_slot_info_t *si = &sv->slots[a];
    const uint8_t *slot = sv->data + a * GEN3_SLOT_SIZE;
#define SEC(id) (slot + si->sector_for_id[id] * GEN3_SECTOR_SIZE)
    const uint8_t *s0 = SEC(0);
    uint16_t want0 = rd16(s0 + 0xFF6);
    bool m_rs = gen3_sector_checksum(s0, SB2_LEN_RS) == want0;
    bool m_fr = gen3_sector_checksum(s0, SB2_LEN_FRLG) == want0;
    bool m_e = gen3_sector_checksum(s0, SB2_LEN_E) == want0;
    gen3_game_t g = GEN3_GAME_UNKNOWN;
    if (hint != GEN3_GAME_UNKNOWN) {
        /* Length alone cannot separate E from FRLG when the bytes between
         * 0xF24 and 0xF2C are zero, so also use the 0xAC marker: FRLG sets
         * unkFlag1 (=1) there, Emerald stores its random security key. */
        uint32_t k = rd32(s0 + 0xAC);
        bool ok = (hint == GEN3_GAME_RS && m_rs) || (hint == GEN3_GAME_FRLG && m_fr && k == 1) ||
                  (hint == GEN3_GAME_E && m_e && k != 1);
        if (!ok) {
            snprintf(err, errlen, "save does not match %s layout", gen3_game_name(hint));
            gen3_save_free(sv);
            return -1;
        }
        g = hint;
        sv->game_from_hint = true;
    } else {
        int n = m_rs + m_fr + m_e;
        uint32_t k = rd32(s0 + 0xAC);
        if (n == 1) g = m_rs ? GEN3_GAME_RS : m_fr ? GEN3_GAME_FRLG : GEN3_GAME_E;
        else if (n > 1) {
            if (k == 1 && m_fr) g = GEN3_GAME_FRLG;
            else if (k == 0 && m_rs) g = GEN3_GAME_RS;
            else if (m_e) g = GEN3_GAME_E;
            else g = m_fr ? GEN3_GAME_FRLG : GEN3_GAME_RS;
        }
    }
    sv->game = g;
    memcpy(sv->trainer_name_raw, s0, 8);
    sv->gender = s0[8];
    sv->tid = rd16(s0 + 0x0A);
    sv->sid = rd16(s0 + 0x0C);
    sv->play_hours = rd16(s0 + 0x0E);
    sv->play_minutes = s0[0x10];
    sv->play_seconds = s0[0x11];
    sv->security_key = g == GEN3_GAME_E ? rd32(s0 + 0xAC) : g == GEN3_GAME_FRLG ? rd32(s0 + 0xF20) : 0;
    memcpy(sv->dex_owned_bits, s0 + 0x28, 49);
    sv->dex_owned_bits[48] &= 0x03;
    for (int i = 0; i < 49; i++) { /* 386 flags -> 49 bytes */
        for (int b = 0; b < 8; b++) {
            int n = i * 8 + b;
            if (n >= 386) break;
            sv->dex_owned += (s0[0x28 + i] >> b) & 1;
            sv->dex_seen += (s0[0x5C + i] >> b) & 1;
        }
    }
    const uint8_t *s1 = SEC(1);
    size_t pc = (g == GEN3_GAME_FRLG) ? 0x34 : 0x234, po = (g == GEN3_GAME_FRLG) ? 0x38 : 0x238;
    if (g != GEN3_GAME_UNKNOWN) {
        sv->party_count = s1[pc] <= 6 ? s1[pc] : 0;
        for (int i = 0; i < sv->party_count; i++) memcpy(sv->party[i], s1 + po + i * GEN3_PK3_PARTY_SIZE, GEN3_PK3_PARTY_SIZE);
    }
    if (g != GEN3_GAME_UNKNOWN)
        for (int id = 1; id <= 4; id++) memcpy(sv->sb1 + (id - 1) * GEN3_SECTOR_DATA, SEC(id), sb1_chunk_len(g, id));
    memcpy(sv->sb1_orig, sv->sb1, sizeof sv->sb1);
    for (int id = 5; id <= 13; id++)
        memcpy(sv->storage + (id - 5) * GEN3_SECTOR_DATA, SEC(id), storage_chunk_len(id));
    memcpy(sv->storage_orig, sv->storage, GEN3_STORAGE_SIZE);
#undef SEC
    return 0;
}

void gen3_save_free(gen3_save_t *sv) {
    free(sv->data);
    sv->data = NULL;
}

const uint8_t *gen3_box_raw(const gen3_save_t *sv, int box, int slot) {
    if (box < 0 || box >= GEN3_BOXES || slot < 0 || slot >= GEN3_BOX_SLOTS) return NULL;
    return sv->storage + 4 + (box * GEN3_BOX_SLOTS + slot) * GEN3_PK3_BOX_SIZE;
}

void gen3_box_set(gen3_save_t *sv, int box, int slot, const uint8_t *raw) {
    uint8_t *dst = (uint8_t *)gen3_box_raw(sv, box, slot);
    if (!dst) return;
    if (raw) memcpy(dst, raw, GEN3_PK3_BOX_SIZE);
    else memset(dst, 0, GEN3_PK3_BOX_SIZE);
}

void gen3_box_name(const gen3_save_t *sv, int box, char *out, size_t outlen) {
    if (box < 0 || box >= GEN3_BOXES) { if (outlen) out[0] = 0; return; }
    gen3_decode_text(sv->storage + 0x8344 + box * 9, 9, sv->japanese, out, outlen);
}

int gen3_box_count(const gen3_save_t *sv, int box) {
    int n = 0;
    for (int s = 0; s < GEN3_BOX_SLOTS; s++)
        if (!gen3_pk3_is_empty(gen3_box_raw(sv, box, s))) n++;
    return n;
}

int gen3_current_box(const gen3_save_t *sv) { return sv->storage[0] < GEN3_BOXES ? sv->storage[0] : 0; }

void gen3_trainer_name(const gen3_save_t *sv, char *out, size_t outlen) {
    gen3_decode_text(sv->trainer_name_raw, 8, sv->japanese, out, outlen);
}

bool gen3_storage_dirty(const gen3_save_t *sv) {
    return memcmp(sv->storage, sv->storage_orig, GEN3_STORAGE_SIZE) != 0;
}

int gen3_save_build(const gen3_save_t *sv, uint8_t **out, size_t *out_len, char *err, size_t errlen) {
    *out = NULL; *out_len = 0;
    if (sv->game == GEN3_GAME_UNKNOWN) { snprintf(err, errlen, "refusing to write: game layout unknown"); return -1; }
    uint8_t *img = malloc(sv->size);
    if (!img) { snprintf(err, errlen, "out of memory"); return -1; }
    memcpy(img, sv->data, sv->size);
    const gen3_slot_info_t *si = &sv->slots[sv->active_slot];
    int dst_slot = 1 - sv->active_slot;
    uint32_t counter = si->counter + 1;
    const uint8_t *src = sv->data + sv->active_slot * GEN3_SLOT_SIZE;
    uint8_t *dst = img + dst_slot * GEN3_SLOT_SIZE;
    bool sb1_dirty = memcmp(sv->sb1, sv->sb1_orig, sizeof sv->sb1) != 0;
    for (int id = 0; id < GEN3_SECTORS; id++) {
        int pos = si->sector_for_id[id];
        uint8_t *d = dst + pos * GEN3_SECTOR_SIZE;
        memcpy(d, src + pos * GEN3_SECTOR_SIZE, GEN3_SECTOR_SIZE);
        size_t exact = storage_chunk_len(id);
        if (exact) {
            memcpy(d, sv->storage + (id - 5) * GEN3_SECTOR_DATA, exact);
            wr16(d + 0xFF6, gen3_sector_checksum(d, exact));
        }
        size_t sb1 = sb1_dirty ? sb1_chunk_len(sv->game, id) : 0;
        if (sb1) {
            memcpy(d, sv->sb1 + (id - 1) * GEN3_SECTOR_DATA, sb1);
            memset(d + sb1, 0, GEN3_SECTOR_DATA - sb1);
            wr16(d + 0xFF6, gen3_sector_checksum(d, sb1));
        }
        wr32(d + 0xFFC, counter);
    }
    /* Reparse and verify the result before handing it out. */
    gen3_save_t chk;
    char e2[160];
    if (gen3_save_load(&chk, img, sv->size, sv->game, e2, sizeof e2) != 0) {
        snprintf(err, errlen, "verification failed: %s", e2);
        free(img);
        return -1;
    }
    int ok = chk.active_slot == dst_slot && chk.slots[dst_slot].counter == counter &&
             memcmp(chk.storage, sv->storage, GEN3_STORAGE_SIZE) == 0 &&
             memcmp(chk.sb1, sv->sb1, sizeof sv->sb1) == 0 &&
             chk.tid == sv->tid && chk.sid == sv->sid && chk.party_count == sv->party_count &&
             memcmp(chk.party, sv->party, sizeof sv->party) == 0;
    /* the previously active slot must be byte-identical */
    ok = ok && memcmp(img + sv->active_slot * GEN3_SLOT_SIZE, sv->data + sv->active_slot * GEN3_SLOT_SIZE, GEN3_SLOT_SIZE) == 0;
    ok = ok && memcmp(img + 2 * GEN3_SLOT_SIZE, sv->data + 2 * GEN3_SLOT_SIZE, sv->size - 2 * GEN3_SLOT_SIZE) == 0;
    gen3_save_free(&chk);
    if (!ok) { snprintf(err, errlen, "verification failed: rebuilt save differs"); free(img); return -1; }
    *out = img;
    *out_len = sv->size;
    return 0;
}
