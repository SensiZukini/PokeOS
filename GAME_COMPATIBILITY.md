# Game compatibility (capability manifest)

Source of truth: `src/core/rom.c` registry. Status meanings:
**Verified** = tested on real saves with evidence in TEST_REPORT.md;
**Experimental** = implemented and tested on synthetic fixtures only;
**Not supported** = hidden/blocked in the UI.

Nothing is *Verified* yet. Real-save evidence so far (host only, see
TEST_REPORT §6): eleven owner-supplied English saves — Red, Blue, Yellow,
Gold, Silver, Crystal, Ruby, Sapphire, Emerald, FireRed, LeafGreen — all read
completely; every boxed Pokémon in them (some had none) survived a PC → HOME → PC round trip byte-identically, and Gen I ↔ Gen II
cross-game transfers between copies of them succeeded. Everything stays
Experimental until written saves have been loaded by the real games on the
device. "Play" means picoarch is started with the Gambatte (GB/GBC) or gpSP (GBA)
core, which the PokéOS image builds itself (the 36dfe8a image lacked them,
B-021). Launching has not yet been confirmed on a device.

| Games (identified by header) | Core | Play | Trainer / party / boxes / dex (read) | PICO HOME transfers |
|---|---|---|---|---|
| Ruby, Sapphire, Emerald, FireRed, LeafGreen — English (USA/EUR codes `AXVE AXPE AXVP AXPP BPEE BPEP BPRE BPGE BPRP BPGP`) | gpSP | Experimental | Experimental | Experimental (requires Settings › Save writes) |
| Same games — Japanese, German, French, Italian, Spanish | gpSP | Experimental | Experimental | Not supported |
| Red, Blue, Yellow — international (cartridge destination code ≠ Japan) | Gambatte | Experimental | Experimental | Experimental (requires Settings › Save writes) |
| Red, Green, Blue, Yellow — Japanese (destination code Japan) | Gambatte | Experimental | Not supported | Not supported |
| Gold, Silver, Crystal — international (cartridge destination code ≠ Japan) | Gambatte | Experimental | Experimental | Experimental (requires Settings › Save writes) |
| Gold, Silver, Crystal — Japanese (destination code Japan) | Gambatte | Experimental | Not supported | Not supported |

## Where a Pokémon can go

| From ↓ / To → | Red / Blue / Yellow | Gold / Silver / Crystal | Ruby / Sapphire / Emerald / FireRed / LeafGreen |
|---|---|---|---|
| Red / Blue / Yellow | yes | yes (Time Capsule rules) | no |
| Gold / Silver / Crystal | yes if it is one of the 151, knows only Gen I moves, is not an egg and holds no Mail (Time Capsule rules) | yes | no |
| Ruby / Sapphire / Emerald / FireRed / LeafGreen | no | no | yes |

Every transfer goes through PICO HOME (deposit, then withdraw to the
destination chosen with START on that game's box). Gen III ↔ Gen I/II is not
offered because the real games have no way to trade with each other.
Conversion follows the in-game Time Capsule (pret/pokecrystal
`engine/link/link.asm`): Gen I → II turns the catch-rate byte into a held item
(with the game's substitutions), sets friendship to 70; Gen II → I stores the
held item as the catch-rate byte, sets the Gen I types from the species and
HP to full. Species, nickname, OT name/ID, level, EXP, DVs, Stat Exp, moves and
PP are kept, so the Pokémon is the same one (same shininess/DVs).
HOME keeps the original record; a converted copy is written only into the
destination save.

Gen I/II box rules: boxes are lists (a withdrawn Pokémon goes to the end of
the box; "auto" picks the first box with room, starting with the current
box). In Red/Blue/Yellow, a save that has never changed PC boxes in-game has
uninitialised box banks: only the current box can be used until the player
changes boxes once in the game. In Gold/Silver/Crystal, writes are refused
when the main save copy is damaged and the game would load the backup.

Gen III saves written by emulators with a 16-byte real-time-clock footer
(131,088 bytes, e.g. mGBA) are accepted; the footer is kept unchanged.

Gen II notes: the international layout was taken from pret/pokegold
(Gold and Silver have byte-identical save layouts) and pret/pokecrystal
symbol tables — see docs/GEN2_SAVE_LAYOUT.md. Header titles do not reveal
the language of international cartridges; English, French, German, Italian
and Spanish releases are believed to share the layout but only the English
layout is confirmed by pret. A save is used only if its check values and
checksum match (main copy, else the backup copy), so a different layout
(Japanese, Korean, unknown hacks) is reported as "No valid save found"
instead of being misread. Accented characters outside the English charmap
show as "?". The game loads the current box from its bank slot, so PokéOS
treats the bank copy as authoritative and updates both copies when writing.

Gen I notes: Red, Blue and Yellow share one layout (pret/pokered and
pret/pokeyellow symbol tables — see docs/GEN1_SAVE_LAYOUT.md). There is a
single copy of the game data, so a save is used only if its checksum
matches. PC boxes in banks 2/3 are validated by structure (count, species
list, entries); a box is shown as "damaged" only if that is inconsistent.
Their per-box checksums are not checked by the game itself, so a stale one is
only reported by `pokecore-cli inspect1`. Types shown for Gen I Pokémon are the Gen I
types (e.g. Magnemite is pure Electric). European non-English releases are
believed to share the layout but are unconfirmed. Writes keep the main
checksum and the bank checksums (all-box and per-box) correct.

Unrecognised ROMs and archives are ignored by the library. ROM hacks keep
their base game header and are therefore treated as the base game for
launching; save reading works only if the hack keeps the vanilla layout
(no guarantee — see BUGS.md B-004).

Save files: picoarch's `$HOME/.picoarch/data/<core>/<rom>.sav|.srm` (legacy
`~/.picoarch-<core>/` honoured). If both `.sav` and `.srm` exist the game is
marked ambiguous and transfers are refused.
