#!/usr/bin/env bash
set -euo pipefail

IMAGES="${1:?usage: make-sdcard.sh <buildroot images dir> <out.img>}"
OUT="${2:?usage: make-sdcard.sh <buildroot images dir> <out.img>}"
DTB="${DTB:-ums512-rg-rotate.dtb}"
UBOOT_IMG="${UBOOT_IMG:-}"
# The stock SPL never looks at the SD card, and an SD card without a "uboot"
# partition makes the (patched) SPL fall back to the eMMC, i.e. stock Android.
# So a U-Boot image is required unless you explicitly opt out.
ALLOW_NO_UBOOT="${ALLOW_NO_UBOOT:-0}"
UBOOT_MB="${UBOOT_MB:-16}"
# Size of the GALLA boot partition. Empty = work it out from what goes on it (see below).
BOOT_MB="${BOOT_MB:-}"
# Microsoft basic data, so Windows gives the GALLA partition a drive letter
# (Windows hides EFI System Partitions). Override with the ESP GUID if needed:
# BOOT_TYPE=C12A7328-F81F-11D2-BA4B-00A0C93EC93B
BOOT_TYPE="${BOOT_TYPE:-EBD0A0A2-B9E5-4433-87C0-68B6B72699C7}"
CMDLINE="${CMDLINE:-console=tty0 quiet loglevel=0 rdinit=/init}"

MiB=$((1024 * 1024))
KERNEL="$IMAGES/Image"
DTBFILE="$(find "$IMAGES" -name "$DTB" | head -n1)"
[ -f "$KERNEL" ]  || { echo "missing $KERNEL" >&2; exit 1; }
[ -f "$DTBFILE" ] || { echo "missing $DTB under $IMAGES" >&2; exit 1; }

