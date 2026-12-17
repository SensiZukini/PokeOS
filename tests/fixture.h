/* Shared synthetic fixtures for HOME/transaction tests. */
#ifndef POKEOS_TEST_FIXTURE_H
#define POKEOS_TEST_FIXTURE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/gen3.h"
#include "core/gen3_synth.h"
#include "core/util.h"

static inline void fx_write_save(const char *path, gen3_game_t g, uint32_t counter) {
    static uint8_t boxes[GEN3_BOXES * GEN3_BOX_SLOTS][GEN3_PK3_BOX_SIZE];
    static bool occ[GEN3_BOXES * GEN3_BOX_SLOTS];
    memset(occ, 0, sizeof occ);
    gen3_synth_mon_t mons[] = {
        {252, 5, 0x12345678, NULL, 0, {1, 43, 0, 0}, false},
        {255, 14, 0x9ABCDEF1, "BLAZE", 0, {10, 45, 52, 0}, false},
        {258, 30, 0x0BADF00D, NULL, 0, {33, 39, 55, 0}, false},
    };
    for (int i = 0; i < 3; i++) { gen3_synth_pk3(&mons[i], 12345, 54321, boxes[i]); occ[i] = true; }
    static uint8_t img[GEN3_SAVE_SIZE];
    gen3_synth_save_t cfg = {g, "MAY", 12345, 54321, counter, true, 2};
    gen3_synth_save(&cfg, (const uint8_t(*)[GEN3_PK3_BOX_SIZE])boxes, occ, GEN3_BOXES * GEN3_BOX_SLOTS, img);
    pk_write_file_atomic(path, img, sizeof img);
}

static inline int fx_load(const char *path, gen3_save_t *sv) {
    uint8_t *b; size_t n;
    char err[200];
    if (pk_read_file(path, &b, &n, 1 << 20) != 0) return -1;
    int r = gen3_save_load(sv, b, n, GEN3_GAME_UNKNOWN, err, sizeof err);
    free(b);
    if (r) fprintf(stderr, "    load: %s\n", err);
    return r;
}
#endif
