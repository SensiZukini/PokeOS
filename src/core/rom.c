#include "core/rom.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/util.h"

#define X CAP_EXPERIMENTAL
#define U CAP_UNSUPPORTED
/* Gen III English builds: parser + transactional box writes implemented and
 * tested on synthetic fixtures only -> EXPERIMENTAL until real-save evidence. */
#define CAPS_G3_EN {X, X, X, X, X, X}
/* Other languages: same structures per pret, but writes stay disabled until
 * verified on real saves of that language. */
#define CAPS_G3_INTL {X, X, X, X, U, X}
/* Gen I, Japanese Gen II: launch only; adapters not implemented. */
#define CAPS_LAUNCH {X, U, U, U, U, U}
/* International Gen II: read-only adapter (core/gen2.c), synthetic-fixture
 * tested; no write path exists. */
#define CAPS_G2_READ {X, X, X, X, U, X}
#define CAPS_G1_READ {X, X, X, X, U, X}

#define G3C(code, title, lang, year, game, region, caps) \
    {"gba.pokemon." code, PK_PLAT_GBA, code, -1, title, region, lang, 3, year, game, "gpsp", caps}
#define G3(code, rev, title, lang, year, game) \
    G3C(code, title, #lang, year, game, (game) == GEN3_GAME_FRLG ? "Kanto" : "Hoenn", CAPS_FOR_##lang)
#define CAPS_FOR_en CAPS_G3_EN
#define CAPS_FOR_ja CAPS_G3_INTL
#define CAPS_FOR_de CAPS_G3_INTL
#define CAPS_FOR_fr CAPS_G3_INTL
#define CAPS_FOR_it CAPS_G3_INTL
#define CAPS_FOR_es CAPS_G3_INTL

static const pk_game_entry_t k_registry[] = {
    /* Hoenn */
    G3("AXVE", -1, "Pokémon Ruby", en, 2002, GEN3_GAME_RS),
    G3("AXPE", -1, "Pokémon Sapphire", en, 2002, GEN3_GAME_RS),
    G3("AXVP", -1, "Pokémon Ruby", en, 2003, GEN3_GAME_RS),
    G3("AXPP", -1, "Pokémon Sapphire", en, 2003, GEN3_GAME_RS),
    G3("AXVJ", -1, "ポケットモンスター ルビー", ja, 2002, GEN3_GAME_RS),
    G3("AXPJ", -1, "ポケットモンスター サファイア", ja, 2002, GEN3_GAME_RS),
    G3("AXVD", -1, "Pokémon Rubin", de, 2003, GEN3_GAME_RS),
    G3("AXPD", -1, "Pokémon Saphir", de, 2003, GEN3_GAME_RS),
    G3("AXVF", -1, "Pokémon Rubis", fr, 2003, GEN3_GAME_RS),
    G3("AXPF", -1, "Pokémon Saphir", fr, 2003, GEN3_GAME_RS),
    G3("AXVI", -1, "Pokémon Rubino", it, 2003, GEN3_GAME_RS),
    G3("AXPI", -1, "Pokémon Zaffiro", it, 2003, GEN3_GAME_RS),
    G3("AXVS", -1, "Pokémon Rubí", es, 2003, GEN3_GAME_RS),
    G3("AXPS", -1, "Pokémon Zafiro", es, 2003, GEN3_GAME_RS),
    G3("BPEE", -1, "Pokémon Emerald", en, 2005, GEN3_GAME_E),
    G3("BPEP", -1, "Pokémon Emerald", en, 2005, GEN3_GAME_E),
    G3("BPEJ", -1, "ポケットモンスター エメラルド", ja, 2004, GEN3_GAME_E),
    G3("BPED", -1, "Pokémon Smaragd", de, 2005, GEN3_GAME_E),
    G3("BPEF", -1, "Pokémon Émeraude", fr, 2005, GEN3_GAME_E),
    G3("BPEI", -1, "Pokémon Smeraldo", it, 2005, GEN3_GAME_E),
    G3("BPES", -1, "Pokémon Esmeralda", es, 2005, GEN3_GAME_E),
    /* Kanto (Gen III) */
    G3("BPRE", -1, "Pokémon FireRed", en, 2004, GEN3_GAME_FRLG),
    G3("BPGE", -1, "Pokémon LeafGreen", en, 2004, GEN3_GAME_FRLG),
    G3("BPRP", -1, "Pokémon FireRed", en, 2004, GEN3_GAME_FRLG),
    G3("BPGP", -1, "Pokémon LeafGreen", en, 2004, GEN3_GAME_FRLG),
    G3("BPRJ", -1, "ポケットモンスター ファイアレッド", ja, 2004, GEN3_GAME_FRLG),
    G3("BPGJ", -1, "ポケットモンスター リーフグリーン", ja, 2004, GEN3_GAME_FRLG),
    G3("BPRD", -1, "Pokémon Feuerrote", de, 2004, GEN3_GAME_FRLG),
    G3("BPGD", -1, "Pokémon Blattgrüne", de, 2004, GEN3_GAME_FRLG),
    G3("BPRF", -1, "Pokémon Rouge Feu", fr, 2004, GEN3_GAME_FRLG),
    G3("BPGF", -1, "Pokémon Vert Feuille", fr, 2004, GEN3_GAME_FRLG),
    G3("BPRI", -1, "Pokémon Rosso Fuoco", it, 2004, GEN3_GAME_FRLG),
    G3("BPGI", -1, "Pokémon Verde Foglia", it, 2004, GEN3_GAME_FRLG),
    G3("BPRS", -1, "Pokémon Rojo Fuego", es, 2004, GEN3_GAME_FRLG),
    G3("BPGS", -1, "Pokémon Verde Hoja", es, 2004, GEN3_GAME_FRLG),
    /* Gen I / II -- identified by header title. The header cannot
     * distinguish English/French/German/... international builds, so
     * language is "intl" unless the destination code is Japan.  Red, Blue
     * and Yellow share one save layout (core/gen1.h). */
    {"gb.pokemon.red", PK_PLAT_GB, "POKEMON RED", -1, "Pokémon Red", "Kanto", "intl", 1, 1998, GEN3_GAME_UNKNOWN, "gambatte", CAPS_G1_READ, GEN2_GAME_UNKNOWN, true},
    {"gb.pokemon.blue", PK_PLAT_GB, "POKEMON BLUE", -1, "Pokémon Blue", "Kanto", "intl", 1, 1998, GEN3_GAME_UNKNOWN, "gambatte", CAPS_G1_READ, GEN2_GAME_UNKNOWN, true},
    {"gb.pokemon.yellow", PK_PLAT_GBC, "POKEMON YELLOW", -1, "Pokémon Yellow", "Kanto", "intl", 1, 1999, GEN3_GAME_UNKNOWN, "gambatte", CAPS_G1_READ, GEN2_GAME_UNKNOWN, true},
    /* Japanese releases use a different save layout: launch only. */
    {"gb.pokemon.red.ja", PK_PLAT_GB, "POKEMON RED", -1, "ポケットモンスター 赤", "Kanto", "ja", 1, 1996, GEN3_GAME_UNKNOWN, "gambatte", CAPS_LAUNCH},
    {"gb.pokemon.green", PK_PLAT_GB, "POKEMON GREEN", -1, "Pokémon Green", "Kanto", "ja", 1, 1996, GEN3_GAME_UNKNOWN, "gambatte", CAPS_LAUNCH},
    {"gb.pokemon.blue.ja", PK_PLAT_GB, "POKEMON BLUE", -1, "ポケットモンスター 青", "Kanto", "ja", 1, 1996, GEN3_GAME_UNKNOWN, "gambatte", CAPS_LAUNCH},
    {"gb.pokemon.yellow.ja", PK_PLAT_GBC, "POKEMON YELLOW", -1, "ポケットモンスター ピカチュウ", "Kanto", "ja", 1, 1998, GEN3_GAME_UNKNOWN, "gambatte", CAPS_LAUNCH},
    /* Gen II international (destination code != Japan). Gold/Silver share
     * one save layout; Crystal has its own (core/gen2.h). */
    {"gbc.pokemon.gold", PK_PLAT_GBC, "POKEMON_GLD", -1, "Pokémon Gold", "Johto", "intl", 2, 2000, GEN3_GAME_UNKNOWN, "gambatte", CAPS_G2_READ, GEN2_GAME_GS},
    {"gbc.pokemon.silver", PK_PLAT_GBC, "POKEMON_SLV", -1, "Pokémon Silver", "Johto", "intl", 2, 2000, GEN3_GAME_UNKNOWN, "gambatte", CAPS_G2_READ, GEN2_GAME_GS},
    {"gbc.pokemon.crystal", PK_PLAT_GBC, "PM_CRYSTAL", -1, "Pokémon Crystal", "Johto", "intl", 2, 2001, GEN3_GAME_UNKNOWN, "gambatte", CAPS_G2_READ, GEN2_GAME_C},
    /* Japanese Gen II: different save layout, adapter not implemented. */
    {"gbc.pokemon.gold.ja", PK_PLAT_GBC, "POKEMON_GLD", -1, "ポケットモンスター 金", "Johto", "ja", 2, 1999, GEN3_GAME_UNKNOWN, "gambatte", CAPS_LAUNCH},
    {"gbc.pokemon.silver.ja", PK_PLAT_GBC, "POKEMON_SLV", -1, "ポケットモンスター 銀", "Johto", "ja", 2, 1999, GEN3_GAME_UNKNOWN, "gambatte", CAPS_LAUNCH},
    {"gbc.pokemon.crystal.ja", PK_PLAT_GBC, "PM_CRYSTAL", -1, "ポケットモンスター クリスタル", "Johto", "ja", 2, 2000, GEN3_GAME_UNKNOWN, "gambatte", CAPS_LAUNCH},
};
#undef X
#undef U

const pk_game_entry_t *pk_registry(int *count) {
    *count = (int)PK_ARRAY_LEN(k_registry);
    return k_registry;
}

const char *pk_platform_name(pk_platform_t p) {
    switch (p) {
    case PK_PLAT_GB: return "Game Boy";
    case PK_PLAT_GBC: return "Game Boy Color";
    case PK_PLAT_GBA: return "Game Boy Advance";
    default: return "Unknown";
    }
}

const char *pk_cap_name(pk_cap_status_t s) {
    return s == CAP_VERIFIED ? "verified" : s == CAP_EXPERIMENTAL ? "experimental" : "unsupported";
}

static const uint8_t k_nintendo_logo_gba_start[4] = {0x24, 0xFF, 0xAE, 0x51};
static const uint8_t k_nintendo_logo_gb_start[4] = {0xCE, 0xED, 0x66, 0x66};

static void identify_header(const uint8_t *rom, size_t len, pk_rom_info_t *o) {
    if (len >= 0xC0 && memcmp(rom + 4, k_nintendo_logo_gba_start, 4) == 0) {
        o->platform = PK_PLAT_GBA;
        memcpy(o->title, rom + 0xA0, 12);
        o->title[12] = 0;
        memcpy(o->code, rom + 0xAC, 4);
        o->code[4] = 0;
        o->revision = rom[0xBC];
        uint8_t chk = 0;
        for (int i = 0xA0; i <= 0xBC; i++) chk = (uint8_t)(chk - rom[i]);
        chk = (uint8_t)(chk - 0x19);
        o->header_ok = chk == rom[0xBD];
        int n;
        const pk_game_entry_t *r = pk_registry(&n);
        for (int i = 0; i < n; i++)
            if (r[i].platform == PK_PLAT_GBA && strcmp(r[i].code, o->code) == 0 &&
                (r[i].revision < 0 || r[i].revision == o->revision)) { o->entry = &r[i]; break; }
    } else if (len >= 0x150 && memcmp(rom + 0x104, k_nintendo_logo_gb_start, 4) == 0) {
        o->platform = (rom[0x143] & 0x80) ? PK_PLAT_GBC : PK_PLAT_GB;
        memcpy(o->title, rom + 0x134, 16);
        o->title[16] = 0;
        for (int i = 0; i < 16; i++) if ((unsigned char)o->title[i] < 0x20 || (unsigned char)o->title[i] > 0x7E) { o->title[i] = 0; break; }
        o->revision = rom[0x14C];
        uint8_t x = 0;
        for (int i = 0x134; i <= 0x14C; i++) x = (uint8_t)(x - rom[i] - 1);
        o->header_ok = x == rom[0x14D];
        bool japan = rom[0x14A] == 0;
        int n;
        const pk_game_entry_t *r = pk_registry(&n);
        const pk_game_entry_t *any = NULL;
        for (int i = 0; i < n; i++) {
            if (r[i].platform != PK_PLAT_GB && r[i].platform != PK_PLAT_GBC) continue;
            size_t cl = strlen(r[i].code);
            if (strncmp(o->title, r[i].code, cl) != 0) continue;
            /* Exact title match only; avoid "POKEMON RED" matching hacks
             * with longer titles. Gen II titles carry a manufacturer code. */
            char next = o->title[cl];
            if (next != 0 && r[i].generation == 1) continue;
            /* Prefer the entry for the cartridge's destination (Japan vs
             * elsewhere); fall back to any entry with this title. */
            if ((strcmp(r[i].language, "ja") == 0) == japan) { o->entry = &r[i]; break; }
            if (!any) any = &r[i];
        }
        if (!o->entry) o->entry = any;
    }
}

int pk_rom_identify(const uint8_t *rom, size_t len, bool compute_hash, pk_rom_info_t *o) {
    memset(o, 0, sizeof *o);
    o->size = (long long)len;
    identify_header(rom, len, o);
    if (compute_hash) {
        o->crc32 = pk_crc32(0, rom, len);
        pk_sha1(rom, len, o->sha1);
    }
    return o->platform == PK_PLAT_UNKNOWN ? -1 : 0;
}

int pk_rom_identify_file(const char *path, bool compute_hash, pk_rom_info_t *o) {
    memset(o, 0, sizeof *o);
    if (compute_hash) {
        uint8_t *buf; size_t len;
        if (pk_read_file(path, &buf, &len, 64u << 20) != 0) return -1;
        int r = pk_rom_identify(buf, len, true, o);
        free(buf);
        return r;
    }
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    uint8_t hdr[0x150];
    size_t n = fread(hdr, 1, sizeof hdr, f);
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fclose(f);
    identify_header(hdr, n, o);
    o->size = sz;
    return o->platform == PK_PLAT_UNKNOWN ? -1 : 0;
}
