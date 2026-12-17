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
| PokéCore Gen I (read-only, intl Red/Blue/Yellow) | implemented, synthetic-tested; layout from pret symbol tables | test_gen1, docs/GEN1_SAVE_LAYOUT.md |
| PICO HOME transactions + recovery (Gen III) | implemented, 26 power-loss scenarios pass | test_txn |
| PokéUI launcher (all screens, EN + JP names, backups/restore, Gen I/II read-only views) | implemented, host + headless tested | test_ui, docs/screenshots |
| ARM build (FunKey SDK) | builds; core tests pass under qemu-arm | `make arm`, `make arm-test` |
| Upstream baseline image | **built** (451 MiB, sha256 in TEST_REPORT §5) | `make image` exit 0 |
| PokéOS image | **built** with `firmware/build.sh pokeos` from commit 9d1888c (Gen I + II read-only, duplicate-guard fix, Gen I box-checksum fix); binary verified inside rootfs and run under qemu-arm | TEST_REPORT §5 |
| Real RG Nano | **never booted / never run** | – |
| Real saves | host only: 1 English Emerald + 1 English FireRed save (owner-supplied, not in git) read fully and round-tripped through HOME byte-identically; 1 English Red + 1 English Gold save read fully (read-only; B-016 fixed); Ruby/Sapphire/LeafGreen, Yellow/Blue, Silver/Crystal and non-English not yet | TEST_REPORT §6 |

## Dev-container specifics (not in the repo)
- Upstream tree: `/home/user/upstream/rgnano-os` (patched, built). Its
  `buildroot/package/openal/openal.hash` carries a local sha256 for the
  git-tag openal tarball (see BUILD.md); HTTPS mirror lines are in both
  `output/.config` files.
- `/opt/FunKey-sdk -> /opt/FunKey-sdk-2.3.0` symlink and squashfs-tools were
  added for upstream's gmu package.
- pret/pokecrystal, pret/pokegold, pret/pokered and pret/pokeyellow (under
  `/home/user/upstream/`) were built only to read their `.sym` files; the
  built ROMs were deleted. `make data POKERED=/home/user/upstream/pokered`
  regenerates `src/data/gen1_data.c`.
- The session scratch directory is wiped without warning: always `mkdir -p`
  and use absolute paths with `set -e` (a failed `cd` once made `rm -f *`
  delete top-level files of the upstream tree; restored with `git checkout`,
  patch 0002 re-applied by build.sh).
- Shinonome fonts for `tools/gen_font.py`: `apt-get download
  xfonts-shinonome` + `dpkg -x` into the scratchpad (see BUILD.md).

## Exact next tasks
1. Device test session with the user (they write the image to an SD card
   themselves; never do it for them). Test plan: boot to PokéOS; every key;
   launch a GBA and a GB/GBC game and return; battery indicator; power-off
   from the launcher; power-off during a transfer → recovery on next open;
   Gen I/II save browsing on real Red/Yellow and Crystal/Gold saves.
2. More real saves from the owner (kept out of git): distinct Ruby, Sapphire
   and LeafGreen saves (the ones supplied were copies of the Emerald and
   FireRed saves), Gen I/II, non-English. Then load PokéOS-written saves in
   the real games on the device; only then may capabilities become VERIFIED.
3. Roadmap items (ROADMAP.md): fully Japanese UI chrome, LiveLink,
   PokéStudio.

## Open decisions for the user
- Project license (D-010).
- Whether PokéOS stays the default frontend or becomes opt-in.
