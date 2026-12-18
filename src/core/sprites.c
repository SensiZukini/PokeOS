/* Pokémon sprite pack loader.  See sprites.h and tools/fetch_sprites.py. */
#include "core/sprites.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/util.h"


void spk_free(spk_pack_t *p) {
    free(p->file);
    free(p->e);
    free(p->pal_store);
    memset(p, 0, sizeof *p);
}

static int key_cmp(const spk_entry_t *a, const spk_entry_t *b) {
    int ka[5] = {a->national, a->kind, a->form, a->shiny, a->frame};
    int kb[5] = {b->national, b->kind, b->form, b->shiny, b->frame};
    for (int i = 0; i < 5; i++)
        if (ka[i] != kb[i]) return ka[i] < kb[i] ? -1 : 1;
    return 0;
}
static int qcmp(const void *a, const void *b) { return key_cmp(a, b); }

int spk_parse(spk_pack_t *p, uint8_t *buf, size_t len, char *err, size_t errlen) {
    memset(p, 0, sizeof *p);
#define FAIL(...) do { snprintf(err, errlen, __VA_ARGS__); if (!p->file) free(buf); spk_free(p); return -1; } while (0)
    if (!buf || len < SPK_HEADER) FAIL("sprite pack too short");
    if (memcmp(buf, SPK_MAGIC, 8) != 0) FAIL("not a PokéOS sprite pack");
    uint32_t n = rd32(buf + 8), npal = rd32(buf + 12), pixlen = rd32(buf + 16);
    if (n > 200000 || npal > 65535) FAIL("sprite pack header out of range");
    uint64_t need = (uint64_t)SPK_HEADER + (uint64_t)n * SPK_ENTRY + (uint64_t)npal * 32 + pixlen;
    if (need != len) FAIL("sprite pack size mismatch (%llu vs %zu bytes)", (unsigned long long)need, len);
    p->file = buf;
    p->len = len;
    memcpy(p->source, buf + 20, 44);
    p->source[44] = 0;
    p->n_pals = npal;
    p->pal_store = malloc(npal ? (size_t)npal * 32 : 1);
    p->e = malloc(n ? (size_t)n * sizeof *p->e : 1);
    if (!p->pal_store || !p->e) FAIL("out of memory");
    const uint8_t *pp = buf + SPK_HEADER + (size_t)n * SPK_ENTRY;
    for (uint32_t i = 0; i < npal * 16; i++) p->pal_store[i] = rd16(pp + 2 * i);
    p->pals = p->pal_store;
    p->pix = pp + (size_t)npal * 32;
    p->pix_len = pixlen;
    bool sorted = true;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *q = buf + SPK_HEADER + (size_t)i * SPK_ENTRY;
        spk_entry_t e = {rd16(q), q[2], q[3], q[4], q[5], q[6], q[7], q[8], q[9], rd16(q + 10), rd32(q + 12)};
        uint64_t sz = (uint64_t)e.w8 * e.h8 * 32;
        bool ok = e.national >= 1 && e.national <= SPK_NATIONAL_MAX && e.kind <= SPK_ANIM && e.shiny <= 1 &&
                  e.w8 >= 1 && e.w8 <= SPK_MAX_DIM8 && e.h8 >= 1 && e.h8 <= SPK_MAX_DIM8 && e.pal < npal &&
                  e.nframes >= 1 && e.frame < e.nframes && (uint64_t)e.pix + sz <= pixlen;
        if (!ok) { p->dropped++; continue; }
        if (p->n && key_cmp(&p->e[p->n - 1], &e) > 0) sorted = false;
        p->e[p->n++] = e;
    }
    if (!sorted) qsort(p->e, (size_t)p->n, sizeof *p->e, qcmp);
    for (int s = 0; s <= SPK_NATIONAL_MAX + 1; s++) p->first[s] = p->n;
    for (int i = p->n - 1; i >= 0; i--) p->first[p->e[i].national] = i;
    if (!p->n) FAIL("sprite pack has no usable images");
    return 0;
#undef FAIL
}

int spk_load(spk_pack_t *p, const char *path, char *err, size_t errlen) {
    uint8_t *buf = NULL;
    size_t len = 0;
    memset(p, 0, sizeof *p);
    if (pk_read_file(path, &buf, &len, SPK_MAX_FILE) != 0) {
        snprintf(err, errlen, "cannot read %s", path);
        return -1;
    }
    return spk_parse(p, buf, len, err, errlen);
}

