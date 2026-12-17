#include <stdlib.h>
#include <string.h>
#include "core/rom.h"
#include "core/library.h"
#include "core/util.h"
#include "testlib.h"

/* Synthetic headers only: logo bytes checked by the identifier are the first
 * four bytes of the boot logo; the rest of each image is zero. */
static void make_gba(uint8_t *rom, const char *title, const char *code, uint8_t rev) {
    memset(rom, 0, 0x200);
    const uint8_t logo[4] = {0x24, 0xFF, 0xAE, 0x51};
    memcpy(rom + 4, logo, 4);
    memcpy(rom + 0xA0, title, strlen(title));
    memcpy(rom + 0xAC, code, 4);
    rom[0xB2] = 0x96;
    rom[0xBC] = rev;
    uint8_t c = 0;
    for (int i = 0xA0; i <= 0xBC; i++) c = (uint8_t)(c - rom[i]);
    rom[0xBD] = (uint8_t)(c - 0x19);
}

static void make_gb(uint8_t *rom, const char *title, uint8_t cgb, uint8_t dest) {
    memset(rom, 0, 0x200);
    const uint8_t logo[4] = {0xCE, 0xED, 0x66, 0x66};
    memcpy(rom + 0x104, logo, 4);
    memcpy(rom + 0x134, title, strlen(title));
    rom[0x143] = cgb;
    rom[0x14A] = dest;
    uint8_t x = 0;
    for (int i = 0x134; i <= 0x14C; i++) x = (uint8_t)(x - rom[i] - 1);
    rom[0x14D] = x;
}

static void t_identify(void) {
    uint8_t rom[0x200];
    pk_rom_info_t ri;
    make_gba(rom, "POKEMON EMER", "BPEE", 0);
    CHECK_EQ(pk_rom_identify(rom, sizeof rom, true, &ri), 0);
    CHECK(ri.header_ok);
    CHECK(ri.entry != NULL);
    CHECK_EQ(ri.entry->gen3_game, GEN3_GAME_E);
    CHECK_STR(ri.entry->language, "en");
    CHECK_EQ(ri.entry->caps.write_boxes, CAP_EXPERIMENTAL);
    make_gba(rom, "POKEMON FIRE", "BPRJ", 1);
    pk_rom_identify(rom, sizeof rom, false, &ri);
    CHECK(ri.entry && ri.entry->gen3_game == GEN3_GAME_FRLG);
    CHECK_STR(ri.entry->language, "ja");
    CHECK_EQ(ri.entry->caps.write_boxes, CAP_UNSUPPORTED);   /* JP writes not enabled */
    CHECK_EQ(ri.revision, 1);
    make_gba(rom, "SOMEGAME", "AAAE", 0);
    pk_rom_identify(rom, sizeof rom, false, &ri);
    CHECK(ri.entry == NULL);
    rom[0xBD] ^= 1;
    pk_rom_identify(rom, sizeof rom, false, &ri);
    CHECK(!ri.header_ok);
    make_gb(rom, "PM_CRYSTAL", 0xC0, 1);
    pk_rom_identify(rom, sizeof rom, false, &ri);
    CHECK(ri.entry && ri.entry->generation == 2);
    CHECK_EQ(ri.platform, PK_PLAT_GBC);
    CHECK(ri.header_ok);
    CHECK_EQ(ri.entry->gen2_game, GEN2_GAME_C);
    CHECK_EQ(ri.entry->caps.read_boxes, CAP_EXPERIMENTAL);
    CHECK_EQ(ri.entry->caps.write_boxes, CAP_EXPERIMENTAL);
    make_gb(rom, "PM_CRYSTAL", 0xC0, 0);          /* Japanese cartridge */
    pk_rom_identify(rom, sizeof rom, false, &ri);
    CHECK(ri.entry && ri.entry->generation == 2);
    CHECK_STR(ri.entry->language, "ja");
    CHECK_EQ(ri.entry->gen2_game, GEN2_GAME_UNKNOWN);
    CHECK_EQ(ri.entry->caps.read_boxes, CAP_UNSUPPORTED);
    CHECK_EQ(ri.entry->caps.write_boxes, CAP_UNSUPPORTED);
    make_gb(rom, "POKEMON_SLVAAXE", 0x80, 1);
    pk_rom_identify(rom, sizeof rom, false, &ri);
    CHECK(ri.entry && ri.entry->gen2_game == GEN2_GAME_GS);
    CHECK_STR(ri.entry->language, "intl");
    make_gb(rom, "POKEMON RED", 0x00, 0);         /* JP Red: launch only */
    pk_rom_identify(rom, sizeof rom, false, &ri);
    CHECK(ri.entry && ri.entry->generation == 1);
    CHECK_STR(ri.entry->language, "ja");
    CHECK(!ri.entry->gen1_save);
    CHECK_EQ(ri.entry->caps.read_boxes, CAP_UNSUPPORTED);
    make_gb(rom, "POKEMON RED", 0x00, 1);
    pk_rom_identify(rom, sizeof rom, false, &ri);
    CHECK(ri.entry && ri.entry->generation == 1);
    CHECK(ri.entry->gen1_save);
    CHECK_EQ(ri.entry->caps.read_boxes, CAP_EXPERIMENTAL);
    CHECK_EQ(ri.entry->caps.write_boxes, CAP_EXPERIMENTAL);
    make_gb(rom, "POKEMON YELLOW", 0x80, 1);
    pk_rom_identify(rom, sizeof rom, false, &ri);
    CHECK(ri.entry && ri.entry->gen1_save);
    CHECK_STR(ri.entry->title, "Pokémon Yellow");
    make_gb(rom, "POKEMON GREEN", 0x00, 1);       /* no intl Green: falls back */
    pk_rom_identify(rom, sizeof rom, false, &ri);
    CHECK(ri.entry && !ri.entry->gen1_save);
    make_gb(rom, "POKEMON REDX", 0x00, 1);  /* longer title: not the official build */
    pk_rom_identify(rom, sizeof rom, false, &ri);
    CHECK(ri.entry == NULL);
    uint8_t junk[16] = {1, 2, 3};
    CHECK_EQ(pk_rom_identify(junk, sizeof junk, false, &ri), -1);
}

