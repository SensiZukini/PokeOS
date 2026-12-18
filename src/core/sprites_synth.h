/* Synthetic Gen III "ROM" with sprite tables laid out like the real games
 * (back table right before the palette table, icon table + indices + icon
 * palettes together). Pictures are procedural circles; no game data. */
#ifndef POKEOS_SPRITES_SYNTH_H
#define POKEOS_SPRITES_SYNTH_H
#include <stddef.h>
#include <stdint.h>

/* Palette colour 1 of species s is spr_synth_color(s) (BGR555). */
static inline uint16_t spr_synth_color(int s) { return (uint16_t)(0x4000 | (s & 0x3FFF)); }
/* Caller frees. len receives the size (1 MiB). Game code "BPEE". */
uint8_t *spr_synth_rom(size_t *len);
#endif
