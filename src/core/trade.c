#include "core/trade.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "core/gen1.h"
#include "core/gen2.h"
#include "core/gen3.h"
#include "core/home.h"
#include "core/util.h"
#include "data/gen1_data.h"
#include "data/gen2_data.h"
#include "data/gen3_data.h"

/* Item ids: Gen II from pokecrystal constants/item_constants.asm, Gen III
 * from pokeemerald include/constants/items.h. */
enum { G2_KINGS_ROCK = 0x52, G2_METAL_COAT = 0x8F, G2_DRAGON_SCALE = 0x97, G2_UP_GRADE = 0xAC, G2_EVERSTONE = 0x70 };
enum { G3_KINGS_ROCK = 187, G3_DEEP_SEA_TOOTH = 192, G3_DEEP_SEA_SCALE = 193, G3_EVERSTONE = 195,
       G3_METAL_COAT = 199, G3_DRAGON_SCALE = 201, G3_UP_GRADE = 218 };

typedef struct { uint16_t from, to; uint8_t min_gen; uint8_t item2; uint16_t item3; } trade_evo_t;

static const trade_evo_t k_evos[] = {
    {64, 65, 1, 0, 0},     /* Kadabra -> Alakazam */
    {67, 68, 1, 0, 0},     /* Machoke -> Machamp */
    {75, 76, 1, 0, 0},     /* Graveler -> Golem */
    {93, 94, 1, 0, 0},     /* Haunter -> Gengar */
    {61, 186, 2, G2_KINGS_ROCK, G3_KINGS_ROCK},     /* Poliwhirl -> Politoed */
    {79, 199, 2, G2_KINGS_ROCK, G3_KINGS_ROCK},     /* Slowpoke -> Slowking */
    {95, 208, 2, G2_METAL_COAT, G3_METAL_COAT},     /* Onix -> Steelix */
    {123, 212, 2, G2_METAL_COAT, G3_METAL_COAT},    /* Scyther -> Scizor */
    {117, 230, 2, G2_DRAGON_SCALE, G3_DRAGON_SCALE},/* Seadra -> Kingdra */
    {137, 233, 2, G2_UP_GRADE, G3_UP_GRADE},        /* Porygon -> Porygon2 */
    {366, 367, 3, 0, G3_DEEP_SEA_TOOTH},            /* Clamperl -> Huntail */
    {366, 368, 3, 0, G3_DEEP_SEA_SCALE},            /* Clamperl -> Gorebyss */
};

int trade_target(int gen, int national, int item, bool *uses_item, int *needs_item) {
    if (uses_item) *uses_item = false;
    if (needs_item) *needs_item = 0;
    if ((gen == 2 && item == G2_EVERSTONE) || (gen == 3 && item == G3_EVERSTONE)) return 0;
    for (size_t i = 0; i < sizeof k_evos / sizeof k_evos[0]; i++) {
        const trade_evo_t *e = &k_evos[i];
        if (e->from != national || gen < e->min_gen) continue;
        int need = gen == 2 ? e->item2 : gen == 3 ? e->item3 : 0;
        if (e->min_gen > 1 && gen == 1) continue;
        if (!need) return e->to;
        if (needs_item && !*needs_item) *needs_item = need;
        if (item == need) {
            if (uses_item) *uses_item = true;
            return e->to;
        }
    }
    return 0;
}

static bool has_trade_evo(int gen, int national) {
    for (size_t i = 0; i < sizeof k_evos / sizeof k_evos[0]; i++)
        if (k_evos[i].from == national && gen >= k_evos[i].min_gen) return true;
    return false;
}

const char *trade_item_name(int gen, int item) {
    if (gen == 2 && item > 0 && item < 256) return gen2_item_name[item];
    if (gen == 3 && item > 0 && item < GEN3_NUM_ITEMS) return gen3_item_name[item];
    return "";
}

static void upper(const char *in, char *out, size_t n) {
    size_t i = 0;
    for (; in[i] && i + 1 < n; i++) out[i] = (char)toupper((unsigned char)in[i]);
    out[i] = 0;
}

/* Gen I/II nickname (11 bytes, 0x50-terminated): renamed only if it is the
 * old species' default name. */
static void rename_legacy(uint8_t *nick, int from, int to) {
    char cur[64], old[32], neu[32];
    gen2_decode_text(nick, 11, cur, sizeof cur);
    upper(pk_species_name_en[from], old, sizeof old);
    if (strcmp(cur, old) != 0) return;
    upper(pk_species_name_en[to], neu, sizeof neu);
    uint8_t tmp[11];
    if (gen2_encode_text(neu, tmp, 11) > 0) memcpy(nick, tmp, 11);
}

