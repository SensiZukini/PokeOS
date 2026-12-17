/* Synthetic Gen I save builder.
 *
 * Produces structurally valid 32 KiB Red/Blue/Yellow saves from scratch for
 * automated tests and the clearly-labelled host demo.  Contains no data from
 * any commercial game save.  Synthetic Pokémon carry OT name "SYNTH". */
#ifndef POKEOS_GEN1_SYNTH_H
#define POKEOS_GEN1_SYNTH_H

#include <stdbool.h>
#include <stdint.h>
#include "core/gen1.h"

typedef struct {
    uint8_t species;        /* national dex 1..151 */
    uint8_t level;
    uint8_t dv_atk, dv_def, dv_spe, dv_spc;
    uint16_t stat_exp;      /* applied to all five stats */
    const char *nickname;   /* NULL -> species name uppercase */
    uint8_t moves[4];
} gen1_synth_mon_t;

typedef struct {
    const char *trainer;
    uint16_t tid;
    uint8_t cur_box;         /* 0-based */
    bool boxes_initialized;  /* bit 7 of the current-box byte */
    bool corrupt_box;        /* break the stored checksum of the first non-current bank box */
    bool corrupt_box_list;   /* make the first non-current bank box's species list inconsistent */
} gen1_synth_save_t;

/* Writes a GEN1_SAVE_SIZE image into out.  boxes[box*20+slot] with
 * occupied[] fill the PC (compacted in order, as the game stores them). */
void gen1_synth_save(const gen1_synth_save_t *cfg, const gen1_synth_mon_t *party, int n_party,
                     const gen1_synth_mon_t *boxes, const bool *occupied, uint8_t *out);

#endif
