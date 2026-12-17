/* ROM identification and the versioned game registry (PokéBridge). */
#ifndef POKEOS_ROM_H
#define POKEOS_ROM_H

#include <stdbool.h>
#include <stdint.h>
#include "core/gen2.h"
#include "core/gen3.h"

typedef enum { PK_PLAT_UNKNOWN = 0, PK_PLAT_GB, PK_PLAT_GBC, PK_PLAT_GBA } pk_platform_t;

typedef enum {
    CAP_UNSUPPORTED = 0,  /* not implemented for this build */
    CAP_EXPERIMENTAL,     /* implemented + synthetic-fixture tested, not verified on real saves */
    CAP_VERIFIED,         /* verified against real saves with evidence in TEST_REPORT.md */
} pk_cap_status_t;

/* Per-capability status (CapabilityManifest). */
typedef struct {
    pk_cap_status_t launch;
    pk_cap_status_t read_trainer;
    pk_cap_status_t read_party;
    pk_cap_status_t read_boxes;
    pk_cap_status_t write_boxes;
    pk_cap_status_t read_dex;
} pk_caps_t;

typedef struct {
    const char *id;            /* stable registry id, e.g. "gba.pokemon.emerald.en-us.r0" */
    pk_platform_t platform;
    const char *code;          /* GBA 4-char game code / GB title prefix */
    int revision;              /* -1 = any */
    const char *title;         /* display title */
    const char *region_label;  /* "Kanto", "Johto", "Hoenn" */
    const char *language;      /* "en", "ja", "fr", "de", "it", "es", "?" */
    int generation;
    int year;
    gen3_game_t gen3_game;     /* Gen III save layout, if applicable */
    const char *core;          /* emulator core: gpsp / gambatte */
    pk_caps_t caps;
    gen2_game_t gen2_game;     /* Gen II save layout, if applicable */
    bool gen1_save;            /* Gen I (R/B/Y international) save layout */
} pk_game_entry_t;

typedef struct {
    pk_platform_t platform;
    char title[17];
    char code[5];              /* GBA game code */
    int revision;
    bool header_ok;            /* header checksum valid */
    uint32_t crc32;
    uint8_t sha1[20];
    long long size;
    const pk_game_entry_t *entry; /* NULL if not a recognised Pokémon build */
    bool hash_verified;        /* exact dump hash present in verified list */
} pk_rom_info_t;

/* Identify from in-memory ROM bytes (hashes computed when compute_hash). */
int pk_rom_identify(const uint8_t *rom, size_t len, bool compute_hash, pk_rom_info_t *out);
/* Identify from file: reads only the header unless compute_hash. */
int pk_rom_identify_file(const char *path, bool compute_hash, pk_rom_info_t *out);

const pk_game_entry_t *pk_registry(int *count);
const char *pk_platform_name(pk_platform_t p);
const char *pk_cap_name(pk_cap_status_t s);

#endif
