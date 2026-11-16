# GallaOS (GallaCFW)

Galla is a minimal Buildroot-based OS for the Anbernic RG Rotate (Unisoc UMS512/T618).
Built entirely on GitHub Actions.

Kernel: [`beebono/linux-mainline-sprd`](https://github.com/beebono/linux-mainline-sprd)
(branch `rg-rotate`, `ums512_defconfig`, DTB `ums512-rg-rotate.dtb`), as used by
[`beebono/rg-rotate-linux`](https://github.com/beebono/rg-rotate-linux).

## What it is

- Buildroot 2025.02 LTS with a prebuilt Bootlin aarch64 toolchain.
- The root filesystem is an initramfs embedded in the kernel `Image` - no rootfs partition.
- busybox `init` runs one program, `galla-display` (`br2-external/package/galla-display`), which:
  1. feeds `/dev/watchdog0` and `/dev/watchdog1` (the board resets after ~60 s otherwise),
  2. initialises the panel framebuffer `/dev/fb0`,
  3. mutes kernel printk and unbinds fbcon so nothing is drawn over the display.

## Build

Push to `main`, open a PR, or run the workflow manually (Actions -> *Build GallaOS* ->
Run workflow; you can pick another kernel repo/ref). Push a tag like `v0.1` to also
publish a GitHub release.

Artifacts: `Image`, `ums512-rg-rotate.dtb`, `galla-sdcard.img.gz`, `SHA256SUMS`.

## Boot it

```bash
gunzip galla-sdcard.img.gz
sudo dd if=galla-sdcard.img of=/dev/sdX bs=4M conv=fsync status=progress
```

The image uses the same GPT layout as `tools/scripts/build_sdcard_debian.sh`:
p1 = raw 16 MiB `uboot` slot, p2 = FAT32 `GALLA_BT` with `/Image`, the DTB and
`/extlinux/extlinux.conf`. **The `uboot` slot is empty** unless you supply a U-Boot
image (`UBOOT_IMG=... scripts/make-sdcard.sh ...`); that image needs a stock `uboot_*.img`
wrapper from your own device dump, so it cannot be built in CI. By default it relies on
the SPL/U-Boot already flashed on your device, which scans the SD card's extlinux config.

If your U-Boot expects the FAT partition at a different index, use the loose
`Image` + DTB artifacts instead.

## Local build

```bash
wget https://buildroot.org/downloads/buildroot-2025.02.12.tar.xz && tar xf buildroot-*.tar.xz
make -C buildroot-2025.02.12 O=$PWD/out BR2_EXTERNAL=$PWD/br2-external galla_defconfig
make -C buildroot-2025.02.12 O=$PWD/out BR2_EXTERNAL=$PWD/br2-external
scripts/make-sdcard.sh out/images galla-sdcard.img
```
