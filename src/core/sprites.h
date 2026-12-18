/* Pokémon sprites read from the user's own Gen III ROM.
 *
 * PokéOS ships no game art. When a Gen III cartridge dump is in the library,
 * the front pictures, icons and palettes are located by structure (not by
 * fixed address), decompressed and cached on the SD card so the UI can draw
 * real sprites instead of coloured tokens. Without a ROM the cache does not
 * exist and the UI keeps its tokens.
 */
#ifndef POKEOS_SPRITES_H
#define POKEOS_SPRITES_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SPR_SPECIES 412          /* internal species ids 0..411 */
#define SPR_TABLE_LEN 440        /* entries in the game's per-species tables */
#define SPR_FRONT_BYTES 2048     /* 64x64 4bpp */
#define SPR_ICON_BYTES 512       /* 32x32 4bpp, first animation frame */
#define SPR_ICON_PALS 6

typedef struct {
    uint32_t front_table, back_table, pal_table, shiny_table;
    uint32_t icon_table, icon_index, icon_pal_table; /* ROM offsets */
} spr_tables_t;

typedef struct {
    bool present;
    uint8_t icon_pal;                   /* 0..5 */
    uint8_t front[SPR_FRONT_BYTES];     /* 64x64, 4bpp GBA tiles */
    uint8_t icon[SPR_ICON_BYTES];
    uint16_t pal[16], shiny[16];        /* GBA BGR555 */
} spr_mon_t;

typedef struct {
    char code[5];                       /* game code of the source ROM */
    uint16_t icon_pals[SPR_ICON_PALS][16];
    spr_mon_t mon[SPR_SPECIES];
} spr_set_t;

/* GBA BIOS LZ77 (type 0x10). Returns bytes written or -1 on malformed input. */
long spr_lz77(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap);

/* Locate the tables in a ROM image. 0 on success. */
int spr_scan(const uint8_t *rom, size_t len, spr_tables_t *t);

/* Decode every species into set. 0 on success (at least 386 species present). */
int spr_extract(const uint8_t *rom, size_t len, spr_set_t *set);

/* Cache file I/O (atomic write). */
int spr_save(const spr_set_t *set, const char *path);
int spr_load(spr_set_t *set, const char *path);

/* Build <cache_path> from rom_path if the cache is missing. 0 if cache ready. */
int spr_build_cache(const char *rom_path, const char *cache_path);

/* Pixel (colour index 0..15) at x,y of a 4bpp tiled image w pixels wide. */
static inline int spr_px(const uint8_t *tiles, int w, int x, int y) {
    int tile = (y >> 3) * (w >> 3) + (x >> 3);
    int b = tiles[tile * 32 + (y & 7) * 4 + ((x & 7) >> 1)];
    return (x & 1) ? b >> 4 : b & 15;
}

#endif
