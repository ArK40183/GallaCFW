# GallaOS (GallaCFW)

Galla is a minimal Buildroot-based OS for the Anbernic RG Rotate (Unisoc UMS512/T618):
a custom launcher plus RetroArch with a Neo Geo Pocket / Color core. Built entirely on
GitHub Actions.

Kernel: [`beebono/linux-mainline-sprd`](https://github.com/beebono/linux-mainline-sprd)
(branch `rg-rotate`, `ums512_defconfig`, DTB `ums512-rg-rotate.dtb`), as used by
[`beebono/rg-rotate-linux`](https://github.com/beebono/rg-rotate-linux).

## How it boots

1. Kernel boots with the whole OS as an initramfs embedded in the `Image` (RAM only).
2. `galla-watchdog` feeds the hardware watchdogs; `galla-display` puts the Galla splash on the panel.
3. **First ever boot:** `S30galla-roms` finds the SD card (the disk whose GPT has a partition named
   `GALLA`), moves the backup GPT to the end of the card, creates partition 3 in all the free space,
   formats it FAT32 with the label **ROMS**, and creates:
   ```
   ROMS:/roms/ngp
   ROMS:/roms/ngpc
   ROMS:/galla/{saves,states,covers}
   ```
   Later boots just mount it. The script never touches any disk that doesn't carry `GALLA`, so the
   internal eMMC is safe.
4. `galla-session` starts `galla-ui`, the launcher. Picking a game starts RetroArch with the
   Beetle NGP core; **Select + Start** quits back to the launcher.

Put `.ngp`, `.ngc`, `.ngpc` (or `.zip`) files on the card's ROMS drive from a PC.

## Launcher

MustardOS-style frontend in red and black (SDL2/KMSDRM, gamepad read straight from evdev).
Main menu is a 4x2 tile grid with the selected name in a bar underneath:

| Tile | Opens |
| --- | --- |
| Explore Content | All Games / Neo Geo Pocket Color / Neo Geo Pocket, with cover preview |
| Collection | your favourites (press **X** on any game to add/remove) |
| History | recently played games |
| Applications | `ROMS:/galla/apps/*.sh` launcher scripts |
| Information | Activity Tracker, Screenshots, Storage Space, Input Tester, Device Details, Credits, Reload Frontend, Third Party |
| Configuration | General Settings, Customisation, Connectivity, Cores, Power, Storage, Backup (**pages are empty placeholders for now**) |
| Reboot / Shutdown | confirmation dialog, then reboot / power off |

Controls: D-pad moves, **A** selects, **B** goes back, **X** toggles favourite. In a game, **Select + Start** returns to the launcher.
Optional cover art: `ROMS:/galla/covers/<rom file name without extension>.png` (or `.jpg`); games without art get a generated card.
Favourites, history and play counts live in `ROMS:/galla/{favourites,history,activity}`.

## Build

Push to `main`, open a PR, or run the workflow manually (Actions -> *Build GallaOS* -> Run workflow;
you can pick another kernel repo/ref). Push a tag like `v0.1` to also publish a GitHub release.
A fresh build is slow (Mesa, RetroArch, the kernel); downloads are cached afterwards.

The workflow fails with `Buildroot did not accept: <option>` if any option in
`br2-external/configs/galla_defconfig` is not known to the Buildroot version in use.

Artifacts: `Image`, `ums512-rg-rotate.dtb`, `galla-sdcard.img.gz`, `SHA256SUMS`.

## Boot it

```bash
gunzip galla-sdcard.img.gz
sudo dd if=galla-sdcard.img of=/dev/sdX bs=4M conv=fsync status=progress
```

GPT layout (same as `tools/scripts/build_sdcard_debian.sh`): p1 = raw 16 MiB `uboot` slot,
p2 = 256 MiB FAT32 `GALLA`, flagged bootable (`/Image`, DTB, `/extlinux/extlinux.conf`); p3 `ROMS` is created on first boot.
**The `uboot` slot is empty** unless you supply a U-Boot image (`UBOOT_IMG=... scripts/make-sdcard.sh ...`);
that needs a stock `uboot_*.img` wrapper from your own dump, so CI can't build it. By default the image
relies on the SPL/U-Boot already on your device, which scans the SD card's extlinux config.

## Known limits

- Audio needs the AGDSP firmware (included, from your repo's initramfs overlay) and a working mixer state.
  `S40galla-audio` sets `DSP VBC Profile Select`; for the full route, save a working state with
  `alsactl store -f /mnt/ROMS/galla/asound.state` and it is restored on boot.
- Graphics use Mesa panfrost with a software fallback; the Mali userspace path is untested on this kernel.
- RetroArch button codes are the standard Linux `BTN_*` values (A=BTN_EAST, B=BTN_SOUTH, Select/Start
  `314`/`315`, D-pad `544`-`547`); edit `br2-external/board/rg-rotate/overlay/etc/galla/retroarch.cfg`
  if your physical layout differs.

## Local build

```bash
wget https://buildroot.org/downloads/buildroot-2025.02.12.tar.xz && tar xf buildroot-*.tar.xz
make -C buildroot-2025.02.12 O=$PWD/out BR2_EXTERNAL=$PWD/br2-external galla_defconfig
make -C buildroot-2025.02.12 O=$PWD/out BR2_EXTERNAL=$PWD/br2-external
scripts/make-sdcard.sh out/images galla-sdcard.img
```
