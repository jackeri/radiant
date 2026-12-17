# Checklist before Qt is removed

Two editors are built now: the Qt one (`build/install/radiant`) and the ImGui one (`build/install/Radiant.app`). Qt can
go once everything you use works in the ImGui editor. Go through this at your own pace, in any order.

- Tick `[x]` what is fine. Write what is wrong under the item. Put "not used" beside what you never use.
- Nothing is deleted before its item is ticked, and then one part at a time, as separate commits.
- To compare, start the Qt editor: `cd build/install && ./radiant`. Do not save both over the same map file.
- Work on a copy of a map (File > Save As).

**Tested so far** says what was tried. On 2026-12-16 all dialogs and panels that nobody had opened were opened and used
once in hidden windows, and the mistakes found were fixed. On 2026-12-17 the rest followed, with the real compiler:

| | Meaning |
|---|---|
| **No** | It builds and the editor starts. Nobody has been recorded opening it: expect mistakes here |
| **Partly** | Some of it was seen in pictures or tried with simulated clicks; the item says what |
| **Yes** | Tried with simulated mouse and keys, in hidden windows. Not the same as using it |

Every command that the Qt editor's windows register by name exists in the ImGui editor too. Whether each one does the
same is what this list is for. "Different on purpose" is not a mistake, but say so if you do not like it.

## 1. Everyday work

A normal hour of mapping covers most of this.

- [ ] **Opening and saving maps** (File menu): New, Open, Import, Save, Save as, Save selected, Save region, recent
  files. Close with unsaved changes and try each button.
  *Tested:* yes, each dialog and button once.
  *Different on purpose:* the file dialog is the editor's own, not the system's; hidden files are not listed.
- [ ] **3D view:** fly mode (right click in and out), moving, selecting, dragging, extruding, middle click painting.
  *Tested:* yes; a real mouse wheel and trackpad no.
- [ ] **2D views:** drawing, selecting, moving, resizing, zoom, Ctrl+Tab, the right click entity menu, the background
  image (Misc menu). *Tested:* drawing, dragging, the entity menu and the
  background image yes.
- [ ] **Layouts and panels** (View > Layout): try each layout, dock and undock panels, drag one out of the main window,
  restart and see that it is kept. *Tested:* switching layouts yes; detached windows partly.
  *Different on purpose:* a layout applies at once and everything can be moved afterwards.
- [ ] **Menus and shortcuts:** the shortcuts you use most, above all those with Shift, Option and the arrow keys.
  *Tested:* partly, with simulated keys.
  *Different on purpose:* if two commands share a shortcut, the first by name runs; Qt runs neither.
- [ ] **Toolbars:** the top bar, and the filter bar on the right, with its right clicks (detail, caulk textures).
  Right click elsewhere on a bar chooses the buttons. *Tested:* partly: some of the right clicks.
  *Different on purpose:* they cannot be moved.
- [ ] **Status bar and console** (O): selecting and copying lines in the console, its right click menu.
  *Tested:* yes. *Different on purpose:* whole lines are selected, not characters.
- [ ] **Copy and paste** within the editor and into a second ImGui editor. *Tested:* within the editor yes.
  *Different on purpose:* does not work between the Qt and the ImGui editor.

## 2. Panels

- [ ] **Texture browser** (T): folders, filter, applying, the right click menu, the View menu, favourites.
  *Tested:* partly. *Different on purpose:* a folder opens with a single click.
- [ ] **Texture tags** (the Tags tab): add, rename, delete, assign, search by several. *Tested:* yes; deleting up to its question.
- [ ] **Find / Replace textures** ("Find" in the texture browser). *Tested:* yes; docking it no.
  *Different on purpose:* it shows pictures, and "Select" replaces an empty replacement.
- [ ] **Entity inspector** (N): change the class, spawnflags, add, change and delete keys, angles, colours, choose a model
  and a sound, several entities at once. *Tested:* yes.
- [ ] **Entity list** (Shift+L): filter, click, Cmd+click, Shift+click, AutoFocus. *Tested:* yes.
- [ ] **Surface inspector** (S): shift, scale, rotate, fit, the steps, several faces, patches, surface flags if the game
  has them. *Tested:* partly (pictures).
- [ ] **Layers** (L): new, rename, colour, delete, hide, drag to reorder and nest, move the selection (Shift+Q), save and
  reload. *Tested:* yes.
- [ ] **Model browser** (/): folders, turning a model, inserting one. *Tested:* yes; turning no
  (simulated clicks cannot do it).
  *Different on purpose:* the folders are read when it is first opened.

## 3. Compiling

- [ ] **Running a build** (Build menu): start, the progress in the status bar, Stop, the result. Compile a map that
  leaks and follow the trail (next / previous leak spot). *Tested:* yes, with q3map2 on small maps.
  *Different on purpose:* the leak spots begin at the outer end of the trail and reach the entity; before, the first and
  the last point were left out (changed in both editors).
- [ ] **Build messages** with errors: a click shows the brush. *Tested:* yes.
- [ ] **Build > Customize...:** add, rename, reorder, copy and delete builds and commands; change a variable.
  *Tested:* yes. *Different on purpose:* empty the name to delete, drag to move, Cmd+drag to copy; Qt uses keys.

## 4. Settings

