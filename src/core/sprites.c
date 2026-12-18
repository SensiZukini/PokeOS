#include "core/sprites.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/util.h"

#define ROM_BASE 0x08000000u
#define TAG_SHINY 500
#define TAG_ICON_PAL 56000
#define MAX_ROM (32u << 20)

long spr_lz77(const uint8_t *src, size_t src_len, uint8_t *dst, size_t dst_cap) {
    if (src_len < 4 || src[0] != 0x10) return -1;
    size_t out_len = src[1] | (src[2] << 8) | ((size_t)src[3] << 16);
    if (out_len > dst_cap) return -1;
    size_t si = 4, di = 0;
    while (di < out_len) {
        if (si >= src_len) return -1;
        uint8_t flags = src[si++];
        for (int b = 0; b < 8 && di < out_len; b++, flags <<= 1) {
            if (flags & 0x80) {
                if (si + 1 >= src_len) return -1;
                size_t n = (src[si] >> 4) + 3;
                size_t disp = (((size_t)(src[si] & 15) << 8) | src[si + 1]) + 1;
                si += 2;
                if (disp > di) return -1;
                for (size_t k = 0; k < n && di < out_len; k++, di++) dst[di] = dst[di - disp];
            } else {
                if (si >= src_len) return -1;
                dst[di++] = src[si++];
            }
        }
    }
    return (long)out_len;
}

static bool rom_ptr(const uint8_t *rom, size_t len, size_t off, uint32_t *out) {
    if (off + 4 > len) return false;
    uint32_t p = rd32(rom + off);
    if (p < ROM_BASE || p - ROM_BASE >= len) return false;
    if (out) *out = p - ROM_BASE;
    return true;
}

/* {ptr, u16 size, u16 tag} entries with size 0x800 and tag == index. */
static bool is_pic_table(const uint8_t *rom, size_t len, size_t o) {
    if (o + SPR_SPECIES * 8 > len) return false;
    for (int i = 0; i < SPR_SPECIES; i++) {
        const uint8_t *e = rom + o + i * 8;
        if (rd16(e + 4) != 0x800 || rd16(e + 6) != i || !rom_ptr(rom, len, o + i * 8, NULL)) return false;
    }
    return true;
}

/* {ptr, u16 tag, u16 0} entries with tag == base + index. */
static bool is_pal_table(const uint8_t *rom, size_t len, size_t o, int base) {
    if (o + SPR_SPECIES * 8 > len) return false;
    for (int i = 0; i < SPR_SPECIES; i++) {
        const uint8_t *e = rom + o + i * 8;
        if (rd16(e + 4) != base + i || rd16(e + 6) != 0 || !rom_ptr(rom, len, o + i * 8, NULL)) return false;
    }
    return true;
}

