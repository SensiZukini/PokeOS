#include "core/gen1_synth.h"

#include <ctype.h>
#include <string.h>

#include "core/gen2.h"
#include "core/gen3.h"
#include "data/gen1_data.h"
#include "data/gen3_data.h"

#define BOX_MONS    0x16
#define BOX_OTS     0x2AA
#define BOX_NICKS   0x386
#define PARTY_MONS  8
#define PARTY_OTS   0x110
#define PARTY_NICKS 0x152

static void put_be16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }

static uint8_t gen3_type_to_gen1(uint8_t t) {
    static const uint8_t map[17] = {0, 1, 2, 3, 4, 5, 7, 8, 0, 0, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A};
    return t < 17 ? map[t] : 0;
}

static void encode_or(const char *s, const char *fallback, uint8_t *dst, size_t max) {
    if (gen2_encode_text(s, dst, max) < 0) gen2_encode_text(fallback, dst, max);
}

static void mon_nickname(const gen1_synth_mon_t *m, uint8_t out[GEN1_NAME_LEN]) {
    if (m->nickname) { encode_or(m->nickname, "SYNTH", out, GEN1_NAME_LEN); return; }
    char up[32] = "";
    const char *n = pk_species_name_en[m->species];
    if (n) {
        size_t i = 0;
        for (; n[i] && i < sizeof up - 1; i++) up[i] = (char)toupper((unsigned char)n[i]);
        up[i] = 0;
    }
    encode_or(up, "MON", out, GEN1_NAME_LEN);
}

static void build_mon(const gen1_synth_mon_t *m, uint16_t tid, bool party, uint8_t *r) {
    memset(r, 0, party ? GEN1_MON_PARTY_SIZE : GEN1_MON_BOX_SIZE);
    r[0] = gen1_dex_to_internal(m->species);
    r[3] = m->level;
    r[5] = gen3_type_to_gen1(gen1_species[m->species].types[0]);
    r[6] = gen3_type_to_gen1(gen1_species[m->species].types[1]);
    r[7] = 45;
    for (int i = 0; i < 4; i++) {
        r[8 + i] = m->moves[i];
        r[29 + i] = m->moves[i] ? 25 : 0;
    }
    put_be16(r + 12, tid);
    const gen3_species_info_t *si = &gen3_species[gen3_national_to_internal[m->species]];
    uint32_t exp = gen3_exp_for_level(si->growth_rate, m->level);
    r[14] = (uint8_t)(exp >> 16); r[15] = (uint8_t)(exp >> 8); r[16] = (uint8_t)exp;
    for (int i = 0; i < 5; i++) put_be16(r + 17 + 2 * i, m->stat_exp);
    r[27] = (uint8_t)(m->dv_atk << 4 | (m->dv_def & 15));
    r[28] = (uint8_t)(m->dv_spe << 4 | (m->dv_spc & 15));
    gen1_pk1_t p;
    gen1_pk1_parse(r, false, NULL, NULL, &p);
    uint16_t hp = (uint16_t)gen1_calc_stat(&p, 0);
    put_be16(r + 1, hp);
    if (party) {
        r[33] = m->level;
        put_be16(r + 34, hp);
        for (int s = 1; s < 5; s++) put_be16(r + 36 + 2 * (s - 1), (uint16_t)gen1_calc_stat(&p, s));
    }
}

static void build_box(const gen1_synth_mon_t *const *mons, int n, uint16_t tid, uint8_t *b) {
    memset(b, 0, GEN1_BOX_SIZE);
    b[0] = (uint8_t)n;
    for (int i = 0; i < n; i++) {
        b[1 + i] = gen1_dex_to_internal(mons[i]->species);
        build_mon(mons[i], tid, false, b + BOX_MONS + i * GEN1_MON_BOX_SIZE);
        gen2_encode_text("SYNTH", b + BOX_OTS + i * GEN1_NAME_LEN, GEN1_NAME_LEN);
        mon_nickname(mons[i], b + BOX_NICKS + i * GEN1_NAME_LEN);
    }
    b[1 + n] = 0xFF;
}

static void dex_set(uint8_t *bits, int n) {
    if (n >= 1 && n <= GEN1_DEX_COUNT) bits[(n - 1) >> 3] |= (uint8_t)(1u << ((n - 1) & 7));
}

