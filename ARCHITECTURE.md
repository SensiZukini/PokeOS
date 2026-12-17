# Architecture

```
 RG Nano (Allwinner V3s, 64 MB, 240x240)
 └─ FunKey-OS (DrUm78 rg_nano fork, Buildroot 2021.02, Linux, musl, SDL 1.2)
    └─ /usr/local/sbin/frontend  (patched: frontend "pokeos" is the default)
       └─ /usr/bin/pokeos-session         shell loop
          ├─ /usr/bin/pokeos              PokéUI launcher (this repo)
          │    exit 10 + $POKEOS_DATA/launch.req  → launch request
          └─ /usr/games/launchers/gba_launch_gpsp.sh | gb_launch.sh   (stock)
               └─ picoarch + gpsp / gambatte libretro cores
```

## Layers
| Layer | Path | Depends on |
|---|---|---|
| PokéCore | `src/core` | libc only |
| Data | `src/data` (generated) | – |
| PokéUI toolkit | `src/ui` | core (types only) |
| App + screens | `src/app` | core, ui, platform |
| Platform | `src/app/platform_{sdl,headless}.c` | SDL 1.2 / none |

PokéCore never draws; the UI never touches save bytes directly except
through `gen3_*` getters. All save mutations go through `core/home.c`.

## Save model (Gen III)
`gen3_save_load` copies the 128 KiB file, validates both 14-sector slots
(id, checksum, signature, exact or bounded lengths), picks the newest valid
slot by counter, detects layout RS/E/FRLG (section-0 length + 0xAC marker;
a ROM hint must agree) and exposes trainer, party, boxes and the raw
storage. `gen3_save_build` writes **only the inactive slot** with
counter+1, then re-parses the result and requires byte equality of the
untouched slot and of all non-storage data.

## PICO HOME transactions (`core/home.c`, `core/txn.c`)
Deposit / withdraw are move operations with a write-ahead journal under
`$POKEOS_DATA/journal/`:

1. `BEGIN` – pre-save SHA-1, operation details (fsync'd).
2. `BACKUP_OK` – verified vault snapshot of the save.
3. `RECORD_STAGED` – HOME record written atomically (state PENDING_*).
4. `SAVE_STAGED` – new save bytes built and verified in memory; post SHA-1 journaled.
5. Save written atomically (tmp + fsync + rename + dir fsync) → `SAVE_COMMITTED`.
6. Record state finalized, box layout updated, receipt to `history.log`, journal removed.

On every `home_open`, recovery compares the current save hash against the
journaled pre/post hashes and either completes or rolls back; a torn save
is restored from the verified backup. Anything ambiguous is left with
`needs_attention` and nothing is deleted. 26 injected power-loss points are
tested (TEST_REPORT.md).

Storage files: `home/records/<uuid>.pkr` (PKHR v1, CRC32), `home/boxes.bin`
(PKHB v1, CRC32, rebuildable from records), `home/history/`, `vault/<label>/`.

## Launch flow
The UI writes `launch.req` (`core=`, `rom=`) atomically and exits 10; the
session script runs the stock launcher (which records the emulator pid so
`powerdown` can signal it) and restarts PokéOS. PokéOS itself handles
SIGUSR1/SIGTERM by saving config and exiting.

## Input map (fkgpiod → SDL keys)
A=a B=b X=x Y=y ↑=u ↓=d ←=l →=r Start=s L=m R=n Menu=q. Menu acts as Back.