int spr_scan(const uint8_t *rom, size_t len, spr_tables_t *t) {
    memset(t, 0, sizeof *t);
    size_t pics[4];
    int npics = 0;
    bool have_pal = false, have_shiny = false, have_ipal = false;
    for (size_t o = 0; o + 16 <= len; o += 4) {
        const uint8_t *e = rom + o;
        /* cheap pre-filters on the first two entries */
        if (rd16(e + 4) == 0x800 && rd16(e + 6) == 0 && rd16(e + 12) == 0x800 && rd16(e + 14) == 1) {
            if (npics < 4 && is_pic_table(rom, len, o)) pics[npics++] = o;
        } else if (rd32(e + 4) == 0 && rd32(e + 12) == 1) {
            if (!have_pal && is_pal_table(rom, len, o, 0)) { t->pal_table = (uint32_t)o; have_pal = true; }
        } else if (rd32(e + 4) == TAG_SHINY && rd32(e + 12) == TAG_SHINY + 1) {
            if (!have_shiny && is_pal_table(rom, len, o, TAG_SHINY)) { t->shiny_table = (uint32_t)o; have_shiny = true; }
        } else if (!have_ipal && rd32(e + 4) == TAG_ICON_PAL && rd32(e + 12) == TAG_ICON_PAL + 1) {
            bool ok = true;
            for (int i = 0; i < SPR_ICON_PALS && ok; i++)
                ok = o + i * 8 + 8 <= len && rd32(rom + o + i * 8 + 4) == (uint32_t)(TAG_ICON_PAL + i) &&
                     rom_ptr(rom, len, o + i * 8, NULL);
            if (ok) { t->icon_pal_table = (uint32_t)o; have_ipal = true; }
        }
    }
    if (!have_pal || !have_shiny || npics < 2) return -1;
    /* In every Gen III build the back-picture table directly precedes the
     * palette table; any other matching table holds front pictures. */
    size_t back = t->pal_table >= SPR_TABLE_LEN * 8 ? t->pal_table - SPR_TABLE_LEN * 8 : (size_t)-1;
    for (int i = 0; i < npics; i++) {
        if (pics[i] == back) t->back_table = (uint32_t)back;
        else if (!t->front_table) t->front_table = (uint32_t)pics[i];
    }
    if (!t->back_table || !t->front_table) return -1;
    /* Icons: pointer table, then u8 palette indices, then the icon palette
     * table (pokemon_icon.c keeps them together). */
    if (have_ipal) {
        for (size_t n = SPR_TABLE_LEN; n == SPR_TABLE_LEN && !t->icon_table; n++) {
            for (size_t pad = 0; pad < 4; pad++) {
                size_t idx = t->icon_pal_table - n - pad;
                if (idx < n * 4 || idx > t->icon_pal_table) continue;
                size_t tab = idx - n * 4;
                bool ok = true;
                for (size_t i = 0; i < n && ok; i++) ok = rom[idx + i] < SPR_ICON_PALS && rom_ptr(rom, len, tab + i * 4, NULL);
                if (ok) {
                    t->icon_table = (uint32_t)tab;
                    t->icon_index = (uint32_t)idx;
                    break;
                }
            }
        }
    }
    return 0;
}

static int lz_at(const uint8_t *rom, size_t len, uint32_t off, uint8_t *dst, size_t want) {
    uint8_t tmp[16384]; /* Castform and animated Emerald pics hold several frames */
    if (off >= len) return -1;
    long n = spr_lz77(rom + off, len - off, tmp, sizeof tmp);
    if (n < (long)want) return -1;
    memcpy(dst, tmp, want);
    return 0;
}

int spr_extract(const uint8_t *rom, size_t len, spr_set_t *set) {
    spr_tables_t t;
    memset(set, 0, sizeof *set);
    if (len < 0xC0 || spr_scan(rom, len, &t) != 0) return -1;
    memcpy(set->code, rom + 0xAC, 4);
    set->code[4] = 0;
    bool icons = t.icon_table != 0;
    if (icons) {
        for (int i = 0; i < SPR_ICON_PALS; i++) {
            uint32_t p;
            if (!rom_ptr(rom, len, t.icon_pal_table + i * 8, &p) || p + 32 > len) { icons = false; break; }
            for (int c = 0; c < 16; c++) set->icon_pals[i][c] = rd16(rom + p + c * 2);
        }
    }
    int ok = 0;
    for (int s = 1; s < SPR_SPECIES; s++) {
        spr_mon_t *m = &set->mon[s];
        uint32_t fp, pp, sp;
        uint8_t pal[32], shiny[32];
        if (!rom_ptr(rom, len, t.front_table + s * 8, &fp) || !rom_ptr(rom, len, t.pal_table + s * 8, &pp) ||
            !rom_ptr(rom, len, t.shiny_table + s * 8, &sp))
            continue;
        if (lz_at(rom, len, fp, m->front, SPR_FRONT_BYTES) || lz_at(rom, len, pp, pal, 32) || lz_at(rom, len, sp, shiny, 32))
            continue;
        for (int c = 0; c < 16; c++) { m->pal[c] = rd16(pal + c * 2); m->shiny[c] = rd16(shiny + c * 2); }
        if (icons) {
            uint32_t ip;
            if (rom_ptr(rom, len, t.icon_table + s * 4, &ip) && ip + SPR_ICON_BYTES <= len) {
                memcpy(m->icon, rom + ip, SPR_ICON_BYTES);
                m->icon_pal = rom[t.icon_index + s];
            }
        }
        m->present = true;
        ok++;
    }
    /* Species 252..276 are unused placeholders ("?") in Gen III; 386 real
     * species plus those is the minimum for a genuine table. */
    return ok >= 386 ? 0 : -1;
}

