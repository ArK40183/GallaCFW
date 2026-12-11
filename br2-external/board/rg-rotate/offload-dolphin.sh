#!/bin/sh
# Buildroot finalize hook (see external.mk): packs Dolphin, cage and everything only they need into
# $BINARIES_DIR/galla/dolphin.sqfs and takes them out of the initramfs, so the kernel Image does not grow by
# the size of Qt. At run time galla-triforce loop-mounts the image at /opt/dolphin.
#
# usage: BINARIES_DIR=<images dir> READELF=<target readelf> MKSQUASHFS=<host mksquashfs> offload-dolphin.sh <target dir>
set -eu
T="${1:?usage: offload-dolphin.sh <target dir>}"
OUT="${BINARIES_DIR:?BINARIES_DIR is not set}/galla"
READELF="${READELF:?READELF is not set}"
MKSQ="${MKSQUASHFS:-mksquashfs}"
S="$OUT/dolphin-bundle"

[ -x "$T/usr/bin/dolphin-emu" ] || { echo "offload-dolphin: dolphin-emu not in target, skipping"; exit 0; }
rm -rf "$S"; mkdir -p "$S/bin" "$S/lib" "$S/share" "$S/plugins"

mv "$T/usr/bin/dolphin-emu" "$S/bin/"
[ -x "$T/usr/bin/cage" ] && mv "$T/usr/bin/cage" "$S/bin/"
[ -d "$T/usr/share/dolphin-emu" ] && mv "$T/usr/share/dolphin-emu" "$S/share/"
# keyboard layouts for cage (wlroots needs them or it cannot create an XKB context); galla-triforce sets XKB_CONFIG_ROOT
[ -d "$T/usr/share/X11/xkb" ] && { mkdir -p "$S/share"; mv "$T/usr/share/X11/xkb" "$S/share/xkb"; }
# fonts: this Qt has no fontconfig, so it reads plain .ttf files from QT_QPA_FONTDIR (set by galla-triforce)
if [ -d "$T/usr/share/fonts" ]; then
	mkdir -p "$S/share/fonts"
	find "$T/usr/share/fonts" -name '*.ttf' -exec cp -L {} "$S/share/fonts/" \;
	rm -rf "$T/usr/share/fonts"
fi
for d in usr/lib/qt6/plugins usr/plugins usr/lib/plugins; do
	[ -d "$T/$d" ] && { cp -a "$T/$d/." "$S/plugins/"; rm -rf "$T/$d"; }
done

# libraries: the NEEDED closure of the binaries and Qt plugins, minus what the base system always has
base='libc.so.6 libm.so.6 libdl.so.2 libpthread.so.0 librt.so.1 libgcc_s.so.1 libstdc++.so.6 libresolv.so.2 libutil.so.1'
q="$(mktemp)"; seen=" "
find "$S/bin" "$S/plugins" -type f > "$q"
while [ -s "$q" ]; do
	f="$(sed -n 1p "$q")"; sed -i 1d "$q"
	for n in $("$READELF" -d "$f" 2>/dev/null | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'); do
		case "$seen" in *" $n "*) continue ;; esac
		seen="$seen$n "
		case " $base " in *" $n "*) continue ;; esac
		case "$n" in ld-linux*|libEGL.*|libGLES*|libGL.*|libgbm.*|libdrm.*|libasound.*|libudev.*) continue ;; esac
		for d in usr/lib lib; do
			if [ -e "$T/$d/$n" ]; then cp -L "$T/$d/$n" "$S/lib/$n"; echo "$S/lib/$n" >> "$q"; break; fi
		done
	done
done
rm -f "$q"

# Libraries that stay in the initramfs because something left in it needs them. RetroArch (and any core or tool)
# can link a library that is also one of Dolphin's (RetroArch's configure picks up libxkbcommon whenever it is built
# for cage), and moving that library away leaves retroarch dying with "error while loading shared libraries" before
# it draws a frame. So: collect the NEEDED closure of everything that remains outside the bundle and never delete those.
# Library "families" are kept whole (libxkbcommon.so, .so.0, .so.0.0.0) so symlinks stay valid.
keepfam=" "
q2="$(mktemp)"; seen2=" "
for d in usr/bin usr/sbin bin sbin usr/libexec usr/lib/libretro; do
	[ -d "$T/$d" ] && find "$T/$d" -type f >> "$q2"
done
while [ -s "$q2" ]; do
	f="$(sed -n 1p "$q2")"; sed -i 1d "$q2"
	for n in $("$READELF" -d "$f" 2>/dev/null | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'); do
		case "$seen2" in *" $n "*) continue ;; esac
		seen2="$seen2$n "
		keepfam="$keepfam${n%%.so*} "
		for d in usr/lib lib; do
			if [ -e "$T/$d/$n" ]; then echo "$(readlink -f "$T/$d/$n")" >> "$q2"; break; fi
		done
	done
done
rm -f "$q2"

# take the libraries only Dolphin and cage use out of the initramfs (the copies in the bundle are the ones used)
for g in 'libQt6*' 'libwlroots*' 'libseat*' 'libinput*' 'libxkbcommon*' 'libpixman*' 'libicu*' 'libdouble-conversion*' \
	'libb2*' 'libpugixml*' 'libmd4c*' 'libpcre2-16*' 'libwayland-server*' 'libwayland-cursor*' 'libdisplay-info*' 'libliftoff*'; do
	for f in "$T"/usr/lib/$g "$T"/lib/$g; do
		[ -e "$f" ] || [ -L "$f" ] || continue
		b="${f##*/}"
		case "$keepfam" in *" ${b%%.so*} "*) echo "offload-dolphin: keeping $b in the initramfs (still needed outside the bundle)"; continue ;; esac
		rm -f "$f"
	done
done
rm -rf "$T/usr/lib/cmake" "$T/usr/lib/qt6/mkspecs" 2>/dev/null || true

# guard: every shared library the binaries left in the initramfs ask for must still be there, otherwise the device
# boots but the program (retroarch!) cannot start. Fail the build here instead of on the handheld.
bad=0
base_all="$base ld-linux-aarch64.so.1"
for d in usr/bin usr/sbin bin sbin usr/lib/libretro; do
	[ -d "$T/$d" ] || continue
	for f in $(find "$T/$d" -type f); do
		for n in $("$READELF" -d "$f" 2>/dev/null | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'); do
			case " $base_all " in *" $n "*) continue ;; esac
			[ -e "$T/usr/lib/$n" ] || [ -e "$T/lib/$n" ] || [ -e "$T/usr/lib64/$n" ] || [ -e "$T/lib64/$n" ] || { echo "offload-dolphin: ERROR ${f#$T} needs $n, which is not in the initramfs" >&2; bad=1; }
		done
	done
done
[ "$bad" = 0 ] || exit 1

rm -f "$OUT/dolphin.sqfs"
"$MKSQ" "$S" "$OUT/dolphin.sqfs" -noappend -comp zstd -Xcompression-level 12 -all-root -quiet
echo "offload-dolphin: dolphin.sqfs $(du -h "$OUT/dolphin.sqfs" | cut -f1) ($(ls "$S/lib" | wc -l) libs, $(ls "$S/bin" | tr '\n' ' '))"
