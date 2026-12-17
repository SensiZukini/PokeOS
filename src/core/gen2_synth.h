/* Synthetic Gen II save builder.
 *
 * Produces structurally valid 32 KiB Gold/Silver/Crystal saves from scratch
 * for automated tests and the clearly-labelled host demo.  Contains no data
 * from any commercial game save.  Synthetic Pokémon carry OT name "SYNTH". */
#ifndef POKEOS_GEN2_SYNTH_H
#define POKEOS_GEN2_SYNTH_H

#include <stdbool.h>
#include <stdint.h>
#include "core/gen2.h"

typedef struct {
    uint8_t species;        /* national dex 1..251 */
    uint8_t level;
    uint8_t dv_atk, dv_def, dv_spe, dv_spc;
    const char *nickname;   /* NULL -> species name uppercase */
    uint8_t item;
    uint8_t moves[4];
    bool egg;
} gen2_synth_mon_t;

typedef struct {
    gen2_game_t game;
    const char *trainer;
    uint16_t tid;
    uint8_t gender;          /* Crystal only */
    uint8_t cur_box;         /* 0-based */
    bool write_backup;       /* also write a valid backup copy */
    bool corrupt_main;       /* break the main checksum (backup test) */
} gen2_synth_save_t;

/* Writes a GEN2_SAVE_SIZE image into out.  party[0..n_party) form the party;
 * boxes[box*20+slot] with occupied[] fill the PC (slots are compacted in
 * order, as the game stores them). */
void gen2_synth_save(const gen2_synth_save_t *cfg, const gen2_synth_mon_t *party, int n_party,
                     const gen2_synth_mon_t *boxes, const bool *occupied, uint8_t *out);

#endif
