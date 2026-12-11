#!/bin/sh
# Move RetroArch out of the embedded initramfs and stage its runtime-only catalogs.
set -eu
T="${1:?usage: offload-runtime.sh <target dir>}"
SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
CONFIG_DIR="$SCRIPT_DIR/runtime-config"
OUT="${BINARIES_DIR:?BINARIES_DIR is not set}/galla/runtime"
mkdir -p "$OUT/bin" "$OUT/config"
[ -x "$T/usr/bin/retroarch" ] || { echo "offload-runtime: RetroArch binary missing" >&2; exit 1; }
mv -f "$T/usr/bin/retroarch" "$OUT/bin/retroarch"
for f in retroarch.cfg cores.conf coreopts.conf; do
  [ -s "$CONFIG_DIR/$f" ] || { echo "offload-runtime: missing runtime source $CONFIG_DIR/$f" >&2; exit 1; }
  install -m 0644 "$CONFIG_DIR/$f" "$OUT/config/$f"
done
# Config catalogs live outside the rootfs overlay, so they are never copied
# into TARGET_DIR or embedded in the initramfs.
[ ! -e "$T/usr/bin/retroarch" ] || { echo "offload-runtime: RetroArch remains in initramfs" >&2; exit 1; }
for f in retroarch.cfg cores.conf coreopts.conf; do
  [ ! -e "$T/etc/galla/$f" ] || { echo "offload-runtime: $f unexpectedly exists in initramfs" >&2; exit 1; }
done
echo "offload-runtime: moved RetroArch and staged 3 runtime configs outside initramfs"
