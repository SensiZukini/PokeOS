/* Synthetic Gen III save builder.
 *
 * Produces structurally valid saves from scratch for automated tests and
 * the clearly-labelled host demo.  Contains no data from any commercial
 * game save.  Synthetic Pokémon are marked with OT name "SYNTH". */
#ifndef POKEOS_GEN3_SYNTH_H
#define POKEOS_GEN3_SYNTH_H

#include <stdint.h>
#include "core/gen3.h"

typedef struct {
    uint16_t national;
    uint8_t level;
    uint32_t pid;
    const char *nickname;   /* NULL -> species name uppercase */
    uint16_t item;
    uint16_t moves[4];
    bool egg;
} gen3_synth_mon_t;

/* Build an 80-byte stored Pokémon with the given trainer IDs. */
void gen3_synth_pk3(const gen3_synth_mon_t *m, uint16_t tid, uint16_t sid, uint8_t raw[GEN3_PK3_BOX_SIZE]);

typedef struct {
    gen3_game_t game;
    const char *trainer;
    uint16_t tid, sid;
    uint32_t counter;              /* save counter of the newest slot */
    bool second_slot_valid;        /* older valid copy in the other slot */
    int rotation;                  /* sector rotation 0..13 */
} gen3_synth_save_t;

/* Writes a 128 KiB save into out (must be GEN3_SAVE_SIZE bytes). Box
 * contents are taken from boxes[box*30+slot] (NULL entries = empty). */
void gen3_synth_save(const gen3_synth_save_t *cfg, const uint8_t (*boxes)[GEN3_PK3_BOX_SIZE],
                     const bool *occupied, int n_slots, uint8_t *out);

#endif
