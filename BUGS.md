# Known issues and limitations

| ID | Issue | Status |
|---|---|---|
| B-001 | Nothing tested on real RG Nano hardware yet (input map, SDL video mode, battery path, powerdown signal) | open |
| B-002 | Real saves tested on the host only (TEST_REPORT §6); none written by PokéOS has been loaded by a real game yet | open |
| B-003 | Japanese glyph subset only covers characters used by game names, data tables and the Gen III JP charmap; arbitrary kanji (e.g. in file names) render as "?" | by design |
| B-004 | ROM hacks are identified as their base game; their saves may not follow vanilla layout | open — reads are validated and refused if invalid |
| B-005 | Box names / summary for Japanese-language saves untested | open |
| B-006 | Clock is hidden unless the system time looks set (year ≥ 2024) | by design |
| B-007 | Emulator save states can reintroduce a transferred Pokémon (duplication) if loaded after a transfer | documented in confirmation dialog |
| B-009 | (fixed) backups named by wall-clock time could sort wrongly within one second or after a clock reset, letting retention delete the newest backups; now sequence-numbered | fixed |
| B-008 | (fixed) `-Wformat-truncation` warnings: a ROM file name longer than the library buffer would have been truncated and resolved to the wrong save path. Such ROMs (and over-long vault/journal entries) are now skipped instead (`skipped_long_names` in diagnostics); the build has no warnings | fixed |
| B-010 | (fixed) Makefile had no header dependencies: after `app.h` changed, stale objects used the old `app_t` layout (ASan global-buffer-overflow in the headless demo). Now `-MMD -MP` | fixed |
| B-011 | (fixed) Summary › Stats drew the EXP line below the panel, hidden by the footer | fixed |
| B-012 | Gen II: non-English European saves are expected to share the English layout but only English is confirmed; accented characters outside the English charmap show "?" | open |
| B-013 | Gen II: Japanese and Korean saves are not supported (rejected by validation, not misread) | by design |
| B-014 | Gen I: non-English European saves are expected to share the English layout but only English is confirmed; Japanese saves are not supported (rejected by validation) | open / by design |
| B-015 | (fixed) Real-save finding: withdrawing a Pokémon was refused as a "duplicate" when the save already held identical copies made before PokéOS (cloning glitch), so it could not go back to its own save. HOME records now store how many identical copies existed (save + HOME) at deposit; a withdrawal is refused only if it would raise that number | fixed |
| B-016 | (fixed) Real-save finding: Pokémon Red PC boxes 2–12 were shown as "damaged" because their stored per-box checksums were stale (e.g. after a save editor). The game never verifies those checksums on load (pret `engine/menus/save.asm` only writes them), so PokéOS now validates box structure instead and reports a stale checksum only as a note | fixed |
| B-017 | (fixed) Real-save finding: a Sapphire save of 131,088 bytes (128 KiB + 16-byte emulator RTC footer) was rejected as "not a save". Such footers are now accepted and preserved | fixed |
| B-018 | (fixed) Gen II reader preferred the active-box copy of the current box; the game itself reloads the current box from its bank slot (pret `LoadBox`), so a differing active copy is now only flagged and both are written together | fixed |
| B-019 | (fixed) PICO HOME: the withdraw destination was always the last source cycled with Y. START on a game's box now selects it as destination (toast confirms) | fixed |
| B-020 | Gen I: Yellow (or Red/Blue) saves that never changed PC box in-game have uninitialised box banks; only the current box accepts Pokémon until the player changes box once | by design (matches the game) |
| B-021 | (fixed) **First real-device finding:** every game returned to PokéOS after a black screen. The image had picoarch but no emulator cores (`/usr/games/gambatte_libretro.so`, `gpsp_libretro.so`); the upstream tree does not build them. The image now builds both, and a failed launch shows its reason in PokéOS instead of returning silently | fixed (rebuilt image; device re-test pending) |
