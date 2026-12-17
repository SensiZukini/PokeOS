#include "core/gen2_synth.h"

#include <ctype.h>
#include <string.h>

#include "core/gen3.h"
#include "data/gen3_data.h"

#define PARTY_SPECIES 0x001
#define PARTY_MONS    0x008
#define PARTY_OTS     0x128
#define PARTY_NICKS   0x16A
#define DEX_CAUGHT    0x1C2
#define DEX_SEEN      0x1E2
#define BOX_SPECIES   0x001
#define BOX_MONS      0x016
#define BOX_OTS       0x296
#define BOX_NICKS     0x372
#define BOX_BLOCK     0x44E

static void put_be16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }

static void encode_or(const char *s, const char *fallback, uint8_t *dst, size_t max) {
    if (gen2_encode_text(s, dst, max) < 0) gen2_encode_text(fallback, dst, max);
}

static void mon_nickname(const gen2_synth_mon_t *m, uint8_t out[GEN2_NAME_LEN]) {
    if (m->egg) { encode_or("EGG", "EGG", out, GEN2_NAME_LEN); return; }
    if (m->nickname) { encode_or(m->nickname, "SYNTH", out, GEN2_NAME_LEN); return; }
    char up[32] = "";
    const char *n = pk_species_name_en[m->species];
    if (n) {
        size_t i = 0;
        for (; n[i] && i < sizeof up - 1; i++) up[i] = (char)toupper((unsigned char)n[i]);
        up[i] = 0;
    }
    encode_or(up, "MON", out, GEN2_NAME_LEN);
}

static void build_mon(const gen2_synth_mon_t *m, uint16_t tid, bool party, uint8_t *r) {
    memset(r, 0, party ? GEN2_MON_PARTY_SIZE : GEN2_MON_BOX_SIZE);
    r[0] = m->species;
    r[1] = m->item;
    for (int i = 0; i < 4; i++) {
        r[2 + i] = m->moves[i];
        r[23 + i] = m->moves[i] ? 20 : 0;
    }
    put_be16(r + 6, tid);
    const gen3_species_info_t *si = &gen3_species[gen3_national_to_internal[m->species]];
    uint32_t exp = gen3_exp_for_level(si->growth_rate, m->level);
    r[8] = (uint8_t)(exp >> 16); r[9] = (uint8_t)(exp >> 8); r[10] = (uint8_t)exp;
    r[21] = (uint8_t)(m->dv_atk << 4 | (m->dv_def & 15));
    r[22] = (uint8_t)(m->dv_spe << 4 | (m->dv_spc & 15));
    r[27] = m->egg ? 20 : 70;
    r[31] = m->level;
    if (party) {
        gen2_pk2_t p;
        gen2_pk2_parse(r, false, NULL, NULL, GEN2_GAME_GS, &p);
        uint16_t hp = (uint16_t)gen2_calc_stat(&p, 0);
        put_be16(r + 34, hp);
        put_be16(r + 36, hp);
        for (int s = 1; s < 6; s++) put_be16(r + 38 + 2 * (s - 1), (uint16_t)gen2_calc_stat(&p, s));
    }
}

static void build_box(const gen2_synth_mon_t *const *mons, int n, uint16_t tid, uint8_t *b) {
    memset(b, 0, BOX_BLOCK);
    b[0] = (uint8_t)n;
    for (int i = 0; i < n; i++) {
        b[BOX_SPECIES + i] = mons[i]->egg ? GEN2_SPECIES_EGG : mons[i]->species;
        build_mon(mons[i], tid, false, b + BOX_MONS + i * GEN2_MON_BOX_SIZE);
        gen2_encode_text("SYNTH", b + BOX_OTS + i * GEN2_NAME_LEN, GEN2_NAME_LEN);
        mon_nickname(mons[i], b + BOX_NICKS + i * GEN2_NAME_LEN);
    }
    b[BOX_SPECIES + n] = 0xFF;
}

static void dex_set(uint8_t *bits, int n) {
    if (n >= 1 && n <= GEN2_DEX_MAX) bits[(n - 1) >> 3] |= (uint8_t)(1u << ((n - 1) & 7));
}

