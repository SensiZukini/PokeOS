# Game compatibility (capability manifest)

Source of truth: `src/core/rom.c` registry. Status meanings:
**Verified** = tested on real saves with evidence in TEST_REPORT.md;
**Experimental** = implemented and tested on synthetic fixtures only;
**Not supported** = hidden/blocked in the UI.

Nothing is *Verified* yet. "Play" means the stock FunKey-OS emulator is
launched; it has not yet been exercised by PokéOS on a device.

| Games (identified by header) | Core | Play | Trainer / party / boxes / dex (read) | PICO HOME transfers |
|---|---|---|---|---|
| Ruby, Sapphire, Emerald, FireRed, LeafGreen — English (USA/EUR codes `AXVE AXPE AXVP AXPP BPEE BPEP BPRE BPGE BPRP BPGP`) | gpSP | Experimental | Experimental | Experimental (requires Settings › Save writes) |
| Same games — Japanese, German, French, Italian, Spanish | gpSP | Experimental | Experimental | Not supported |
| Red, Blue, Yellow (intl), Green (JP) | Gambatte | Experimental | Not supported | Not supported |
| Gold, Silver, Crystal (intl) | Gambatte | Experimental | Not supported | Not supported |

Unrecognised ROMs and archives are ignored by the library. ROM hacks keep
their base game header and are therefore treated as the base game for
launching; save reading works only if the hack keeps the vanilla layout
(no guarantee — see BUGS.md B-004).

Save files: picoarch's `$HOME/.picoarch/data/<core>/<rom>.sav|.srm` (legacy
`~/.picoarch-<core>/` honoured). If both `.sav` and `.srm` exist the game is
marked ambiguous and transfers are refused.