static const spk_entry_t *find(const spk_pack_t *p, int nat, int kind, int form, int shiny, int frame) {
    if (nat < 1 || nat > SPK_NATIONAL_MAX) return NULL;
    for (int i = p->first[nat]; i < p->n && p->e[i].national == nat; i++) {
        const spk_entry_t *e = &p->e[i];
        if (e->kind == kind && e->form == form && e->shiny == shiny && e->frame == frame) return e;
    }
    return NULL;
}

/* shiny -> normal, form -> default form */
static const spk_entry_t *find_fb(const spk_pack_t *p, int nat, int kind, int form, bool shiny, int frame) {
    const spk_entry_t *e = NULL;
    if (shiny) e = find(p, nat, kind, form, 1, frame);
    if (!e) e = find(p, nat, kind, form, 0, frame);
    if (!e && form) {
        if (shiny) e = find(p, nat, kind, 0, 1, frame);
        if (!e) e = find(p, nat, kind, 0, 0, frame);
    }
    return e;
}

bool spk_get(const spk_pack_t *p, int national, spk_kind_t kind, int form, bool shiny, int frame, spk_image_t *out) {
    if (!p || !p->n || !out) return false;
    if (form < 0 || form > 255) form = 0;
    const spk_entry_t *e = NULL;
    if (kind == SPK_ANIM) {
        const spk_entry_t *f0 = find_fb(p, national, SPK_ANIM, form, shiny, 0);
        if (f0) {
            int f = frame < 0 ? 0 : frame % f0->nframes;
            e = find(p, national, SPK_ANIM, f0->form, f0->shiny, f);
            if (!e) e = f0;                         /* a frame is missing: hold the first */
        }
        if (!e) kind = SPK_FRONT;                   /* no animation: still picture */
    }
    if (!e) e = find_fb(p, national, kind, form, shiny, 0);
    if (!e) e = find_fb(p, national, kind == SPK_ICON ? SPK_FRONT : SPK_ICON, form, shiny, 0);
    if (!e) return false;
    out->tiles = p->pix + e->pix;
    out->w = e->w8 * 8;
    out->h = e->h8 * 8;
    out->pal = p->pals + (size_t)e->pal * 16;
    out->animated = e->kind == SPK_ANIM;
    out->nframes = e->kind == SPK_ANIM ? e->nframes : 1;
    out->delay_ms = e->kind == SPK_ANIM ? e->delay10 * 10 : 0;
    return true;
}

size_t spk_build(const spk_build_item_t *items, int n, const char *source, uint8_t *buf, size_t cap) {
    size_t pix = 0;
    for (int i = 0; i < n; i++) pix += (size_t)items[i].e.w8 * items[i].e.h8 * 32;
    size_t need = SPK_HEADER + (size_t)n * SPK_ENTRY + (size_t)n * 32 + pix;
    if (!buf || cap < need) return need;
    memset(buf, 0, need);
    memcpy(buf, SPK_MAGIC, 8);
    wr32(buf + 8, (uint32_t)n);
    wr32(buf + 12, (uint32_t)n);
    wr32(buf + 16, (uint32_t)pix);
    snprintf((char *)buf + 20, 44, "%s", source ? source : "");
    uint8_t *pe = buf + SPK_HEADER, *pp = pe + (size_t)n * SPK_ENTRY, *px = pp + (size_t)n * 32;
    size_t off = 0;
    for (int i = 0; i < n; i++) {
        const spk_entry_t *e = &items[i].e;
        uint8_t *q = pe + (size_t)i * SPK_ENTRY;
        wr16(q, e->national);
        q[2] = e->kind; q[3] = e->form; q[4] = e->shiny; q[5] = e->frame;
        q[6] = e->nframes; q[7] = e->delay10; q[8] = e->w8; q[9] = e->h8;
        wr16(q + 10, (uint16_t)i);
        wr32(q + 12, (uint32_t)off);
        for (int c = 0; c < 16; c++) wr16(pp + i * 32 + c * 2, items[i].pal[c]);
        size_t sz = (size_t)e->w8 * e->h8 * 32;
        memcpy(px + off, items[i].tiles, sz);
        off += sz;
    }
    return need;
}
