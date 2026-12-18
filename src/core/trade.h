/* Link Trade Station: trade evolutions for Pokémon stored in PICO HOME.
 *
 * Applies what a link trade does to the traded Pokémon — and nothing else —
 * following pret (pokered/pokecrystal evos_attacks, pokeemerald
 * GetEvolutionTargetSpecies): species changes, a required held item is used
 * up, an Everstone (Gen II/III) prevents it, an unchanged default nickname
 * becomes the new species name. OT, IDs, experience, IVs/DVs, EVs/Stat Exp,
 * moves, PID and met data stay as they are (moves the evolved form would
 * learn at this level are not added; the in-game Move Reminder can teach
 * them).
 */
#ifndef POKEOS_TRADE_H
#define POKEOS_TRADE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Target species (national dex) when a Pokémon of gen with national/held
 * item would evolve by trade; 0 if not. *uses_item: the item is consumed.
 * *needs_item: the item a trade evolution needs (0 none) even when the
 * held item does not match (for hints). */
int trade_target(int gen, int national, int held_item, bool *uses_item, int *needs_item);

/* format: REC_FMT_PK3 / PK1 / PK2 (home.h). Evolves payload in place.
 * Returns the new national dex number, or 0 with why filled. */
int trade_evolve_payload(int format, uint8_t *payload, size_t len, char *why, size_t n);

/* Item name for a trade item id of a generation ("King's Rock"). */
const char *trade_item_name(int gen, int item);

/* home_trade_evolve (home.h) applies this to a stored record. */

#endif
