# Test report

Date: 2026-12-17. All results below were produced in the cloud development
container (x86-64 Ubuntu 24.04, GCC 13.3). **No test has run on a real
RG Nano yet.** All save data is synthetic.

## 1. Host tests (`make test`, ASan + UBSan)
| Suite | Checks | Result | Covers |
|---|---|---|---|
| test_util | 46 | pass | SharkPort (.sps) container parsing (synthetic), CRC32, SHA-1 vectors, atomic write, mkdirs, uuid, vault ordering within one second, retention, dedup, damaged-snapshot fallback, side-file restore |
| test_gen2 | 2122 | pass | Gen II layout tables (backup pieces tile the game data exactly; known party offsets 0x288A/0x2865; box offsets), text codec, item table, stat formula (max Mewtwo 415/318), shiny/gender/Unown rules, Crystal caught data, GS + Crystal load from main and backup copy, active-box precedence, RTC-footer size, wrong-layout/blank/corrupt rejection, damaged box isolation, 400-iteration mutation fuzz |
| test_gen1 | 218 | pass | Gen I internal-index map (190 entries, each of #1–151 exactly once, round trip), Gen I base stats/types, box offsets and checksum placement, stat formula (max Mewtwo 415/318/358/406, Mew), party/box parsing, current-box precedence over its stale bank copy, uninitialised banks (empty boxes), stale per-box checksum still read (the game never checks it) and reported, box with an inconsistent species list isolated as damaged, main-checksum/party-inconsistency/blank/short rejection, 2000-iteration mutation fuzz |
| test_gen3 | 864 | pass | data tables, EXP curves, PK3 decrypt/encrypt round-trip (48 PIDs/all substruct orders), shiny, tamper detection, stat formula, EN/JP text codec, E/FRLG/RS detection across 14 sector rotations, slot fallback on corruption, rejection of truncated/blank/both-corrupt saves, rebuild verification, mutation fuzzing |
| test_home | 70 | pass | deposit/withdraw, preflight (empty, bad checksum, bad egg, duplicates), pre-existing identical copies can be deposited and returned while the save-state duplication trick stays refused, older records keep the strict duplicate rule, box rebuild from records, hint mismatch refusal |
| test_txn | 167 | pass | 26 injected power-loss points (each journal phase of deposit and withdraw, atomic-rename faults 1–6, torn save write); every scenario ends with exactly one copy of the Pokémon, no journal left, no needs_attention |
| test_rom | 46 | pass | GBA/GB header identification, registry, capability flags, Japanese vs international R/B/Y and GSC by destination code, library scan, save resolution, ambiguity flag, over-long ROM file names skipped (never truncated) |
| test_ui | 40 | pass | glyph coverage of every EN+JP species/move/ability/nature name, Gen II/III item names, both Gen III charmaps, the Gen II charmap and every registry title in all 3 font sizes; scripted UI: backup restore, writes-off blocks transfer (save SHA-1 unchanged), launch request, enable-writes dialog, deposit, cancel, withdraw, every screen renders; Gen II: Crystal box browsed read-only in PICO HOME, summary data, X with writes enabled changes nothing (save SHA-1 unchanged, HOME empty); Gen I: Red box browsed read-only, summary data incl. stored Gen I types, X refused with writes enabled, trainer/dex/info screens render, save SHA-1 unchanged |
| **Total** | **3573** | **pass** | |

## 2. ARM build
`make arm` with FunKey SDK 2.3.0 (GCC 10.2, musl, armv7-a/neon-vfpv4/hard-float):
`build/arm/pokeos` 198 KB stripped (text 193 KB, bss 238 KB),
`build/arm/pokecore-cli` 112 KB. Exit status 0.

## 3. ARM binaries under QEMU user mode (`make arm-test`, qemu-arm 8.2.2)
test_util 46, test_gen3 864, test_gen2 2122, test_gen1 218, test_home 70,
test_txn 167, test_rom 46 — all pass (3533 checks). Also: ARM `pokecore-cli demo/inspect/deposit` produced a HOME
store read back identically by the x86 build (format is endian-stable).
`pokeos --version` runs under QEMU. The SDL UI itself was not run under QEMU
(no display).

## 4. UI rendering
33 screenshots (incl. 5 Gen II and 5 Gen I screens) rendered by the headless backend from the synthetic demo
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
| PokéOS (`firmware/build.sh pokeos`, commit 9d1888c: + Gen I stale box-checksum fix B-016) | built, exit 0; binary in image = target build, `--version` OK under qemu-arm | 472,907,776 B | `a5480cf02376838a1042aae1920a90293ed1b22b101cbd17935524b2c5516bad` |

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

## 7. Real device
Not performed. Required before any feature can be marked Verified.
