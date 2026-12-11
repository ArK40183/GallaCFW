#!/bin/sh
# Move RetroArch and its emulator configuration out of the embedded initramfs.
set -eu
T="${1:?usage: offload-runtime.sh <target dir>}"
OUT="${BINARIES_DIR:?BINARIES_DIR is not set}/galla/runtime"
mkdir -p "$OUT/bin" "$OUT/config"
[ -x "$T/usr/bin/retroarch" ] || { echo "offload-runtime: RetroArch binary missing" >&2; exit 1; }
mv -f "$T/usr/bin/retroarch" "$OUT/bin/retroarch"
for f in retroarch.cfg cores.conf coreopts.conf; do
  [ -s "$T/etc/galla/$f" ] || { echo "offload-runtime: missing /etc/galla/$f" >&2; exit 1; }
  mv -f "$T/etc/galla/$f" "$OUT/config/$f"
done
# Build-time guard: none of these runtime files may remain embedded.
[ ! -e "$T/usr/bin/retroarch" ] || { echo "offload-runtime: RetroArch remains in initramfs" >&2; exit 1; }
for f in retroarch.cfg cores.conf coreopts.conf; do
  [ ! -e "$T/etc/galla/$f" ] || { echo "offload-runtime: $f remains in initramfs" >&2; exit 1; }
done
echo "offload-runtime: moved RetroArch and 3 emulator configs to ROMS runtime payload"
