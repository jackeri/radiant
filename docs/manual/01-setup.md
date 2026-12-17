# Setup

## Install and start

How to build the editor is described in the file `COMPILING` in the source. The result is the folder `build/install/`:
start `Radiant.app` on a Mac, `radiant-imgui` on Linux or `radiant-imgui.exe` on Windows. The folders beside it
(`modules`, `plugins`, `gamepacks`, `bitmaps`) belong to the editor, so move the folder as a whole.

A *game pack* tells the editor about a game: its entities, its compile commands and where its files are. The one for
Wolfenstein: Enemy Territory and ET: Legacy is **ETPack**.

## The first start

The editor asks which game to use, then for its folder. On a Mac it suggests `/Applications/ETLegacy`, if the game is
there. Everything can be changed later in **Edit > Preferences** (**P**), under **Game > Paths**:

| Setting | What to enter |
|---|---|
| **Engine Path** | The folder of the game, with `etmain` in it. |
| **Home Path** | Empty: the editor finds the folder in which the game keeps its own files. Fill it in to keep your maps somewhere else. |
| **Extra Resource Path** | Up to five more folders with textures, shaders and models. Enter the `ETPack` folder of the game pack here: it has the pictures of the tool textures, such as *caulk*. |

Without a setting, the home path of ET: Legacy is

- `~/Library/Application Support/etlegacy` on a Mac,
- `~/.etlegacy` on Linux,
- `Documents/ETLegacy` on Windows.

### Where files are looked for

The editor and the compiler look in `etmain` of every path, for loose files and in the `.pk3` archives. The original
`pak0.pk3` of the game has to be in one of them, or there are hardly any textures.

Save your maps in `etmain/maps` of the home path. The game finds them there without further work.

## The map compiler

The Build menu runs *q3map2*. A build of the editor can include it; if not, enter its file in
**Preferences > Settings > Build > Map Compiler**. [Compiling](10-compiling.md) describes the rest.

## Open a map

- **File > Open...** (**Ctrl+O**), or one of the recent maps at the end of the File menu
- Drop a `.map` file on the window
- On a Mac, open it from the Finder or drop it on the Dock icon
- Start the editor with the map's file name behind it

The last map is opened at the start, unless you switch that off in the [preferences](11-preferences.md).

## Safety copies

**Autosave** is on and writes a copy every 15 minutes, if something changed. The copy of `mymap.map` is
`mymap.autosave.map`, beside it. A map that was never saved goes to `maps/autosave.map` in the home path.

**Snapshots** are off. With them every autosave becomes a new file, `snapshots/mymap.0.map`, `mymap.1.map` and so on,
so you can go back to an older state. They are not cleaned up: delete old ones yourself.

**After a crash** the next start offers the newest copy of the unsaved changes. Accept it, look at it, and save: it
opens under the name of your map and has not replaced it yet.

## Settings folder

The settings are kept outside the editor's folder, so a new version keeps them:

- Mac: `~/Library/Application Support/Radiant/`
- Windows: `%APPDATA%\Radiant\`
- Linux: `~/.config/radiant/`, or `radiant/` in `$XDG_CONFIG_HOME` if that is set

There is one folder in it for each game, such as `et.game`.

**Settings from before:** the first start copies the settings of NetRadiant-custom 1.6.0 and of older versions of this
editor. They were in `~/.netradiant/1.6.0/`, on Windows in `%APPDATA%\NetRadiantSettings\1.6.0\`. The old folder is not
changed, and after that first start it is not read any more.

Useful files there: `radiant.log`, the messages of the last start; `shortcuts.ini`, your keys; `imgui.ini`, the
arrangement of the windows.

The folders of the editor, the game and your maps can have letters such as `ä` in their names. On Windows this needs
Windows 10 version 1903 or newer. Use plain English letters in the name of a map all the same: the game and the map
compiler may not find the file otherwise.

> **Portable:** make a folder named `settings` inside the editor's folder, and the settings are kept in that.
