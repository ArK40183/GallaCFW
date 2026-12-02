#!/usr/bin/env bash
# Build update.tar from a Buildroot images dir (the same inputs make-sdcard.sh uses).
# Copy the result to ROMS:/update/update.tar on the SD card and reboot.
set -euo pipefail

IMAGES="${1:?usage: make-update.sh <buildroot images dir> <out update.tar> [version]}"
OUT="${2:?usage: make-update.sh <buildroot images dir> <out update.tar> [version]}"
VERSION="${3:-$(date -u +%Y%m%d-%H%M)}"
DTB="${DTB:-ums512-rg-rotate.dtb}"

KERNEL="$IMAGES/Image"
DTBFILE="$(find "$IMAGES" -name "$DTB" | head -n1)"
[ -f "$KERNEL" ]  || { echo "missing $KERNEL" >&2; exit 1; }
[ -f "$DTBFILE" ] || { echo "missing $DTB under $IMAGES" >&2; exit 1; }

tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
cp "$KERNEL" "$tmp/Image"
cp "$DTBFILE" "$tmp/$DTB"
echo "$VERSION" > "$tmp/VERSION"
(cd "$tmp" && sha256sum Image "$DTB" VERSION > SHA256SUMS)

# plain ustar, root-owned, fixed member order (SHA256SUMS last)
tar --format=ustar --owner=0 --group=0 --numeric-owner -C "$tmp" -cf "$OUT" Image "$DTB" VERSION SHA256SUMS
echo "Created $OUT ($VERSION, $(du -h "$OUT" | cut -f1))"
