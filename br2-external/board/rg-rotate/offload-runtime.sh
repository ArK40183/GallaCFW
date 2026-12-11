#!/bin/sh
# Move RetroArch and its emulator configuration out of the embedded initramfs.
# Buildroot runs TARGET_FINALIZE_HOOKS before it applies BR2_ROOTFS_OVERLAY, so
# the three config files must be taken from the overlay source tree at this point.
set -eu
T="${1:?usage: offload-runtime.sh <target dir>}"
SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
OVERLAY_CONFIG="$SCRIPT_DIR/overlay/etc/galla"
OUT="${BINARIES_DIR:?BINARIES_DIR is not set}/galla/runtime"
mkdir -p "$OUT/bin" "$OUT/config"
[ -x "$T/usr/bin/retroarch" ] || { echo "offload-runtime: RetroArch binary missing" >&2; exit 1; }
mv -f "$T/usr/bin/retroarch" "$OUT/bin/retroarch"
for f in retroarch.cfg cores.conf coreopts.conf; do
  # Prefer a file already present in TARGET_DIR (for alternate Buildroot
  # integration); otherwise move it out of the overlay before Buildroot's
  # later overlay rsync, preventing a duplicate copy in the initramfs.
  if [ -s "$T/etc/galla/$f" ]; then
    mv -f "$T/etc/galla/$f" "$OUT/config/$f"
  elif [ -s "$OVERLAY_CONFIG/$f" ]; then
    mv -f "$OVERLAY_CONFIG/$f" "$OUT/config/$f"
  else
    echo "offload-runtime: missing $f in target and rootfs overlay" >&2
    exit 1
  fi
done
# Build-time guard: none of these runtime files may remain embedded.
[ ! -e "$T/usr/bin/retroarch" ] || { echo "offload-runtime: RetroArch remains in initramfs" >&2; exit 1; }
for f in retroarch.cfg cores.conf coreopts.conf; do
  [ ! -e "$T/etc/galla/$f" ] || { echo "offload-runtime: $f remains in initramfs" >&2; exit 1; }
  [ ! -e "$OVERLAY_CONFIG/$f" ] || { echo "offload-runtime: $f would be copied into initramfs from overlay" >&2; exit 1; }
  [ -s "$OUT/config/$f" ] || { echo "offload-runtime: failed to stage $f" >&2; exit 1; }
done
echo "offload-runtime: moved RetroArch and 3 emulator configs to ROMS runtime payload"
