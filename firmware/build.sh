#!/bin/sh
# Builds a PokéOS SD-card image on top of the pinned DrUm78 RG Nano
# FunKey-OS tree. Never writes to any block device: output is an image file.
#
#   firmware/build.sh [baseline|pokeos]      (default: pokeos)
#
# Environment:
#   WORK=<dir>       upstream checkout (default firmware/work/rgnano-os)
#   HTTPS_MIRRORS=1  force HTTPS Buildroot/GNU/kernel mirrors (needed behind
#                    HTTPS-only proxies)
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/.." && pwd)"
MODE="${1:-pokeos}"
UPSTREAM_URL=https://github.com/DrUm78/FunKey-OS.git
UPSTREAM_BRANCH=rg_nano
UPSTREAM_COMMIT=384286a5e41ed160bc58bd3a3d5e22cfe1c5eb2e
WORK="${WORK:-$HERE/work/rgnano-os}"

log() { echo "[pokeos-build] $*"; }

# Upstream's gmu package builds with a prebuilt FunKey SDK expected at
# /opt/FunKey-sdk (its ./configure --host=arm-funkey-linux-musleabihf falls
# back to the host compiler, and fails, when that toolchain is not on PATH)
# and needs mksquashfs on the host.
if [ ! -x /opt/FunKey-sdk/bin/arm-funkey-linux-musleabihf-gcc ]; then
    log "missing /opt/FunKey-sdk (FunKey SDK 2.3.0; see BUILD.md)"; exit 1
fi
command -v mksquashfs >/dev/null || { log "missing mksquashfs (squashfs-tools)"; exit 1; }
export PATH="/opt/FunKey-sdk/bin:$PATH"

if [ ! -d "$WORK/.git" ]; then
    log "cloning $UPSTREAM_URL ($UPSTREAM_BRANCH)"
    mkdir -p "$(dirname "$WORK")"
    git clone --branch "$UPSTREAM_BRANCH" "$UPSTREAM_URL" "$WORK"
fi
cd "$WORK"
if [ "$(git rev-parse HEAD)" != "$UPSTREAM_COMMIT" ]; then
    git fetch origin "$UPSTREAM_BRANCH"
    git checkout --detach "$UPSTREAM_COMMIT"
fi
git submodule update --init

if [ "$MODE" = pokeos ]; then
    for p in "$HERE"/patches/*.patch; do
        if git apply --reverse --check "$p" 2>/dev/null; then log "already applied: $(basename "$p")"
        else log "applying $(basename "$p")"; git apply "$p"; fi
    done
fi

# Generate .config files (upstream rule), then optional HTTPS mirrors.
export FORCE_UNSAFE_CONFIGURE=1
make Recovery/output/.config FunKey/output/.config >/dev/null 2>&1 || true
if [ "${HTTPS_MIRRORS:-0}" = 1 ]; then
    for cfg in Recovery/output/.config FunKey/output/.config; do
        [ -f "$cfg" ] || continue
        sed -i '/^BR2_BACKUP_SITE=/d;/^BR2_GNU_MIRROR=/d;/^BR2_KERNEL_MIRROR=/d' "$cfg"
        printf '%s\n' 'BR2_BACKUP_SITE="https://sources.buildroot.net"' \
            'BR2_GNU_MIRROR="https://ftp.gnu.org/gnu"' 'BR2_KERNEL_MIRROR="https://cdn.kernel.org/pub"' >> "$cfg"
    done
fi
FK_EXT=../FunKey
if [ "$MODE" = pokeos ]; then
    export POKEOS_EXTERNAL="$HERE/external"
    FK_EXT="../FunKey:$POKEOS_EXTERNAL"
    grep -q '^BR2_PACKAGE_POKEOS=y' FunKey/output/.config || echo 'BR2_PACKAGE_POKEOS=y' >> FunKey/output/.config
fi
make -C buildroot BR2_EXTERNAL=../Recovery O=../Recovery/output olddefconfig >/dev/null
make -C buildroot BR2_EXTERNAL="$FK_EXT" O=../FunKey/output olddefconfig >/dev/null
if [ "$MODE" = pokeos ]; then
    # always rebuild PokéOS from the current source tree
    make -C buildroot BR2_EXTERNAL="$FK_EXT" O=../FunKey/output pokeos-dirclean >/dev/null 2>&1 || true
fi

# GitHub archive URLs are refused by some proxies; pre-seed tarballs via git.
"$HERE/scripts/prefetch-github-archives.sh" "$WORK/download" || log "prefetch skipped"

log "building ($MODE); this takes a long time on first run"
make image
img=$(ls -t images/*.img | head -1)
sha256sum "$img" | tee "$img.sha256"
log "image: $WORK/$img"
