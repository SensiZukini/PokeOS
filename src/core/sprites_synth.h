/* Synthetic sprite packs for tests and screenshots: procedural discs, no
 * game art.  Pixels use colour 1 = SPK_SYNTH_BODY (normal) or
 * SPK_SYNTH_SHINY (shiny) and colour 2 = SPK_SYNTH_ANIM on animation frames. */
#ifndef POKEOS_SPRITES_SYNTH_H
#define POKEOS_SPRITES_SYNTH_H
#include <stddef.h>
#include <stdint.h>

#define SPK_SYNTH_BODY 0x07E0    /* RGB565 green */
#define SPK_SYNTH_SHINY 0xF800   /* RGB565 red */
#define SPK_SYNTH_ANIM 0x001F    /* RGB565 blue */

enum {
    SPK_SYNTH_NO_ICONS = 1,      /* omit icons (fronts must stand in) */
    SPK_SYNTH_NO_FRONTS = 2,     /* omit fronts (icons must stand in) */
    SPK_SYNTH_DROP_FRAME = 4,    /* animations lack their last frame */
};

/* Species 1..max_national (default form). Even species get a shiny front,
 * species divisible by 3 a 3-frame animation, and #201 forms 1-3 when
 * max_national >= 201; species 7 is left out entirely.  Caller frees. */
uint8_t *spk_synth_pack(int max_national, unsigned flags, size_t *len);
#endif
