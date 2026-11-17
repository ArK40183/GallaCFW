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
   `GALLA`), moves the backup GPT to the end of the card, creates a `ROMS` partition in all the free space,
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

Pixel-art, MustardOS-style frontend in red and black (SDL2/KMSDRM, gamepad read straight from evdev),
laid out for the RG Rotate's **1:1 720x720 screen**.

The whole UI is drawn on a fixed **240x240 logical canvas** that SDL scales by an exact integer
(3x on the Rotate) with nearest-neighbour filtering, so every UI pixel is a crisp 3x3 block, nothing is
ever stretched, and the layout is square. On any other output size the canvas is still integer-scaled and
centred with black borders. The font (5x7 bitmap, monospaced) and the icons (16x16) are compiled into the
binary; there are no TTF files and no SDL2_ttf. Cover art is shrunk to an 80x80 slot when loaded, so it
shows as chunky pixels as well.

Main menu is a 4x2 grid of square tiles with the selected name in a bar underneath and a one-line summary
below that:

| Tile | Opens |
| --- | --- |
| Explore Content | All Games / Neo Geo Pocket Color / Neo Geo Pocket, with cover preview |
| Collection | your favourites (press **X** on any game to add/remove) |
| History | recently played games |
| Applications | `ROMS:/galla/apps/*.sh` launcher scripts |
| Information | Activity Tracker, Screenshots, Storage Space, Input Tester, Device Details, Credits, Reload Frontend, Third Party |
| Configuration | General Settings, Customisation, Connectivity, Cores, Power, Storage, Backup (**pages are empty placeholders for now**) |
| Reboot / Shutdown | confirmation dialog, then reboot / power off |

Game lists keep the list on the left and a cover panel (cover, wrapped title, system, play count) on the
right; long titles scroll in the selected row.

Controls: D-pad moves, **A** selects, **B** goes back, **X** toggles favourite. In a game, **Select + Start** returns to the launcher.
Optional cover art: `ROMS:/galla/covers/<rom file name without extension>.png` (or `.jpg`); games without art get a generated card.
Favourites, history and play counts live in `ROMS:/galla/{favourites,history,activity}`.

### Editing the font and icons

The glyphs and icons are defined in `br2-external/package/galla-ui/tools/gen-pixel-assets.py`, which
writes `src/galla-pixel.h` (checked in). After changing the art:

```bash
python3 br2-external/package/galla-ui/tools/gen-pixel-assets.py \
    br2-external/package/galla-ui/src/galla-pixel.h preview.png   # preview needs Pillow
```

### Previewing the screens on a PC

`br2-external/package/galla-ui/tests/run.sh <outdir>` compiles the launcher against a tiny software
stand-in for SDL and writes a 720x720 PNG of every screen (needs gcc, plus Pillow for the PNGs). It does
not need SDL installed and does not touch the device build.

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

GPT layout: p1 = 256 MiB FAT32 `GALLA` (type "basic data" so Windows shows it), flagged bootable
(`/Image`, DTB, `/extlinux/extlinux.conf`); `ROMS` is created in the free space on first boot.

**No `uboot` partition by default.** The device's SPL looks for a GPT partition named `uboot` on the
SD card *before* it uses the internal U-Boot. An empty one makes the device hang with no sign of life
until the card is removed, so the partition is only created when you pass a real image
(`UBOOT_IMG=... scripts/make-sdcard.sh ...`, needs a stock `uboot_*.img` wrapper from your own dump; then
`uboot` is p1 and `GALLA` is p2). Without it the image relies on the U-Boot already on your device,
which scans the SD card's extlinux config.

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
