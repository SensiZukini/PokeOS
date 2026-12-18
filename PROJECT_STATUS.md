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
| PokéCore Gen II (read + box writes, intl Gold/Silver/Crystal) | implemented; synthetic-tested + real-save round trips on host | test_gen2, test_legacy, docs/GEN2_SAVE_LAYOUT.md |
| PokéCore Gen I (read + box writes, intl Red/Blue/Yellow) | implemented; synthetic-tested + real-save round trips on host | test_gen1, test_legacy, docs/GEN1_SAVE_LAYOUT.md |
| Gen I ↔ Gen II conversion (Time Capsule rules) | implemented, tested | test_legacy, `src/core/convert.c` |
| PICO HOME transactions + recovery (Gen I, II, III) | implemented; 26 Gen III + 11 Gen I power-loss scenarios pass | test_txn, test_legacy |
| PokéUI launcher (all screens, EN + JP names, backups/restore, transfers for all three generations) | implemented, host + headless tested | test_ui, docs/screenshots |
| ARM build (FunKey SDK) | builds; core tests pass under qemu-arm | `make arm`, `make arm-test` |
| Upstream baseline image | **built** (451 MiB, sha256 in TEST_REPORT §5) | `make image` exit 0 |
| PokéOS image | **built** (personal) with `firmware/build.sh pokeos` from commit 6da38bf plus the local 1025-species sprite pack (D-028; not publishable); binary verified inside rootfs and run under qemu-arm; not yet tested on the device | TEST_REPORT §5 |
| Real RG Nano | owner booted image 36dfe8a: PokéOS UI works, games did not launch (B-021, missing emulator cores — fixed, re-test pending) | TEST_REPORT §7 |
| Real saves | host only, owner-supplied, not in git: English Red, Blue, Yellow, Gold, Silver, Crystal, Ruby, Sapphire, Emerald, FireRed, LeafGreen all read; all boxed Pokémon round-tripped through HOME byte-identically; Red ↔ Gold/Silver/Crystal/Blue/Yellow cross transfers OK (B-016–B-019 fixed). Non-English not yet | TEST_REPORT §6 |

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

## Feature batch requested by the owner on 2026-12-18 (in this order)
Status markers are updated as each lands; anything not marked done is not done.
1. Automatic save history (vault snapshot before launch + after return) and
   Adventure Journal (diff of save digests → entries, Journal screen). — done (host-tested: test_journal, test_ui flow 14; device untested)
2. Pokémon Inspector (Hidden Power, shiny, IV/DV judge). — done (test_inspect; formulas checked against pret)
3. Sprites — replaced on 2026-12-18 (D-028) by a bundled sprite pack built from
   PokeAPI/sprites by tools/fetch_sprites.py (git-ignored assets/sprites/, installed as
   /usr/share/pokeos/sprites.pak; SD-card PokeOS/sprites.pak overrides). Loader with
   bounds-checked entries and fallbacks in src/core/sprites.c (test_sprites 147, test_ui
   flow 15); Buddy plays the Emerald idle animation. Earlier ROM extraction — done then removed.
   National Pokédex #1-1025 (D-029): src/data/dex_data.c from PokeAPI (tools/gen_dex_data.py),
   Fairy type, sprites for all 1025 in the pack; progress/Living Dex stay #1-386 (src/core/sprites.c; test_sprites + test_ui flow 15 on a
   synthetic ROM layout; scanner verified on locally built pret Emerald, FireRed and Ruby
   (retail SHA-1s), table addresses equal to the .sym files, 411/411 species decoded;
   ROMs stay outside the repo. Device timing of the one-time cache build untested.)
4. Event triggers via the games' own unlocks: Emerald/FRLG/RS tickets & ship
   flags, Crystal GS Ball (offsets from pret). — done (src/core/events.c, Adventures › Y
   Events; test_events 153 incl. power loss + torn write, test_ui flow 16. Synthetic saves
   only: not yet confirmed in a real game that the ferry/receptionist reacts.)
5. Link Trade Station with trade evolutions. — done (src/core/trade.c, home_trade_evolve; Summary of a
   PICO HOME Pokémon › A Trade; test_trade 81, test_ui flow 17. Moves learnt on evolution are not added.)
6. Living Dex tracker. — done (screen_dex.c: Y toggles Living Dex in the Pokédex once any save/HOME is readable;
   counts non-egg Pokémon in parties, PC boxes and PICO HOME; xN copies, Missing, X jumps to next missing;
   entry shows "Stored: <game> · Box N (+k)"; test_ui flow 18; screenshots 44/45)
7. Pokémon buddy companion (Tamagotchi-style). — done (core/buddy.c + screen_buddy.c; Home card next
   to Continue; buddy chosen from the player's own stored species; Food/Joy/Energy decay with real
   time (paused when the clock is not set), Feed (4 berries), Play "Which hand?", Pet (10 min
   cooldown), Sleep/Wake; friendship grows with care and with game sessions via the Journal;
   state in <data>/buddy.ini, never in a game save; test_buddy 108, test_ui flow 19)

## Exact next tasks
0. Owner re-test of the image with emulator cores: launch a GB, GBC and GBA
   game, play, save in-game, quit back to PokéOS, check the save shows the
   new data in PICO HOME. If a launch fails, PokéOS now shows the reason;
   picoarch logs nothing by default.
1. Device test session with the user (they write the image to an SD card
   themselves; never do it for them). Test plan: boot to PokéOS; every key;
   launch a GBA and a GB/GBC game and return; battery indicator; power-off
   from the launcher; power-off during a transfer → recovery on next open;
   Gen I/II save browsing on real Red/Yellow and Crystal/Gold saves; then
   load PokéOS-written saves (one transfer per generation pair) in the real
   games — Red → Crystal, Gold → Red, Emerald → FireRed.
2. Only after a written save has been loaded by the real game on the device
   may a capability become VERIFIED (edit `src/core/rom.c`, test_rom,
   GAME_COMPATIBILITY.md). Non-English saves still needed.
   Delete any working copies of owner saves at the end of a session.
3. Roadmap items (ROADMAP.md): fully Japanese UI chrome, LiveLink,
   PokéStudio.

## Open decisions for the user
- Project license (D-010).
- Whether PokéOS stays the default frontend or becomes opt-in.
