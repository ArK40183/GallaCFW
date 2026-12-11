#!/bin/sh
# Buildroot finalize hook (see external.mk): keeps the kernel's initramfs small.
#
# GallaOS runs from an initramfs that is embedded in the kernel Image, and U-Boot loads
# that whole Image into RAM. Every libretro core put in /usr/lib/libretro makes the Image
# bigger. This moves every core that is NOT listed in builtin-cores.txt out of the target
# tree into $BINARIES_DIR/galla/cores/, before the initramfs is packed. make-sdcard.sh then
# stages that folder for first-boot migration into ROMS:/galla/cores/ and make-update.sh ships it in
# update.tar; at run time galla-coreinst looks there too.
#
# With builtin-cores.txt intentionally empty, every libretro core is offloaded.
# usage: BINARIES_DIR=<images dir> offload-cores.sh <target dir>
set -eu

TARGET_DIR="${1:?usage: offload-cores.sh <target dir>}"
OUT="${BINARIES_DIR:?BINARIES_DIR is not set}/galla/cores"
KEEP="$(dirname "$0")/builtin-cores.txt"
SRC="$TARGET_DIR/usr/lib/libretro"

[ -f "$KEEP" ] || { echo "offload-cores: missing $KEEP" >&2; exit 1; }
keep_list="$(grep -v '^[[:space:]]*#' "$KEEP" | tr -d '\r' | sed 's/[[:space:]]*$//' | grep -v '^$' || true)"
is_kept() { printf '%s\n' "$keep_list" | grep -qxF -- "$1"; }

# $OUT is kept between builds on purpose: a core that is not rebuilt is no longer in the
# target tree (it was moved out last time), so wiping $OUT would lose it. Delete
# $BINARIES_DIR/cores yourself after removing a core package.
mkdir -p "$OUT"

# a core that was offloaded earlier but has since been added to builtin-cores.txt goes back in
if [ -d "$OUT" ]; then
	for f in "$OUT"/*_libretro.so; do
		[ -f "$f" ] || continue
		n="${f##*/}"
		if is_kept "$n"; then
			mkdir -p "$SRC"
			mv -f "$f" "$SRC/$n"
		fi
	done
fi

moved=0
if [ -d "$SRC" ]; then
	for f in "$SRC"/*_libretro.so; do
		[ -f "$f" ] || continue
		n="${f##*/}"
		is_kept "$n" && continue
		mv -f "$f" "$OUT/$n"
		moved=$((moved + 1))
	done
fi

# Fail the build rather than silently embedding a core if the offload step did not
# remove it. This is especially important now that the policy is zero cores in Image.
remaining=0
if [ -d "$SRC" ]; then
	for f in "$SRC"/*_libretro.so; do
		[ -f "$f" ] || continue
		echo "offload-cores: ERROR: core remains in initramfs: ${f##*/}" >&2
		remaining=$((remaining + 1))
	done
fi
[ "$remaining" -eq 0 ] || exit 1

kb_in=0; kb_out=0
[ -d "$SRC" ] && kb_in="$(du -sk "$SRC" | cut -f1)"
kb_out="$(du -sk "$OUT" | cut -f1)"
count=0
for f in "$OUT"/*_libretro.so; do [ -f "$f" ] && count=$((count + 1)); done
echo "offload-cores: moved $moved core(s); verified zero cores remain in initramfs"
echo "offload-cores: initramfs has ${kb_in} KiB of cores, ROMS payload gets ${kb_out} KiB ($count files)"
