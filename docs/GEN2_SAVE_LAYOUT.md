# Gen II save layout (international Gold / Silver / Crystal)

Source: symbol tables produced by building pret/pokegold @5141f8d2 and
pret/pokecrystal @96e5274b with rgbds 1.0.4 (`make`, then reading
`pokegold.sym`, `pokesilver.sym`, `pokecrystal.sym`), plus pret's
`ram/sram.asm`, `engine/menus/save.asm`, `macros/ram.asm` and
`engine/pokemon/mon_stats.asm`. The ROMs built for this were deleted after
the symbol files were read; nothing from them is in the repository.
`pokegold.sym` and `pokesilver.sym` are identical for every SRAM symbol and
for the WRAM blocks that are saved.

SRAM is 32 KiB = 4 banks × 0x2000. File offset = bank × 0x2000 + (address − 0xA000).

| Item | Gold/Silver | Crystal |
|---|---|---|
| Options | 0x2000 | 0x2000 |
| Check value 1 (= 99) | 0x2008 | 0x2008 |
| Game data (logical block) | 0x2009, 0xD60 bytes | 0x2009, 0xB7A bytes |
| Checksum (16-bit LE byte sum of the game data) | 0x2D69 | 0x2D0D |
| Check value 2 (= 127) | 0x2D6B | 0x2D0F |
| Active (current) box copy, 0x44E bytes | 0x2D6C | 0x2D10 |
| Boxes 1–7 | 0x4000 + n × 0x450 | same |
| Boxes 8–14 | 0x6000 + (n−7) × 0x450 | same |
| Player gender (Crystal, not checksummed) | – | 0x3E3D bit 0 |

Inside the logical game data (offset from 0x2009):

| Field | Gold/Silver | Crystal |
|---|---|---|
| Trainer ID (BE16) | 0x000 | 0x000 |
| Player name (11) | 0x002 | 0x002 |
| Rival name (11) | 0x018 | 0x018 |
| Play time h (BE16), m, s | 0x04A | 0x049 |
| Money (BE24) | 0x3D2 | 0x3D3 |
| Johto, Kanto badges | 0x3DB | 0x3DC |
| Current box (0-based, low nibble) | 0x71B | 0x6F7 |
| Box names 14 × 9 | 0x71E | 0x6FA |
| Pokémon data (party, dex) | 0x881 | 0x85C |

Pokémon data block: party count @0, species list @1 (7 bytes, 0xFF
terminated, 0xFD = egg), party structs @8 (6 × 48), OT names @0x128
(6 × 11), nicknames @0x16A (6 × 11), Pokédex caught bits @0x1C2 (32),
seen bits @0x1E2 (32).

Box block: count @0, species list @1 (21), structs @0x16 (20 × 32), OT
names @0x296 (20 × 11), nicknames @0x372 (20 × 11).

Backup copy: same logical data. Crystal stores it contiguously at
0x1209 (check values 0x1208 / 0x1F0F, checksum 0x1F0D). Gold/Silver split
it: PlayerData1 (0x226 bytes) @0x15C7, PlayerData2 (0x1AA) @0x3D96,
PlayerData3 (0x47D) @0x0C6B, CurMapData (0x34) @0x7E39, PokemonData
(0x4DF) @0x10E8; check values 0x7E38 / 0x7E6F, checksum 0x7E6D (the game's
own backup checksum adds the pieces' byte sums, which equals the byte sum
of the reassembled block).

Pokémon structure (32 bytes boxed, 48 in the party): species, item,
4 moves, OT ID (BE16), EXP (BE24), Stat Exp ×5 (BE16: HP Atk Def Spe Spc),
DVs (Atk<<4|Def, Spe<<4|Spc; HP DV from the low bits), PP ×4 (top 2 bits
PP Ups), friendship, Pokérus, caught data (Crystal: time<<6|level,
OT gender<<7|location), level; party adds status, unused, HP, max HP,
Atk, Def, Spe, SpA, SpD (BE16).

Rules implemented in core/gen2.c (from pret): shiny = Def, Spe, Spc DV
10 and Atk DV ∈ {2,3,6,7,10,11,14,15}; gender male iff ratio < (Atk DV<<4 |
Spe DV); Unown letter = (middle two bits of Atk, Def, Spe, Spc DVs) / 10.

## Writing (PICO HOME, `gen2_box_remove` / `gen2_box_append`)
`TryLoadSaveFile` → `LoadBox` copies the current box from its bank slot into
the active box area on every load, and saving copies it back (`SaveBox`), so
the bank slot is authoritative. PokéOS edits the bank block (0x44E bytes,
lists packed like Gen I) and, for the current box, copies the result into the
active box area too. Neither area is covered by the game-data checksums
(the active box lies after the checksummed block), and boxes have no
checksums of their own, so no checksum changes. Writes are refused when the main copy
is invalid (the game would load the backup instead).
