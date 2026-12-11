# ROMs and launcher

## ROMs

Copy games to `ROMS:/roms/` from a PC. Put them in the root, in a folder, or in folders inside folders; every level is scanned.

- **System** is guessed from a folder in the path named after a system (`gba`, `GBA`, ...), otherwise from the file extension. A `.zip` fits every system, so a `.zip` outside a system folder (or any file nobody recognises) lands under **Unknown** until you set a system or core on it.
- A `.bin` next to a `.cue` is treated as a CD track and hidden. Sega CD games: `.cue` (+ `.bin` tracks), `.chd` or `.iso`.
- **Options menu:** press **Select** on a game or folder in the launcher for **Rename**, **System**, **Core** and **Reset**. A system or core set on a folder applies to everything inside it, unless a deeper folder or the game has its own. Setting a system on an item also drops a core inherited from a parent.
- Choices are saved by path in `ROMS:/galla/overrides` (tab-separated: path, name, system, core), so ROM files are never modified. Moving or renaming a file on the card loses its overrides.

## Launcher

Pixel-art SDL2 frontend maintained in the separate [GallaOS Frontend repository](https://github.com/GallaOS/GallaOS-Frontend). The interface is drawn with SDL's software renderer on a logical 240x240 canvas and integer-scaled for the display. It normally presents directly to `/dev/fb0`; if framebuffer access is unavailable, it falls back to an SDL texture. Set `GALLA_UI_VIDEO=sdl` to force that fallback. The pixel font and icon artwork are compiled into the frontend.

| Tile | Opens |
| --- | --- |
| Games | The folders in the root of `ROMS:/roms/`, then any games sitting there. Open a folder to browse into it; B goes up one level |
| Collection | favourites |
| History | recently played |
| Applications | **Core Installer**, **RetroArch** (its own menu, no game loaded; Quit RetroArch returns here), then `ROMS:/galla/apps/*.sh` scripts |
| Information | Activity Tracker, Screenshots, Storage Space, Input Tester, Device Details, BIOS Files, Credits, Reload Frontend, Third Party |
| Configuration | General Settings, Customisation, Connectivity, Bluetooth, Emulators, Power, Storage, Backup, and Check for updates |
| Reboot / Shutdown | confirmation dialog |

Controls: D-pad moves, **A** selects/opens, **B** goes back (up one folder when browsing), **X** toggles favourite, **Select** opens the options menu for the highlighted game or folder. In the rename keyboard: A types, X deletes, Select toggles shift, Start saves, B cancels.

**Configuration pages:**

- **General Settings:** Timezone, Clock format, Battery percentage, Hide empty systems, Game list sort, Brightness, Volume, Screen timeout, Show FPS.
- **Customisation:** Color scheme (Crimson, Orange, Gold, Green, Teal, Blue, Purple, Pink, Mono), Font size, List density, Artwork (Pixelated or Full resolution), Game sort, Shader, and Boot logo (Default or Custom).
- **Connectivity:** Wi-Fi network controls; see [Wi-Fi](customization-and-connectivity.md#wi-fi).
- **Bluetooth:** enable/disable Bluetooth, view paired devices, connect/disconnect, forget devices, and scan/pair new devices.
- **Emulators:** one row per system with the core it runs; see [Core settings](emulation.md#core-settings).
- **Power, Storage, Backup:** these sections are present in the frontend navigation; their actual actions depend on the GallaOS system-side implementation.
- **Check for updates:** see [Updating](getting-started.md#updating).

Optional cover art: put it in `ROMS:/artwork/` using the same path as the ROM, with `.png` (or `.jpg`/`.jpeg`) added after the full ROM file name, extension included. The Customisation > Artwork setting switches between Pixelated (scaled to the launcher's logical canvas) and Full resolution presentation. For example `ROMS:/roms/gb/gigidy/mario.gb` gets `ROMS:/artwork/gb/gigidy/mario.gb.png`. Because the ROM's own extension is kept, `mario.gb`, `mario.nes` and `mario.sfc` in the same folder can each have their own art. It is shown beside the selected game. The older flat `ROMS:/galla/covers/<rom file name without extension>.png` still works as a fallback; games without art get a generated card. Favourites, history, play counts, settings and overrides live in `ROMS:/galla/`.

Font and icon art are maintained in the separate frontend repository. Edit `tools/gen-pixel-assets.py` there and run it to regenerate `src/galla-pixel.h`.
