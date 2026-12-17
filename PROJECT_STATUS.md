# Project status

_Last updated: 2026-12-17 (development session 1, continued)._

Working repository: private `SensiZukini/pokeosprivate`, branch
`claude/upbeat-darwin-qh72yg` (remote `origin`). The public
`SensiZukini/PokeOS` (remote `public`) holds an older snapshot; do not push
there unless the owner asks.

## Summary
| Area | State | Evidence |
|---|---|---|
| PokéCore Gen III (read, all RSE/FRLG) | implemented, synthetic-tested | TEST_REPORT §1, §3 |
| PokéCore Gen II (read-only, intl Gold/Silver/Crystal) | implemented, synthetic-tested; layout from pret symbol tables | test_gen2, docs/GEN2_SAVE_LAYOUT.md |
| PICO HOME transactions + recovery (Gen III) | implemented, 26 power-loss scenarios pass | test_txn |
| PokéUI launcher (all screens, EN + JP names, backups/restore, Gen II read-only views) | implemented, host + headless tested | test_ui, docs/screenshots |
| ARM build (FunKey SDK) | builds; core tests pass under qemu-arm | `make arm`, `make arm-test` |
| Upstream baseline image | **built** (451 MiB, sha256 in TEST_REPORT §5) | `make image` exit 0 |
| PokéOS image | **built** with `firmware/build.sh pokeos`; binary verified inside rootfs and run under qemu-arm | TEST_REPORT §5 |
| Real RG Nano | **never booted / never run** | – |
| Real saves | **never tested** | – |

## Dev-container specifics (not in the repo)
- Upstream tree: `/home/user/upstream/rgnano-os` (patched, built). Its
  `buildroot/package/openal/openal.hash` carries a local sha256 for the
  git-tag openal tarball (see BUILD.md); HTTPS mirror lines are in both
  `output/.config` files.
- `/opt/FunKey-sdk -> /opt/FunKey-sdk-2.3.0` symlink and squashfs-tools were
  added for upstream's gmu package.
- pret/pokecrystal and pret/pokegold were built only to read their `.sym`
  files; the built ROMs were deleted.

## Exact next tasks
1. Device test session with the user (they write the image to an SD card
   themselves; never do it for them). Test plan: boot to PokéOS; every key;
   launch a GBA and a GB/GBC game and return; battery indicator; power-off
   from the launcher; power-off during a transfer → recovery on next open;
   Gen II save browsing on a real Crystal/Gold save.
2. Real-save read-only verification with user-provided saves kept out of git
   (Gen III and Gen II). Only then may capabilities become VERIFIED.
3. Gen I (Red/Blue/Yellow) read-only adapter, same method (pret/pokered,
   pokeyellow symbol tables).
4. Remaining format-truncation warnings in txn.c / vault.c / library.c /
   gen3_synth.c (harmless, snprintf-bounded) — tidy.
5. Roadmap items (ROADMAP.md): fully Japanese UI chrome, LiveLink,
   PokéStudio.

## Open decisions for the user
- Project license (D-010).
- Whether PokéOS stays the default frontend or becomes opt-in.
