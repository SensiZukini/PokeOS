# Project status

_Last updated: 2026-12-17 (development session 1)._

## Summary
| Area | State | Evidence |
|---|---|---|
| PokéCore Gen III (read, all RSE/FRLG) | implemented, synthetic-tested | TEST_REPORT §1, §3 |
| PICO HOME transactions + recovery | implemented, 26 power-loss scenarios pass | test_txn |
| PokéUI launcher (all screens, EN + JP names, save backups/restore) | implemented, host + headless tested | test_ui, docs/screenshots |
| ARM build (FunKey SDK) | builds; core tests pass under qemu-arm | `make arm`, `make arm-test` |
| Firmware integration | package/patches/script written; **not yet built into an image** | firmware/ |
| Upstream baseline image | build in progress in dev container (see below) | – |
| Real RG Nano | **never run** | – |
| Real saves | **never tested** | – |

## Baseline firmware build log (dev container)
- Upstream: DrUm78/FunKey-OS rg_nano @384286a5, buildroot @6f0a238a.
- Needed: HTTPS mirror override (proxy is HTTPS-only), GitHub archive prefetch (proxy refuses `/archive/`), `FORCE_UNSAFE_CONFIGURE=1`.
- Attempt 3 ended EXIT=2 after 26 min: openal-soft.org refused by the proxy, 1.8.466 not on sources.buildroot.net. Workaround: tarball from git tag openal-soft-1.8.466 (043fe6ed) + local hash entry `7b1d939e…` in the dev tree only. Attempt 4 started.
- Attempt 1: failed (plain-HTTP downloads). Attempt 2: failed at u-boot download (403 from github archive). Attempt 3: running at time of writing (started ~11:28 UTC); Recovery stage completed, FunKey stage building target packages (gstreamer/libarchive stage at 11:51). Some hosts (e.g. gstreamer.freedesktop.org) are refused by the proxy; Buildroot falls back to sources.buildroot.net.

## Exact next tasks
1. When the baseline image finishes, record size + sha256 in TEST_REPORT §5.
2. Run `firmware/build.sh pokeos` (or, on the existing tree, apply patches and `make POKEOS_EXTERNAL=$PWD/firmware/external image` after enabling `BR2_PACKAGE_POKEOS=y`); fix any packaging errors; record sha256.
3. Ask the user for a device test session (they flash the image themselves). Test plan: boot to PokéOS, every key, launch GBA + GB game and return, battery indicator, power-off from launcher, power-off during transfer → recovery.
4. Real-save read-only verification with user-provided saves kept out of git.
5. JP font, Gen II adapter, vault restore UI (ROADMAP).

## Open decisions for the user
- Project license (D-010).
- Whether to keep PokéOS as default frontend or opt-in.
