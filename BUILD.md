# Building PokéOS

## Host (development, tests, preview)
Requirements: GCC/Clang, make, SDL 1.2 dev headers (`libsdl1.2-dev`) for the
preview window, Python 3 + Pillow (optional, screenshot recompression).

    make                 # pokeos-preview (SDL), pokeos-headless, pokecore-cli, tests
    make test            # ASan + UBSan test suite
    ./build/host/pokecore-cli demo /tmp/pokedemo
    POKEOS_DATA=/tmp/pokedemo/data POKEOS_ROMS=/tmp/pokedemo/roms HOME=/tmp/pokedemo/home ./build/host/pokeos-preview
    # keys: arrows, Enter=A, Backspace=B, x, y, PageUp/PageDown=L/R, Esc=Menu(back)

## Regenerating generated sources
    make data POKEEMERALD=<pret/pokeemerald> POKEAPI=<PokeAPI/pokeapi>
    apt-get download xfonts-shinonome && dpkg-deb -x xfonts-shinonome_*.deb shn
    python3 tools/gen_font.py <fcambus/spleen> src/data/font_data.c shn/usr/share/fonts/X11/misc src/data/gen3_data.c src/core/rom.c src/data/gen2_data.c src/data/dex_data.c   # rom.c holds JP titles incl. 赤/青

## ARM cross-build with the FunKey SDK
SDK: `https://github.com/FunKey-Project/FunKey-OS/releases/download/FunKey-OS-2.3.0/FunKey-sdk-2.3.0.tar.gz`
sha256 `f0b12a4a5300f674af8169ae03039fd0dd2fb94588ba96d17a353daba1ac3e35`.
Extract to `/opt` (gives `/opt/FunKey-sdk-2.3.0`). If `relocate-sdk.sh` is not
run, fix the loader link:
`ln -sf libc.so /opt/FunKey-sdk-2.3.0/arm-funkey-linux-musleabihf/sysroot/lib/ld-musl-armhf.so.1`.

    make arm             # build/arm/pokeos, build/arm/pokecore-cli
    make arm-test        # needs qemu-user (qemu-arm)

The FunKey S SDK shares SoC, libc (musl) and SDL 1.2 with the RG Nano fork;
the firmware build below compiles PokéOS with the fork's own toolchain, so
the SDK is only a development convenience.

## Firmware image
Requirements: Buildroot host deps (build-essential, git, rsync, bc, cpio,
unzip, wget, python3, file), `squashfs-tools`, ~15 GB disk, several hours on
first build (≈40 min on a fast 2026 machine), and the FunKey SDK 2.3.0
reachable as `/opt/FunKey-sdk` (e.g. `ln -s /opt/FunKey-sdk-2.3.0
/opt/FunKey-sdk`). Upstream's `gmu` package compiles its bundled FLAC and
WavPack with that prebuilt SDK rather than Buildroot's toolchain: its
`./configure --host=arm-funkey-linux-musleabihf` silently falls back to the
host compiler (and then fails on ARM assembly) when the SDK is not on
`PATH`. `build.sh` checks both and puts `/opt/FunKey-sdk/bin` on `PATH`.

    python3 tools/fetch_sprites.py  # optional: sprite pack (personal builds only)
    firmware/build.sh baseline      # unmodified upstream image (reference)
    firmware/build.sh pokeos        # image with PokéOS as default frontend

When `assets/sprites/pokeos-sprites.pak` exists the PokéOS package installs it
as `/usr/share/pokeos/sprites.pak`; otherwise the image shows type tokens. See
assets/sprites/README.md (the pack is git-ignored and must not be published).

What `build.sh` does:
1. clones DrUm78/FunKey-OS `rg_nano` and checks out `384286a5e41ed160bc58bd3a3d5e22cfe1c5eb2e` (+ buildroot submodule `6f0a238a`) into `firmware/work/rgnano-os`;
2. (pokeos) applies `firmware/patches/0001-frontend-add-pokeos.patch` (frontend `pokeos`, made default) and `0002-makefile-optional-pokeos-external.patch`;
3. enables `BR2_PACKAGE_POKEOS` from `firmware/external` (BR2_EXTERNAL `POKEOS`), which also selects the emulator cores `libretro-gambatte` (Game Boy/Color) and `libretro-gpsp` (GBA). Upstream's tree builds only the picoarch frontend: its launch scripts expect `/usr/games/gambatte_libretro.so` and `/usr/games/gpsp_libretro.so`, which upstream release images get from outside this tree. PokéOS builds them from libretro sources pinned to the revisions DrUm78/picoarch's patches were made for, with those patches (in the package directories);
4. `HTTPS_MIRRORS=1` forces HTTPS Buildroot/GNU/kernel mirrors (needed behind HTTPS-only proxies);
5. pre-seeds GitHub `/archive/` tarballs with `git archive` (`firmware/scripts/prefetch-github-archives.sh`) for networks that refuse those URLs, and the `fonts-droid` tarball (normally from android.googlesource.com) from GitHub's AOSP mirror at the same commit;
6. runs upstream `make image` → `images/FunKey-sdcard-DrUm78_RG_Nano.img` and writes its `.sha256`.

Restricted-network note: if `openal-soft.org` is unreachable, the prefetch
script builds `openal-soft-1.8.466.tar.bz2` from the upstream git tag
(`043fe6ed`). Its bytes differ from Buildroot's recorded sha256, so in that
case the local `buildroot/package/openal/openal.hash` entry must be replaced
with the generated tarball's sha256 (done in the development container,
documented in PROJECT_STATUS.md). With normal network access, the original
tarball and hash are used unchanged.

Core smoke test (no device needed; synthetic ROMs only):

    python3 tools/make_test_roms.py /tmp/roms
    /opt/FunKey-sdk-2.3.0/bin/arm-funkey-linux-musleabihf-gcc -O1 -o /tmp/core_smoke tools/core_smoke.c -ldl
    T=<work>/FunKey/output/target
    qemu-arm -L $T /tmp/core_smoke $T/usr/games/gambatte_libretro.so /tmp/roms/test.gb
    qemu-arm -L $T /tmp/core_smoke $T/usr/games/gpsp_libretro.so /tmp/roms/test.gba

gpSP uses its built-in open-source BIOS when no `gba_bios.bin` is present;
no BIOS is shipped.

Running as root requires `FORCE_UNSAFE_CONFIGURE=1` (set by the script).

**Writing the image to an SD card is a manual step for the user.** Nothing in
this repository writes to block devices.
