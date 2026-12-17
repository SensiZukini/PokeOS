#include "core/convert.h"

#include <stdio.h>
#include <string.h>

#include "data/gen1_data.h"

#define BASE_HAPPINESS 70
#define STRUGGLE 165
#define MAGNEMITE 81
#define MAGNETON 82
#define GEN1_ELECTRIC 0x17

uint8_t pk_capsule_item_from_catch_rate(uint8_t c) {
    /* data/items/catch_rate_items.asm */
    static const uint8_t tbl[][2] = {
        {0x19, 0x92}, {0x2D, 0x53}, {0x32, 0xAE}, {0x5A, 0xAD}, {0x64, 0xAD}, {0x78, 0xAD},
        {0x87, 0xAD}, {0xBE, 0xAD}, {0xC3, 0xAD}, {0xDC, 0xAD}, {0xFA, 0xAD}, {0xFF, 0xAD},
    };
    if (c == 0) return 0;
    for (size_t i = 0; i < sizeof tbl / sizeof tbl[0]; i++)
        if (tbl[i][0] == c) return tbl[i][1];
    return c;
}

static uint8_t gen3_type_to_gen1(uint8_t t) {
    static const uint8_t m[17] = {0, 1, 2, 3, 4, 5, 7, 8, 0, 0, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A};
    return t < 17 ? m[t] : 0;
}

int pk_convert_1to2(const uint8_t in[GEN1_PAYLOAD_LEN], uint8_t out[GEN2_PAYLOAD_LEN], char *why, size_t n) {
    if (!gen1_payload_valid(in)) { snprintf(why, n, "Stored Gen I data failed validation."); return -1; }
    int dex = gen1_internal_to_dex(in[0]);
    memset(out, 0, GEN2_PAYLOAD_LEN);
    out[0] = (uint8_t)dex;
    out[1] = pk_capsule_item_from_catch_rate(in[7]);
    memcpy(out + 2, in + 8, 4);      /* moves */
    memcpy(out + 6, in + 12, 2);     /* OT ID */
    memcpy(out + 8, in + 14, 3);     /* EXP */
    memcpy(out + 11, in + 17, 10);   /* stat EXP */
    memcpy(out + 21, in + 27, 2);    /* DVs */
    memcpy(out + 23, in + 29, 4);    /* PP */
    out[27] = BASE_HAPPINESS;
    out[31] = in[3];                 /* level */
    memcpy(out + 32, in + 33, GEN1_NAME_LEN);   /* OT name */
    memcpy(out + 43, in + 44, GEN1_NAME_LEN);   /* nickname */
    out[54] = (uint8_t)dex;
    if (!gen2_payload_valid(out)) { snprintf(why, n, "Conversion produced invalid Gen II data."); return -1; }
    return 0;
}

int pk_convert_2to1(const uint8_t in[GEN2_PAYLOAD_LEN], uint8_t out[GEN1_PAYLOAD_LEN], char *why, size_t n) {
    if (!gen2_payload_valid(in)) { snprintf(why, n, "Stored Gen II data failed validation."); return -1; }
    if (in[54] == GEN2_SPECIES_EGG) { snprintf(why, n, "Eggs cannot go to Red, Blue or Yellow."); return -1; }
    if (in[0] > GEN1_DEX_MAX) { snprintf(why, n, "This Pokémon does not exist in Red, Blue or Yellow."); return -1; }
    for (int i = 0; i < 4; i++)
        if (in[2 + i] > STRUGGLE) { snprintf(why, n, "It knows a move that Red, Blue and Yellow do not have."); return -1; }
    if (GEN2_ITEM_IS_MAIL(in[1])) { snprintf(why, n, "It is holding Mail; take the Mail first."); return -1; }
    memset(out, 0, GEN1_PAYLOAD_LEN);
    out[0] = gen1_dex_to_internal(in[0]);
    out[3] = in[31];
    if (in[0] == MAGNEMITE || in[0] == MAGNETON) {
        out[5] = out[6] = GEN1_ELECTRIC;
    } else {
        out[5] = gen3_type_to_gen1(gen1_species[in[0]].types[0]);
        out[6] = gen3_type_to_gen1(gen1_species[in[0]].types[1]);
    }
    out[7] = in[1];                  /* held item -> catch-rate byte */
    memcpy(out + 8, in + 2, 4);
    memcpy(out + 12, in + 6, 2);
    memcpy(out + 14, in + 8, 3);
    memcpy(out + 17, in + 11, 10);
    memcpy(out + 27, in + 21, 2);
    memcpy(out + 29, in + 23, 4);
    memcpy(out + 33, in + 32, GEN1_NAME_LEN);
    memcpy(out + 44, in + 43, GEN1_NAME_LEN);
    gen1_pk1_t p;
    gen1_payload_parse(out, &p);
    int hp = gen1_calc_stat(&p, 0);
    out[1] = (uint8_t)(hp >> 8);
    out[2] = (uint8_t)hp;
    if (!gen1_payload_valid(out)) { snprintf(why, n, "Conversion produced invalid Gen I data."); return -1; }
    return 0;
}
