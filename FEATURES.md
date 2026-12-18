# Features

## In the release UI (all functional, host-tested; device-untested)
| Feature | Notes |
|---|---|
| Home | Continue last game, section tiles with live counts |
| Adventures | Library scan of the three stock ROM folders, grouped Kanto/Johto/Hoenn; launches via stock emulators |
| Game details | Header check, save path, capability manifest per game |
| PICO HOME | 8+ boxes × 30 (auto-grows), browse HOME and any readable save (Y), pick the withdraw destination (START), summary (A), deposit/withdraw (X) with confirmation, backup and verification. Gen III (RSE/FRLG), Gen II (Gold/Silver/Crystal, intl; 14 boxes × 20) and Gen I (Red/Blue/Yellow, intl; 12 boxes × 20). Red/Blue/Yellow ↔ Gold/Silver/Crystal convert by Time Capsule rules; Gen III ↔ Gen I/II refused |
| Summary | Inspect page (all generations): Gen III IV total + Emerald breeder verdict, best IV, Hidden Power type/power, EV total, shiny value, PID; Gen I/II DVs, HP DV, Hidden Power, shininess (Gen I: as it would be in G/S/C), Stat Exp total, Pokérus (Gen II), Time Capsule held item (Gen I). Gen III: Info / Stats (computed stats, IVs, EVs, nature) / Moves (PP). Gen I: Info (OT, EXP, HP) / Stats (HP, Attack, Defense, Special, Speed with DVs and Stat Exp) / Moves. Gen II: Info (OT, item, Crystal met data, friendship, Pokérus) / Stats (stored party stats or computed, DVs, Stat Exp) / Moves |
| Pokédex | National #001–386, caught/seen merged from all readable Gen I, II and III saves and HOME, entry with types, base stats, abilities, growth, egg groups, gender ratio, catch rate |
| Trainer | Card per Gen I / II / III save: name, ID, play time, dex counts, PC count, party; Gen I/II add badge count |
| Settings | 9 original themes, Save writes (off by default, confirmation), Japanese names, spoiler-free Pokédex, export diagnostics, About/licenses |
| Pokémon pictures | Real sprites for all 1025 species from a sprite pack built into your firmware (tools/fetch_sprites.py, PokeAPI/sprites): Gen III icons and Emerald fronts for #1-386 (Summary, PICO HOME, Pokédex, Home), PokeAPI pixel sprites for #387-1025, shiny colours, Unown forms, animated Buddy; anything missing falls back to a coloured type token |
| Event Pokémon | Adventures › Y (or game details › Y): Old Sea Map (Mew), Eon Ticket (Latias/Latios), Aurora Ticket (Deoxys), Mystic Ticket (Lugia, Ho-Oh) for Emerald; Aurora/Mystic Ticket for FireRed/LeafGreen; Eon Ticket for Ruby/Sapphire; GS Ball (Celebi) for Crystal. Gives the key item and sets the flags the original event set; the Pokémon is then met in the game. Needs Save writes; backed up, journaled and verified |
| Pokémon Buddy | Home › Buddy card: one of your own stored Pokémon lives in PokéOS; Food/Joy/Energy change with real time (paused if the clock isn't set), Feed berries, play "Which hand?", pet, put to sleep; friendship hearts grow with care and with the time you spend playing your games; never touches a game save |
| National Pokédex | All 1025 species: #1-386 with the Gen III data your games use plus your seen/caught progress; #387-1025 with names (EN/JP), types incl. Fairy, base stats, abilities, growth, egg groups and gender from PokeAPI, marked "not in GB/GBA games" and left out of the Living Dex |
| Living Dex | Pokédex › Y: which species you actually have stored (party, PC boxes of every readable save, PICO HOME), copies per species, "Missing" markers, X jumps to the next missing one; each entry shows where a copy is stored |
| Link Trade Station | Summary of a Pokémon in PICO HOME › A Trade: evolves it as a link trade would (Alakazam, Machamp, Golem, Gengar; Politoed, Slowking, Steelix, Scizor, Kingdra, Porygon2 with their held item; Huntail/Gorebyss in Gen III); Everstone blocks; withdraw it to a game afterwards |
| Adventure Journal | After every game launched from PokéOS: play time, new Pokémon, evolutions, party level-ups, badges (Gen I/II), new Pokédex entries, Pokémon that left the save. Home › Journal, newest first |
| Save backups | Per-game list of automatic backups, made before and after every game session as well as before transfers/restores (sequence-numbered, identical consecutive copies skipped, newest 30 kept); restore validates the backup, backs up the current save first, replaces atomically and verifies |
| Recovery | Interrupted transfers completed or rolled back at next PICO HOME open |
| pokecore-cli | identify, inspect, inspect1 (Gen I), inspect2 (Gen II), synth-save, synth-save1, synth-save2, sps-extract (SharkPort → raw save), deposit, withdraw (all generations; optional game hint and auto box), recover, home-list, vault-list, demo |

## Not in the UI (candidates; see ROADMAP.md)
LiveLink, PokéStudio desktop app, Gen I/II party transfers (boxes only), Japanese Gen I/II saves, fully Japanese UI chrome (menus are English; Pokémon data names can be Japanese),
sprite/art import, theme editor,
regional fan games, battle/trade features, cloud sync.
