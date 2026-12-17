# Game compatibility (capability manifest)

Source of truth: `src/core/rom.c` registry. Status meanings:
**Verified** = tested on real saves with evidence in TEST_REPORT.md;
**Experimental** = implemented and tested on synthetic fixtures only;
**Not supported** = hidden/blocked in the UI.

Nothing is *Verified* yet. Real-save evidence so far (host only, see
TEST_REPORT §6): one English Emerald and one English FireRed save read
completely and survived a full PC → HOME → PC round trip byte-identically;
one English Red and one English Gold save read completely (read-only).
Both stay Experimental until the written saves have been loaded by the real
game on the device. "Play" means the stock FunKey-OS emulator is
launched; it has not yet been exercised by PokéOS on a device.

| Games (identified by header) | Core | Play | Trainer / party / boxes / dex (read) | PICO HOME transfers |
|---|---|---|---|---|
| Ruby, Sapphire, Emerald, FireRed, LeafGreen — English (USA/EUR codes `AXVE AXPE AXVP AXPP BPEE BPEP BPRE BPGE BPRP BPGP`) | gpSP | Experimental | Experimental | Experimental (requires Settings › Save writes) |
| Same games — Japanese, German, French, Italian, Spanish | gpSP | Experimental | Experimental | Not supported |
| Red, Blue, Yellow — international (cartridge destination code ≠ Japan) | Gambatte | Experimental | Experimental, **read-only** | Not supported (view only in PICO HOME) |
| Red, Green, Blue, Yellow — Japanese (destination code Japan) | Gambatte | Experimental | Not supported | Not supported |
| Gold, Silver, Crystal — international (cartridge destination code ≠ Japan) | Gambatte | Experimental | Experimental, **read-only** | Not supported (view only in PICO HOME) |
| Gold, Silver, Crystal — Japanese (destination code Japan) | Gambatte | Experimental | Not supported | Not supported |

Gen II notes: the international layout was taken from pret/pokegold
(Gold and Silver have byte-identical save layouts) and pret/pokecrystal
symbol tables — see docs/GEN2_SAVE_LAYOUT.md. Header titles do not reveal
the language of international cartridges; English, French, German, Italian
and Spanish releases are believed to share the layout but only the English
layout is confirmed by pret. A save is used only if its check values and
checksum match (main copy, else the backup copy), so a different layout
(Japanese, Korean, unknown hacks) is reported as "No valid save found"
instead of being misread. Accented characters outside the English charmap
show as "?". PokéOS has no Gen II write path at all.

Gen I notes: Red, Blue and Yellow share one layout (pret/pokered and
pret/pokeyellow symbol tables — see docs/GEN1_SAVE_LAYOUT.md). There is a
single copy of the game data, so a save is used only if its checksum
matches. PC boxes in banks 2/3 are validated by structure (count, species
list, entries); a box is shown as "damaged" only if that is inconsistent.
Their per-box checksums are not checked by the game itself, so a stale one is
only reported by `pokecore-cli inspect1`. Types shown for Gen I Pokémon are the Gen I
types (e.g. Magnemite is pure Electric). European non-English releases are
believed to share the layout but are unconfirmed. PokéOS has no Gen I write
path at all.

Unrecognised ROMs and archives are ignored by the library. ROM hacks keep
their base game header and are therefore treated as the base game for
launching; save reading works only if the hack keeps the vanilla layout
(no guarantee — see BUGS.md B-004).

Save files: picoarch's `$HOME/.picoarch/data/<core>/<rom>.sav|.srm` (legacy
`~/.picoarch-<core>/` honoured). If both `.sav` and `.srm` exist the game is
marked ambiguous and transfers are refused.
