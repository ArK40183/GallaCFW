#!/bin/sh
# Off-device test of galla-coreinst.  usage: tests/coreinst-test.sh
here="$(cd "$(dirname "$0")" && pwd)"
t="$(mktemp -d)"; trap 'rm -rf "$t"' EXIT
mkdir -p "$t/lib" "$t/roms/cores"
touch "$t/lib/snes9x_libretro.so" "$t/lib/fceumm_libretro.so" "$t/roms/cores/snes9x2010_libretro.so"
printf 'snes|Super Nintendo|SNES|snes9x_libretro.so|.sfc\nnes|NES|NES|fceumm_libretro.so|.nes\ndc|Dreamcast|DC|flycast_libretro.so|.cdi\n' >"$t/cores.conf"
export CORE_DIR="$t/lib" ROMS="$t/roms" CORES_CONF="$t/cores.conf" CORELIST_CONF="$here/../src/corelist.conf"
c="sh $here/../src/galla-coreinst"
fail=0
check() { if [ "$2" != "$3" ]; then echo "FAIL $1: got [$2] want [$3]"; fail=1; fi; }
row() { $c list | grep "^$1|$2|" | cut -d'|' -f4,5; }

check "builtin default" "$(row snes snes9x_libretro.so)" "1|default"
check "alt ready" "$(row snes snes9x2010_libretro.so)" "0|ready"
check "alt missing" "$(row nes nestopia_libretro.so)" "0|missing"
check "no duplicate rows" "$($c list | grep -c '^snes|snes9x_libretro.so|')" "1"
$c install snes9x2010_libretro.so; check "install" "$(row snes snes9x2010_libretro.so)" "0|installed"
$c use snes snes9x2010_libretro.so
check "use" "$(row snes snes9x2010_libretro.so)" "0|default"
check "builtin no longer default" "$(row snes snes9x_libretro.so)" "1|installed"
check "default path" "$($c default snes)" "$t/roms/galla/cores/snes9x2010_libretro.so"
$c use nes snes9x2010_libretro.so; $c use snes builtin
check "use builtin" "$($c default snes)" "$t/lib/snes9x_libretro.so"
check "other system untouched" "$(cat "$t/roms/galla/core-defaults")" "nes|snes9x2010_libretro.so"
$c use snes snes9x2010_libretro.so; $c remove snes9x2010_libretro.so
check "remove deletes" "$(row snes snes9x2010_libretro.so)" "0|ready"
check "remove clears defaults" "$(cat "$t/roms/galla/core-defaults")" ""
check "falls back to builtin" "$($c default snes)" "$t/lib/snes9x_libretro.so"
$c install nestopia_libretro.so 2>/dev/null; check "install missing fails" "$?" "2"
$c install '../evil' 2>/dev/null; check "bad name rejected" "$?" "1"
$c use snes nothere_libretro.so 2>/dev/null; check "use uninstalled fails" "$?" "1"
check "find builtin" "$($c find fceumm_libretro.so)" "$t/lib/fceumm_libretro.so"
if command -v curl >/dev/null 2>&1 && command -v unzip >/dev/null 2>&1 && command -v python3 >/dev/null 2>&1; then
	mkdir -p "$t/srv"
	python3 -c "import zipfile,sys; z=zipfile.ZipFile(sys.argv[1],'w'); z.writestr('nestopia_libretro.so','x'); z.close()" "$t/srv/nestopia_libretro.so.zip"
	CORE_URL="file://$t/srv" $c download nestopia_libretro.so; check "download ok" "$?" "0"
	check "download installs" "$(row nes nestopia_libretro.so)" "0|installed"
	CORE_URL="file://$t/srv" $c download quicknes_libretro.so 2>/dev/null; check "download missing fails" "$?" "5"
	check "no part files left" "$(ls "$t/roms/galla/cores" | grep -c part)" "0"
fi
check "uninstalled builtin is offered" "$(row dc flycast_libretro.so)" "1|missing"
[ $fail = 0 ] && echo "coreinst test: PASS" || { echo "coreinst test: FAIL"; exit 1; }