/* Cache file: "PKSPR1\0\0", code[4], u32 species, icon pals, then per
 * species: u8 present, u8 icon_pal, front, icon, pal, shiny. */
#define CACHE_MAGIC "PKSPR1\0\0"
#define REC_BYTES (2 + SPR_FRONT_BYTES + SPR_ICON_BYTES + 64)
#define CACHE_BYTES (16 + SPR_ICON_PALS * 32 + SPR_SPECIES * REC_BYTES)

int spr_save(const spr_set_t *set, const char *path) {
    uint8_t *b = calloc(1, CACHE_BYTES);
    if (!b) return -1;
    memcpy(b, CACHE_MAGIC, 8);
    memcpy(b + 8, set->code, 4);
    wr32(b + 12, SPR_SPECIES);
    uint8_t *p = b + 16;
    for (int i = 0; i < SPR_ICON_PALS; i++)
        for (int c = 0; c < 16; c++, p += 2) wr16(p, set->icon_pals[i][c]);
    for (int s = 0; s < SPR_SPECIES; s++) {
        const spr_mon_t *m = &set->mon[s];
        *p++ = m->present;
        *p++ = m->icon_pal;
        memcpy(p, m->front, SPR_FRONT_BYTES); p += SPR_FRONT_BYTES;
        memcpy(p, m->icon, SPR_ICON_BYTES); p += SPR_ICON_BYTES;
        for (int c = 0; c < 16; c++, p += 2) wr16(p, m->pal[c]);
        for (int c = 0; c < 16; c++, p += 2) wr16(p, m->shiny[c]);
    }
    int r = pk_write_file_atomic(path, b, CACHE_BYTES);
    free(b);
    return r;
}

int spr_load(spr_set_t *set, const char *path) {
    uint8_t *b = NULL;
    size_t n = 0;
    if (pk_read_file(path, &b, &n, CACHE_BYTES + 1) != 0) return -1;
    if (n != CACHE_BYTES || memcmp(b, CACHE_MAGIC, 8) || rd32(b + 12) != SPR_SPECIES) { free(b); return -1; }
    memset(set, 0, sizeof *set);
    memcpy(set->code, b + 8, 4);
    const uint8_t *p = b + 16;
    for (int i = 0; i < SPR_ICON_PALS; i++)
        for (int c = 0; c < 16; c++, p += 2) set->icon_pals[i][c] = rd16(p);
    for (int s = 0; s < SPR_SPECIES; s++) {
        spr_mon_t *m = &set->mon[s];
        m->present = *p++ != 0;
        m->icon_pal = *p++ % SPR_ICON_PALS;
        memcpy(m->front, p, SPR_FRONT_BYTES); p += SPR_FRONT_BYTES;
        memcpy(m->icon, p, SPR_ICON_BYTES); p += SPR_ICON_BYTES;
        for (int c = 0; c < 16; c++, p += 2) m->pal[c] = rd16(p);
        for (int c = 0; c < 16; c++, p += 2) m->shiny[c] = rd16(p);
    }
    free(b);
    return 0;
}

int spr_build_cache(const char *rom_path, const char *cache_path) {
    if (pk_file_size(cache_path) == CACHE_BYTES) return 0;
    uint8_t *rom = NULL;
    size_t len = 0;
    if (pk_read_file(rom_path, &rom, &len, MAX_ROM) != 0) return -1;
    spr_set_t *set = malloc(sizeof *set);
    int r = -1;
    if (set && spr_extract(rom, len, set) == 0) {
        r = spr_save(set, cache_path);
        if (r == 0) pk_log("sprites: cached %s from %s", cache_path, set->code);
    } else {
        pk_log("sprites: no sprite tables found in %s", rom_path);
    }
    free(set);
    free(rom);
    return r;
}
