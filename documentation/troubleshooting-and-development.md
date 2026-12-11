# Troubleshooting and development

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

## Frontend source

The SDL2 launcher is maintained separately at https://github.com/GallaOS/GallaOS-Frontend.
The Buildroot `galla-ui` package fetches that repository's `main` branch during every clean
package build, then compiles the launcher as part of the normal GallaOS image build.

## License

GallaOS's own code (launcher, splash/watchdog, session scripts, Buildroot packages and configuration) is released under the [MIT License](LICENSE).


## Frontend source and tests

The launcher source lives in the separate [GallaOS-Frontend repository](https://github.com/GallaOS/GallaOS-Frontend), not in the GallaOS main source tree. The repository contains `src/galla-ui.c`, generated pixel-font/icon headers, host-side SDL mocks and tests under `tests/`, and the pixel-asset generator under `tools/`.

The GallaOS Buildroot `galla-ui` package fetches and compiles the frontend as part of the normal system image build. Frontend-specific behavior should be checked against that repository; system services and device integration remain part of the GallaOS main repository.