void gen1_synth_save(const gen1_synth_save_t *cfg, const gen1_synth_mon_t *party, int n_party,
                     const gen1_synth_mon_t *boxes, const bool *occupied, uint8_t *out) {
    memset(out, 0, GEN1_SAVE_SIZE);
    uint8_t *md = out + GEN1_OFF_MAIN;
    encode_or(cfg->trainer ? cfg->trainer : "SYNTH", "SYNTH", out + GEN1_OFF_PLAYER_NAME, GEN1_NAME_LEN);
    encode_or("RIVAL", "RIVAL", md + GEN1_MAIN_RIVAL, GEN1_NAME_LEN);
    put_be16(md + GEN1_MAIN_PLAYER_ID, cfg->tid);
    md[GEN1_MAIN_MONEY] = 0x01; md[GEN1_MAIN_MONEY + 1] = 0x23; md[GEN1_MAIN_MONEY + 2] = 0x45; /* 12345 */
    md[GEN1_MAIN_BADGES] = 0x0F;     /* first four badges */
    md[GEN1_MAIN_CUR_BOX] = (uint8_t)(cfg->cur_box | (cfg->boxes_initialized ? 0x80 : 0));
    md[GEN1_MAIN_PLAY_TIME] = 21;
    md[GEN1_MAIN_PLAY_TIME + 2] = 43;
    md[GEN1_MAIN_PLAY_TIME + 3] = 5;

    uint8_t *pd = out + GEN1_OFF_PARTY;
    if (n_party > GEN1_PARTY_SLOTS) n_party = GEN1_PARTY_SLOTS;
    pd[0] = (uint8_t)n_party;
    for (int i = 0; i < n_party; i++) {
        pd[1 + i] = gen1_dex_to_internal(party[i].species);
        build_mon(&party[i], cfg->tid, true, pd + PARTY_MONS + i * GEN1_MON_PARTY_SIZE);
        gen2_encode_text("SYNTH", pd + PARTY_OTS + i * GEN1_NAME_LEN, GEN1_NAME_LEN);
        mon_nickname(&party[i], pd + PARTY_NICKS + i * GEN1_NAME_LEN);
        dex_set(md + GEN1_MAIN_DEX_OWNED, party[i].species);
        dex_set(md + GEN1_MAIN_DEX_SEEN, party[i].species);
    }
    pd[1 + n_party] = 0xFF;

    int corrupt_done = 0;
    for (int b = 0; b < GEN1_BOXES; b++) {
        const gen1_synth_mon_t *list[GEN1_BOX_SLOTS];
        int n = 0;
        for (int s = 0; s < GEN1_BOX_SLOTS; s++) {
            int k = b * GEN1_BOX_SLOTS + s;
            if (boxes && occupied && occupied[k]) {
                list[n++] = &boxes[k];
                dex_set(md + GEN1_MAIN_DEX_OWNED, boxes[k].species);
                dex_set(md + GEN1_MAIN_DEX_SEEN, boxes[k].species);
            }
        }
        if (b == cfg->cur_box) {
            build_box(list, n, cfg->tid, out + GEN1_OFF_CUR_BOX);
            if (cfg->boxes_initialized) build_box(list, 0, cfg->tid, out + gen1_box_file_offset(b));
        } else if (cfg->boxes_initialized) {
            build_box(list, n, cfg->tid, out + gen1_box_file_offset(b));
        }
    }
    dex_set(md + GEN1_MAIN_DEX_SEEN, 16);   /* seen-only entry (Pidgey) */
    if (cfg->boxes_initialized) {
        for (int bank = 0; bank < 2; bank++) {
            uint32_t base = bank ? 0x6000u : 0x4000u;
            for (int i = 0; i < 6; i++) {
                int b = bank * 6 + i;
                out[base + GEN1_BANK_BOX_SUMS + (uint32_t)i] =
                    gen1_checksum(out + gen1_box_file_offset(b), GEN1_BOX_SIZE);
                if ((cfg->corrupt_box || cfg->corrupt_box_list) && !corrupt_done && b != cfg->cur_box) {
                    if (cfg->corrupt_box) out[base + GEN1_BANK_BOX_SUMS + (uint32_t)i] ^= 0x5A;
                    if (cfg->corrupt_box_list) out[gen1_box_file_offset(b) + 1] = 0x1F;   /* MissingNo. */
                    corrupt_done = 1;
                }
            }
            out[base + GEN1_BANK_ALL_SUM] = gen1_checksum(out + base, 6 * GEN1_BOX_SIZE);
        }
    }
    out[GEN1_OFF_CHECKSUM] = gen1_checksum(out + GEN1_OFF_PLAYER_NAME, GEN1_OFF_CHECKSUM - GEN1_OFF_PLAYER_NAME);
}
