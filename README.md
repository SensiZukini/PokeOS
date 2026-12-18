# PokéOS

An unofficial, Pokémon-focused launcher and save-management layer for the
**Anbernic RG Nano**, built on DrUm78's RG Nano fork of FunKey-OS.

* **PokéUI** – a native 240×240 launcher: Continue, Adventures (your own games
  grouped by region), PICO HOME, National Pokédex, trainer cards, settings.
* **PokéCore** – a tested Gen III (Ruby/Sapphire/Emerald/FireRed/LeafGreen)
  save adapter with checksum, slot and integrity verification.
* **PICO HOME** – storage for Pokémon outside any game save, with journaled,
  backed-up, verified transfers that survive power loss.

PokéOS ships **no games or BIOS**, and the repository contains no game
artwork: Pokémon sprites are fetched into a local, git-ignored pack by
`tools/fetch_sprites.py` for personal builds (see assets/sprites/README.md). Saves are
read-only until you enable *Save writes* in Settings.

Status: development preview. Nothing has been tested on real RG Nano
hardware yet — see [PROJECT_STATUS.md](PROJECT_STATUS.md) and
[TEST_REPORT.md](TEST_REPORT.md).

| | |
|---|---|
| ![home](docs/screenshots/01-home.png) | ![pico](docs/screenshots/06-pico-emerald.png) |
| ![summary](docs/screenshots/08-summary-stats.png) | ![dex](docs/screenshots/11-dex-entry.png) |

(Screenshots rendered by the headless backend from synthetic demo data.)

Quick start (host): `make && make test && ./tools/render_screenshots.sh`.
Firmware: see [BUILD.md](BUILD.md).
