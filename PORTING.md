# radiant-imgui: moving NetRadiant-custom from Qt5 to Dear ImGui

`radiant-imgui/` is a git clone of `../netradiant-custom/` (upstream commit 82161339) on branch `imgui`,
with remote `upstream` pointing at Garux's repository. The original stays untouched as the reference for
behavior; this tree is changed freely.

## Decisions

- UI: Dear ImGui, docking branch, vendored in `libs/imgui` (v1.93.1-docking, see `libs/imgui/VERSION`). Window, input and GL context: GLFW (system package).
- Build: CMake only (the GNU make system is removed).
- Images: stb_image for JPEG and PNG (libjpeg and libpng removed).
- assimp: `libs/assimp` built through `ExternalProject_Add` (default, has Radiant's fixes and the IQM
  importer), or the system assimp with `-DRADIANT_SYSTEM_ASSIMP=ON`.
- Map compilers (`tools/`) are out of scope: q3map2 is ported in a separate project.
- Unused code is deleted rather than kept for compatibility (the original is in `../netradiant-custom/`).
- Migration is incremental: the editor keeps working at every step.

## Usability priorities

1. Window layout and docking: rearrange, save and restore view and panel layouts.
2. Texture/shader browser: finding, filtering and applying textures.
3. Entity editing: entity inspector, keys/values, spawnflags.
4. Compile workflow: run the compiler from the editor, show leaks and errors.

## Plan

### Phase 0: build baseline (done)

CMake build of the Qt editor, 13 modules and 8 plugins; stb_image; assimp option; dead code removed
(202 never-compiled files, GTK-era plugins, picomodel, splines, rapidjson, make system, `tools/`).

### Phase 1: take Qt out of the core (done)

What the new UI will be built on is now free of Qt; Qt is left only in UI code (windows, dialogs, menus,
widgets), which phases 2 to 4 replace.

- OpenGL: `gl()` returns our `GLFunctions` (`include/glfunctions.h`, platform GL headers in
  `include/glplatform.h`) instead of `QOpenGLFunctions_2_0`: the 121 GL functions the code uses, with the
  same names and signatures, resolved at runtime through a GetProcAddress callback (Qt's for now, GLFW's
  later). Extension checks use `GLFunctions::hasExtension`. No call site changed; the modules do not link Qt.
- GL text: `libs/gtkutil/glfont.cpp` rasterizes with stb_truetype (the copy in Dear ImGui,
  `libs/imgui/imstb_truetype.h`). Same atlas and display lists for `drawString`, same three-variant label
  textures for `renderString`, same metrics. Points map to pixels as Qt did (72 dpi on macOS, 96 elsewhere).
  Not yet checked by eye.
- Shortcuts: `Shortcut` (`libs/shortcut.h`, key + modifiers) replaces `QKeySequence` in the command
  registry (`radiant/commands.*`) and the `Command`/`Toggle`/`KeyEvent` records (now `libs/command.h`).
  Its text form is Qt's portable text; all 173 shortcut strings in the code give exactly Qt's text and
  convert back to an equal QKeySequence (tested against Qt). The Qt UI converts with `shortcut_to_qt` /
  `shortcut_from_qt` (`libs/gtkutil/accelerator.h`).
- Timers: `MainLoopTimer` (`libs/mainloop.h`) replaces `QTimer` in `IdleDraw` (run once when idle) and the
  compile monitor in `watchbsp.cpp` (25 ms polling). The UI drives it: it installs a wakeup and calls
  `MainLoop_run()`; under Qt one single-shot QTimer does this (`MainLoop_connectQt`). Checked: idle
  callbacks run, and an untouched editor uses 0% CPU.
- Plugin API (`include/qerplugin.h`): dialog functions take an opaque `void* parent` window handle instead
  of `QWidget*` (plugins passing a QWidget* compile unchanged); the directory dialog takes and returns
  `const char*` instead of `QString`; the unused `m_pfnNewIcon` (returned a QIcon) is removed.
  shaderplug and ufoaiplug no longer use Qt.

### Phase 2: GLFW + ImGui shell

New main loop (GLFW window, ImGui docking). Render the camera, 2D (XY/XZ/YZ) and texture views into
framebuffers shown as ImGui windows. Mouse and keyboard go to the existing view code
(`camwindow.cpp`, `xywindow.cpp`, `texwindow.cpp`). Menus and shortcuts from the existing command list
(`commands.cpp`). Map open/save, console. Layouts saved with ImGui's ini.

### Phase 3: panels, in priority order

Texture browser, entity inspector and entity list, compile menu and output (leaks, errors), surface
inspector, patch inspector, preferences, layers, find/replace and the remaining dialogs (`gtkdlgs.cpp`).
Each one is replaced, then its Qt code is deleted.

### Phase 4: plugins and removing Qt

Port or drop the Qt dialogs of bobtoolz, brushexport, prtview, shaderplug, sunplug, ufoaiplug, meshtex,
terrain_generator. Remove Qt from CMake.

## Running

Fetch a gamepack (`PACKFILTER=ETPack BATCH=1 sh download-gamepacks.sh`); the build installs packs from
`games/` into `build/install/gamepacks/`. The game directory is asked on first start, or set
`EnginePath` in `~/.netradiant/1.6.0/et.game/local.pref`.

## Qt footprint (start of phase 1)

Files using Qt classes: ~115 in `radiant/` and `libs/gtkutil/`, 23 in plugins. Most: `gtkdlgs.cpp`,
`entityinspector.cpp`, `mainframe.cpp`, `build.cpp`, `texwindow.cpp`, `surfacedialog.cpp`, `dialog.cpp`,
`layerswindow.cpp`, `select.cpp`, `camwindow.cpp`. Core files without Qt: `brush`, `patch`, `selection*`,
`renderstate`, `undo`, `eclass*`, `referencecache`, `winding`.

## Deviations from upstream

- JPEG/PNG through stb_image: 4-channel (CMYK) JPEGs are converted to RGB with alpha 255; the libjpeg
  loader copied the 4th channel into alpha. 12-bit and arithmetic-coded JPEGs are not supported (the
  stock libjpeg build did not support them either).
- Gamepack data problems are console warnings, not assertion dialogs: a missing engine executable name
  (`engine_macos` etc.; ETPack has none for macOS), a missing `color` (default 0 0.5 0) or point-entity
  `box` (default 16x16x16) in XML entity definitions (47 ETPack classes have no color).
- GLSL program validation failure is a warning: the editor validates right after linking, when the
  framebuffer may be incomplete (macOS: "Current draw framebuffer is invalid").
- The OpenGL font preference (`OpenGLFont`) is a font file path, not a family name (there is no font
  database without Qt); empty or "Myriad Pro" is the bundled `bitmaps/MyriadPro-Regular.ttf`. The menu
  command asks for a file and a size.
- `shortcuts.ini` is always written in Qt's portable text ("Ctrl+Z"). Upstream wrote Qt's native text, which
  on macOS is symbols ("⌘Z") that its own reader does not parse.
- A key the `Shortcut` type cannot represent (media keys etc.) is refused in the shortcut editor with a
  warning instead of being stored.
- In-tree assimp is linked statically into `assmodel` (upstream: shared `libassimp_`); its `-Werror` is off.
