# GallaOS (GallaCFW)

Galla CFW is a minimal Buildroot-based Linux custom firmware for the Anbernic RG Rotate (Unisoc UMS512/T618)

Kernel: [`beebono/linux-mainline-sprd`](https://github.com/beebono/linux-mainline-sprd)
(branch `rg-rotate`, `ums512_defconfig`, DTB `ums512-rg-rotate.dtb`), as used by
[`beebono/rg-rotate-linux`](https://github.com/beebono/rg-rotate-linux).

## Features

- **Minimal, fast boot:** the whole OS runs from RAM (initramfs inside the kernel `Image`), with a boot logo on screen the moment the display driver comes up.
- **Zero-setup SD card:** first boot creates a FAT32 `ROMS` partition in the free space, with one folder per system, plus `bios`, saves, states, covers and apps folders. Disks without a `GALLA` partition are never touched, so the internal eMMC is safe.
- **12 systems out of the box:** Game Boy / Color / Advance, Neo Geo Pocket / Color, Mega Drive, Master System, Game Gear, SG-1000, Sega CD and WonderSwan / Color, via Gambatte, mGBA, Beetle NGP, Genesis Plus GX and Beetle WonderSwan. Add more by editing one config file ([Cores](#cores)).
- **Pixel-art launcher:** a 1:1 layout for the RG Rotate's 720x720 screen, cover art with generated fallbacks, favourites, history, play counts and sortable game lists ([Launcher](#launcher)).
- **BIOS checks:** the launcher tells you which BIOS file a system needs instead of silently failing ([BIOS files](#bios-files)).
- **Settings you can tweak on the device:** timezone, 12/24-hour clock, battery percentage, hide empty systems, game list sort, brightness, volume and screen timeout. On General Settings, **Left/Right** nudge the highlighted value by one (e.g. brightness 10% to 11%), while **A** cycles or toggles it as before. All values are saved on the ROMS card.
- **Safe updates without reflashing:** drop `update.tar` into `ROMS:/update/` and reboot. It is checksummed, validated and swapped in atomically, with a progress bar and no boot loops ([Updating](#updating)).
- **Automatic GPU and audio setup:** RetroArch starts with the right sound card un-muted and falls back to a working GPU driver if Mesa picks software rendering ([Performance](#performance-retroarch-running-at-a-few-fps)).
- **Hackable from a PC:** custom boot logo, per-device RetroArch overrides (`retroarch-user.cfg`), an environment file (`env.sh`), launcher scripts in `galla/apps`, and a `retroarch-last.log` that explains slow games.

## How it boots

1. Kernel boots with the whole OS as an initramfs embedded in the `Image` (RAM only).
2. The very first things in `/etc/inittab` (right after mounting `/proc`, `/sys` and `/dev`) start `galla-display`,
   which waits for `/dev/fb0` (polling every 20ms) and paints the boot logo the moment the display driver is up,
   long before the rest of the init scripts run. `galla-watchdog` feeds the hardware watchdogs.
3. **First ever boot:** `S30galla-roms` finds the SD card (the disk whose GPT has a partition named
   `GALLA`), moves the backup GPT to the end of the card, creates a `ROMS` partition in all the free space,
   formats it FAT32 with the label **ROMS**, and creates:
   ```
   ROMS:/roms/{ngp,ngpc,gb,gbc,gba,md,sms,gg,sg,segacd,wsc,ws}     (one folder per system in cores.conf)
   ROMS:/bios                                                      (BIOS / boot ROMs, see BIOS files)
   ROMS:/galla/{saves,states,covers,apps}
   ROMS:/update
   ```
   Later boots just mount it. The script never touches any disk that doesn't carry `GALLA`, so the
   internal eMMC is safe.
4. `S35galla-update` applies `ROMS:/update/update.tar` if one is there (see [Updating](#updating)) and reboots.
5. `galla-session` starts `galla-ui`, the launcher. Picking a game starts RetroArch with the
   core for that system (see [Cores](#cores)); **Menu + Select** quits back to the launcher.

Put ROMs in the matching folder on the card's ROMS drive from a PC: `.ngp` in `roms/ngp`, `.ngc`/`.ngpc` in
`roms/ngpc`, `.gb` in `roms/gb`, `.gbc` in `roms/gbc` (`.zip` works in any of them).

## Cores

Libretro cores live in `br2-external/package/galla-core-<name>/` (one directory per core, since Buildroot names
a package after its directory), listed under one menu in `package/galla-cores/Config.in`. Shared build/install
macros are in `br2-external/external.mk`.

| System | Folder | Core | Package |
| --- | --- | --- | --- |
| Neo Geo Pocket Color | `roms/ngpc` | `mednafen_ngp_libretro.so` | `galla-core-ngp` |
| Neo Geo Pocket | `roms/ngp` | `mednafen_ngp_libretro.so` | `galla-core-ngp` |
| Game Boy Color | `roms/gbc` | `gambatte_libretro.so` | `galla-core-gambatte` |
| Game Boy | `roms/gb` | `gambatte_libretro.so` | `galla-core-gambatte` |
| Game Boy Advance | `roms/gba` | `mgba_libretro.so` | `galla-core-mgba` |
| Mega Drive / Genesis | `roms/md` | `genesis_plus_gx_libretro.so` | `galla-core-genesis-plus-gx` |
| Master System | `roms/sms` | `genesis_plus_gx_libretro.so` | `galla-core-genesis-plus-gx` |
| Game Gear | `roms/gg` | `genesis_plus_gx_libretro.so` | `galla-core-genesis-plus-gx` |
| SG-1000 | `roms/sg` | `genesis_plus_gx_libretro.so` | `galla-core-genesis-plus-gx` |
| Sega CD | `roms/segacd` | `genesis_plus_gx_libretro.so` | `galla-core-genesis-plus-gx` |
| WonderSwan Color | `roms/wsc` | `mednafen_wswan_libretro.so` | `galla-core-wswan` |
| WonderSwan | `roms/ws` | `mednafen_wswan_libretro.so` | `galla-core-wswan` |

`board/rg-rotate/overlay/etc/galla/cores.conf` maps each system to its folder, menu name, core and extensions.
The launcher's Explore Content menu, the ROM folder creation on first boot and `galla-session` all read that
one file. To add a system: copy a `galla-core-*` directory, source its `Config.in` from `galla-cores/Config.in`,
set `BR2_PACKAGE_GALLA_CORE_<NAME>=y` in `galla_defconfig`, and add a line to `cores.conf`.

### BIOS files

GallaOS does not ship any BIOS or boot ROMs; copy the ones you own into `ROMS:/bios/` (next to `ROMS:/roms/`; it is RetroArch's system
directory and is created on first boot, and files an older build kept in `galla/system` are moved there; names are not case-sensitive on the FAT card). `board/rg-rotate/overlay/etc/galla/bios.conf` lists what each
system uses (`rom folder | file | need | description`):

| System | File(s) | Need |
| --- | --- | --- |
| Sega CD | `bios_CD_U.bin` (USA), `bios_CD_E.bin` (Europe), `bios_CD_J.bin` (Japan) | **required**: at least one, matching your games' region |
| Mega Drive | `bios_MD.bin` | optional (TMSS boot screen) |
| Master System | `bios_U.sms`, `bios_E.sms`, `bios_J.sms` | optional (boot ROM) |
| Game Gear | `bios.gg` | optional (boot ROM) |
| Game Boy / Color | `gb_bios.bin`, `gbc_bios.bin` | optional (boot animation) |
| Game Boy Advance | `gba_bios.bin` | optional (built-in replacement is used without it) |

Without a required BIOS the launcher will not start the game: it shows a "BIOS file needed" box naming the file instead of
dropping back to the menu. **Information > BIOS Files** lists every file with `OK`, `Missing` or `Optional`. Optional boot ROMs
are only used when the core's own option for them is on (e.g. mGBA "Use BIOS file if found", Genesis Plus GX "System boot ROM").
To support another BIOS, add a line to `bios.conf`; no code change is needed. Put Sega CD games in `roms/segacd` as `.cue`
(+ `.bin` tracks), `.chd` or `.iso`; the launcher lists the `.cue`/`.chd`/`.iso`, not the track files.

The gambatte package is pinned to a commit hash in `galla-core-gambatte.mk` (upstream has no release tags, and
Buildroot's git downloader cannot fetch a bare branch name like `master`). Bump the hash to update the core.

## Boot logo

The logo is drawn by `galla-display` (`br2-external/package/galla-display`), started from `inittab` before any
init script, so it appears as soon as the kernel's display driver registers `/dev/fb0`. By default it is the
launcher's look: the red/black dithered gradient with **GALLA** in the built-in pixel font. It is drawn on the same
240x240 canvas and integer-scaled (3x on the Rotate).

To use your own image, put a binary PPM (`P6`, 8-bit) at
`br2-external/board/rg-rotate/overlay/usr/share/galla/bootlogo.ppm`. It is shown centred, scaled by the largest
whole number that fits, on black. For crisp results make it 240x240 (or 720x720 for the Rotate) and keep it
under about 1.7 MB; e.g. `convert logo.png -resize 240x240 -depth 8 bootlogo.ppm`. The progress bar for updates
is drawn near the bottom edge, so keep that area free.

Preview the default logo on a PC: `br2-external/package/galla-display/tests/preview.sh <outdir>` writes
`logo.ppm` (and `logo.png` with Pillow).

Anything before init (U-Boot and the kernel's own startup) is outside Galla's control, so the logo can't appear
earlier than the display driver. The kernel cmdline in `make-sdcard.sh` includes `vt.global_cursor_default=0`
to keep the text cursor off the panel; it only changes on a freshly written card image, not via `update.tar`.

## Updating

Every CI build also publishes `update.tar` next to the full SD card image (`scripts/make-update.sh` makes
the same file locally). It replaces the kernel + embedded OS (`Image`) and DTB on the `GALLA` partition, so
you can update a card without reflashing it:

1. Copy `update.tar` to `ROMS:/update/update.tar` (the folder is created on boot).
2. Reboot the device. An "Updating..." label and a progress bar show under the boot logo while it applies, then it reboots by itself.

The tar holds only `Image`, `ums512-rg-rotate.dtb`, `VERSION` and `SHA256SUMS`. On boot `S35galla-update`
rejects anything else, checks the checksums and that `Image` is an arm64 kernel, makes sure there is room, and
refuses to run on a battery below 25% that isn't charging (the tar stays put until you plug in). It writes the
new files beside the old ones, reads them back, and only then renames them over the old ones, so a bad tar or
failed copy leaves the current system untouched. A rejected tar becomes `update.tar.failed` (no boot loops);
the reason is in `ROMS:/update/update.log`. It does not touch the `uboot` partition or your ROMS files, so a new U-Boot still needs a reflash.
The running build is shown as **Build** under Information -> Device Details.

## Launcher

Pixel-art, MustardOS-style frontend in red and black (SDL2 software renderer, output straight to the
framebuffer, gamepad read straight from evdev), laid out for the RG Rotate's **1:1 720x720 screen**.

The whole UI is drawn on a fixed **240x240 logical canvas** by SDL's *software* renderer, then scaled by an
exact integer (3x on the Rotate) with nearest-neighbour into `/dev/fb0`. Every UI pixel is a crisp 3x3 block,
nothing is ever stretched, and the layout is square. On any other output size the canvas is still
integer-scaled and centred with black borders. No GL is involved in the menu, so it runs at ~60fps even
without a working GPU driver. If fbdev is unusable (not 32bpp, no `/dev/fb0`) it falls back to showing the
canvas as one SDL/GL texture; set `GALLA_UI_VIDEO=sdl` to force that path. The font (5x7 bitmap, monospaced)
and the icons (16x16) are compiled into the binary; there are no TTF files and no SDL2_ttf. Cover art is
shrunk to an 80x80 slot when loaded, so it shows as chunky pixels as well.

Main menu is a 4x2 grid of square tiles with the selected name in a bar underneath and a one-line summary
below that:

| Tile | Opens |
| --- | --- |
| Explore Content | All Games plus one entry per system in `cores.conf` (NGPC, NGP, GBC, GB, GBA, MD, SMS, GG, SG, SCD, WSC, WS), with cover preview |
| Collection | your favourites (press **X** on any game to add/remove) |
| History | recently played games |
| Applications | `ROMS:/galla/apps/*.sh` launcher scripts |
| Information | Activity Tracker, Screenshots, Storage Space, Input Tester, Device Details, BIOS Files, Credits, Reload Frontend, Third Party |
| Configuration | General Settings, Customisation, Connectivity, Cores, Power, Storage, Backup (**pages are empty placeholders for now**) |
| Reboot / Shutdown | confirmation dialog, then reboot / power off |

Game lists keep the list on the left and a cover panel (cover, wrapped title, system, play count) on the
right; long titles scroll in the selected row.

Controls: D-pad moves, **A** selects, **B** goes back, **X** toggles favourite. In a game, **Menu + Select** returns to the launcher.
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
you must enter a **GallaOS version**, e.g. `0.4`, and can pick another kernel repo/ref). Push a tag like `v0.1` to also publish a GitHub release.
A fresh build is slow (Mesa, RetroArch, the kernel); downloads are cached afterwards.

The workflow fails with `Buildroot did not accept: <option>` if any option in
`br2-external/configs/galla_defconfig` is not known to the Buildroot version in use.

Artifacts: `Image`, `ums512-rg-rotate.dtb`, `rootfs.cpio.gz`, `galla-sdcard.img.gz`, `update.tar`, `SHA256SUMS`.
Each build is stamped `<version>-<date>-<commit>` into `/etc/galla-release` (and into `update.tar`'s `VERSION`);
the version you entered is also what the launcher shows under Device Details.

## Boot it

```bash
gunzip galla-sdcard.img.gz
sudo dd if=galla-sdcard.img of=/dev/sdX bs=4M conv=fsync status=progress
```

GPT layout: p1 = 16 MiB raw `uboot` slot (DHTB-wrapped U-Boot), p2 = 256 MiB FAT32 `GALLA` (type "basic data" so
Windows shows it), flagged bootable (`/Image`, DTB, `/extlinux/extlinux.conf`); `ROMS` is created in the free space on
first boot. **U-Boot's extlinux scan is hardcoded to `mmc 1:2`, so `GALLA` must stay partition 2.**

### Why it used to boot stock Android

The stock SPL on the RG Rotate never looks at the SD card, and the stock eMMC U-Boot does not scan it for
`extlinux.conf`, so a card without a `uboot` partition just boots the Android on the eMMC. The boot chain that works is:

```
custom SPL (flashed once to the eMMC) -> U-Boot from the SD card's GPT partition named "uboot"
  -> extlinux scan of SD p2 -> Image + DTB
```

So you need both:

1. **A custom SPL on the device** (one-time, e.g. via beebono's SPL flasher, or the one bundled with GammaOS Nano 1.4+).
   The stock SPL cannot boot from the SD card. If the card is ever unbootable, the SPL falls back to the eMMC.
2. **A `uboot` partition on the card.** `scripts/make-sdcard.sh` now refuses to build without `UBOOT_IMG`, and CI downloads one
   (workflow input `uboot_url`, default `uboot_dhtb.img` from thwonp/base618 v0.1) and writes it for you.

An *empty* `uboot` partition hangs the device, which is why the slot is only created when a real image is supplied.
`ALLOW_NO_UBOOT=1` restores the old image without it (only useful if your eMMC U-Boot already scans the SD card).

## Performance (RetroArch running at a few fps)

A Game Boy / NGP core needs almost no CPU, so single-digit fps means the *renderer or audio* is stalling, not the
core. RetroArch is now launched the way RG OS launches it:

- **Sound card chosen and un-muted per launch** (`/usr/bin/galla-audio-prep`, a port of RG OS's audio setup). It picks the
  first non-HDMI card, uses its lowest playback PCM as `audio_device = "plughw:<card>,<pcm>"`, and switches on the
  output mixer controls by name. Before, RetroArch opened ALSA's `default` device, which does not exist without an
  `asound.conf`; with `audio_sync` on, every frame then waited on a sound card that was missing or muted.
- **RG OS's RetroArch settings** (`retroarch.cfg`): plain GL through KMS with the default swapchain, no integer scaling,
  `threaded_data_runloop_enable`, and no rewind, savestate thumbnails, history or menu widgets.
- **RG OS's launch environment**: `SDL_VIDEODRIVER=dummy` (RetroArch draws through KMS/GL itself), a Mesa shader cache and
  `nice -n -5`. The CPU/GPU governors are still pinned to `performance` while a game runs.

The two other usual causes on this build:

1. **Software GL.** If panfrost is not driving the GPU (no `/dev/dri/renderD*`), Mesa falls back to `swrast`,
   which without LLVM is *softpipe* and takes a few fps at 720x720.
2. **Audio blocking.** If the ALSA route is still not working, audio sync makes every frame wait on the sound card.

After running any game, `ROMS:/galla/retroarch-last.log` holds the GPU render-node check, the audio device that was
chosen (`galla-audio-prep` lines) and RetroArch's `[GL]`/`[KMS]`/`[ALSA]` lines (renderer string, audio errors).
`Renderer: ... softpipe` or `llvmpipe` (or `no render node` at the top) means cause 1; ALSA errors or underruns mean cause 2.

To test without rebuilding, create `ROMS:/galla/retroarch-user.cfg` (appended over `retroarch.cfg`):

```
# cause 2 test: if fps jumps to 60 (silent), audio routing is the problem
audio_enable = "false"
# or keep audio but never wait on it
audio_sync = "false"
```

If the log shows software GL, fixing it means getting the GPU going (the DTB needs the Mali node enabled and
`CONFIG_DRM_PANFROST` is already set), or building Mesa with LLVM for llvmpipe (large, since the whole OS lives in RAM).

### What `retroarch-last.log` now tells you

Each game now also records: the DRM nodes and which kernel driver owns each `/dev/dri/card*`, GPU/display lines from
`dmesg`, and CPU/GPU governors and clocks sampled 8 s into the game. While a game runs, `galla-session` sets the CPU
(and GPU devfreq) governors to `performance` and restores them when you return to the launcher; on a kernel without
cpufreq the log says so.

Reading it:

- `Renderer: ... Mali-G52` / `Panfrost` -> the GPU is in use; look at audio next (below).
- `Renderer: ... softpipe` or `llvmpipe` -> software GL. If a `renderD*` node **is** listed, the kernel side works and
  Mesa is choosing software anyway (it does not know the display driver in `card0`). Create `ROMS:/galla/env.sh` and
  try, one at a time:
  ```
  export MESA_LOADER_DRIVER_OVERRIDE=kmsro
  export MESA_LOADER_DRIVER_OVERRIDE=panfrost
  ```
  (`env.sh` is sourced before RetroArch starts, no rebuild needed.) If there is **no** render node, the problem is
  the kernel/DTB (Mali node, clocks, power domain, regulator), not userspace.
- `[ALSA]` errors / underruns -> use the `audio_enable = "false"` test above.

## Known limits

- Audio needs the AGDSP firmware (included, from your repo's initramfs overlay) and a working mixer state.
  `S40galla-audio` sets `DSP VBC Profile Select`; for the full route, save a working state with
  `alsactl store -f /mnt/ROMS/galla/asound.state` and it is restored on boot.
- RetroArch renders through Mesa panfrost with a software fallback; the Mali userspace path is untested on this
  kernel. The launcher doesn't use it (CPU-rendered into fbdev), so the menu is unaffected. Without vsync on
  fbdev, fast scrolling can tear a little.
- Updates replace only the kernel/OS and DTB; U-Boot and the SPL are still flashed by hand.
- Inputs use the **same layout as RG OS on the RG Rotate**, so the launcher and RetroArch behave alike. RetroArch's joypad
  drivers number a pad's buttons 0, 1, 2... rather than using raw `BTN_*` codes, so `/usr/bin/galla-input-cfg` works the
  numbers out at launch from the pad's real key bitmap and `galla-session` appends the result to the RetroArch config.
  `retroarch.cfg` also carries RG OS's fixed binds as defaults in case no pad is detected. The generated binds and any
  detection message are copied to `ROMS:/galla/retroarch-last.log` after each game.

### Built-in serial pad

The RG Rotate's own buttons are not a kernel input device: a controller reports them over a UART. `galla-serialpad`
(`br2-external/package/galla-serialpad`) reads that UART and re-creates the pad through `/dev/uinput` as `galla-serialpad`
with the same 17 keys as RG OS (`BTN_SOUTH` 304 ... `BTN_DPAD_RIGHT` 547). It always registers all 17, so joydev numbers
them 0-16, which is exactly what the defaults in `retroarch.cfg` expect, and `galla-ui` and `galla-input-cfg` pick it up
like any other pad. `S31galla-serialpad` starts it after the ROMS card is mounted and before the launcher; its log is
included in `ROMS:/galla/retroarch-last.log`.

The kernel needs `CONFIG_INPUT_UINPUT` and `CONFIG_SERIAL_SPRD` (both added to `linux.fragment`), and the device tree must
enable the UART the pad controller sits on.

**The frame layout in `etc/galla/serialpad.conf` is an unverified placeholder** (`AA 55 <mask lo> <mask hi> <xor>` on
`/dev/ttyS1` at 115200). Match it to the real pad without rebuilding:

1. Run `galla-serialpad -c /etc/galla/serialpad.conf --dump` and press buttons: it prints the raw bytes and what it decoded.
2. Put the port, baud, `sync`, `frame_len`, `mask_offset`/`mask_bytes`, `checksum`, `invert` and the `bitN = <button>` map in
   `ROMS:/galla/serialpad.conf` (read after the built-in file) and reboot.

Test the frame parser on a PC with `br2-external/package/galla-serialpad/tests/run.sh`.

### Gamepad driver: linuxraw

Like RG OS, `retroarch.cfg` sets `input_joypad_driver = "linuxraw"` (kernel joydev, `/dev/input/js*`; `CONFIG_INPUT_JOYDEV=y`
is in the kernel fragment). Video is KMS/GL and audio ALSA. Check `retroarch-last.log` after a game for the generated binds.

#### Button map (index = position in the pad's key bitmap)

The pad has D-pad, four face buttons, L1/R1/L2/R2, Select, Start and Menu (L3/R3 are bound only if the pad reports them).
There are no analog sticks. Names are RetroPad names; the launcher uses A = confirm, B = back, X = options.

| Button | evdev | index | RetroPad bind |
|---|---|---|---|
| B (bottom) / A (right) | 304 / 305 | 0 / 1 | `b_btn` / `a_btn` |
| X (top) / Y (left) | 307 / 308 | 2 / 3 | `x_btn` / `y_btn` |
| L1 / R1 | 310 / 311 | 4 / 5 | `l_btn` / `r_btn` |
| L2 / R2 | 312 / 313 | 6 / 7 | `l2_btn` / `r2_btn` |
| Select / Start | 314 / 315 | 8 / 9 | `select_btn` / `start_btn` |
| Menu | 316 | 10 | hotkey enable (hold) |
| L3 / R3 | 317 / 318 | 11 / 12 | `l3_btn` / `r3_btn` (if present) |
| D-pad U/D/L/R | 544-547 | 13-16 | `up/down/left/right_btn` |

If the pad has no L3/R3 the D-pad indices shift down by two (11-14); the script recomputes them.

#### D-pad variants

Not every kernel reports the D-pad as `BTN_DPAD_*` (544-547). `galla-input-cfg` and the launcher handle all three:

| The pad reports the D-pad as | Launcher | RetroArch |
|---|---|---|
| `BTN_DPAD_*` keys 544-547 | key codes | `up/down/left/right_btn` (joydev index) |
| a hat, `ABS_HAT0X/Y` | virtual keys 764-767 (also usable in the first-boot mapper) | `up/down/left/right_axis = "-N"/"+N"`, also for the Menu+D-pad slot hotkeys |
| plain arrow keys (`KEY_UP` 103, `KEY_LEFT` 105, `KEY_RIGHT` 106, `KEY_DOWN` 108) | key codes | joydev never exposes keys below `BTN_MISC`, so the pad is tagged `ID_INPUT_KEY=1` and bound as keyboard arrows |

`retroarch-last.log` shows which case applied: look for `hat axis N` in the first line and `_axis` / `input_player1_up = "up"` lines in the binds.

Hotkeys, all while **holding Menu** (same as RG OS):

| Menu + | Action |
|---|---|
| Start | Exit emulator |
| Select | Open the RetroArch menu |
| R1 / L1 | Save state / Load state |
| D-pad Right / Left | State slot +1 / -1 |
| R2 (hold) | Fast-forward |
| X | Screenshot |
| A | Pause |

To try another joypad driver without rebuilding, put `input_joypad_driver = "sdl2"` (or `"udev"`) in `ROMS:/galla/retroarch-user.cfg`.

## Local build

```bash
wget https://buildroot.org/downloads/buildroot-2025.02.12.tar.xz && tar xf buildroot-*.tar.xz
make -C buildroot-2025.02.12 O=$PWD/out BR2_EXTERNAL=$PWD/br2-external galla_defconfig
make -C buildroot-2025.02.12 O=$PWD/out BR2_EXTERNAL=$PWD/br2-external
UBOOT_IMG=/path/to/uboot_dhtb.img scripts/make-sdcard.sh out/images galla-sdcard.img
scripts/make-update.sh out/images update.tar 0.4      # optional; the version is required: OTA tar for ROMS:/update/
```

## License

GallaOS's own code (the launcher, splash/watchdog, session scripts, Buildroot packages and configuration in this
repository) is released under the [MIT License](LICENSE).


## ROM folders (no fixed layout)

Drop games anywhere under `roms/` - in the root, in a folder, or in folders inside folders. The launcher scans
every level. The system is guessed from a folder named after it (`gba`, `GBA`, ...) and otherwise from the file
extension; files it cannot place (such as a `.zip` in the root) show up under **Unknown**.

Open **Explore Content > Browse Folders** to walk the folders. Press **Select** on a game or folder to get its
options: **Rename**, **System**, **Core** and **Reset**. A system or core set on a folder applies to everything
inside it unless a deeper folder or the game has its own. Choices are saved by path in `ROMS:/galla/overrides`
(tab-separated: path, name, system folder name, core file), so the ROM files are never touched.
