/* Pokémon Inspector: hidden values derived exactly as the games do. */
#ifndef POKEOS_INSPECT_H
#define POKEOS_INSPECT_H

#include <stdbool.h>
#include <stdint.h>

/* Hidden Power from Gen III IVs (HP Atk Def Spe SpA SpD). Returns the
 * Gen III type id (1 Fighting .. 17 Dark, never Normal/???); *power 30..70. */
int inspect_hp_gen3(const uint8_t ivs[6], int *power);
/* Hidden Power from Gen I/II DVs (HP Atk Def Spe Spc), Gold/Silver/Crystal
 * rules. Type as above; *power 31..70. */
int inspect_hp_gen2(const uint8_t dv[5], int *power);
/* Emerald Battle Frontier breeder's verdict for an IV total (0..186) and
 * for the best single IV. */
const char *inspect_iv_judge(int total);
const char *inspect_iv_stat_word(int iv);
/* Gold/Silver/Crystal shininess from DVs (also what a Gen I Pokémon becomes). */
bool inspect_gen2_shiny(const uint8_t dv[5]);
/* Gen III shiny value: (TID ^ SID ^ PID high ^ PID low); shiny when < 8. */
unsigned inspect_gen3_shiny_value(uint32_t pid, uint32_t otid);

#endif
