<img src="https://raw.githubusercontent.com/GallaOS/GallaOS/main/distribution/GallaOS/logos/gallaos-logo.png" width=292>

---

GallaOS is a minimal Buildroot-based Linux emulation CFW for the Anbernic RG Rotate (Unisoc UMS512/T618). GallaOS is a community driven project that aims for the best Linux emulation experience possible on the Anbernic RG Rotate while remaining customisable, feature filled and easy to use.

Kernel: [`beebono/linux-mainline-sprd`](https://github.com/beebono/linux-mainline-sprd) (branch `rg-rotate`,
`ums512_defconfig`, DTB `ums512-rg-rotate.dtb`), as used by [`beebono/rg-rotate-linux`](https://github.com/beebono/rg-rotate-linux).

## Features

- **Fast boot:** the whole OS runs from RAM (initramfs inside the kernel `Image`); the boot logo shows as soon as the display driver is up.
- **Zero-setup SD card:** first boot creates a FAT32 `ROMS` partition in the free space. Disks without a `GALLA` partition are never touched, so the internal eMMC is safe.
- **Drop-in ROMs:** put games anywhere under `roms/`, at any depth. No fixed system folders ([ROMs](#roms)).
- **25 systems out of the box:** NES / Famicom Disk System, Super Nintendo, Nintendo 64, Sega Dreamcast, Neo Geo, PC Engine / CD, Atari 2600, PlayStation, Game Boy / Color / Advance, Neo Geo Pocket / Color, Mega Drive, Master System, Game Gear, SG-1000, Sega CD, WonderSwan / Color, PICO-8, Sega Saturn ([Cores](#cores)).
- **Pixel-art launcher:** cover art, favourites, history, play counts, sortable lists, and a per-game/folder options menu ([Launcher](#launcher)).
- **Drop-in shaders:** built-in Off / LCD grid / DMG (Game Boy) screen shaders, and any `.glsl` or `.glslp` you put in `ROMS:/galla/shaders/` shows up in the shader list automatically ([Shaders](#shaders)).
- **BIOS checks:** the launcher names the BIOS file a system needs instead of failing silently ([BIOS files](#bios-files)).
- **On-device settings:** timezone, clock format, battery percentage, hide empty systems, sort, brightness, volume, screen timeout, show FPS; colour scheme, font size, list density, shader and boot logo; Wi-Fi; and the core each system uses, with that core's own settings ([Configuration](#launcher)). Left/Right nudge a value by one, A cycles or toggles it.
- **Core Installer and per-core settings:** install alternative cores over Wi-Fi (or from the SD card), pick the default core per system, and tune every core (built-in or installed) from the launcher ([Core Installer](#core-installer), [Core settings](#core-settings)).
- **Safe updates without reflashing:** **Configuration > Check for updates** downloads the latest release over Wi-Fi, or drop `update.tar` into `ROMS:/update/` and reboot ([Updating](#updating)).
- **Hackable from a PC:** boot logo, `retroarch-user.cfg`, `env.sh`, launcher scripts in `galla/apps`, and a `retroarch-last.log` that explains slow games.

## How it boots

1. The kernel boots with the OS as an initramfs embedded in `Image`.
2. `/etc/inittab` starts `galla-display` (paints the boot logo once `/dev/fb0` exists) and `galla-watchdog`.
3. `S30galla-roms` finds the SD card (the disk whose GPT has a partition named `GALLA`). On first boot it creates and formats a `ROMS` partition (FAT32) and these folders:
   ```
   ROMS:/roms                      (your games, any layout)
   ROMS:/artwork                   (cover art: same layout as roms/, <rom name>.png)
   ROMS:/bios                      (BIOS / boot ROMs)
   ROMS:/galla/{saves,states,covers,apps}
   ```
   Later boots just mount it.
4. `S35galla-update` applies `ROMS:/update/update.tar` if present, then reboots.
5. `galla-session` runs the launcher `galla-ui`. Picking a game starts RetroArch with that game's core; **Menu + Select** returns to the launcher.

## ROMs

Copy games to `ROMS:/roms/` from a PC. Put them in the root, in a folder, or in folders inside folders; every level is scanned.

- **System** is guessed from a folder in the path named after a system (`gba`, `GBA`, ...), otherwise from the file extension. A `.zip` fits every system, so a `.zip` outside a system folder (or any file nobody recognises) lands under **Unknown** until you set a system or core on it.
- A `.bin` next to a `.cue` is treated as a CD track and hidden. Sega CD games: `.cue` (+ `.bin` tracks), `.chd` or `.iso`.
- **Options menu:** press **Select** on a game or folder in the launcher for **Rename**, **System**, **Core** and **Reset**. A system or core set on a folder applies to everything inside it, unless a deeper folder or the game has its own. Setting a system on an item also drops a core inherited from a parent.
- Choices are saved by path in `ROMS:/galla/overrides` (tab-separated: path, name, system, core), so ROM files are never modified. Moving or renaming a file on the card loses its overrides.

## Cores

Libretro cores are in `br2-external/package/emulators/libretro/galla-core-<name>/`, listed in `package/emulators/libretro/galla-cores/Config.in`; shared build macros are in `br2-external/external.mk`.

| System | Extensions | Core | Package |
| --- | --- | --- | --- |
| Neo Geo Pocket (Color) | `.ngp` `.ngc` `.ngpc` `.npc` | `mednafen_ngp_libretro.so` | `galla-core-ngp` |
| NES / Famicom, Famicom Disk System | `.nes` `.unf` `.unif` `.fds` `.qd` | `fceumm_libretro.so` | `galla-core-fceumm` |
| Super Nintendo | `.sfc` `.smc` `.swc` `.fig` | `snes9x_libretro.so` | `galla-core-snes9x` |
| PC Engine / TurboGrafx-16, PC Engine CD | `.pce` `.sgx` `.cue` `.chd` | `mednafen_pce_fast_libretro.so` | `galla-core-pce` |
| Atari 2600 | `.a26` `.bin` | `stella2014_libretro.so` | `galla-core-stella` |
| PICO-8 (FAKE-08) | `.p8` `.png` | `fake08_libretro.so` | `galla-core-fake08` |
| PlayStation | `.cue` `.chd` `.pbp` `.iso` `.m3u` | `pcsx_rearmed_libretro.so` | `galla-core-pcsx-rearmed` |
| Sega Saturn | `.cue` `.chd` `.iso` `.ccd` `.mds` `.bin` `.m3u` `.zip` | `yabause_libretro.so` | `galla-core-yabause` |
| Nintendo 64 | `.z64` `.n64` `.v64` `.zip` | `mupen64plus_next_libretro.so` | `galla-core-mupen64plus-next` |
| Sega Dreamcast | `.gdi` `.cdi` `.chd` `.cue` `.m3u` | `flycast_libretro.so` | `galla-core-flycast` |
| Neo Geo AES / MVS | `.neo` | `geolith_libretro.so` | `galla-core-geolith` |
| Game Boy / Color | `.gb` `.gbc` | `gambatte_libretro.so` | `galla-core-gambatte` |
| Game Boy Advance | `.gba` | `mgba_libretro.so` | `galla-core-mgba` |
| Mega Drive, Master System, Game Gear, SG-1000, Sega CD | `.md` `.gen` `.smd` `.bin` `.sms` `.gg` `.sg` `.cue` `.chd` `.iso` | `genesis_plus_gx_libretro.so` | `galla-core-genesis-plus-gx` |
| WonderSwan / Color | `.ws` `.pc2` `.wsc` | `mednafen_wswan_libretro.so` | `galla-core-wswan` |

`board/rg-rotate/runtime-config/cores.conf` is the single map the launcher and `galla-session` read, one system per line:
`system folder name | menu name | tag | core | extensions`. The folder name is what the launcher matches against folders in a path.
To add a system: copy a `galla-core-*` directory, source its `Config.in` from `galla-cores/Config.in`, set `BR2_PACKAGE_GALLA_CORE_<NAME>=y` in `galla_defconfig`, and add a line to `cores.conf`.

The Core choice in the options menu lists every core named in `cores.conf`, whatever the system.
Core source revisions are pinned in each `galla-core-*.mk`; bump the revision there to update a core. Yabause is software-rendered and Saturn performance varies substantially by game and device. PICO-8 cartridges go in `ROMS:/roms/pico8/` (or any folder named `pico8`); FAKE-08 supports `.p8` and cartridge `.png` files. FAKE-08 is a compatibility implementation, not the official PICO-8 runtime.
Nintendo 64 uses Mupen64Plus-Next (GLideN64, GLES3 build, aarch64 dynarec); performance varies by game. The pad has no analog sticks, so for N64 cores the D-pad also drives the left stick; the C buttons default to the right stick and can be remapped in RetroArch's Quick Menu > Controls. Core options are written once to `ROMS:/galla/n64-core-options.cfg` (edit from a PC; delete to restore the defaults). ParaLLEl N64 is offered in the Core Installer as an alternative; it must be a GLES (or GL-free) aarch64 build to load.
Sega Dreamcast uses Flycast (upstream release, built with CMake `LIBRETRO=ON`, GLES 3 renderer, arm64 dynarec, no Vulkan). Put games in `ROMS:/roms/dreamcast/` (or any folder named `dreamcast`); `.gdi` and `.cdi` are recognised anywhere, while `.chd` / `.cue` need the folder because other CD systems share them. The `.bin` / `.raw` tracks next to a `.gdi` are hidden. As on N64 the D-pad also drives the left stick. Core options (640x480, threaded rendering, automatic frame skip, audio DSP off) are written once to `ROMS:/galla/dreamcast-core-options.cfg`. Naomi / Atomiswave arcade sets are not set up as a system.
Neo Geo uses Geolith, which loads `.neo` files (one file per game, converted from MAME sets with the tools in the Geolith project), not MAME `.zip` sets; put them in `ROMS:/roms/neogeo/` (`.neo` is recognised anywhere). It needs `neogeo.zip` in `ROMS:/bios/`. Core options (MVS hardware) are written once to `ROMS:/galla/neogeo-core-options.cfg`; set `geolith_system_type` to `aes` or `uni` from a PC. Neo Geo CD discs (`.cue` / `.chd`) work if you set the Geolith core on them in the options menu and add `neocd.zip` / `neocdz.zip` to `bios`. FinalBurn Neo is offered in the Core Installer for `.zip` sets.


### Sega / Nintendo Triforce (standalone Dolphin)

Triforce arcade games run in standalone **Dolphin** (mainline 2609b, which carries crediar's Triforce support and switches to Triforce mode by itself when it detects a Triforce game). Only Triforce is set up: there is no GameCube or Wii system.

- Package `galla-dolphin` builds Dolphin's Qt frontend for GLES (no Vulkan) and runs it in batch mode inside `cage`, a one-window Wayland compositor on DRM, because Dolphin has no KMS/GBM window system of its own.
- Dolphin, cage, Qt and their libraries are **not** in the initramfs. `board/rg-rotate/offload-dolphin.sh` packs them into `dolphin.sqfs`; `make-sdcard.sh` stages it for first-boot migration into `ROMS:/galla/dolphin.sqfs`; updates also install it there. `galla-triforce` loop-mounts it at `/opt/dolphin`.
- Games go in `ROMS:/roms/triforce/` (the folder name is required: `.iso` is shared with other systems). Use one **decrypted `.iso` per game**, not MAME archives. No BIOS is needed.
- Everything Dolphin saves lives in `ROMS:/galla/dolphin/`. First-run `Config/Dolphin.ini` and `Config/GFX.ini` are written once (ARM64 JIT, OpenGL as GLES, native resolution, ALSA); edit them from a PC. Delete them to get the defaults back.
- **Pad mapping:** do it once in *Applications > Dolphin Setup* (Dolphin's full window; needs a touchscreen, mouse or keyboard). The pad shows up to Dolphin as the evdev device `galla-serialpad`. Map the Triforce controls (Coin, Service, Test) in Dolphin's controller settings.
- **Menu + Select** quits the game (`galla-quitwatch`). The log of the last run is `ROMS:/galla/triforce-last.log`.
- The Mali-G52 and two Cortex-A75 cores are well below what Dolphin is normally run on: expect to tune `GFX.ini` per game, and some games may not reach full speed.

### Sega Model 1 / 2 / 3 (standalone Keisho)

Sega Model 1, 2 and 3 arcade games run in standalone **[Keisho](https://github.com/Keisho-Emu/Keisho)** (pinned to v0.9.64 in `package/emulators/standalone/galla-keisho`).

- Keisho draws through SDL3's KMS/DRM backend, so it needs no compositor. It is built with the software and OpenGL ES 3.1 renderers (no Vulkan: Panfrost has none) and stays in the initramfs; its data folder is `/usr/share/keisho`.
- **Software renderer is the default** (the Mali-G52 only has GLES, and Keisho's README recommends software without a strong GPU). Change it in Keisho's menu, or with `--graphics-backend` in `ROMS:/galla/keisho-args`.
- Games are MAME-style `.zip` sets in `ROMS:/roms/model1/`, `model2/` and `model3/`. Keisho identifies them by CRC32, so one launcher script (`galla-keisho`) serves all three. Parent sets and BIOS zips go in the same folder as the game. Model 1 and 3 fall back to the Model 2 folder when theirs is empty.
- Everything Keisho saves (`keisho.ini`, NVRAM, save states, screenshots, textures) is in `ROMS:/galla/keisho/`. The log of the last run is `ROMS:/galla/keisho-last.log`.
- `galla-keisho` pins Keisho to the two fast Cortex-A75 cores (its speed depends on one fast core) and sets the performance governor for the game.
- **Menu + Select** quits the game (`galla-quitwatch`); Keisho's own Guide (= Menu) + Start also quits. **Menu + A** opens Keisho's settings. *Applications > Keisho Setup* opens its game picker and settings with no game loaded.
- Optional files in `ROMS:/galla/`: `keisho-args` (extra command-line options), `sdl-gamecontrollerdb.txt` (extra gamepad mappings), `env.sh`.

### Keeping the kernel Image small

The whole OS is an initramfs inside the kernel `Image`, and U-Boot loads that entire `Image` into RAM. **Every libretro core is moved out of the initramfs at build time** (`board/rg-rotate/offload-cores.sh`, a Buildroot finalize hook); no cores are embedded in the kernel `Image`. All cores are shipped on the writable `ROMS` partition under `ROMS:/galla/cores/`. RetroArch itself and its emulator configuration catalogs (`retroarch.cfg`, `cores.conf`, `coreopts.conf`) are also offloaded into `ROMS:/galla/runtime/` and `ROMS:/galla/config/`; only a runtime symlink remains at `/usr/bin/retroarch` after ROMS mounts.

- `scripts/make-sdcard.sh` stages them temporarily in the boot image; first boot migrates them into `ROMS:/galla/cores/`.
- `scripts/make-update.sh` puts them in `update.tar` as `cores.tar`; the on-device updater installs them directly into `ROMS:/galla/cores/`, checking ROMS free space before writing.
- At boot `S30galla-roms` mounts the boot partition temporarily read-write, migrates the staged assets into `ROMS:/galla/`, removes the staging copy, then remounts the boot partition read-only. `galla-coreinst` and the launcher load every offloaded core from `ROMS:/galla/cores`.

So adding a core needs no extra step: add its package and `cores.conf` line as described above and it lands in `ROMS:/galla/cores` automatically. `builtin-cores.txt` is intentionally empty; do not add core names there unless you explicitly want a core embedded in the kernel. After removing a core package, delete `out/images/galla/cores/` so the stale file is not shipped. `make-sdcard.sh` prints the `Image` size on every build.

### Core Installer

Each configured system ships with one built-in core. **Applications > Core Installer** automatically lists that core for every system in `board/rg-rotate/runtime-config/cores.conf`, plus the alternatives in `package/galla/galla-coreinst/src/corelist.conf` (`system folder | core file | name`). Keep alternative entries limited to system folders present in `cores.conf`; the core-installer test checks that all configured systems appear and that there are no orphan catalog entries. With Wi-Fi connected, select **Get** on a missing core to download it from the Libretro aarch64 buildbot. Offline, copy the core to `ROMS:/cores/`:

1. Copy `<core>_libretro.so` or its buildbot zip from a PC into `ROMS:/cores/` (`https://buildbot.libretro.com/nightly/linux/aarch64/latest/`). It must be a 64-bit ARM Linux build.
2. Open the installer. The row says **Ready**; **A** installs it into `ROMS:/galla/cores/` (it survives OS updates).
3. **A** on an installed row makes it that system's default (`ROMS:/galla/core-defaults`); **A** on the built-in row switches back. **X** removes an installed core.

Installed cores also appear in the **Core** choice of a game's or folder's options menu. The work is done by the `galla-coreinst` package (`/usr/bin/galla-coreinst`, a shell tool the launcher and `galla-session` both call; test: `package/galla/galla-coreinst/tests/coreinst-test.sh`). Zip install needs BusyBox `unzip`; copy the `.so` out of the zip if that is missing. BIOS needs are per system, not per core (see below).

### Core settings

**Configuration > Emulators** lists every system with the core it runs now.

- **Left / Right** switch a system among its installed cores (the built-in one plus anything from the Core Installer). This is the same choice as **A** on a core in the Core Installer and is stored in `ROMS:/galla/core-defaults`.
- **A** opens the settings of that core. Each setting starts at **Default** (nothing stored, so the GallaOS profile in `galla-session` applies); Left/Right step through the values, **X** resets the whole page to Default.
- Choices are saved per core in `ROMS:/galla/core-options/<core>.cfg` as `key = "value"` lines, so they apply to every system and game that uses that core. At launch `galla-session` merges the file over the core's option file (a copy in `/run/galla`, the profile files on the card are never edited), and a choice always wins.
- A system whose core has no catalog entry shows "has no settings here"; use RetroArch's own menu (**Applications > RetroArch**). Triforce runs in Dolphin and has no page here.

The catalog is `board/rg-rotate/runtime-config/coreopts.conf`, one setting per line: `core file | libretro option key | menu label | allowed values` (values separated by commas, so none may contain a comma; at most 12 values and 24 settings per core). It covers every core in `cores.conf` and every alternative in `corelist.conf`, except FAKE-08 and Retro8, which have no options. Keys a core does not know are ignored by the core. To add a setting, add a line with the exact key and value strings the core uses. The core-installer test fails when a core has no catalog entry, so adding a core means adding its settings too.

### BIOS files

GallaOS ships no BIOS. Copy yours into `ROMS:/bios/` (RetroArch's system directory; names are case-insensitive). `etc/galla/bios.conf` lists what each system uses (`system | file | need | description`); add a line there to support another BIOS.

| System | File(s) | Need |
| --- | --- | --- |
| Sega CD | `bios_CD_U.bin`, `bios_CD_E.bin`, `bios_CD_J.bin` | **required**: one, matching your games' region |
| Mega Drive | `bios_MD.bin` | optional |
| Master System | `bios_U.sms`, `bios_E.sms`, `bios_J.sms` | optional |
| Game Gear | `bios.gg` | optional |
| Game Boy / Color | `gb_bios.bin`, `gbc_bios.bin` | optional |
| Game Boy Advance | `gba_bios.bin` | optional (a built-in replacement is used) |
| Famicom Disk System | `disksys.rom` | **required** for `.fds` games |
| PlayStation | `scph5501.bin`, `scph5500.bin`, `scph5502.bin` | optional (a built-in replacement is used, but a real BIOS is more compatible) |
| Sega Saturn | `saturn_bios.bin` | optional (recommended; improves compatibility) |
| Sega Dreamcast | `dc/dc_boot.bin`, `dc/dc_flash.bin` (in a `dc` subfolder) | optional (Flycast's built-in HLE BIOS is used; a real one is more compatible) |
| Neo Geo | `neogeo.zip` (`aes.zip` only if you switch Geolith to AES) | **required** |
| PC Engine CD | `syscard3.pce` | **required** (other System Card versions work if you name the file this) |

Without a required BIOS the launcher shows a "BIOS file needed" box. **Information > BIOS Files** lists every file as `OK`, `Missing` or `Optional`. Optional boot ROMs are used only if the core's own option for them is on.

## Launcher

Pixel-art, MustardOS-style frontend in red and black (SDL2 software renderer, drawn to the framebuffer, gamepad read from evdev). It is drawn on a fixed 240x240 canvas and integer-scaled (3x on the Rotate's 720x720 screen). Font and icons are compiled in. `GALLA_UI_VIDEO=sdl` forces the SDL texture fallback.

| Tile | Opens |
| --- | --- |
| Games | The folders in the root of `ROMS:/roms/`, then any games sitting there. Open a folder to browse into it; B goes up one level |
| Collection | favourites |
| History | recently played |
| Applications | **Core Installer**, **RetroArch** (its own menu, no game loaded; Quit RetroArch returns here), then `ROMS:/galla/apps/*.sh` scripts |
| Information | Activity Tracker, Screenshots, Storage Space, Input Tester, Device Details, BIOS Files, Credits, Reload Frontend, Third Party |
| Configuration | General Settings, Customisation, Connectivity (Wi-Fi), Emulators, and Check for updates. Power, Storage and Backup are placeholders ("coming soon") |
| Reboot / Shutdown | confirmation dialog |

Controls: D-pad moves, **A** selects/opens, **B** goes back (up one folder when browsing), **X** toggles favourite, **Select** opens the options menu for the highlighted game or folder. In the rename keyboard: A types, X deletes, Select toggles shift, Start saves, B cancels.

**Configuration pages:**

- **General Settings:** Timezone, Clock format, Battery percentage, Hide empty systems, Game list sort, Brightness, Volume, Screen timeout, Show FPS.
- **Customisation:** Color scheme (Crimson, Orange, Gold, Green, Teal, Blue, Purple, Pink, Mono), Font size, List density, Game sort, [Shader](#shaders) and Boot logo (Default or Custom, see [Boot logo](#boot-logo)).
- **Connectivity:** Wi-Fi, see [Wi-Fi](#wi-fi).
- **Emulators:** one row per system with the core it runs, see [Core settings](#core-settings).
- **Check for updates:** see [Updating](#updating).

Optional cover art: put it in `ROMS:/artwork/` using the same path as the ROM, with `.png` (or `.jpg`/`.jpeg`) added after the full ROM file name, extension included. For example `ROMS:/roms/gb/gigidy/mario.gb` gets `ROMS:/artwork/gb/gigidy/mario.gb.png`. Because the ROM's own extension is kept, `mario.gb`, `mario.nes` and `mario.sfc` in the same folder can each have their own art. It is shown beside the selected game. The older flat `ROMS:/galla/covers/<rom file name without extension>.png` still works as a fallback; games without art get a generated card. Favourites, history, play counts, settings and overrides live in `ROMS:/galla/`.

Font and icon art: edit `br2-external/package/galla/galla-ui/tools/gen-pixel-assets.py`, then run it to rewrite `src/galla-pixel.h`.

## Updating

Every CI build publishes `update.tar` (`scripts/make-update.sh` makes it locally). It replaces the kernel + OS (`Image`) and DTB on the `GALLA` partition. Two ways to apply it:

- **Over Wi-Fi:** connect in **Configuration > Connectivity**, then pick **Configuration > Check for updates**. The launcher asks GitHub for the newest release (prereleases are included and marked) and offers it if it is newer than the running build. Accepting downloads `update.tar` to `ROMS:/update/`, checks that it holds the expected files, and reboots into the update. This is done by `/usr/bin/galla-update` (`check` / `install`).
- **From a PC:** copy `update.tar` to `ROMS:/update/update.tar` and reboot.

Either way, a progress bar shows under the logo on the next boot, then the device reboots itself.

The tar holds `Image`, `ums512-rg-rotate.dtb`, `VERSION` and `SHA256SUMS`. `S35galla-update` rejects anything else, verifies checksums, needs enough free space and a battery of 25%+ (or charging), and swaps files in atomically. A rejected tar becomes `update.tar.failed`; the reason is in `ROMS:/update/update.log`. U-Boot, the SPL and ROMS are never touched. The running build is shown under Information > Device Details.

## Shaders

Pick one under **Configuration > Customisation > Shader** (Left/Right or A), or cycle them from the in-game menu. Built in: Off, LCD grid and DMG (Game Boy).

Shaders are found automatically, with nothing to register:

- **On the SD card:** drop a `.glsl` (single pass) or a `.glslp` preset, plus any files it uses, into `ROMS:/galla/shaders/`. A bare `.glsl` gets a single-pass preset generated for it. A card shader with the same name as a built-in one replaces it.
- **In the source tree:** put the same files in `br2-external/board/rg-rotate/overlay/usr/share/galla/shaders/`.

The menu name is the file name (`my-shader.glsl` shows as "My shader"). To set a nicer one, put `// galla-name: My Shader` in the first lines of the `.glsl`. Shaders must be GLSL ES 1.00 (see `lcd-grid.glsl` for the layout). At game start `galla-session` copies both folders into `/run/galla/shaders`, which RetroArch cycles through.

## Boot logo

`galla-display` draws the default logo (the launcher's red/black gradient with **GALLA**). To use your own, add a binary PPM (`P6`, 8-bit, ideally 240x240 or 720x720, under ~1.7 MB) at `br2-external/board/rg-rotate/overlay/usr/share/galla/bootlogo.ppm`. Keep the bottom edge free for the update progress bar. Preview the default with `br2-external/package/galla/galla-display/tests/preview.sh <outdir>`.

## Build

Push to `main`, open a PR, or run **Actions > Build GallaOS** (enter a GallaOS version such as `0.4`; the kernel repo/ref are optional inputs). Push a tag like `v0.1` to publish a release. The workflow fails with `Buildroot did not accept: <option>` if `galla_defconfig` contains an option the Buildroot version doesn't know.

Artifacts: `Image`, `ums512-rg-rotate.dtb`, `rootfs.cpio.gz`, `galla-sdcard.img.gz`, `update.tar`, `SHA256SUMS`. Builds are stamped `<version>-<date>-<commit>` into `/etc/galla-release`.

Native Linux / WSL build (Ubuntu or Debian recommended):

```bash
sudo apt-get update
sudo apt-get install -y build-essential bc bison flex libssl-dev libelf-dev \
  libncurses-dev cpio unzip rsync file wget curl git python3 perl \
  mtools dosfstools fdisk device-tree-compiler

# From the repository root; the first build downloads Buildroot and can take
# a while. Subsequent builds reuse ./dl, ./out and the compiler cache.
GALLA_VERSION=0.4 JOBS="$(nproc)" ./build.sh
```

`build.sh` follows the same Buildroot configuration, kernel repository/ref,
release stamping, checks and artifact assembly as the GitHub Actions workflow.
It downloads the default RG Rotate DHTB U-Boot automatically. To use a local
image or override build inputs:

```bash
UBOOT_IMG=/path/to/uboot_dhtb.img GALLA_VERSION=0.5 ./build.sh
KERNEL_REPO=https://example.com/linux.git KERNEL_REF=my-branch ./build.sh
./build.sh --help
```

The finished files are written to `artifacts/` (`galla-sdcard.img.gz`,
`update.tar`, kernel, DTB, initramfs and `SHA256SUMS`). The build requires
several GB of free disk space; allow substantially more for Buildroot downloads,
intermediate objects and the compiler cache. WSL2 is supported; build inside
the Linux filesystem (for example `~/src/GallaOS`), not under `/mnt/c`, for
better filesystem performance. Do not run the build with `sudo`.

## Boot it

```bash
gunzip galla-sdcard.img.gz
sudo dd if=galla-sdcard.img of=/dev/sdX bs=4M conv=fsync status=progress
```

GPT layout: p1 = 16 MiB raw `uboot` slot, p2 = 256 MiB FAT32 `GALLA` (bootable: `/Image`, DTB, `/extlinux/extlinux.conf`); `ROMS` is created in the free space on first boot. **U-Boot scans `mmc 1:2`, so `GALLA` must stay partition 2.**

The stock SPL never boots from the SD card, so you need a custom SPL on the eMMC (one-time, e.g. beebono's SPL flasher or GammaOS Nano 1.4+) and a `uboot` partition on the card. `make-sdcard.sh` refuses to build without `UBOOT_IMG` (CI downloads one via the `uboot_url` input). An empty `uboot` partition hangs the device. `ALLOW_NO_UBOOT=1` skips it, only useful if your eMMC U-Boot already scans the SD card.

## Performance and logs

If RetroArch runs at a few fps, the renderer or audio is stalling, not the core. It is launched like RG OS does: a sound card is picked and un-muted per launch (`galla-audio-prep`), plain GL through KMS, `nice -n -5`, and CPU/GPU governors pinned to `performance` while a game runs.

After every game, `ROMS:/galla/retroarch-last.log` holds the DRM nodes, GPU/display `dmesg` lines, governors and clocks 8 s in, the chosen audio device, the generated input binds and RetroArch's `[GL]`/`[KMS]`/`[ALSA]` lines.

- `Renderer: ... softpipe`/`llvmpipe`, or `no render node`: software GL. With no render node the kernel/DTB is at fault (Mali node, clocks, power). With a node, create `ROMS:/galla/env.sh` and try `export MESA_LOADER_DRIVER_OVERRIDE=kmsro`, then `panfrost`.
- `[ALSA]` errors or underruns: test with `audio_enable = "false"` (or `audio_sync = "false"`) in `ROMS:/galla/retroarch-user.cfg`, which is appended over `retroarch.cfg`.

Other per-device files in `ROMS:/galla/`: `env.sh`, `retroarch-user.cfg` (e.g. `input_joypad_driver = "sdl2"`), `serialpad.conf`, `asound.state`.

## Input

Inputs match RG OS on the RG Rotate. `galla-input-cfg` works out RetroArch's joypad button numbers at launch from the pad's real key bitmap (driver `linuxraw`, kernel joydev) and `galla-session` appends them to the config. It handles D-pads reported as `BTN_DPAD_*`, as a hat (`ABS_HAT0X/Y`) or as arrow keys.

The Rotate's buttons arrive over a UART, so `galla-serialpad` (`br2-external/package/drivers/galla-serialpad`, started by `S31galla-serialpad`) recreates the pad through `/dev/uinput` with RG OS's 17 keys. The kernel needs `CONFIG_INPUT_UINPUT` and `CONFIG_SERIAL_SPRD` (in `linux.fragment`) and the DT must enable the pad's UART.

**The frame layout in `etc/galla/serialpad.conf` is an unverified placeholder** (`AA 55 <mask lo> <mask hi> <xor>` on `/dev/ttyS1`, 115200). To match the real pad: run `galla-serialpad -c /etc/galla/serialpad.conf --dump`, press buttons, then put the corrected settings in `ROMS:/galla/serialpad.conf` and reboot. Test the parser on a PC with `br2-external/package/drivers/galla-serialpad/tests/run.sh`.

## In-game menu

**Tap Menu** during a game (press and release it on its own) to pause and slide a menu in from the left edge: **Resume**, **Restart**, **Shader**, **Quit**. D-pad Up/Down moves (hold to scroll), **A** or **Start** picks, **B** or **Menu** again resumes. A, Start and B act when you let go of them, so the game never sees the press that resumed it. The panel shows the same cleaned-up game name as the launcher (no `(USA)`/`[!]` tags). **Shader** switches to the next shader and keeps the menu up so you can see the change behind it. Quit ends the game and returns to the launcher.

The daemon rescans for pads every few seconds, so the built-in pad is picked up even if a USB pad was already connected. It is a small daemon, `galla-gamemenu` (`package/galla/galla-gamemenu/src/galla-gamemenu.c`, started by `S33galla-gamemenu`). RetroArch here has no networking, so it is driven through the same stdin FIFO as the volume keys: `PAUSE_TOGGLE`, `RESET`, `SHADER_NEXT`, `QUIT`. The panel is a RetroArch image overlay with one screen per highlighted entry plus a hidden one, and RetroArch can only step to the *next* overlay, so moving the highlight up steps round the ring (a brief flicker of the other screens). It is not artwork: `galla-gamemenu --render <dir> [title]` draws it from the item table in `galla-gamemenu.c` (panel, game title, rows, selection bar, hint footer, in the launcher's pixel font) and `galla-session` runs that before every game. To change an entry, edit `ITEMS` and `menu_pick`; the screen count and navigation follow. Logic test: `package/galla/galla-gamemenu/tests/gamemenu-test.sh`.

Holding Menu with another button still gives the hotkeys below, so Menu+Start, Menu+Select and the rest behave as before. To turn the panel off, add `input_overlay_enable = "false"` to `ROMS:/galla/retroarch-user.cfg`.

Hotkeys while **holding Menu**: Start exit, Select RetroArch menu, R1/L1 save/load state, D-pad Right/Left state slot +1/-1, R2 fast-forward, X screenshot, A pause.

## Known limits

- Audio needs the AGDSP firmware (included) and a working mixer state. Save a working one with `alsactl store -f /mnt/ROMS/galla/asound.state`; it is restored on boot.
- RetroArch uses Mesa panfrost with a software fallback; the Mali path is untested on this kernel. The menu is CPU-rendered and unaffected, though fast scrolling can tear without vsync.
- Updates replace only the kernel/OS and DTB; U-Boot and the SPL are flashed by hand.
- `galla-ui/tests/run.sh` (PC screenshots of every screen) currently fails to build because its SDL stand-in lacks some newer calls.

## License

GallaOS's own code (launcher, splash/watchdog, session scripts, Buildroot packages and configuration) is released under the [MIT License](LICENSE).

## Wi-Fi

**Configuration > Connectivity** has the Wi-Fi controls: **Wi-Fi** (on/off, remembered across boots), **Network** and **IP address** (live status), **Join network** (scans, pick a network with A, type the password on the on-screen keyboard; X rescans) and **Forget network**. Open networks join without a password. In the password keyboard Select = shift, **Y = symbols page**, X = delete, Start = join.

It is a thin layer over `wpa_supplicant` + `udhcpc`, driven by `/usr/bin/galla-wifi` (`status|on|off|scan|connect|forget`) and started at boot by `S36galla-wifi`. The saved network and the on/off flag live on the card in `ROMS:/galla/wpa_supplicant.conf` and `ROMS:/galla/wifi`. The interface is assumed to be `wlan0`; it needs the Unisoc WCN Wi-Fi driver from the kernel tree plus the firmware already in the overlay (`wcnmodem.bin`, `sprd/wifi_board_config*.ini`). If the driver does not create `wlan0` the page shows "No chip found".

### Bluetooth

Configuration > Bluetooth has an on/off switch, the connected device, **Paired devices** (A connects / disconnects, X forgets) and **Add device** (scans for a few seconds, A pairs; no PIN, so game pads, most keyboards and mice). It is a thin layer over BlueZ, driven by `/usr/bin/galla-bluetooth` (`status|on|off|boot|restore|save|scan|list|pair|connect|disconnect|forget`) and started at boot by `S37galla-bluetooth`. The on/off flag is `ROMS:/galla/bluetooth` and the pairings are kept in `ROMS:/galla/bluetooth.tar` (FAT cannot hold BlueZ's `AA:BB:...` folder names). The kernel tree's Unisoc WCN Bluetooth driver must register `hci0`; if the chip is a UART instead, put the `hciattach` arguments in `ROMS:/galla/bt-hciattach`. With no adapter the page shows "No adapter found".


### Runtime payload offloading

RetroArch and the emulator configuration catalogs are not embedded in the kernel initramfs. The Buildroot finalize hook `board/rg-rotate/offload-runtime.sh` moves the RetroArch executable and stages `retroarch.cfg`, `cores.conf`, and `coreopts.conf` from `board/rg-rotate/runtime-config/` into `output/images/galla/runtime/`. These runtime-only files are deliberately outside the rootfs overlay, so they are never copied into the initramfs. `make-sdcard.sh` stages this payload on the GALLA boot partition for first boot; `S30galla-roms` migrates it to `ROMS:/galla/runtime/` and `ROMS:/galla/config/`, then creates `/usr/bin/retroarch` as a symlink to the ROMS copy. The UI and core installer read the configuration catalogs directly from ROMS. Updates carry the same files in `runtime.tar`. Shared runtime libraries remain in the base system so RetroArch can start reliably and other system tools retain their dependencies.

## Frontend source

The SDL2 launcher is maintained separately at https://github.com/GallaOS/GallaOS-Frontend.
The Buildroot `galla-ui` package fetches that repository's `main` branch during every clean
package build, then compiles the launcher as part of the normal GallaOS image build.
