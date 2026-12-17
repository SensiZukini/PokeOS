# Test report

Date: 2026-12-17. All results below were produced in the cloud development
container (x86-64 Ubuntu 24.04, GCC 13.3). **No test has run on a real
RG Nano yet.** All save data is synthetic.

## 1. Host tests (`make test`, ASan + UBSan)
| Suite | Checks | Result | Covers |
|---|---|---|---|
| test_util | 37 | pass | CRC32, SHA-1 vectors, atomic write, mkdirs, uuid, vault ordering within one second, retention, dedup, damaged-snapshot fallback, side-file restore |
| test_gen3 | 864 | pass | data tables, EXP curves, PK3 decrypt/encrypt round-trip (48 PIDs/all substruct orders), shiny, tamper detection, stat formula, EN/JP text codec, E/FRLG/RS detection across 14 sector rotations, slot fallback on corruption, rejection of truncated/blank/both-corrupt saves, rebuild verification, mutation fuzzing |
| test_home | 47 | pass | deposit/withdraw, preflight (empty, bad checksum, bad egg, duplicates), box rebuild from records, hint mismatch refusal |
| test_txn | 167 | pass | 26 injected power-loss points (each journal phase of deposit and withdraw, atomic-rename faults 1–6, torn save write); every scenario ends with exactly one copy of the Pokémon, no journal left, no needs_attention |
| test_rom | 27 | pass | GBA/GB header identification, registry, capability flags, library scan, save resolution, ambiguity flag |
| test_ui | 18 | pass | glyph coverage of every EN+JP species/move/ability/nature name and both Gen III charmaps in all 3 font sizes; scripted UI: backup restore, writes-off blocks transfer (save SHA-1 unchanged), launch request, enable-writes dialog, deposit, cancel, withdraw, every screen renders |
| **Total** | **1160** | **pass** | |

## 2. ARM build
`make arm` with FunKey SDK 2.3.0 (GCC 10.2, musl, armv7-a/neon-vfpv4/hard-float):
`build/arm/pokeos` 149 KB stripped (text 146 KB, bss 227 KB),
`build/arm/pokecore-cli` 92 KB. Exit status 0.

## 3. ARM binaries under QEMU user mode (`make arm-test`, qemu-arm 8.2.2)
test_util 37, test_gen3 864, test_home 47, test_txn 167, test_rom 27 — all pass
(1142 checks). Also: ARM `pokecore-cli demo/inspect/deposit` produced a HOME
store read back identically by the x86 build (format is endian-stable).
`pokeos --version` runs under QEMU. The SDL UI itself was not run under QEMU
(no display).

## 4. UI rendering
18 screenshots rendered by the headless backend from the synthetic demo
(`tools/render_screenshots.sh`), reviewed visually for clipping/overlap;
fixed: custom glyph bit alignment, settings help overflow, dialog height,
grid status line contrast.

Host-only measurement (x86, -O2, no sanitizers): scripted session of 20 key
presses, 12 ms wall, 13 MB max RSS (includes glibc). Not representative of
the device.

## 5. Firmware image
See PROJECT_STATUS.md for the baseline/PokéOS image build status.

## 6. Real device
Not performed. Required before any feature can be marked Verified.
