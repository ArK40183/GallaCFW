# ROMs and launcher

## ROMs

Copy games to `ROMS:/roms/` from a PC. Put them in the root, in a folder, or in folders inside folders; every level is scanned.

- **System** is guessed from a folder in the path named after a system (`gba`, `GBA`, ...), otherwise from the file extension. A `.zip` fits every system, so a `.zip` outside a system folder (or any file nobody recognises) lands under **Unknown** until you set a system or core on it.
- A `.bin` next to a `.cue` is treated as a CD track and hidden. Sega CD games: `.cue` (+ `.bin` tracks), `.chd` or `.iso`.
- **Options menu:** press **Select** on a game or folder in the launcher for **Rename**, **System**, **Core** and **Reset**. A system or core set on a folder applies to everything inside it, unless a deeper folder or the game has its own. Setting a system on an item also drops a core inherited from a parent.
- Choices are saved by path in `ROMS:/galla/overrides` (tab-separated: path, name, system, core), so ROM files are never modified. Moving or renaming a file on the card loses its overrides.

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
