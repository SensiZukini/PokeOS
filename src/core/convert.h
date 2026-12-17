/* Cross-game conversion of HOME payloads between Gen I and Gen II, following
 * the games' own Time Capsule (pret/pokecrystal engine/link/link.asm):
 *   Gen I -> Gen II: catch-rate byte becomes the held item (with the
 *     TimeCapsule_CatchRateItems substitutions), friendship 70, Pokérus and
 *     caught data cleared; moves, IDs, EXP, stat EXP, DVs, PP unchanged.
 *   Gen II -> Gen I: only #1-151 with moves up to Struggle (#165), no eggs,
 *     no mail; held item stored in the catch-rate byte, types from the
 *     species (Magnemite/Magneton pure Electric), HP = max HP.
 * Gen III has no trade path with Gen I/II, so no conversion is offered. */
#ifndef POKEOS_CONVERT_H
#define POKEOS_CONVERT_H

#include <stddef.h>
#include <stdint.h>
#include "core/gen1.h"
#include "core/gen2.h"

uint8_t pk_capsule_item_from_catch_rate(uint8_t catch_rate);
/* 0 on success; -1 with a user-facing reason. */
int pk_convert_1to2(const uint8_t in[GEN1_PAYLOAD_LEN], uint8_t out[GEN2_PAYLOAD_LEN], char *why, size_t n);
int pk_convert_2to1(const uint8_t in[GEN2_PAYLOAD_LEN], uint8_t out[GEN1_PAYLOAD_LEN], char *why, size_t n);

#endif
