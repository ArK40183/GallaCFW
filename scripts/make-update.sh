#!/usr/bin/env bash
# Build update.tar from a Buildroot images dir (the same inputs make-sdcard.sh uses).
# Copy the result to ROMS:/update/update.tar on the SD card and reboot.
set -euo pipefail

USAGE="usage: make-update.sh <buildroot images dir> <out update.tar> <galla version>"
IMAGES="${1:?$USAGE}"
OUT="${2:?$USAGE}"
VERSION="${3:?$USAGE}"
[ -n "$VERSION" ] || { echo "$USAGE" >&2; exit 1; }
DTB="${DTB:-ums512-rg-rotate.dtb}"

KERNEL="$IMAGES/Image"
DTBFILE="$(find "$IMAGES" -name "$DTB" | head -n1)"
[ -f "$KERNEL" ]  || { echo "missing $KERNEL" >&2; exit 1; }
[ -f "$DTBFILE" ] || { echo "missing $DTB under $IMAGES" >&2; exit 1; }

tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
cp "$KERNEL" "$tmp/Image"
cp "$DTBFILE" "$tmp/$DTB"
echo "$VERSION" > "$tmp/VERSION"
members="Image $DTB VERSION"

# Libretro cores that offload-cores.sh moved out of the initramfs: shipped as a flat cores.tar,
# which the on-device updater unpacks into /cores on the GALLA partition.
CORES="$IMAGES/cores"
if ls "$CORES"/*_libretro.so >/dev/null 2>&1; then
	(cd "$CORES" && tar --format=ustar --owner=0 --group=0 --numeric-owner -cf "$tmp/cores.tar" *_libretro.so)
	members="$members cores.tar"
fi
# Dolphin + Triforce add-on (offload-dolphin.sh): shipped as-is, the updater puts it on the GALLA partition.
# Opt-in (WITH_DOLPHIN=1): updaters older than this feature reject a tar with extra files ("tar has unexpected files").
if [ "${WITH_DOLPHIN:-0}" = 1 ] && [ -f "$IMAGES/dolphin.sqfs" ]; then
	cp "$IMAGES/dolphin.sqfs" "$tmp/dolphin.sqfs"
	members="$members dolphin.sqfs"
fi
(cd "$tmp" && sha256sum $members > SHA256SUMS)

# plain ustar, root-owned, fixed member order (SHA256SUMS last)
tar --format=ustar --owner=0 --group=0 --numeric-owner -C "$tmp" -cf "$OUT" $members SHA256SUMS
echo "Created $OUT ($VERSION, $(du -h "$OUT" | cut -f1))"
