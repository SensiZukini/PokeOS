/* Synthetic sprite packs: see sprites_synth.h. */
#include "core/sprites_synth.h"

#include <stdlib.h>
#include <string.h>

#include "core/sprites.h"

/* w x h 4bpp tiles with a disc of colour idx, shifted by dy. */
static uint8_t *disc(int w, int h, int idx, int dy) {
    uint8_t *t = calloc((size_t)w * h / 2, 1);
    if (!t) return NULL;
    int cx = w / 2, cy = h / 2 + dy, r = w / 2 - 2;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            if ((x - cx) * (x - cx) + (y - cy) * (y - cy) > r * r) continue;
            int tile = (y >> 3) * (w >> 3) + (x >> 3);
            uint8_t *b = &t[tile * 32 + (y & 7) * 4 + ((x & 7) >> 1)];
            *b |= (uint8_t)(idx << ((x & 1) * 4));
        }
    return t;
}

uint8_t *spk_synth_pack(int max_national, unsigned flags, size_t *len) {
    int cap = max_national * 8 + 16, n = 0;
    spk_build_item_t *it = calloc((size_t)cap, sizeof *it);
    if (!it) return NULL;
#define ADD(nat, kind_, form_, shiny_, frame_, nfr, w, h, idx, dy, c1)                                   \
    do {                                                                                                 \
        spk_build_item_t *x = &it[n++];                                                                  \
        x->e = (spk_entry_t){(uint16_t)(nat), kind_, form_, shiny_, frame_, nfr, 12, (w) / 8, (h) / 8, 0, 0}; \
        x->tiles = disc(w, h, idx, dy);                                                                  \
        x->pal[1] = c1;                                                                                  \
        x->pal[2] = SPK_SYNTH_ANIM;                                                                      \
        x->pal[3] = (uint16_t)(nat);                                                                     \
    } while (0)
    for (int s = 1; s <= max_national; s++) {
        if (s == 7) continue;
        if (!(flags & SPK_SYNTH_NO_FRONTS)) {
            ADD(s, SPK_FRONT, 0, 0, 0, 1, 32, 32, 1, 0, SPK_SYNTH_BODY);
            if (s % 2 == 0) ADD(s, SPK_FRONT, 0, 1, 0, 1, 32, 32, 1, 0, SPK_SYNTH_SHINY);
        }
        if (!(flags & SPK_SYNTH_NO_ICONS)) ADD(s, SPK_ICON, 0, 0, 0, 1, 16, 16, 1, 0, SPK_SYNTH_BODY);
        if (s % 3 == 0) {
            int nf = flags & SPK_SYNTH_DROP_FRAME ? 2 : 3;
            for (int f = 0; f < nf; f++) ADD(s, SPK_ANIM, 0, 0, f, 3, 32, 32, f ? 2 : 1, f - 1, SPK_SYNTH_BODY);
        }
        if (s == 201)
            for (int form = 1; form <= 3; form++) ADD(s, SPK_FRONT, form, 0, 0, 1, 32, 32, 3, 0, SPK_SYNTH_BODY);
    }
    size_t need = spk_build(it, n, "synthetic test pack", NULL, 0);
    uint8_t *buf = malloc(need);
    if (buf) spk_build(it, n, "synthetic test pack", buf, need);
    for (int i = 0; i < n; i++) free((void *)it[i].tiles);
    free(it);
    if (len) *len = buf ? need : 0;
    return buf;
}