int trade_evolve_payload(int format, uint8_t *p, size_t len, char *why, size_t n) {
    bool uses = false;
    int need = 0, to = 0;
    if (format == REC_FMT_PK3) {
        if (len < GEN3_PK3_BOX_SIZE) { snprintf(why, n, "Damaged record."); return 0; }
        gen3_pk3_t pk;
        gen3_pk3_parse(p, &pk);
        if (!pk.checksum_ok || pk.bad_egg || !pk.national) { snprintf(why, n, "This Pokémon's data does not check out."); return 0; }
        if (pk.is_egg) { snprintf(why, n, "Eggs cannot evolve."); return 0; }
        to = trade_target(3, pk.national, pk.item, &uses, &need);
        if (!to) goto refuse3;
        if (pk.language != 1 && pk.language != 2) { snprintf(why, n, "Only English or Japanese Pokémon can be traded here."); return 0; }
        bool jp = pk.language == 1;
        uint8_t dec[48], hdr[32];
        memcpy(dec, pk.dec, 48);
        memcpy(hdr, p, 32);
        wr16(dec, gen3_national_to_internal[to]);
        if (uses) wr16(dec + 2, 0);
        char cur[64], old[32];
        gen3_decode_text(p + 8, 10, jp, cur, sizeof cur);
        if (jp) snprintf(old, sizeof old, "%s", pk_species_name_ja[pk.national]);
        else upper(pk_species_name_en[pk.national], old, sizeof old);
        if (strcmp(cur, old) == 0) {
            char neu[32];
            if (jp) snprintf(neu, sizeof neu, "%s", pk_species_name_ja[to]);
            else upper(pk_species_name_en[to], neu, sizeof neu);
            uint8_t nick[10];
            if (gen3_encode_text(neu, nick, 10, jp) > 0) memcpy(hdr + 8, nick, 10);
        }
        uint8_t out[GEN3_PK3_BOX_SIZE];
        gen3_pk3_encode(hdr, dec, out);
        gen3_pk3_t chk;
        gen3_pk3_parse(out, &chk);
        if (!chk.checksum_ok || chk.national != to || chk.pid != pk.pid || chk.otid != pk.otid || chk.exp != pk.exp ||
            memcmp(chk.ivs, pk.ivs, 6) != 0 || memcmp(chk.moves, pk.moves, sizeof pk.moves) != 0) {
            snprintf(why, n, "Verification failed; nothing changed.");
            return 0;
        }
        memcpy(p, out, GEN3_PK3_BOX_SIZE);
        return to;
    refuse3:
        if (pk.item == G3_EVERSTONE && has_trade_evo(3, pk.national)) snprintf(why, n, "It is holding an Everstone.");
        else if (need) snprintf(why, n, "Needs to hold %s.", trade_item_name(3, need));
        else snprintf(why, n, "Does not evolve by trade.");
        return 0;
    }
    if (format == REC_FMT_PK1) {
        if (len < GEN1_PAYLOAD_LEN || !gen1_payload_valid(p)) { snprintf(why, n, "This Pokémon's data does not check out."); return 0; }
        int from = gen1_internal_to_dex(p[0]);
        to = trade_target(1, from, 0, NULL, NULL);
        if (!to) { snprintf(why, n, "Does not evolve by trade in Red, Blue or Yellow."); return 0; }
        p[0] = gen1_dex_to_internal(to);
        /* stored types follow the species (Gen I type ids) */
        for (int k = 0; k < 2; k++) {
            uint8_t want = gen1_species[to].types[k];
            for (int t = 0; t < 0x1B; t++)
                if (gen1_type_to_gen3((uint8_t)t) == want) { p[5 + k] = (uint8_t)t; break; }
        }
        rename_legacy(p + 44, from, to);
        if (gen1_internal_to_dex(p[0]) != to || !gen1_payload_valid(p)) { snprintf(why, n, "Verification failed."); return 0; }
        return to;
    }
    if (format == REC_FMT_PK2) {
        if (len < GEN2_PAYLOAD_LEN || !gen2_payload_valid(p)) { snprintf(why, n, "This Pokémon's data does not check out."); return 0; }
        if (p[54] == 0xFD) { snprintf(why, n, "Eggs cannot evolve."); return 0; }
        int from = p[0];
        to = trade_target(2, from, p[1], &uses, &need);
        if (!to) {
            if (p[1] == G2_EVERSTONE && has_trade_evo(2, from)) snprintf(why, n, "It is holding an Everstone.");
            else if (need) snprintf(why, n, "Needs to hold %s.", trade_item_name(2, need));
            else snprintf(why, n, "Does not evolve by trade.");
            return 0;
        }
        p[0] = (uint8_t)to;
        p[54] = (uint8_t)to;
        if (uses) p[1] = 0;
        rename_legacy(p + 43, from, to);
        if (!gen2_payload_valid(p)) { snprintf(why, n, "Verification failed."); return 0; }
        return to;
    }
    snprintf(why, n, "Unknown record format.");
    return 0;
}
