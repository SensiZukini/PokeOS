/* Pokémon sprite pack (built by tools/fetch_sprites.py from PokeAPI/sprites).
 *
 * The pack is a single file of 16-colour 4bpp tiled images: Gen III fronts,
 * shiny fronts, icons, Unown forms and short idle animations for #1-386.
 * It is installed in the firmware (/usr/share/pokeos/sprites.pak) or put on
 * the SD card; it is never in the repository.  Every entry is bounds-checked
 * at load time; lookups fall back (form -> default form, shiny -> normal,
 * animation -> still, front <-> icon) and report false when nothing fits, so
 * the UI draws its placeholder token instead.
 *
 * File layout (little endian): see tools/fetch_sprites.py.
 */
#ifndef POKEOS_SPRITES_H
#define POKEOS_SPRITES_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SPK_MAGIC "PKSPAK1"
#define SPK_HEADER 64
#define SPK_ENTRY 16
#define SPK_NATIONAL_MAX 1025
#define SPK_MAX_DIM8 12            /* 96 px */
#define SPK_MAX_FILE (32u << 20)

typedef enum { SPK_FRONT = 0, SPK_ICON = 1, SPK_ANIM = 2 } spk_kind_t;

typedef struct {
    uint16_t national;
    uint8_t kind, form, shiny, frame, nframes, delay10, w8, h8;
    uint16_t pal;
    uint32_t pix;
} spk_entry_t;

typedef struct {
    uint8_t *file;                 /* whole file; pixels point into it */
    size_t len;
    spk_entry_t *e;                /* valid entries only, file order */
    int n;
    int dropped;                   /* entries rejected by validation */
    const uint16_t *pals;          /* n_pals x 16, RGB565 (aligned copy) */
    uint16_t *pal_store;
    uint32_t n_pals;
    const uint8_t *pix;
    uint32_t pix_len;
    int first[SPK_NATIONAL_MAX + 2]; /* index of first entry per species, n if none */
    char source[48];
} spk_pack_t;

typedef struct {
    const uint8_t *tiles;          /* 4bpp tiles, w/8 * h/8 * 32 bytes */
    int w, h;
    const uint16_t *pal;           /* 16 colours, index 0 transparent */
    int nframes, delay_ms;         /* animation info (1 / 0 for stills) */
    bool animated;
} spk_image_t;

/* Parses a pack held in memory (takes ownership of buf on success and on
 * failure). Returns 0, or -1 with err set; on -1 the pack is empty. */
int spk_parse(spk_pack_t *p, uint8_t *buf, size_t len, char *err, size_t errlen);
int spk_load(spk_pack_t *p, const char *path, char *err, size_t errlen);
void spk_free(spk_pack_t *p);

/* Looks up an image with fallbacks.  kind SPK_ANIM with frame f returns
 * that frame (modulo the frame count) or the still front if the species has
 * no animation.  Returns false if nothing at all exists for the species. */
bool spk_get(const spk_pack_t *p, int national, spk_kind_t kind, int form, bool shiny, int frame,
             spk_image_t *out);

/* Writes a pack image to buf (for tests and tools); returns bytes needed. */
typedef struct {
    spk_entry_t e;
    const uint8_t *tiles;          /* w8*h8*32 bytes */
    uint16_t pal[16];
} spk_build_item_t;
size_t spk_build(const spk_build_item_t *items, int n, const char *source, uint8_t *buf, size_t cap);

/* Pixel (colour index 0..15) at x,y of a 4bpp tiled image w pixels wide. */
static inline int spr_px(const uint8_t *tiles, int w, int x, int y) {
    int tile = (y >> 3) * (w >> 3) + (x >> 3);
    int b = tiles[tile * 32 + (y & 7) * 4 + ((x & 7) >> 1)];
    return (x & 1) ? b >> 4 : b & 15;
}

#endif
