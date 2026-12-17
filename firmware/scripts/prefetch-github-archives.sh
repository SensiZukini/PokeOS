#!/bin/sh
# Pre-populate the Buildroot download cache with tarballs that upstream
# fetches from GitHub "/archive/" URLs. Some networks (including the build
# environment used for PokéOS development) refuse those endpoints while
# allowing git. Each tarball is produced from the exact pinned tag/commit
# with `git archive`; Buildroot strips the top directory, so the extracted
# tree is identical to GitHub's archive (bytes of the .tar.gz differ).
#
# Usage: prefetch-github-archives.sh <FunKey-OS checkout>/download
set -eu
DL="${1:?download dir}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

fetch() { # repo ref pkgdir filename
    repo="$1"; ref="$2"; pkg="$3"; file="$4"
    out="$DL/$pkg/$file"
    if [ -s "$out" ]; then echo "have $out"; return; fi
    mkdir -p "$DL/$pkg"
    d="$WORK/$pkg"
    git init -q "$d"
    git -C "$d" fetch -q --depth 1 "https://github.com/$repo" "$ref"
    git -C "$d" archive --format=tar --prefix="${pkg}-src/" FETCH_HEAD | gzip -n > "$out.tmp"
    mv "$out.tmp" "$out"
    echo "made $out ($(git -C "$d" rev-parse FETCH_HEAD))"
}

fetch FunKey-Project/u-boot refs/tags/u-boot-FunKey-1.00 uboot u-boot-FunKey-1.00.tar.gz
fetch DrUm78/linux refs/tags/v1.0-rg-nano linux v1.0-rg-nano.tar.gz
fetch gcw0/FluidLite fdd05bad03cdb24d1f78b5fe3453842890c1b0e8 fluidlite fluidlite-fdd05bad03cdb24d1f78b5fe3453842890c1b0e8.tar.gz
fetch dmtx/dmtx-utils refs/tags/v0.7.6 dmtx-utils dmtx-utils-0.7.6.tar.gz
# openal-soft.org is unreachable from some networks and sources.buildroot.net
# does not carry 1.8.466. The git tag tree matches the release, but the
# tarball bytes differ from Buildroot's recorded sha256, so the build must
# download it once with BR_NO_CHECK_HASH_FOR=openal-soft-1.8.466.tar.bz2
# (see BUILD.md). The tag commit is printed for the record.
if [ ! -s "$DL/openal/openal-soft-1.8.466.tar.bz2" ]; then
    mkdir -p "$DL/openal"
    d="$WORK/openal"
    git init -q "$d"
    git -C "$d" fetch -q --depth 1 https://github.com/kcat/openal-soft refs/tags/openal-soft-1.8.466
    git -C "$d" archive --format=tar --prefix=openal-soft-1.8.466/ FETCH_HEAD | bzip2 -9 > "$DL/openal/openal-soft-1.8.466.tar.bz2"
    echo "made $DL/openal/openal-soft-1.8.466.tar.bz2 ($(git -C "$d" rev-parse FETCH_HEAD))"
fi
# fonts-droid comes from android.googlesource.com "+archive" (unreachable
# from some networks; Buildroot skips its hash because googlesource archives
# are not reproducible). Same tree from GitHub's AOSP mirror, blobs fetched
# lazily so only data/fonts is downloaded.
if [ ! -s "$DL/fonts-droid/fonts.tar.gz" ]; then
    mkdir -p "$DL/fonts-droid"
    d="$WORK/droid"
    git init -q "$d"
    git -C "$d" fetch -q --depth 1 --filter=blob:none https://github.com/aosp-mirror/platform_frameworks_base.git \
        074990596701553b8b51ff22290453de522f0d15
    git -C "$d" archive --format=tar FETCH_HEAD:data/fonts | gzip -n > "$DL/fonts-droid/fonts.tar.gz"
    echo "made $DL/fonts-droid/fonts.tar.gz (aosp-mirror 07499059 data/fonts)"
fi
