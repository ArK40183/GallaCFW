#!/bin/sh
# Buildroot finalize hook (see external.mk): packs the Keisho binary and its working directory (data/, shaders/) into
# $BINARIES_DIR/galla/keisho.sqfs and takes them out of the initramfs, so the kernel Image does not carry Keisho (~14 MB).
# At run time galla-keisho loop-mounts the image at /opt/keisho.
#
# Only the binary and its data move. Keisho's shared libraries (pugixml, harfbuzz, fontconfig, libcurl, glib, ...) stay in
# the initramfs: other programs (bluetoothd, Dolphin's bundle) use them too, and a library missing at run time would make
# Keisho die before it draws a frame. This hook therefore has to run AFTER offload-dolphin.sh: that script keeps every
# library that a program still in the initramfs needs, and it can only do so while /usr/bin/keisho is still in there.
#
# usage: BINARIES_DIR=<images dir> READELF=<target readelf> MKSQUASHFS=<host mksquashfs> offload-keisho.sh <target dir>
set -eu
T="${1:?usage: offload-keisho.sh <target dir>}"
OUT="${BINARIES_DIR:?BINARIES_DIR is not set}/galla"
READELF="${READELF:?READELF is not set}"
MKSQ="${MKSQUASHFS:-mksquashfs}"
S="$OUT/keisho-bundle"

[ -x "$T/usr/bin/keisho" ] || { echo "offload-keisho: keisho not in target, skipping"; exit 0; }
[ -d "$T/usr/share/keisho" ] || { echo "offload-keisho: ERROR /usr/share/keisho (Keisho's data folder) is missing" >&2; exit 1; }
mkdir -p "$OUT"
rm -rf "$S"; mkdir -p "$S/bin" "$S/share"

mv "$T/usr/bin/keisho" "$S/bin/keisho"
mv "$T/usr/share/keisho" "$S/share/keisho"

# guard: every shared library Keisho asks for must still be in the initramfs (it is no longer found next to the binary).
# Fail the build here instead of on the handheld.
base='libc.so.6 libm.so.6 libdl.so.2 libpthread.so.0 librt.so.1 libgcc_s.so.1 libstdc++.so.6 libresolv.so.2 libutil.so.1 ld-linux-aarch64.so.1'
bad=0
for n in $("$READELF" -d "$S/bin/keisho" 2>/dev/null | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'); do
	case " $base " in *" $n "*) continue ;; esac
	[ -e "$T/usr/lib/$n" ] || [ -e "$T/lib/$n" ] || { echo "offload-keisho: ERROR keisho needs $n, which is not in the initramfs" >&2; bad=1; }
done
[ "$bad" = 0 ] || exit 1
[ ! -e "$T/usr/bin/keisho" ] && [ ! -e "$T/usr/share/keisho" ] || { echo "offload-keisho: Keisho remains in the initramfs" >&2; exit 1; }

rm -f "$OUT/keisho.sqfs"
"$MKSQ" "$S" "$OUT/keisho.sqfs" -noappend -comp zstd -Xcompression-level 12 -all-root -quiet
echo "offload-keisho: keisho.sqfs $(du -h "$OUT/keisho.sqfs" | cut -f1) ($(find "$S" -type f | wc -l) files)"
