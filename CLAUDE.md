# Notes for Claude sessions working on PokéOS

Read first: PROJECT_STATUS.md (current state + exact next task), then
DECISIONS.md and ARCHITECTURE.md. The original specification is the
"PokéOS Complete Master Prompt" supplied by the user (not in the repo);
its rules are summarised below and must keep being followed.

## Repository
Work happens in the **private** repository `SensiZukini/pokeosprivate`.
The public `SensiZukini/PokeOS` holds an older snapshot; do not push there
unless the owner asks (they chose private on 2026-12-17).

## Non-negotiable rules
- Never flash, format or repartition a physical drive without the user's
  explicit selection and approval. Builds produce image files only.
- No commercial ROMs, BIOS, keys or copyrighted game art in the repo or
  tests. Tests use synthetic fixtures (`core/gen3_synth.c`, `core/sprites_synth.c`,
  header-only ROM stubs). Never use personal saves in CI.
- Pokémon sprites (owner's decision 2026-12-18, DECISIONS D-028): the sprite
  pack is built locally by `tools/fetch_sprites.py` from PokeAPI/sprites into
  git-ignored `assets/sprites/` and installed into the owner's personal
  firmware images. Never commit the pack or its cache, never put real sprites
  in docs/screenshots, and never publish an image that contains them.
- Saves are read-only by default. Writes only for adapters whose capability
  is EXPERIMENTAL/VERIFIED, only with the user setting enabled, always via
  the journaled transaction path in `core/home.c` (backup → stage → verify).
- No dead buttons / fake features in the UI. If something is not supported,
  it is hidden or labelled "Not supported". Japanese glyphs are a subset
  (kana + characters used in data tables); if you add JP strings, regenerate
  the font (see BUILD.md) and keep test_ui's glyph-coverage test passing.
- Never claim a test/build ran unless it did; keep host / QEMU / ARM-build /
  real-device results separate in TEST_REPORT.md.
- Do not create public repos, releases or change visibility without approval.
- Git: develop on the branch the session names; commit messages end with
  the attribution lines the harness gives; no model names in commits/code.

## Layout
- `src/core` PokéCore (no UI deps): util, gen3, gen3_synth, rom registry,
  library scan, txn journal, vault backups, home (PICO HOME), config.
- `src/ui` framebuffer renderer, fonts, themes, widgets.
- `src/app` app state machine, screens, platform backends (SDL, headless).
- `src/data` generated tables (`make data`, `tools/gen_font.py`).
- `tools/pokecore_cli.c` CLI; `tools/render_screenshots.sh`.
- `firmware/` Buildroot external package, upstream patches, build.sh.

## Common commands
    make && make test            # host build with ASan/UBSan + tests
    make arm                     # cross build (FunKey SDK at /opt/FunKey-sdk-2.3.0)
    make arm-test                # core tests as ARM binaries under qemu-arm
    python3 tools/fetch_sprites.py  # sprite pack -> assets/sprites (git-ignored)
    ./tools/render_screenshots.sh docs/screenshots
    firmware/build.sh pokeos     # full SD image (hours on first run)