- [ ] **Preferences** (P): change something on each page you use, press OK, restart, see that it is kept.
  *Tested:* all pages opened; only a few values changed and kept after a restart.
  *Different on purpose:* no Layout page, as View > Layout replaces it.
- [ ] **First start:** game selection and engine path. It shows with a new settings folder:
  `HOME=$(mktemp -d) build/install/Radiant.app/Contents/MacOS/Radiant`. Your own settings are not touched.
  *Tested:* yes.
- [ ] **Shortcuts...** (Edit menu): change one, cause a conflict, reset it. *Tested:* yes.
- [ ] **Themes and colours** (Misc > Theming): the GUI themes, the viewport themes, single colours, the OpenGL font.
  *Tested:* switching to Light, a viewport theme, the font and one single colour yes.
  *Different on purpose:* four themes of its own. Qt's seven are lost with Qt.

## 5. Tool dialogs

*Tested:* yes, each once, except where it says otherwise. Each needs half a minute: open it, use it once, undo.

- [ ] Map Info (M) and Find Entity/Brush (Misc menu)
- [ ] Arbitrary rotation (Shift+R) and Arbitrary scale (Cmd+Shift+S)
- [ ] CSG Tool (Brush > CSG)
- [ ] Prism, Cone, Sphere, Rock, Icosahedron (Brush menu): the question for the number of sides
- [ ] Simple Patch Mesh (Shift+P), Cap Selection (Shift+C), Deform, Thicken (Cmd+T)
- [ ] Creating a light: the intensity question; entity colour (K)
- [ ] Shader editor (right click a texture, shader view): colours, completion, find, save
- [ ] Install Map Developer's Files, if your game pack has any. *Tested:* with a made-up set of files
- [ ] Help menu: About, the game's links. *Not tested:* the links (they open the browser)
- [ ] The small window during long operations, such as loading a large map

## 6. Plugins

The plugins keep two versions of each dialog until Qt goes. All of the new ones have been opened, and the tools
used once except where it says otherwise. Commands without a dialog use the same code in both editors.

- [ ] **bobToolz:** Stair Builder, Aperture Door, Door Builder, Intersect, Make Chain, Path Plotter, Reset Textures, Vis
  Viewer, Polygon Builder, and Tree Planter's settings if you use it.
- [ ] **brushexport:** Export selected as Wavefront Object
- [ ] **meshtex:** Set S/T Scale, Get Info, General Function
- [ ] **Portal Viewer:** load a `.prt`, show the portals in 2D and 3D, Configure
- [ ] **SunPlug:** ET-MapCoordinator
- [ ] **Terrain Generator:** Generate Terrain, with a brush selected

shaderplug and the UFO:AI plugin have no dialogs, so nothing changes for them.

## 7. Decisions before the end

- [ ] **Windows and Linux.** Decided on 2026-12-17: the editor supports macOS, Windows and Linux. So Qt stays until the
  ImGui editor has been built and tried on all three. Until now it has only been run on macOS, and its Windows parts
  have not even been built. The user tests both.
- [ ] **What replaces the old editor's name.** On Windows and Linux the program is called `radiant-imgui`, as `radiant`
  is the Qt one. It can take the name `radiant` afterwards.
- [ ] **A way back.** Tag the last commit with both editors, for example `last-qt`.

## What is deleted for what

For whoever does the removal. Everything is in `radiant/` unless a folder is given.

| Confirmed | Can go |
|---|---|
| Texture browser, tags | `texwidget.cpp` |
| Find / Replace | `findtexturedialog.cpp` |
| Entity inspector, name completion | `entityinspector.cpp`, `textureentry.h` |
| Entity list | `entitylist.cpp`, `treemodel.cpp` |
| Surface inspector | `surfacedialog.cpp`, `patchdialog.cpp` |
| Layers | `layerswindow.cpp` |
| Model browser | `modelwidget.cpp` |
| Build messages and Customize | `feedbackdialog.cpp`, `builddialog.cpp` |
| Preferences, first start | `preferencedialog.cpp` |
| Shortcuts | `commandlistdialog.cpp` |
| Tool dialogs, shader editor | `qtdialogs.cpp` |
| Themes | `theme.cpp`, `setup/data/tools/themes/` |
| Plugins | the Qt dialogs in `contrib/`: all between `#ifdef RADIANT_QT` and `#endif` |
| All of sections 1 to 6, and section 7 decided | the rest: `main.cpp`, `mainframe.cpp`, `groupdialog.cpp`, `camwidget.cpp`, `xywidget.cpp`, `consolewidget.cpp`, `dialog.*`, `qtmisc.*`, `filterbar.cpp`, `pluginmenu.cpp`, `plugintoolbar.cpp`, `viewinput_qt.h`, `windowobservers_qt.cpp`, `libs/qtutil/`, Qt in `CMakeLists.txt` and `COMPILING` |

Notes:

- The Qt editor stops being complete with the first deletion. It links only while all its parts exist, so a removed part
  needs an empty stand-in until the end; or everything is confirmed first and Qt goes in one series of commits.
- Headers of the same names are shared with the core (`entitylist.h`, `surfacedialog.h`, `treemodel.h`...): only their Qt
  parts can go.
- `autosave.cpp` and `error.cpp` in the core, which has no Qt, still include `qtutil/messagebox.h`: take the includes
  out before `libs/qtutil/` goes.