static void t_library(void) {
    const char *root = t_tmpdir("lib");
    char d1[600], d2[600], p[900], home[600];
    snprintf(d1, sizeof d1, "%s/Game Boy Advance", root);
    snprintf(d2, sizeof d2, "%s/Game Boy", root);
    snprintf(home, sizeof home, "%s/home", root);
    pk_mkdirs(d1); pk_mkdirs(d2);
    uint8_t rom[0x200];
    make_gba(rom, "POKEMON EMER", "BPEE", 0);
    snprintf(p, sizeof p, "%s/Pokemon Emerald.gba", d1); pk_write_file_atomic(p, rom, sizeof rom);
    make_gba(rom, "OTHER", "ZZZE", 0);
    snprintf(p, sizeof p, "%s/Other.gba", d1); pk_write_file_atomic(p, rom, sizeof rom);
    snprintf(p, sizeof p, "%s/Archive.zip", d1); pk_write_file_atomic(p, "PK", 2);
    make_gb(rom, "POKEMON BLUE", 0, 1);
    snprintf(p, sizeof p, "%s/Blue.gb", d2); pk_write_file_atomic(p, rom, sizeof rom);
    /* existing picoarch save for Emerald */
    snprintf(p, sizeof p, "%s/.picoarch/data/gpsp", home); pk_mkdirs(p);
    snprintf(p, sizeof p, "%s/.picoarch/data/gpsp/Pokemon Emerald.sav", home); pk_write_file_atomic(p, "x", 1);
    /* a ROM whose file name does not fit the library buffer is skipped,
     * never truncated (a truncated name would resolve the wrong save) */
    char longname[200];
    memset(longname, 'L', 190);
    memcpy(longname + 190, ".gba", 5);
    make_gba(rom, "POKEMON EMER", "BPEE", 0);
    snprintf(p, sizeof p, "%s/%s", d1, longname); pk_write_file_atomic(p, rom, sizeof rom);
    library_t *lib = malloc(sizeof *lib);
    library_paths_t lp = {{d1, d2}, 2, home};
    library_scan(lib, &lp);
    CHECK_EQ(lib->count, 2);
    CHECK_EQ(lib->skipped_unrecognised, 1);
    CHECK_EQ(lib->skipped_archives, 1);
    CHECK_EQ(lib->skipped_long_names, 1);
    CHECK_STR(lib->games[0].rom.entry->title, "Pokémon Blue");    /* Gen I sorts first */
    CHECK(strstr(lib->games[1].save_path, "gpsp/Pokemon Emerald.sav") != NULL);
    CHECK(!lib->games[1].save_ambiguous);
    snprintf(p, sizeof p, "%s/.picoarch/data/gpsp/Pokemon Emerald.srm", home); pk_write_file_atomic(p, "y", 1);
    library_scan(lib, &lp);
    CHECK(lib->games[1].save_ambiguous);
    CHECK_EQ(lib->games[0].save_path[0], 0);
    free(lib);
}

int main(void) {
    RUN(t_identify);
    RUN(t_library);
    return t_report("test_rom");
}
