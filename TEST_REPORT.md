# Test report

Date: 2026-12-17. All results below were produced in the cloud development
container (x86-64 Ubuntu 24.04, GCC 13.3). **No test has run on a real
RG Nano yet.** All automated tests use synthetic save data; owner-supplied
real saves were checked by hand on the host (§6) and are never committed.

## 1. Host tests (`make test`, ASan + UBSan)
| Suite | Checks | Result | Covers |
|---|---|---|---|
| test_util | 46 | pass | SharkPort (.sps) container parsing (synthetic), CRC32, SHA-1 vectors, atomic write, mkdirs, uuid, vault ordering within one second, retention, dedup, damaged-snapshot fallback, side-file restore |
| test_gen2 | 2214 | pass | Gen II layout tables (backup pieces tile the game data exactly; known party offsets 0x288A/0x2865; box offsets), text codec, item table, stat formula (max Mewtwo 415/318), shiny/gender/Unown rules, Crystal caught data, GS + Crystal load from main and backup copy, bank copy of the current box takes precedence (as in the game) with a differing active copy flagged, RTC-footer size, wrong-layout/blank/corrupt rejection, damaged box isolation, 400-iteration mutation fuzz |
| test_gen1 | 218 | pass | Gen I internal-index map (190 entries, each of #1–151 exactly once, round trip), Gen I base stats/types, box offsets and checksum placement, stat formula (max Mewtwo 415/318/358/406, Mew), party/box parsing, current-box precedence over its stale bank copy, uninitialised banks (empty boxes), stale per-box checksum still read (the game never checks it) and reported, box with an inconsistent species list isolated as damaged, main-checksum/party-inconsistency/blank/short rejection, 2000-iteration mutation fuzz |
| test_gen3 | 864 | pass | data tables, EXP curves, PK3 decrypt/encrypt round-trip (48 PIDs/all substruct orders), shiny, tamper detection, stat formula, EN/JP text codec, E/FRLG/RS detection across 14 sector rotations, slot fallback on corruption, rejection of truncated/blank/both-corrupt saves, rebuild verification, mutation fuzzing |
| test_legacy | 358 | pass | Gen I box remove/append (list shift, main + all-box + per-box checksums, current box vs bank, uninitialised banks refuse non-current boxes), Gen II box remove/append (bank + active copy, backup-loaded save refused), Time Capsule conversion both ways (item table incl. substitutions, Mail/egg/species/move refusals, Magnemite types), HOME deposit/withdraw Red ↔ Blue ↔ Gold ↔ Crystal, Gen III ↔ Gen I/II refused, duplicate guard, 11 power-loss points on Gen I deposit/withdraw |
| test_journal | 72 | pass | save digests (Gen I/II/III), diff → journal events (play time, new/left Pokémon, evolutions, level-ups, badges, dex), journal file round trip, pending record, unchanged-save backup skip |
| test_inspect | 36 | pass | Gen III / Gen II Hidden Power vs pret formulas, Emerald IV judge thresholds and best-stat words, Gen II shininess, Gen III shiny value |
| test_sprites | 148 | pass | Sprite pack: parse, still/icon/shiny lookups, fallbacks (missing shiny, missing and invalid Unown form, animation frames cycling, missing frame, species without animation, icon↔front, absent species, out-of-range numbers), corrupt packs (bad magic, truncated, oversized, absurd header, no usable entries) rejected, bad entries dropped individually, unsorted entries sorted, file load; LeakSanitizer clean |
| test_events | 153 | pass | event lists per game; Emerald (4), FRLG (2), RS (1) unlocks on synthetic saves: key item in the right pocket with quantity XOR security key (none in RS), ship/received flags, Pokémon storage unchanged, second unlock refused, backup per unlock; already-met encounter and full Key Items pocket refused with the file unchanged; wrong layout refused; Crystal GS Ball: exactly 2 bytes change, save still parses, GS/Silver refused, received flag → done; power loss at 3 points + torn write → save unchanged or fully unlocked, journal cleared |
| test_trade | 81 | pass | trade-evolution table per generation (items, Everstone, Gen limits), PK3 evolve keeps PID/IVs/EXP/moves, default nickname renamed, nickname kept, item consumed, refusals leave bytes unchanged; Gen I Haunter → Gengar with Gen I types and names; Gen II Onix + Metal Coat → Steelix (both species bytes, item cleared), Poliwhirl without King's Rock refused; deposit → trade in HOME → withdraw to an Emerald save |
| test_home | 80 | pass | deposit/withdraw, preflight (empty, bad checksum, bad egg, duplicates), pre-existing identical copies can be deposited and returned while the save-state duplication trick stays refused, older records keep the strict duplicate rule, box rebuild from records, hint mismatch refusal, Gen III save with 16-byte RTC footer (131,088 B) loads, transfers and keeps the footer |
| test_txn | 167 | pass | 26 injected power-loss points (each journal phase of deposit and withdraw, atomic-rename faults 1–6, torn save write); every scenario ends with exactly one copy of the Pokémon, no journal left, no needs_attention |
| test_rom | 47 | pass | GBA/GB header identification, registry, capability flags (intl Gen I/II transfers Experimental, Japanese ones unsupported), Japanese vs international R/B/Y and GSC by destination code, library scan, save resolution, ambiguity flag, over-long ROM file names skipped (never truncated) |
| test_buddy | 108 | pass | Buddy care: decay rates per hour, split ticks equal one tick, clock going backwards ignored, week cap, sleep restores energy and wakes at 100, feed/full/asleep refusals, pet cooldown, Which-hand both outcomes, adventure friendship gain and 255 cap, buddy.ini round trip and rejection of bad files |
| test_ui | 130 | pass | National Pokédex: list of 1025, names for #387/#1025, sprites for #906/#1025 from a 1025-species synthetic pack, entries for later species render, entry navigation wraps 1025↔1; glyph coverage of all #387-1025 names and their abilities (EN+JP); Sprites from a synthetic pack on the SD card (icons drawn, placeholder for a missing species, animation frames vs still), corrupt pack → placeholders without crash; Buddy (choose from stored Pokémon, pet + cooldown, berry feed, play, sleep blocks feeding, saved to buddy.ini, change buddy with confirm); Living Dex (stored species count incl. PICO HOME, next-missing jump lands on a missing species, entry renders); Link trade from a HOME Pokémon's Summary (confirm, toast, record species, no second trade); Event Pokémon screen: unlock refused with Save writes off (save SHA-1 unchanged), Aurora Ticket unlocked through the UI with writes on; sprites built from a synthetic ROM in the library and drawn in the Pokédex list, cache reused on next start, no sprites with a header-only stub; Journal after a session (level-up/new-Pokémon entries, backups before and after); glyph coverage of every EN+JP species/move/ability/nature name, Gen II/III item names, both Gen III charmaps, the Gen II charmap and every registry title in all 3 font sizes; scripted UI: backup restore, writes-off blocks transfer (save SHA-1 unchanged), launch request, enable-writes dialog, deposit, cancel, withdraw, every screen renders; Gen II: Crystal box browsed, summary data, deposit to HOME and back (save restored byte-for-byte), Emerald as destination refused; Gen I: Red box browsed, summary incl. stored Gen I types, Red → HOME → Crystal with Time Capsule conversion, Lugia → Red refused, trainer/dex/info screens render |
| **Total** | **4722** | **pass** | |

## 2. ARM build
`make arm` with FunKey SDK 2.3.0 (GCC 10.2, musl, armv7-a/neon-vfpv4/hard-float):
`build/arm/pokeos` 206 KB stripped (text 202 KB, bss 234 KB),
`build/arm/pokecore-cli` 126 KB. Exit status 0, no warnings.

## 3. ARM binaries under QEMU user mode (`make arm-test`, qemu-arm 8.2.2)
test_util 46, test_gen3 864, test_gen2 2214, test_gen1 218, test_legacy 358,
test_journal 72, test_inspect 36, test_sprites 148, test_events 153, test_home 80,
test_trade 81, test_buddy 108, test_txn 167, test_rom 47 — all pass (4592 checks). Also: ARM `pokecore-cli demo/inspect/deposit` produced a HOME
store read back identically by the x86 build (format is endian-stable).
`pokeos --version` runs under QEMU. The SDL UI itself was not run under QEMU
(no display).

Emulator cores (`tools/core_smoke.c`, synthetic ROMs from
`tools/make_test_roms.py`, run under qemu-arm against the firmware target
directory): `gambatte_libretro.so` loads the test GB ROM, 120 frames, audio
produced, 32 KiB battery SRAM exposed; `gpsp_libretro.so` (dynarec, built-in
open BIOS) loads the test GBA ROM, 120 frames, audio produced. picoarch
itself (video/input on the device) was not run.

Sprite pack with real data (host, not in CI): `tools/fetch_sprites.py` against
PokeAPI/sprites d7b009d: no required file missing; pack 5,484,816 B (1,053 fronts and
1,053 shiny for #1-1025 incl. Unown forms, 837 icons, 414 Buddy animations); two runs
give the same sha256. Pokédex entries for Gen 4-9 species checked by eye. Loaded by the
headless build via $POKEOS_SPRITES; Home, Buddy, Pokédex, dex entry, PICO HOME and
Summary renders and decoded animation frames checked by eye. Renders stay outside
the repository. (The earlier ROM sprite scanner was verified on pret builds; it has
been removed, D-028.)

## 4. UI rendering
37 screenshots (incl. 5 Gen II and 9 Gen I/II screens, among them a Gen I → HOME → Crystal transfer) rendered by the headless backend from the synthetic demo
(`tools/render_screenshots.sh`), reviewed visually for clipping/overlap;
fixed: custom glyph bit alignment, settings help overflow, dialog height,
grid status line contrast, summary "EXP" line hidden under the footer
(moved into the stats header row).

Host-only measurement (x86, -O2, no sanitizers): scripted session of 20 key
presses, 12 ms wall, 13 MB max RSS (includes glibc). Not representative of
the device.

## 5. Firmware images (built in the dev container, not booted)
| Image | Result | Size | sha256 |
|---|---|---|---|
| Upstream baseline (DrUm78 rg_nano @384286a5, unmodified sources) | built, `make image` exit 0 | 472,907,776 B (451 MiB); MBR: p1 100 MiB @2048, p2 350 MiB @206848 | `44ec99a3301d02ffb1596b5ffe20ba878facf5d0b752dba2ed58960bd4b74208` |
| PokéOS (`firmware/build.sh pokeos`, commit ad46a9a + build fixes; Gen II, no Gen I) | built, exit 0 (superseded) | 472,907,776 B | `6edf87ae9623e1c272b7676d392adb5626e9c4d17c43e86485c7fc7feefeac87` |
| PokéOS (`firmware/build.sh pokeos`, commit 792e357: Gen I + Gen II read-only) | built, exit 0 (superseded) | 472,907,776 B | `39fba242153ed19f2e64a4228d8f735e605adf6ad58ba39b9104097d81966bee` |
| PokéOS (`firmware/build.sh pokeos`, commit 286ec7a: + duplicate-guard fix, sps-extract) | built, exit 0 (superseded); binary in image = target build, `--version` OK under qemu-arm | 472,907,776 B | `79a0b9997c3ea31570ef0028533014616dd13a344210b8311f38273fe526554c` |
| PokéOS (`firmware/build.sh pokeos`, commit 9d1888c: + Gen I stale box-checksum fix B-016) | built, exit 0 (superseded); binary in image = target build, `--version` OK under qemu-arm | 472,907,776 B | `a5480cf02376838a1042aae1920a90293ed1b22b101cbd17935524b2c5516bad` |
| PokéOS (`firmware/build.sh pokeos`, commit 36dfe8a: Gen I/II transfers, Time Capsule conversion, RTC-footer saves) | built, exit 0 (superseded: no emulator cores, B-021); `/usr/bin/pokeos` from the image's rootfs identical to buildroot's target copy, contains the new code, `--version` OK under qemu-arm; packaged as `.img.xz` (148,608,496 B, sha256 `2189abbc56145f69228f811e463dca3f06e46d968203ba640359101a6cb2609f`) | 472,907,776 B | `e48c7b5864bea7d1b753378d184c0b61aab0c183ce6f6ab6ed5f117d44295ab2` |
| PokéOS personal image (`firmware/build.sh pokeos`, commit 6da38bf + local sprite pack for #1-1025, PokeAPI/sprites d7b009d) | built, exit 0; `/usr/share/pokeos/sprites.pak` (5,484,816 B) and `/usr/bin/pokeos` byte-identical to the build outputs; `--version` under qemu-arm; ARM-compiled loader reads the pack under qemu-arm: 4,595 images, 0 rejected, every species #1-1025 resolves to a picture; `.img.xz` 150,677,976 B (`xz -t` ok), sha256 `40b765aba8d620efa34caa3c00da21283141cde40b4635a6201c429186ff79e8`. Contains copyrighted sprites: personal use only | 472,907,776 B | `549253e28e5516d36e74cf2e91d494b9d39e4beb1b69c11f85c351893fcc91c9` |
| PokéOS personal image (`firmware/build.sh pokeos`, commit 02625f6 + local sprite pack from PokeAPI/sprites d7b009d) | built, exit 0; `/usr/share/pokeos/sprites.pak` (3,740,864 B) byte-identical to `assets/sprites/pokeos-sprites.pak`; `/usr/bin/pokeos` identical to buildroot's target copy, `--version` under qemu-arm; the ARM-compiled loader reads the real pack under qemu-arm with the same result as x86 (2,894 images, 0 rejected, every species resolves); `.img.xz` 150,168,308 B (`xz -t` ok), sha256 `3ae7daf20f87c141dc84c8fafc6dc20ec885e886533e1e51af73d315386bdd48`. Contains copyrighted sprites: personal use only, not published | 472,907,776 B | `eee4e05f73075d17a5d2e773484dd0e0c34fa5a7951902a843507aa8692b1a7b` |
| PokéOS (`firmware/build.sh pokeos`, commit 03722c8: + Journal/auto save history, Inspector, ROM sprites, Event Pokémon, Link Trade Station, Living Dex, Buddy) | built, exit 0; `/usr/bin/pokeos` in the rootfs byte-identical to buildroot's target copy, runs `--version` under qemu-arm; packaged `.img.xz` 149,390,444 B (`xz -t` ok), sha256 `44e5f773523abb75440187fd2250a3bd6aee5e2949de3339320b5a270b20986d` | 472,907,776 B | `e321bd505ca155e1138d76b9610403dc2abfc8f3ddf1f9dda5c9b73471139b51` |
| PokéOS (`firmware/build.sh pokeos`, commit fea118d: + Gambatte and gpSP cores, launch error reporting) | built, exit 0; `/usr/bin/pokeos`, `/usr/games/{picoarch,gambatte_libretro.so,gpsp_libretro.so}`, `/usr/bin/pokeos-session` in the rootfs identical to buildroot's target copies (mode 0755); cores pass the qemu-arm smoke test; packaged `.img.xz` 149,361,584 B, sha256 `fe766d6992b4f2290afc611c7740c87b71356de5337a2a812ece6093a3e0188e` | 472,907,776 B | `1b84836a493709a9cd911374ddddad7a2eea9d63dc46c6f5a5b977f0d1508646` |

Images are not bit-reproducible (filesystem timestamps differ per build);
compare the `pokeos` binary instead.

Download workarounds used (network restrictions of the dev container only):
HTTPS mirrors, `git archive` tarballs for GitHub `/archive/` URLs, openal
1.8.466 from its git tag with a local hash entry, fonts-droid from the AOSP
GitHub mirror. Host fixes: `/opt/FunKey-sdk` symlink + PATH and
squashfs-tools for upstream's gmu package (BUILD.md).

Checks on the PokéOS image (no device; repeated for the 792e357 image):
rootfs partition extracted with `dd` and read with `debugfs`:
`/usr/bin/pokeos` present (198,304 B in the 792e357 image, mode 0755,
identical sha256 to buildroot's target-dir copy; it contains the Gen I
strings), frontend script has
`DEFAULT_FRONTEND=pokeos` and starts `/usr/bin/pokeos-session`. The
`pokeos` binary taken out of the image runs under qemu-arm against the
image's own target libraries: `--version` prints `PokéOS 0.1.0-dev`;
started with `SDL_VIDEODRIVER=dummy` on the synthetic demo it initialises
the RG Nano SDL build, scans 5 games, writes its log and exits on SIGTERM.
The image has **not** been booted (no QEMU machine for the V3s board here)
and has not been written to an SD card.

## 6. Real saves on the host (user-provided, never committed)
Kept only in the session scratch directory; only aggregate results are
recorded here. 2026-12-17: the owner supplied five SharkPort (`.sps`) files
labelled Ruby, Sapphire, Emerald, FireRed and LeafGreen. They contained only
**two distinct saves**: the Ruby/Sapphire/Emerald files are byte-identical
(header "POKEMON EMER", code BPEE) and the FireRed/LeafGreen files are
byte-identical (code BPRE). Ruby, Sapphire and LeafGreen saves were
therefore **not** tested.

| Check (host x86 build, `pokecore-cli`) | Emerald (BPEE) | FireRed (BPRE) |
|---|---|---|
| Container extracted (`sps-extract`) | 128 KiB | 128 KiB |
| Load: layout detected, both save slots valid | yes | yes |
| Pokémon read (party + PC), checksum valid | 411 / 411 | 383 / 383 |
| Trainer names incl. Japanese-origin event Pokémon decode | yes | yes |
| Per-box round trip (deposit whole box → withdraw back), 14 boxes | 407 mons, all boxes identical after fixing B-015 | – |
| Whole PC → HOME (auto-grows to 15/14 boxes) → back | 407 out, 407 back, 0 failures | 377 out, 377 back, 0 failures |
| Byte comparison vs original: PC storage (33,744 B) + sections 0–4 | identical | identical |
| Every write: backup taken, save re-read and verified | yes | yes |

Found: B-015 (duplication guard refused to return a Pokémon whose identical
copy already existed in the save) — fixed and covered by test_home.
Not shown by this: that the real game accepts the written saves (needs the
device or an emulator with the user's own ROM).

Second batch, 2026-12-17: one English Pokémon Red `.sav` (32 KiB) and one
English Pokémon Gold `.sav` (32 KiB + 48-byte RTC footer). Read-only checks
(Gen I/II have no write path):

| Check (host x86 build) | Red | Gold |
|---|---|---|
| Layout detected, main checksum valid | yes | yes (Gold/Silver layout, main copy) |
| Pokémon read (party + PC) | 6 + 184 in 12 boxes | 6 + 274 in 14 boxes |
| Party stats recomputed from base stats/DVs/stat exp = stored values | 30 / 30 | 36 / 36 |
| Boxes shown "damaged" | 11 before fix, 0 after (B-016) | 0 |
| UI (headless): library, PICO HOME boxes, summary, trainer, Pokédex render | yes | yes |
| Save file SHA-1 unchanged after the UI session | yes | yes |

Found: B-016 (Red: 11 PC boxes falsely marked "damaged" because their
stored per-box checksums were stale) — fixed and covered by test_gen1.

Third batch, 2026-12-17: English Blue, Yellow, Silver, Crystal, Ruby,
Sapphire and LeafGreen `.sav` files (all distinct saves). All checks on
copies; the originals were never modified. Write checks ran with the host
`pokecore-cli` and the headless UI.

| Save | Read | PC → HOME → PC round trip (every boxed Pokémon) |
|---|---|---|
| Red (batch 2) | party 6 + 184 boxed | 184 out, 184 back, box data byte-identical, main checksum valid |
| Blue | party 6, 0 boxed | – (nothing boxed) |
| Yellow | party 6, 0 boxed; PC banks never initialised (no box change in-game) | – |
| Gold (batch 2) | party 6 + 274 boxed | 274 out, 274 back, identical |
| Silver | party 6 + 3 boxed | 3 out, 3 back, identical |
| Crystal | party 6, 0 boxed | – |
| Ruby | 33, all checksums valid | 27 out, 27 back, identical |
| Sapphire | 71, all checksums valid — after fixing B-017 (file has a 16-byte RTC footer) | 65 out, 65 back, identical; file size 131,088 kept |
| LeafGreen | party 6, 0 boxed | – |

Cross-game (copies): 20 Red Pokémon deposited; 10 each withdrawn into Blue,
Yellow (current box), Gold, Silver and Crystal — species, nickname, level,
DVs and OT ID preserved, held items per the Time Capsule table; Yellow
non-current box refused as designed; Red → Ruby refused. 20 Gold Pokémon
deposited, 18 withdrawn into Red, 2 refused (they know Gen II moves); Ruby →
Gold refused. Every written save re-loaded and passed its checksums.
Headless UI on copies: Red → HOME → Gold via the PICO HOME screens. Found:
B-017, B-018, B-019 (fixed).

## 7. Real device
2026-12-17, owner report on image 36dfe8a: PokéOS boots and its screens
work; **launching any game failed** (black screen, a sound, back to PokéOS).
Cause B-021 (no emulator cores in the image), fixed in the next image.
Nothing is Verified yet.
