#include "core/sprites_synth.h"

#include <stdlib.h>
#include <string.h>

#include "core/sprites.h"
#include "core/util.h"

#define LEN (1u << 20)
#define PTR(off) (0x08000000u + (uint32_t)(off))

/* Literal-only LZ77 stream (valid for the GBA BIOS decoder). */
static size_t lz_literal(uint8_t *dst, const uint8_t *src, size_t n) {
    size_t o = 0;
    dst[o++] = 0x10;
    dst[o++] = (uint8_t)n;
    dst[o++] = (uint8_t)(n >> 8);
    dst[o++] = (uint8_t)(n >> 16);
    for (size_t i = 0; i < n; i += 8) {
        dst[o++] = 0;
        for (size_t k = i; k < i + 8 && k < n; k++) dst[o++] = src[k];
    }
    return (o + 3) & ~(size_t)3;
}

static void put_px(uint8_t *tiles, int w, int x, int y, int c) {
    int tile = (y >> 3) * (w >> 3) + (x >> 3);
    uint8_t *b = &tiles[tile * 32 + (y & 7) * 4 + ((x & 7) >> 1)];
    *b = (x & 1) ? (uint8_t)((*b & 0x0F) | (c << 4)) : (uint8_t)((*b & 0xF0) | c);
}

static void disc(uint8_t *tiles, int w, int cx, int cy, int r) {
    for (int y = 0; y < w; y++)
        for (int x = 0; x < w; x++) {
            int d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (d <= r * r) put_px(tiles, w, x, y, d >= (r - 2) * (r - 2) ? 2 : 1);
        }
}

uint8_t *spr_synth_rom(size_t *len) {
    uint8_t *r = calloc(1, LEN);
    if (!r) return NULL;
    /* header: logo start bytes, title, code, fixed value, checksum */
    static const uint8_t logo[4] = {0x24, 0xFF, 0xAE, 0x51};
    memcpy(r + 4, logo, 4);
    memcpy(r + 0xA0, "SYNTH SPRITE", 12);
    memcpy(r + 0xAC, "BPEE", 4);
    memcpy(r + 0xB0, "01", 2);
    r[0xB2] = 0x96;
    uint8_t chk = 0;
    for (int i = 0xA0; i <= 0xBC; i++) chk = (uint8_t)(chk - r[i]);
    r[0xBD] = (uint8_t)(chk - 0x19);

    size_t o = 0x1000;
    /* four shared pictures of different sizes */
    uint32_t pics[4];
    for (int k = 0; k < 4; k++) {
        uint8_t t[SPR_FRONT_BYTES] = {0};
        disc(t, 64, 32, 36, 10 + k * 6);
        pics[k] = PTR(o);
        o += lz_literal(r + o, t, sizeof t);
    }
    uint8_t icon[1024] = {0};
    disc(icon, 32, 16, 18, 11);
    uint32_t icon_ptr = PTR(o);
    memcpy(r + o, icon, sizeof icon);
    o += sizeof icon;
    /* per-species palettes (normal + shiny) */
    uint32_t pal[SPR_TABLE_LEN], shiny[SPR_TABLE_LEN];
    for (int s = 0; s < SPR_TABLE_LEN; s++) {
        uint8_t p[32] = {0};
        wr16(p + 2, spr_synth_color(s));
        wr16(p + 4, 0x0000);
        pal[s] = PTR(o);
        o += lz_literal(r + o, p, 32);
        wr16(p + 2, (uint16_t)(spr_synth_color(s) ^ 0x7FFF));
        shiny[s] = PTR(o);
        o += lz_literal(r + o, p, 32);
    }
    uint32_t ipal[SPR_ICON_PALS];
    for (int i = 0; i < SPR_ICON_PALS; i++) {
        ipal[i] = PTR(o);
        wr16(r + o + 2, (uint16_t)(0x001F << (i % 3 * 5)));
        o += 32;
    }
    /* front table, then shiny table, then back + palette tables adjacent */
    size_t front = o; o += SPR_TABLE_LEN * 8;
    size_t sh = o; o += SPR_TABLE_LEN * 8;
    size_t back = o; o += SPR_TABLE_LEN * 8;
    size_t pt = o; o += SPR_TABLE_LEN * 8;
    for (int s = 0; s < SPR_TABLE_LEN; s++) {
        wr32(r + front + s * 8, pics[s % 4]); wr16(r + front + s * 8 + 4, 0x800); wr16(r + front + s * 8 + 6, (uint16_t)s);
        wr32(r + back + s * 8, pics[3 - s % 4]); wr16(r + back + s * 8 + 4, 0x800); wr16(r + back + s * 8 + 6, (uint16_t)s);
        wr32(r + pt + s * 8, pal[s]); wr16(r + pt + s * 8 + 4, (uint16_t)s);
        wr32(r + sh + s * 8, shiny[s]); wr16(r + sh + s * 8 + 4, (uint16_t)(500 + s));
    }
    /* icon pointer table, u8 palette indices, icon palette table */
    o += 0x100;
    size_t it = o; o += SPR_TABLE_LEN * 4;
    size_t ix = o; o += SPR_TABLE_LEN;
    size_t ip = o;
    for (int s = 0; s < SPR_TABLE_LEN; s++) {
        wr32(r + it + s * 4, icon_ptr);
        r[ix + s] = (uint8_t)(s % SPR_ICON_PALS);
    }
    for (int i = 0; i < SPR_ICON_PALS; i++) { wr32(r + ip + i * 8, ipal[i]); wr16(r + ip + i * 8 + 4, (uint16_t)(56000 + i)); }
    *len = LEN;
    return r;
}
