# Decisions

| ID | Decision | Why |
|---|---|---|
| D-001 | Base on DrUm78/FunKey-OS `rg_nano` @384286a5, buildroot submodule @6f0a238a | Only maintained RG Nano firmware; known-good emulators (picoarch). |
| D-002 | Native C11 + SDL 1.2 launcher, own software renderer (RGB565 240×240) | Matches upstream SDK; tiny footprint on 64 MB; no extra runtime deps. |
| D-003 | Launcher hands off to stock launcher scripts via exit code 10 + request file | Keeps upstream pid/powerdown/save-on-shutdown behaviour intact; frees RAM while playing. |
| D-004 | Gen III (Emerald-first, all RSE/FRLG) is the first save adapter | Best-documented format (pret), biggest value for PICO HOME. Gen I/II followed (D-013, D-016, D-019). |
| D-005 | Writes limited to English builds, default off, labelled Experimental | Only synthetic fixtures tested so far; other languages need text-encoding verification. |
| D-006 | HOME stores the original 80-byte PK3 payload unchanged + provenance | Lossless; no conversion until a verified converter exists. |
| D-007 | Procedural type-coloured tokens instead of sprites | No redistributable sprite set; user-supplied art import is future work. |
| D-008 | Spleen (BSD-2) for Latin + Shinonome (public domain) subset for Japanese, as full-width fallback glyphs | Both are bitmap fonts at matching 12/16 px sizes; subset keeps the binary small. A test asserts every EN/JP name and charmap entry has glyphs in all sizes. |
| D-009 | Species/mechanics tables generated from pret/pokeemerald + PokeAPI names, pinned commits | Reproducible; provenance manifest. |
| D-010 | Project license not chosen yet | The repository owner must choose; LICENSE says so. Blocker for any public release. |
| D-011 | GitHub `/archive/` tarballs pre-seeded via `git archive` (prefetch script) | Build environment proxy refuses archive endpoints; trees are identical, tarball bytes differ. |
| D-012 | Settings: Japanese names toggle and spoiler-free Pokédex | Japanese names became shippable once glyph coverage was complete and tested. |
| D-013 | Gen II adapter is read-only first; offsets taken from symbol tables of locally built pret/pokegold and pret/pokecrystal (ROMs deleted after reading `.sym`) | Exact offsets instead of wiki recollection. Read-only removes any risk to real Gen II saves until real-save evidence exists; every load requires valid check values + checksum (main, else backup). |
| D-014 | Japanese Gold/Silver/Crystal are separate, launch-only registry entries selected by the header destination code | Their save layout differs; the international adapter must never be applied to them. |
| D-015 | Gen II species/move/base-stat/gender data reuse the Gen III tables (national ids equal Gen II indices, values unchanged for #1–251); only items get a Gen II table | Avoids a second copy of the same facts; tests cover the Gen II stat and gender formulas. |
| D-016 | Gen I adapter is read-only, offsets from locally built pret/pokered + pret/pokeyellow symbol tables (ROMs deleted); Japanese Red/Green/Blue/Yellow get separate launch-only entries by destination code | Same method and safety argument as D-013/D-014; R/B/Y share one layout. |
| D-017 | Gen I gets its own species table (internal index map, Gen I base stats with Special, Gen I types); growth rates, names and moves reuse the Gen III tables | Gen I stats and some types differ from later generations; move ids 1–165 and growth rates are the same. |
| D-018 | Duplicate guard counts copies instead of forbidding any identical copy: record byte 99 (previously always 0) holds the number of identical copies in save + HOME at deposit; withdraw allowed while save copies + HOME copies ≤ that number; 0 (old records) keeps the strict rule | Real saves contain clones; the strict rule stranded them in HOME. Counting still blocks the save-state duplication path. Old records remain readable without a format version change. |
| D-019 | Gen I/II PC writes (intl only, Experimental, behind Save writes): HOME stores the original 55-byte record (box struct + OT + nickname [+ Gen II species byte]); writes use the same journaled backup → stage → verify path; verification re-reads the save and requires every box and the party unchanged except the one removal/append | Same safety bar as Gen III; real-save round trips were byte-identical. |
| D-020 | Gen I ↔ Gen II conversion follows the in-game Time Capsule exactly (pret/pokecrystal tables); Gen III ↔ Gen I/II is refused | Only what the real games allow; no invented conversion rules. HOME keeps the unconverted original. |
| D-021 | Gen I box writes outside the current box are refused until the save's box banks are initialised (bit 7 of the current-box byte) | Before that the game wipes the banks on the first box change, which would delete a deposited Pokémon. |
| D-022 | Withdraw destination chosen explicitly with START on a game's box view | Y cycles sources for browsing; an implicit "last viewed" target caused wrong destinations. |
| D-023 | Build the Game Boy and GBA cores in the PokéOS Buildroot external (`libretro-gambatte` f6b8ba84, `libretro-gpsp` bc0a3cf2 + DrUm78/picoarch patches); no BIOS shipped (gpSP open BIOS) | Upstream's tree lacks them, so games could not start. Pinned revisions are the ones picoarch's patches apply to; both GPL-2.0, sources fetched at build time. |
