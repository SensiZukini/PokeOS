# Gen I save layout (international Red / Blue / Yellow)

Source: symbol tables produced by building pret/pokered @1982c0c7
(`pokered.sym`, `pokeblue.sym`) and pret/pokeyellow @b452f2ab
(`pokeyellow.sym`) with rgbds 1.0.4, plus pret's `ram/sram.asm`,
`ram/wram.asm`, `engine/menus/save.asm`, `data/pokemon/dex_order.asm`,
`data/pokemon/base_stats/*.asm` and `constants/*`. The ROMs built for this
were deleted after the symbol files were read; nothing from them is in the
repository. Every SRAM symbol and every saved WRAM offset used here is the
same in Red, Blue and Yellow.

SRAM is 32 KiB = 4 banks × 0x2000. File offset = bank × 0x2000 + (address − 0xA000).
There is **one** copy of the game data (no backup copy as in Gen II/III).

| Item | File offset | Size |
|---|---|---|
| Player name (`sPlayerName`, start of the checksummed region) | 0x2598 | 11 |
| Main data (`sMainData` = `wMainDataStart` = `wPokedexOwned`) | 0x25A3 | 0x789 |
| Sprite data | 0x2D2C | 0x200 |
| Party data (`sPartyData`) | 0x2F2C | 0x194 |
| Current box (`sCurBoxData`) | 0x30C0 | 0x462 |
| Tileset animations byte | 0x3522 | 1 |
| Checksum (`sMainDataCheckSum`) | 0x3523 | 1 |
| Boxes 1–6 | 0x4000 + n × 0x462 | |
| Bank 2 all-box checksum / 6 box checksums | 0x5A4C / 0x5A4D.. | 1 / 6 |
| Boxes 7–12 | 0x6000 + (n−6) × 0x462 | |
| Bank 3 all-box checksum / 6 box checksums | 0x7A4C / 0x7A4D.. | 1 / 6 |

Checksum (`CalcCheckSum`): 8-bit sum of the bytes, then complemented
(`cpl`). The main checksum covers 0x2598..0x3522. Each bank box has its own
checksum over its 0x462 bytes. The game only writes these (on save and box
change) and never verifies them when loading, and real saves carry stale
values (B-016). PokéOS therefore validates each box by structure (count ≤ 20,
species list consistent with the count and terminated by 0xFF) and reports a
checksum mismatch only as information.

Inside main data (offset from 0x25A3): Pokédex owned bits 0x000 (19),
seen bits 0x013 (19), money 0x050 (3-byte BCD), rival name 0x053 (11),
badges 0x05F, player ID 0x062 (BE16), current box 0x2A9 (low bits = box
number, bit 7 = the player has switched boxes at least once), play time
0x74A (hours, "maxed" flag, minutes, seconds).

Current box: the box the player has selected lives in `sCurBoxData`
(covered by the main checksum). Its slot in bank 2/3 holds whatever it
contained when the player last switched away, so it is ignored. Before the
first box switch (bit 7 clear) banks 2/3 are uninitialised; the game treats
every other box as empty (`EmptyAllSRAMBoxes` runs on the first switch), and
so does PokéOS.

Party block: count @0, species list @1 (7, 0xFF-terminated), structs @8
(6 × 44), OT names @0x110 (6 × 11), nicknames @0x152 (6 × 11).
Box block: count @0, species list @1 (21), structs @0x16 (20 × 33), OT
names @0x2AA (20 × 11), nicknames @0x386 (20 × 11).

Pokémon structure (33 bytes boxed, 44 in the party): species (internal
index), current HP (BE16), box level, status, type 1, type 2, catch rate
(= held item after a trade to Gen II), 4 moves, OT ID (BE16), EXP (BE24),
Stat Exp ×5 (BE16: HP Atk Def Spe Spc), DVs (Atk<<4|Def, Spe<<4|Spc; the HP
DV is built from the low bits), PP ×4 (top 2 bits PP Ups); the party adds
level, max HP, Attack, Defense, Speed, Special (BE16).

Species are stored as internal indices 1–190 (Rhydon = 1, gaps =
MissingNo.); `tools/gen_gen1_data.py` derives the internal → National Dex
table from `dex_order.asm`. A species list entry or structure with an
index that is not a real Pokémon makes the party (whole save) or that box
invalid. Gen I has no gender, shininess, held items, natures or abilities.

Text uses the same English charmap as Gen II (PokéOS reuses the Gen II
codec; 0x50 terminates). Japanese Red/Green/Blue/Yellow use a different
layout and are launch-only.

## Writing (PICO HOME, `gen1_box_remove` / `gen1_box_append`)
The game loads the current box from 0x30C0 (part of the main checksummed
block) and only copies it back to its bank slot when the player changes
box; the bank copy of the current box is therefore ignored. Box lists are
packed: removing shifts the following entries down and zeroes the freed
slot; appending writes at index `count`. After a change PokéOS recomputes
the main checksum (current box) or the bank's all-box checksum (bank+0x1A4C
over 6 × 0x462) and that box's per-box checksum (bank+0x1A4D+i). Bit 7 of
the current-box byte (file offset 0x284C) says the
banks were initialised; until then the game would wipe them on the first box
change (`EmptyAllSRAMBoxes`), so PokéOS refuses non-current boxes.
