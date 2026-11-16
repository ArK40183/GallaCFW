#!/usr/bin/env bash
# Build a microSD image (GPT + FAT32 /extlinux boot partition) from Buildroot output.
# Unprivileged: needs sfdisk, mkfs.vfat, mtools. No loop devices.
#
# Layout mirrors tools/scripts/build_sdcard_debian.sh in rg-rotate-linux:
#   p1 "uboot"        raw, 16 MiB (filled only if UBOOT_IMG is given)
#   p2 "GALLA_BT"  FAT32: /Image /<dtb> /extlinux/extlinux.conf
set -euo pipefail

IMAGES="${1:?usage: make-sdcard.sh <buildroot images dir> <out.img>}"
OUT="${2:?usage: make-sdcard.sh <buildroot images dir> <out.img>}"
DTB="${DTB:-ums512-rg-rotate.dtb}"
UBOOT_IMG="${UBOOT_IMG:-}"
UBOOT_MB="${UBOOT_MB:-16}"
BOOT_MB="${BOOT_MB:-256}"
CMDLINE="${CMDLINE:-console=tty0 quiet loglevel=0 rdinit=/init}"

KERNEL="$IMAGES/Image"
DTBFILE="$(find "$IMAGES" -name "$DTB" | head -n1)"
[ -f "$KERNEL" ]  || { echo "missing $KERNEL" >&2; exit 1; }
[ -f "$DTBFILE" ] || { echo "missing $DTB under $IMAGES" >&2; exit 1; }

MiB=$((1024 * 1024))
P1=1
P2=$((P1 + UBOOT_MB))
TOTAL=$((P2 + BOOT_MB + 1))
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT

# --- boot filesystem
truncate -s "$((BOOT_MB * MiB))" "$tmp/boot.img"
mkfs.vfat -F 32 -n GALLA_BT "$tmp/boot.img" >/dev/null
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

# --- whole disk
truncate -s "$((TOTAL * MiB))" "$OUT"
sfdisk "$OUT" >/dev/null <<TABLE
label: gpt
unit: sectors
sector-size: 512
start=$((P1 * MiB / 512)), size=$((UBOOT_MB * MiB / 512)), type=21686148-6449-6E6F-744E-656564454649, name="uboot"
start=$((P2 * MiB / 512)), size=$((BOOT_MB * MiB / 512)),  type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B, name="GALLA_BT"
TABLE
if [ -n "$UBOOT_IMG" ]; then
  [ "$(stat -c %s "$UBOOT_IMG")" -le $((UBOOT_MB * MiB)) ] || { echo "UBOOT_IMG too large" >&2; exit 1; }
  dd if="$UBOOT_IMG" of="$OUT" bs=1M seek="$P1" conv=notrunc status=none
fi
dd if="$tmp/boot.img" of="$OUT" bs=1M seek="$P2" conv=notrunc status=none

echo "Created $OUT ($((TOTAL)) MiB)"