# Offloaded runtime assets are staged in GALLA:/galla only for first boot. S30galla-roms
# migrates them to the writable ROMS partition and removes the staging copy.
GALLA_DIR="$IMAGES/galla"
CORES_DIR="$GALLA_DIR/cores"
HAVE_CORES=0
ls "$CORES_DIR"/*_libretro.so >/dev/null 2>&1 && HAVE_CORES=1
RUNTIME_DIR="$GALLA_DIR/runtime"
HAVE_RUNTIME=0
[ -x "$RUNTIME_DIR/bin/retroarch" ] && HAVE_RUNTIME=1
DOLPHIN_SQFS="$GALLA_DIR/dolphin.sqfs"
HAVE_DOLPHIN=0; dolphin_kb=0
[ -f "$DOLPHIN_SQFS" ] && { HAVE_DOLPHIN=1; dolphin_kb=$(( $(stat -c %s "$DOLPHIN_SQFS") / 1024 + 1 )); }
KEISHO_SQFS="$GALLA_DIR/keisho.sqfs"
HAVE_KEISHO=0; keisho_kb=0
[ -f "$KEISHO_SQFS" ] && { HAVE_KEISHO=1; keisho_kb=$(( $(stat -c %s "$KEISHO_SQFS") / 1024 + 1 )); }
payload_kb=$(( ($(stat -c %s "$KERNEL") + $(stat -c %s "$DTBFILE")) / 1024 ))
[ "$HAVE_RUNTIME" = 1 ] && payload_kb=$(( payload_kb + $(du -sk "$RUNTIME_DIR" | cut -f1) ))
[ "$HAVE_CORES" = 1 ] && payload_kb=$(( payload_kb + $(du -sk "$CORES_DIR" | cut -f1) ))
# An on-device update writes the new Image and cores next to the old ones before swapping them,
# so the partition has to hold the payload twice, plus some room to spare. At least 256 MiB.
if [ -z "$BOOT_MB" ]; then
	BOOT_MB=$(( (2 * payload_kb + dolphin_kb + keisho_kb) / 1024 + 64 ))
	[ "$BOOT_MB" -ge 256 ] || BOOT_MB=256
fi
echo "Image: $(( $(stat -c %s "$KERNEL") / 1024 )) KiB, first-boot ROMS payload: $([ "$HAVE_CORES" = 1 ] && du -sk "$CORES_DIR" | cut -f1 || echo 0) KiB cores + $dolphin_kb KiB Dolphin + $keisho_kb KiB Keisho + $([ "$HAVE_RUNTIME" = 1 ] && du -sk "$RUNTIME_DIR" | cut -f1 || echo 0) KiB runtime, staging boot partition: ${BOOT_MB} MiB"

# Boot chain (RG Rotate, custom SPL flashed once to the eMMC):
#   SPL -> U-Boot from the GPT partition named "uboot" on the SD card
#       -> extlinux scan of the SD card's *second* partition (mmc 1:2) -> kernel
# If the SD card has no "uboot" partition the SPL silently falls back to the
# eMMC U-Boot, which boots stock Android. Hence: uboot is p1, GALLA is p2.
if [ -z "$UBOOT_IMG" ] && [ "$ALLOW_NO_UBOOT" != 1 ]; then
  cat >&2 <<MSG
error: UBOOT_IMG is not set.

The card needs a raw "uboot" partition holding a DHTB-wrapped U-Boot for the
RG Rotate (e.g. uboot_dhtb.img from thwonp/base618, or one built from
beebono/u-boot-ums512). Without it the device falls back to the eMMC and
boots stock Android.

  UBOOT_IMG=/path/to/uboot_dhtb.img $0 $IMAGES $OUT

(ALLOW_NO_UBOOT=1 builds the old layout without it; that only boots if your
device already has a U-Boot on the eMMC that scans the SD card.)
MSG
  exit 1
fi
if [ -n "$UBOOT_IMG" ]; then
  [ -f "$UBOOT_IMG" ] || { echo "UBOOT_IMG not found: $UBOOT_IMG" >&2; exit 1; }
  [ "$(stat -c %s "$UBOOT_IMG")" -le $((UBOOT_MB * MiB)) ] || { echo "UBOOT_IMG too large for ${UBOOT_MB} MiB slot" >&2; exit 1; }
  [ "$(head -c4 "$UBOOT_IMG")" = "DHTB" ] || echo "warning: $UBOOT_IMG does not start with a DHTB header; the SPL will probably reject it" >&2
  # uboot = p1, GALLA = p2 (U-Boot's extlinux scan is hardcoded to mmc 1:2)
  P2=$((1 + UBOOT_MB))
else
  P2=1
fi
TOTAL=$((P2 + BOOT_MB + 1))
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT

truncate -s "$((BOOT_MB * MiB))" "$tmp/boot.img"
mkfs.vfat -F 32 -n GALLA "$tmp/boot.img" >/dev/null
cat > "$tmp/extlinux.conf" <<CONF
DEFAULT linux
TIMEOUT 0

LABEL linux
    KERNEL /Image
    FDT /$DTB
    APPEND $CMDLINE
CONF
mmd   -i "$tmp/boot.img" ::/extlinux
mcopy -i "$tmp/boot.img" "$KERNEL"             ::/Image
mcopy -i "$tmp/boot.img" "$DTBFILE"            "::/$DTB"
if [ "$HAVE_CORES" = 1 ] || [ "$HAVE_DOLPHIN" = 1 ] || [ "$HAVE_KEISHO" = 1 ] || [ "$HAVE_RUNTIME" = 1 ]; then
	mmd -i "$tmp/boot.img" ::/galla
fi
if [ "$HAVE_CORES" = 1 ]; then
	mmd -i "$tmp/boot.img" ::/galla/cores
	mcopy -i "$tmp/boot.img" "$CORES_DIR"/*_libretro.so ::/galla/cores/
fi
mcopy -i "$tmp/boot.img" "$tmp/extlinux.conf"  ::/extlinux/extlinux.conf
# Dolphin is staged only so first boot can migrate it to ROMS:/galla.
[ "$HAVE_DOLPHIN" = 1 ] && mcopy -i "$tmp/boot.img" "$DOLPHIN_SQFS" ::/galla/dolphin.sqfs
# Keisho likewise (staged for first-boot migration to ROMS:/galla/keisho.sqfs).
[ "$HAVE_KEISHO" = 1 ] && mcopy -i "$tmp/boot.img" "$KEISHO_SQFS" ::/galla/keisho.sqfs
if [ "$HAVE_RUNTIME" = 1 ]; then
  mmd -i "$tmp/boot.img" ::/galla/runtime
  mmd -i "$tmp/boot.img" ::/galla/runtime/bin
  mmd -i "$tmp/boot.img" ::/galla/runtime/config
  mcopy -i "$tmp/boot.img" "$RUNTIME_DIR/bin/retroarch" ::/galla/runtime/bin/retroarch
  for f in retroarch.cfg cores.conf coreopts.conf; do mcopy -i "$tmp/boot.img" "$RUNTIME_DIR/config/$f" "::/galla/runtime/config/$f"; done
fi

truncate -s "$((TOTAL * MiB))" "$OUT"
{
  echo "label: gpt"
  echo "unit: sectors"
  echo "sector-size: 512"
  if [ -n "$UBOOT_IMG" ]; then
    echo "start=$((1 * MiB / 512)), size=$((UBOOT_MB * MiB / 512)), type=21686148-6449-6E6F-744E-656564454649, name=\"uboot\""
  fi
  echo "start=$((P2 * MiB / 512)), size=$((BOOT_MB * MiB / 512)), type=$BOOT_TYPE, name=\"GALLA\", bootable"
} | sfdisk "$OUT" >/dev/null
if [ -n "$UBOOT_IMG" ]; then
  dd if="$UBOOT_IMG" of="$OUT" bs=1M seek=1 conv=notrunc status=none
fi
dd if="$tmp/boot.img" of="$OUT" bs=1M seek="$P2" conv=notrunc status=none

echo "Created $OUT ($((TOTAL)) MiB)"
