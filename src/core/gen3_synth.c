#include "core/gen3_synth.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "core/util.h"
#include "data/gen3_data.h"

void gen3_synth_pk3(const gen3_synth_mon_t *m, uint16_t tid, uint16_t sid, uint8_t raw[GEN3_PK3_BOX_SIZE]) {
    uint8_t hdr[32] = {0}, dec[48] = {0};
    uint32_t otid = ((uint32_t)sid << 16) | tid;
    wr32(hdr, m->pid);
    wr32(hdr + 4, otid);
    char nick[16];
    if (m->nickname) snprintf(nick, sizeof nick, "%s", m->nickname);
    else {
        snprintf(nick, sizeof nick, "%s", pk_species_name_en[m->national]);
        for (char *c = nick; *c; c++) *c = (char)toupper((unsigned char)*c);
    }
    memset(hdr + 8, 0xFF, 10);
    if (gen3_encode_text(nick, hdr + 8, 10, false) < 0) gen3_encode_text("SYNTH", hdr + 8, 10, false);
    hdr[0x12] = 2;                       /* English */
    hdr[0x13] = m->egg ? 0x06 : 0x02;    /* hasSpecies (+ useEggName) */
    memset(hdr + 0x14, 0xFF, 7);
    gen3_encode_text("SYNTH", hdr + 0x14, 7, false);
    uint16_t internal = gen3_national_to_internal[m->national];
    const gen3_species_info_t *si = &gen3_species[internal];
    wr16(dec + 0, internal);
    wr16(dec + 2, m->item);
    wr32(dec + 4, gen3_exp_for_level(si->growth_rate, m->level));
    dec[9] = 70;
    for (int i = 0; i < 4; i++) { wr16(dec + 12 + 2 * i, m->moves[i]); dec[12 + 8 + i] = m->moves[i] ? 20 : 0; }
    uint16_t origins = (uint16_t)((m->level & 0x7F) | (3u << 7) | (4u << 11)); /* met lv, Emerald, Poké Ball */
    dec[36 + 1] = 16;                     /* met location (synthetic) */
    wr16(dec + 36 + 2, origins);
    uint32_t iv = 0;
    uint32_t seed = m->pid * 1103515245u + 12345u;
    for (int i = 0; i < 6; i++) { seed = seed * 1103515245u + 12345u; iv |= ((seed >> 16) & 31) << (5 * i); }
    if (m->egg) iv |= 1u << 30;
    iv |= (m->pid & 1) << 31;
    wr32(dec + 36 + 4, iv);
    gen3_pk3_encode(hdr, dec, raw);
}

static void put_sector(uint8_t *sec, int id, const uint8_t *data, size_t len, uint32_t counter) {
    memset(sec, 0, GEN3_SECTOR_SIZE);
    memcpy(sec, data, len);
    wr16(sec + 0xFF4, (uint16_t)id);
    wr16(sec + 0xFF6, gen3_sector_checksum(sec, len));
    wr32(sec + 0xFF8, GEN3_SIGNATURE);
    wr32(sec + 0xFFC, counter);
}

static void build_slot(const gen3_synth_save_t *c, const uint8_t *storage, uint32_t counter, uint8_t *slot) {
    uint8_t sb2[GEN3_SECTOR_DATA] = {0}, sb1[4][GEN3_SECTOR_DATA];
    memset(sb1, 0, sizeof sb1);
    memset(sb2, 0xFF, 8);
    gen3_encode_text(c->trainer ? c->trainer : "PKOS", sb2, 8, false);
    sb2[8] = 0;
    wr16(sb2 + 0x0A, c->tid);
    wr16(sb2 + 0x0C, c->sid);
    wr16(sb2 + 0x0E, 12);
    sb2[0x10] = 34;
    sb2[0x11] = 56;
    size_t sb2_len;
    switch (c->game) {
    case GEN3_GAME_RS: sb2_len = 0x890; break;
    case GEN3_GAME_FRLG: sb2_len = 0xF24; sb2[0xAC] = 1; wr32(sb2 + 0xF20, 0x13572468u); break;
    default: sb2_len = 0xF2C; wr32(sb2 + 0xAC, 0x2468ACE1u); break;
    }
    /* a few owned/seen dex flags so the trainer card has data */
    sb2[0x28] = 0x07; sb2[0x5C] = 0x0F;
    sb2[0x50] = 0xA5; /* filler that keeps E/FRLG lengths distinguishable */
    if (c->game != GEN3_GAME_RS) sb2[0x8A0] = 0x5A;
    if (c->game == GEN3_GAME_E) sb2[0xF28] = 0x33;
    /* party: one member copied from box 1 slot 1 if present */
    size_t pc = c->game == GEN3_GAME_FRLG ? 0x34 : 0x234;
    sb1[0][pc] = 0;
    for (int pos = 0; pos < GEN3_SECTORS; pos++) {
        int id = (pos + 14 - c->rotation) % 14;  /* section id stored at this position */
        uint8_t *sec = slot + pos * GEN3_SECTOR_SIZE;
        if (id == 0) put_sector(sec, 0, sb2, sb2_len, counter);
        else if (id <= 4) put_sector(sec, id, sb1[id - 1], GEN3_SECTOR_DATA, counter);
        else {
            size_t off = (size_t)(id - 5) * GEN3_SECTOR_DATA;
            size_t len = GEN3_STORAGE_SIZE - off < GEN3_SECTOR_DATA ? GEN3_STORAGE_SIZE - off : GEN3_SECTOR_DATA;
            put_sector(sec, id, storage + off, len, counter);
        }
    }
}

void gen3_synth_save(const gen3_synth_save_t *c, const uint8_t (*boxes)[GEN3_PK3_BOX_SIZE], const bool *occ,
                     int n, uint8_t *out) {
    static uint8_t storage[GEN3_STORAGE_SIZE];
    memset(storage, 0, sizeof storage);
    for (int i = 0; i < n && i < GEN3_BOXES * GEN3_BOX_SLOTS; i++)
        if (occ[i]) memcpy(storage + 4 + i * GEN3_PK3_BOX_SIZE, boxes[i], GEN3_PK3_BOX_SIZE);
    for (int b = 0; b < GEN3_BOXES; b++) {
        char name[16];
        snprintf(name, sizeof name, "BOX %d", b + 1);
        gen3_encode_text(name, storage + 0x8344 + b * 9, 9, false);
        storage[0x83C2 + b] = (uint8_t)(b % 16);
    }
    memset(out, 0xFF, GEN3_SAVE_SIZE);
    memset(out, 0, 2 * GEN3_SLOT_SIZE);
    int newest = (int)(c->counter & 1);
    build_slot(c, storage, c->counter, out + newest * GEN3_SLOT_SIZE);
    if (c->second_slot_valid && c->counter > 0) {
        /* older slot: same data but box 1 slot 1 empty, counter-1 */
        static uint8_t older[GEN3_STORAGE_SIZE];
        memcpy(older, storage, sizeof older);
        memset(older + 4, 0, GEN3_PK3_BOX_SIZE);
        build_slot(c, older, c->counter - 1, out + (1 - newest) * GEN3_SLOT_SIZE);
    }
}