void gen2_synth_save(const gen2_synth_save_t *cfg, const gen2_synth_mon_t *party, int n_party,
                     const gen2_synth_mon_t *boxes, const bool *occupied, uint8_t *out) {
    const gen2_layout_t *L = gen2_layout(cfg->game);
    memset(out, 0, GEN2_SAVE_SIZE);
    uint8_t data[0xD60];
    memset(data, 0, sizeof data);

    put_be16(data, cfg->tid);
    encode_or(cfg->trainer ? cfg->trainer : "SYNTH", "SYNTH", data + L->player_name, GEN2_NAME_LEN);
    encode_or("RIVAL", "RIVAL", data + L->rival_name, GEN2_NAME_LEN);
    put_be16(data + L->play_time, 12);
    data[L->play_time + 2] = 34;
    data[L->play_time + 3] = 56;
    data[L->money] = 0x00; data[L->money + 1] = 0x0B; data[L->money + 2] = 0xB8; /* 3000 */
    data[L->badges] = 0x07;      /* first three Johto badges */
    data[L->cur_box] = cfg->cur_box;
    for (int i = 0; i < GEN2_BOXES; i++) {
        char nm[8];
        nm[0] = 'B'; nm[1] = 'O'; nm[2] = 'X';
        if (i + 1 >= 10) { nm[3] = '1'; nm[4] = (char)('0' + (i + 1) % 10); nm[5] = 0; }
        else { nm[3] = (char)('1' + i); nm[4] = 0; }
        gen2_encode_text(nm, data + L->box_names + i * GEN2_BOX_NAME_LEN, GEN2_BOX_NAME_LEN);
    }

    uint8_t *pd = data + L->pokemon_data;
    if (n_party > GEN2_PARTY_SLOTS) n_party = GEN2_PARTY_SLOTS;
    pd[0] = (uint8_t)n_party;
    for (int i = 0; i < n_party; i++) {
        pd[PARTY_SPECIES + i] = party[i].egg ? GEN2_SPECIES_EGG : party[i].species;
        build_mon(&party[i], cfg->tid, true, pd + PARTY_MONS + i * GEN2_MON_PARTY_SIZE);
        gen2_encode_text("SYNTH", pd + PARTY_OTS + i * GEN2_NAME_LEN, GEN2_NAME_LEN);
        mon_nickname(&party[i], pd + PARTY_NICKS + i * GEN2_NAME_LEN);
        if (!party[i].egg) { dex_set(pd + DEX_CAUGHT, party[i].species); dex_set(pd + DEX_SEEN, party[i].species); }
    }
    pd[PARTY_SPECIES + n_party] = 0xFF;

    for (int b = 0; b < GEN2_BOXES; b++) {
        const gen2_synth_mon_t *list[GEN2_BOX_SLOTS];
        int n = 0;
        for (int s = 0; s < GEN2_BOX_SLOTS; s++) {
            int k = b * GEN2_BOX_SLOTS + s;
            if (boxes && occupied && occupied[k]) {
                list[n++] = &boxes[k];
                if (!boxes[k].egg) { dex_set(pd + DEX_CAUGHT, boxes[k].species); dex_set(pd + DEX_SEEN, boxes[k].species); }
            }
        }
        if (b == cfg->cur_box) {
            /* the live copy goes to the active box; the bank slot keeps a
             * stale (empty) copy, as after a box switch in-game */
            build_box(list, n, cfg->tid, out + L->active_box);
            build_box(list, 0, cfg->tid, out + gen2_box_file_offset(b));
        } else {
            build_box(list, n, cfg->tid, out + gen2_box_file_offset(b));
        }
    }
    dex_set(pd + DEX_SEEN, 16);  /* seen-only entry (Pidgey) */

    uint16_t sum = gen2_checksum(data, L->data_len);
    out[0x2008] = 99;
    memcpy(out + L->main_data, data, L->data_len);
    out[L->main_checksum] = (uint8_t)sum;
    out[L->main_checksum + 1] = (uint8_t)(sum >> 8);
    out[L->main_checksum + 2] = 127;
    if (cfg->corrupt_main) out[L->main_data + 0x10] ^= 0x5A;
    if (cfg->write_backup) {
        out[L->backup_check1] = 99;
        for (int i = 0; i < L->backup_pieces; i++)
            memcpy(out + L->backup[i].file_off, data + L->backup[i].data_off, L->backup[i].len);
        out[L->backup_checksum] = (uint8_t)sum;
        out[L->backup_checksum + 1] = (uint8_t)(sum >> 8);
        out[L->backup_check2] = 127;
    }
    if (L->player_gender >= 0) out[L->player_gender] = cfg->gender & 1;
}
