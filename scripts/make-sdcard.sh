#!/usr/bin/env bash
set -euo pipefail

IMAGES="${1:?usage: make-sdcard.sh <buildroot images dir> <out.img>}"
OUT="${2:?usage: make-sdcard.sh <buildroot images dir> <out.img>}"
DTB="${DTB:-ums512-rg-rotate.dtb}"
UBOOT_IMG="${UBOOT_IMG:-}"
UBOOT_MB="${UBOOT_MB:-16}"
BOOT_MB="${BOOT_MB:-256}"
# Microsoft basic data, so Windows gives the GALLA partition a drive letter
# (Windows hides EFI System Partitions). Override with the ESP GUID if needed:
# BOOT_TYPE=C12A7328-F81F-11D2-BA4B-00A0C93EC93B
BOOT_TYPE="${BOOT_TYPE:-EBD0A0A2-B9E5-4433-87C0-68B6B72699C7}"
CMDLINE="${CMDLINE:-console=tty0 quiet loglevel=0 rdinit=/init}"

KERNEL="$IMAGES/Image"
DTBFILE="$(find "$IMAGES" -name "$DTB" | head -n1)"
[ -f "$KERNEL" ]  || { echo "missing $KERNEL" >&2; exit 1; }
[ -f "$DTBFILE" ] || { echo "missing $DTB under $IMAGES" >&2; exit 1; }

MiB=$((1024 * 1024))
# A partition named "uboot" on the SD card is picked up by the device's SPL
# *before* the internal U-Boot. If it is empty the SPL jumps into nothing and the
# device shows no sign of life until the card is removed. So only create the
# slot when a real U-Boot image is supplied.
if [ -n "$UBOOT_IMG" ]; then
  [ "$(stat -c %s "$UBOOT_IMG")" -le $((UBOOT_MB * MiB)) ] || { echo "UBOOT_IMG too large" >&2; exit 1; }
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
mcopy -i "$tmp/boot.img" "$tmp/extlinux.conf"  ::/extlinux/extlinux.conf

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
