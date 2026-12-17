# Features

## In the release UI (all functional, host-tested; device-untested)
| Feature | Notes |
|---|---|
| Home | Continue last game, section tiles with live counts |
| Adventures | Library scan of the three stock ROM folders, grouped Kanto/Johto/Hoenn; launches via stock emulators |
| Game details | Header check, save path, capability manifest per game |
| PICO HOME | 8+ boxes × 30 (auto-grows), browse HOME and any readable Gen III save (Y), summary (A), deposit/withdraw (X) with confirmation, backup and verification. Gen II saves (Gold/Silver/Crystal, intl) can be browsed read-only (14 boxes × 20, no transfer action) |
| Summary | Gen III: Info / Stats (computed stats, IVs, EVs, nature) / Moves (PP). Gen II: Info (OT, item, Crystal met data, friendship, Pokérus) / Stats (stored party stats or computed, DVs, Stat Exp) / Moves |
| Pokédex | National #001–386, caught/seen merged from all readable Gen II and Gen III saves and HOME, entry with types, base stats, abilities, growth, egg groups, gender ratio, catch rate |
| Trainer | Card per Gen II / Gen III save: name, ID, play time, dex counts, PC count, party; Gen II adds badge count |
| Settings | 9 original themes, Save writes (off by default, confirmation), Japanese names, spoiler-free Pokédex, export diagnostics, About/licenses |
| Save backups | Per-game list of automatic backups (sequence-numbered, newest 30 kept); restore validates the backup, backs up the current save first, replaces atomically and verifies |
| Recovery | Interrupted transfers completed or rolled back at next PICO HOME open |
| pokecore-cli | identify, inspect, inspect2 (Gen II), synth-save, synth-save2, deposit, withdraw, recover, home-list, vault-list, demo |

## Not in the UI (candidates; see ROADMAP.md)
LiveLink, PokéStudio desktop app, Gen I save adapter, Gen II transfers / Japanese Gen II, fully Japanese UI chrome (menus are English; Pokémon data names can be Japanese),
sprite/art import, theme editor,
regional fan games, battle/trade features, cloud sync.
