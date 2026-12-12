#!/bin/sh
# Buildroot finalize hook: moves keisho into /opt/keisho inside the root filesystem.
# usage: READELF=<target readelf> bundle-keisho.sh <target dir>
set -eu
T="${1:?usage: bundle-keisho.sh <target dir>}"
READELF="${READELF:?READELF is not set}"
S="$T/opt/keisho"

[ -x "$T/usr/bin/keisho" ] || { echo "bundle-keisho: keisho not in target, skipping"; exit 0; }
[ -d "$T/usr/share/keisho" ] || { echo "bundle-keisho: ERROR /usr/share/keisho (Keisho's data folder) is missing" >&2; exit 1; }
rm -rf "$S"; mkdir -p "$S/bin" "$S/share"

mv "$T/usr/bin/keisho" "$S/bin/keisho"
mv "$T/usr/share/keisho" "$S/share/keisho"

# guard: every shared library Keisho asks for must still be in the initramfs (it is no longer found next to the binary).
# Fail the build here instead of on the handheld.
base='libc.so.6 libm.so.6 libdl.so.2 libpthread.so.0 librt.so.1 libgcc_s.so.1 libstdc++.so.6 libresolv.so.2 libutil.so.1 ld-linux-aarch64.so.1'
bad=0
for n in $("$READELF" -d "$S/bin/keisho" 2>/dev/null | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'); do
	case " $base " in *" $n "*) continue ;; esac
	[ -e "$T/usr/lib/$n" ] || [ -e "$T/lib/$n" ] || { echo "bundle-keisho: ERROR keisho needs $n, which is not in the initramfs" >&2; bad=1; }
done
[ "$bad" = 0 ] || exit 1
[ ! -e "$T/usr/bin/keisho" ] && [ ! -e "$T/usr/share/keisho" ] || { echo "bundle-keisho: Keisho remains in the initramfs" >&2; exit 1; }

echo "bundle-keisho: installed to /opt/keisho"
