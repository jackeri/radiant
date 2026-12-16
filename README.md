# Radiant

A level editor for **ET: Legacy** and Wolfenstein: Enemy Territory, and for other games with an id Tech engine.

It is [NetRadiant-custom](https://github.com/Garux/netradiant-custom) with a new interface, made with
[Dear ImGui](https://github.com/ocornut/imgui) instead of Qt, and with new tools to make mapping easier.

![The editor with a small map](docs/images/m-window.png)

## What is new

- **Window**: panels that dock, stack in tabs or go to another screen; layouts at a click; a command palette; a strip
  that tells what the mouse does
- **Building**: draw stairs, arches and cylinders directly, lead faces around a bend, snap dragged faces to the grid
- **Textures**: a UV editor, favourites, find and replace with pictures
- **Entities**: drag them in from a browser, see them as models, search by any key and value
- **Order**: groups, and linked copies that change together
- **Mistakes**: a list of problems while you work, clickable build messages, the last changes back after a crash
- **Speed**: in a large map, a 3D picture that took 88 ms takes 24

It keeps the tools of NetRadiant-custom, such as editing in the 3D view, the clipper, the UV tool, AutoCaulk,
layers, the model browser and the plugins. [What changed since GtkRadiant](docs/reference/08-differences.md) has the
whole story, with the keys that are different.

## Documentation

The **[manual](docs/README.md)** is also in the editor, under **Help > Manual**:

- [Tutorials](docs/README.md#tutorials), from a first room to a finished map, each with its map
- [Game elements](docs/README.md#game-elements) of ET: doors, constructions, objectives, a tank, the release
- [Advanced techniques](docs/README.md#advanced-techniques) and a [mapping guide](docs/README.md#mapping-guide)
- [Reference](docs/README.md#reference): shader keywords, entity keys, compiler options

New here? Begin with [Setup](docs/manual/01-setup.md) and [A first room](docs/tutorials/01-first-room.md).

## Status

- There are no downloads yet: build it yourself.
- It is developed and tested on macOS. Linux and Windows have their code, but are not tested.
- It is tested with the game pack for Enemy Territory. Other game packs of NetRadiant-custom should work.
- The Qt editor is still built beside it, until the new one is confirmed in every part. See [PORTING.md](PORTING.md)
  for the plan, and for every difference in detail.

## Build

You need CMake 3.20, a compiler for C++20, Qt 5, GLFW, glib and libxml2. On macOS with Homebrew:

```sh
brew install cmake ninja qt@5 glib glfw
PACKFILTER=ETPack BATCH=1 sh download-gamepacks.sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt@5
cmake --build build
open build/install/Radiant.app
```

The compiler for maps, *q3map2*, is not part of this project. Pass one with `-DRADIANT_Q3MAP2=/path/to/q3map2`, or
choose it in the preferences. Linux, the application for other Macs and more are in [COMPILING](COMPILING).

## Thanks

This editor stands on the work of many: id Software, the authors of GtkRadiant, Rudolf Polzer and others for NetRadiant,
and Garux for NetRadiant-custom. Their names are in [CONTRIBUTORS](CONTRIBUTORS), the changes of NetRadiant-custom in
its [change log](docs/changelog-custom.txt).

The licences are GPL, LGPL and BSD, depending on the file: see [LICENSE](LICENSE).
