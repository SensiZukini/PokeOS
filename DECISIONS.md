# Decisions

| ID | Decision | Why |
|---|---|---|
| D-001 | Base on DrUm78/FunKey-OS `rg_nano` @384286a5, buildroot submodule @6f0a238a | Only maintained RG Nano firmware; known-good emulators (picoarch). |
| D-002 | Native C11 + SDL 1.2 launcher, own software renderer (RGB565 240×240) | Matches upstream SDK; tiny footprint on 64 MB; no extra runtime deps. |
| D-003 | Launcher hands off to stock launcher scripts via exit code 10 + request file | Keeps upstream pid/powerdown/save-on-shutdown behaviour intact; frees RAM while playing. |
| D-004 | Gen III (Emerald-first, all RSE/FRLG) is the first save adapter | Best-documented format (pret), biggest value for PICO HOME. Gen I/II are launch-only until adapters exist. |
| D-005 | Writes limited to English builds, default off, labelled Experimental | Only synthetic fixtures tested so far; other languages need text-encoding verification. |
| D-006 | HOME stores the original 80-byte PK3 payload unchanged + provenance | Lossless; no conversion until a verified converter exists. |
| D-007 | Procedural type-coloured tokens instead of sprites | No redistributable sprite set; user-supplied art import is future work. |
| D-008 | Spleen fonts (BSD-2) for Latin; Japanese UI deferred | Spleen has no kana/kanji. JP species names exist in data but are not shown until a licensed JP font is added (candidate: Droid Sans Fallback, Apache-2.0). |
| D-009 | Species/mechanics tables generated from pret/pokeemerald + PokeAPI names, pinned commits | Reproducible; provenance manifest. |
| D-010 | Project license not chosen yet | The repository owner must choose; LICENSE says so. Blocker for any public release. |
| D-011 | GitHub `/archive/` tarballs pre-seeded via `git archive` (prefetch script) | Build environment proxy refuses archive endpoints; trees are identical, tarball bytes differ. |
| D-012 | Spoiler-free Pokédex option; no Japanese-names toggle in UI | Only show settings that fully work. |
