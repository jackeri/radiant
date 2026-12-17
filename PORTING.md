# radiant-imgui: moving NetRadiant-custom from Qt5 to Dear ImGui

`radiant-imgui/` is a git clone of `../netradiant-custom/` (upstream commit 82161339) on branch `imgui`,
with remote `upstream` pointing at Garux's repository. The original stays untouched as the reference for
behavior; this tree is changed freely.

## Decisions

- UI: Dear ImGui, docking branch, vendored in `libs/imgui` (v1.93.1-docking, see `libs/imgui/VERSION.txt`). Window, input and GL context: GLFW (system package).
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
- GL text: `libs/uiutil/glfont.cpp` rasterizes with stb_truetype (the copy in Dear ImGui,
  `libs/imgui/imstb_truetype.h`). Same atlas and display lists for `drawString`, same three-variant label
  textures for `renderString`, same metrics. Points map to pixels as Qt did (72 dpi on macOS, 96 elsewhere).
  Not yet checked by eye.
- Shortcuts: `Shortcut` (`libs/shortcut.h`, key + modifiers) replaces `QKeySequence` in the command
  registry (`radiant/commands.*`) and the `Command`/`Toggle`/`KeyEvent` records (now `libs/command.h`).
  Its text form is Qt's portable text; all 173 shortcut strings in the code give exactly Qt's text and
  convert back to an equal QKeySequence (tested against Qt). The Qt UI converts with `shortcut_to_qt` /
  `shortcut_from_qt` (`libs/qtutil/accelerator.h`).
- Timers: `MainLoopTimer` (`libs/mainloop.h`) replaces `QTimer` in `IdleDraw` (run once when idle) and the
  compile monitor in `watchbsp.cpp` (25 ms polling). The UI drives it: it installs a wakeup and calls
  `MainLoop_run()`; under Qt one single-shot QTimer does this (`MainLoop_connectQt`). Checked: idle
  callbacks run, and an untouched editor uses 0% CPU.
- Plugin API (`include/qerplugin.h`): dialog functions take an opaque `void* parent` window handle instead
  of `QWidget*` (plugins passing a QWidget* compile unchanged); the directory dialog takes and returns
  `const char*` instead of `QString`; the unused `m_pfnNewIcon` (returned a QIcon) is removed.
  shaderplug and ufoaiplug no longer use Qt.

### Phase 2: GLFW + ImGui shell (in progress)

GLFW and Qt cannot share one process on macOS (both own the Cocoa application), so the ImGui editor is a
second executable, `radiant-imgui`, without Qt. The Qt `radiant` keeps building and working until the
ImGui one replaces it (phase 4). Both link the same Qt-free core.

1. Core/Qt split (done). The Qt-free editor sources become a library `radiantcore`; files mixing core logic
   and Qt UI are split. Measured at the start: 56 of 91 `radiant/*.cpp` include no Qt, but 20 of those
   still reach Qt through shared headers: `dialog.h` (via `preferences.h`), `gtkutil/accelerator.h`
   (via `commands.h`), `gtkutil/widget.h`, `gtkutil/menu.h`, `gtkmisc.h`, `gtkutil/filechooser.h`,
   `treemodel.h`.
   - `PreferencesPage` becomes an interface (about 80 `append*` calls stay as they are): the Qt dialog
     builds widgets from it; the ImGui one records the items and draws them each frame.
   Done so far (the Qt editor builds and starts after each):
   - `Menu` (`radiant/uimenu.h`): menus are defined once, without Qt. `QtMenu` builds QMenus; the ImGui
     menu will run the same code every frame. Dynamic sections (`addDynamic`: recent files, grid sizes,
     colour swatches, viewport themes) are rebuilt when a Qt menu is about to show.
   - Dialogs the core calls (`radiant/uidialogs.h`, formerly `gtkdlgs.h`): message box, file and colour
     dialogs without a parent argument, and the prompts (light intensity, sides, about...). Each UI
     implements them; the Qt ones are in `qtdialogs.cpp` (formerly `gtkdlgs.cpp`) and `qtmisc.cpp`.
   - Preferences: `PreferencesPage` forwards to a `PreferencesPageBuilder` interface and returns opaque
     `PreferenceItem*`; toggle dependencies are `page.connectToggleDependency()`. The page tree is built
     by `PreferencesDialog_constructTree()` through a `PreferenceTree` interface. `CGameDialog` and
     `PrefsDlg` hold only state; the Qt dialogs moved to `preferencedialog.cpp`.
   - Shader language of the shader editor: `radiant/shadersyntax.cpp` holds the directive tables,
     templates, colouring per line, completion and manual pages (formerly inside `qtdialogs.cpp`); the
     Qt editor turns its spans into `QTextCharFormat`s.
   - Compile feedback: `Feedback` (`g_feedback`, formerly `CDbgDlg`) holds the messages and highlight;
     the Qt list window is `feedbackdialog.cpp`.
   - `ToggleItem` (`libs/toggleitem.h`), the import/export callers (`radiant/importexport.h`) and
     `commands.h` no longer pull in Qt.
   - Hooks the core calls and each UI implements, declared next to their core users under "implemented
     by the UI": console output (`Console_write`; the Qt widget is `consolewidget.cpp`), the save prompt
     (`ui_saveChangesDialog`), the shortcut editor (`DoCommandListDlg`, Qt: `commandlistdialog.cpp`), the
     plugin API dialogs (`PluginAPI_setDialogs`), the map, select, patch and CSG dialogs (`DoMapInfo`,
     `DoFind`, `DoRotateDlg`, `DoScaleDlg`, `DoNewPatchDlg`, `DoCapDlg`, `DoPatchDeformDlg`,
     `DoPatchThickenDlg`, `CSG_Tool`; Qt: `qtdialogs.cpp`, the work they do is in the core), the wait
     window of long operations (`WaitWindow_*`), quitting, the engine path prompt, the clipper cursor and
     the window toggles (`mainframe.h`), and the surface inspector's window (`surfacedialog.h`).
   - `editor.cpp` holds the core of the former `mainframe.cpp`: paths, game name and mode, module loading,
     startup and shutdown, screen updates, the status text, the autosave timer (a `MainLoopTimer`) and
     the global commands. `surfaceinspector.cpp` holds the core of the surface inspector: selected texture
     values, the texture commands, copying and pasting textures. Patch tesselation and patch texture
     functions moved to `patchmanip.cpp`, the common shaders (`GetCommonShader`, caulk) to `select.cpp`.
   - GTK-era names replaced: `libs/gtkutil/` is split into `libs/qtutil/` (Qt widgets and helpers) and
     `libs/uiutil/` (no toolkit: GL font, idle redraw, XOR rectangle, clipboard interface); `gtkmisc.*` is
     `qtmisc.*`, `gtkdlgs.*` became `qtdialogs.cpp` and `uidialogs.h`. The Qt main loop hookup is
     `qtutil/mainloop_qt.*` (formerly `idledraw.cpp`). Names in the measurements above are as they were.
   - `OpenURL` starts `open`/`xdg-open` (`ShellExecute` on Windows) instead of going through Qt.
   - Text combos whose items are known only after the game loads (texture compression) use
     `appendDeferredCombo`.
   - Views: the camera and 2D views (`camwindow.cpp`, `xywindow.cpp`) no longer use Qt. Their input is
     `ViewMouseEvent`/`ViewWheelEvent` (`radiant/viewinput.h`); each UI implements `ViewWindow` for the
     window showing a view (redraw, focus, pointer freezing for free look and dragging, title) and calls
     `CamWnd_on*`/`XYWnd_on*`, `CamWnd_drawScene`, `XYWnd_drawScene`. The Qt GL widgets are in
     `camwidget.cpp` and `xywidget.cpp` (with the 2D views' entity menu); Qt events are converted by
     `viewinput_qt.h`. Deferred redraws and motion run on `MainLoopTimer`s instead of posted Qt events.
     `KeyEvent_connect` (camera movement keys) is a UI function. The modifier tracking of
     `windowobservers.cpp` is core; its Qt event filters are `windowobservers_qt.cpp`.
   - Browsers: the texture browser core (`texwindow.cpp`, state in `texturebrowser.h`: layout, drawing,
     filtering, tags, commands, preferences) and the model browser core (`modelwindow.cpp`: model folders
     tree `ModelFS`, layout, drawing, inserting and assigning models) take input and show through a
     `ViewWindow` like the views; the scroll bar, directory/folder tree, tags list, filter entry and
     menus are the UI (Qt: `texwidget.cpp`, `modelwidget.cpp`). The build menu core (`build.cpp`,
     `buildproject.h`: variables, commands, running a build) is split from its Qt editor dialog and menu
     (`builddialog.cpp`).
   - `radiantcore` is a CMake OBJECT library of the 76 Qt-free `radiant/*.cpp`, compiled without Qt include
     paths, so a Qt include in the core fails the build. OBJECT, not STATIC: module registrations live in
     static constructors that a static archive would drop. The Qt `radiant` is `radiantcore` plus 27 UI
     files. The core calls only UI hooks in them; the ImGui editor must provide the same set (listed by
     the link errors of an executable built from `radiantcore` alone).
   The `MainFrame` class (active 2D view, view pointers) is shared: its core methods are in `editor.cpp`.
   Step 1 is done.
2. `radiant-imgui` skeleton (done). `startup.cpp` (formerly most of `main.cpp`) holds the startup and
   shutdown both editors run (`Startup_begin`, `Startup_core`, `Startup_openMap`, `Shutdown_map`,
   `Shutdown_core`); `main.cpp` is the Qt `main()`. The ImGui editor is `radiant/imgui/`:
   - `main.cpp`: GLFW window with a legacy OpenGL 2.1 context, ImGui with docking (layout in
     `imgui.ini` in the settings directory), GL functions through `glfwGetProcAddress`. The loop sleeps
     until an event or the next `MainLoopTimer`, runs the due timers, and draws frames while something
     changes. Closing the window runs the `Exit` command (save prompt). Calls that open modal dialogs
     from inside a frame go through `UI_postCall`.
   - `mainwindow.cpp`: `MainFrame` (camera and three 2D views, with `ImGuiViewWindow`s), dock space with
     window layouts (see "Views and window layouts" below), status bar, console window, modal message boxes and the save prompt (nested frame
     loop, `UI_runModal`), window title.
   - `uihooks.cpp`: every other "implemented by the UI" function; each logs once that it is missing and
     returns the answer of a cancelled dialog. Plugins are not loaded (six of them use Qt). (Since phase 4
     it holds only the functions that need little or nothing in ImGui; no function is missing.)
   It starts, loads the map and shuts down cleanly with the same log as the Qt editor, minus the parts
   not built yet (shortcuts, Help menu links, texture browser tags).
3. Views (done): the camera, one 2D view (XY; its view type is switched by commands, step 4) and the
   texture browser draw into framebuffers (`radiant/imgui/viewfbo.h`: multisampled, resolved into a
   texture, samples limited to `GL_MAX_SAMPLES`) shown in ImGui windows (`ImGuiViewWindow`,
   `viewwindow.h`). A view is drawn again only when it asks (`queueDraw`) or is resized; its GL state is
   pushed and popped around the drawing, as ImGui draws with the same context. Mouse input over a view
   goes to the core view after the frame (`UI_postCall`), so a view may open a modal dialog; buttons
   pressed in a view keep sending it motion and release outside it. Free look and drag-scrolling hide
   the pointer with GLFW's disabled cursor and pass the motion as deltas. The GL table gained the
   framebuffer object functions. The editor sets the entity module's key-changed callback itself (the
   Qt entity inspector set it; the entity module calls it unconditionally).
   Keyboard input came in step 4; the 2D view's entity menu and the texture browser's menu, tree, tags,
   filter and scroll bar in phase 3; the clipper cursor in phase 4.
4. Menus and shortcuts (done). The main menu is defined once in the core (`radiant/mainmenu.cpp`, moved
   from `mainframe.cpp`, through `Menu`); the Qt editor builds it with `QtMenuBar`/`QtMenu`, the ImGui
   editor records it into a tree (`radiant/imgui/menus.cpp`) drawn every frame, dynamic sections rebuilt
   when drawn. The build menu and Modify > Repeat became dynamic sections (no more Qt refresh code); `Menu`
   gained `setTooltip` (build commands). Keyboard (`radiant/imgui/shortcuts.cpp`), as in the Qt editor: a
   shortcut works once its command is in a menu or connected (`command_connect_accelerator`); key events
   (camera movement) take keys pressed without modifiers, before the shortcuts, and swallow auto-repeat;
   no shortcuts while typing in a field or while a menu or dialog is open, and the keyboard navigation of
   ImGui windows keeps the arrows, Space, Return and Tab, but not Escape,
   which deselects (the views take no navigation). Menus show shortcuts with the macOS key names (Cmd,
   Option, Ctrl). The ImGui editor loads and saves
   `shortcuts.ini` (`user_shortcuts_init/save` moved to `editor.cpp`); `ToggleTextures` is registered by
   the core. The docking layout is saved by ImGui in `imgui.ini` (since step 2).
   The layers commands came in phase 3; the Plugins menu and the toolbar in phase 4.

### Phase 3: panels, in priority order

Texture browser, entity inspector and entity list, compile menu and output (leaks, errors), surface
inspector, patch inspector, preferences, layers, find/replace and the remaining dialogs (`qtdialogs.cpp`, formerly `gtkdlgs.cpp`).
Each one is replaced; its Qt code is deleted only once the ImGui version is fully featured and the user has
confirmed that it looks correct (until then the Qt editor stays complete, as the reference and fallback).

Done:
- Texture browser (`radiant/imgui/texturebrowser.cpp`): one window with a resizable left pane (View menu,
  Refresh, the filter with its match mode button, the directory tree and the tags list as tabs) and the
  textures with their scroll bar (ImGui's `ScrollbarEx`). The texture context menu (copy name, shader view
  and info, select textured, recent and shader's folders), the tags list (assign check boxes, multiple
  selection with Cmd, double click searches, inline rename, its menu on right click) and the tag commands.
  The View and Tags menus moved to the core (`TextureBrowser_constructViewMenu/TagsMenu`, through `Menu`).
  A view can now be drawn inside another ImGui window (`ImGuiViewWindow::drawView`). Not yet
  confirmed by the user; the Qt texture browser stays. Differences: a directory opens on a single click (Qt:
  activation, a double click on macOS); the "Find" button opens Find / Replace (tool dialogs). The left
  pane width is kept in `imgui.ini` (ImGui saves resizable child windows). As Qt, the filter entry takes
  the keyboard while the pointer is over it (cursor at the end) and gives it back when the pointer leaves.
  Beyond Qt: a quick bar over the textures (`radiant/imgui/texturequickbar.cpp`): the favourite textures
  (starred with "Favourite" in the texture menu, in the order starred, a yellow corner) and then the
  recently used ones (the browser's selected texture as it changes, newest first, at most 16, the one at
  startup not counted). A click selects and applies the texture as a click in the browser does (core
  `TextureBrowser_selectShader`, which `SelectTexture` now calls), a middle click only selects it, the
  wheel scrolls the bar, the right click menu stars, removes from recent, clears recent, opens the
  shader's folder. Preferences `ImGuiTextureFavourites`, `ImGuiTextureRecent` (names separated by ';'),
  `ImGuiTextureQuickBar` (View menu of the browser: the bar shown; it is hidden while both lists are
  empty). The bar holds a reference to each shader shown and lets them go when the shader system
  unrealises (a shader system observer). A tooltip over a texture at rest gives its name, size, shader
  file and whether it is a favourite.
- Entity inspector (`radiant/imgui/entityinspector.cpp`): class list with a filter (double click sets the
  class), class description with highlighted "key :" names, spawnflags, key/value list (Delete removes the
  selected key), key and value entries (Return in the key goes to the value, Return there applies), select
  by key/value, Clear All, Delete Key, select targeting/connected/targets, AutoFocus, and an editor per class
  attribute (bool, text, angle, direction, angles, vector, colour/model/sound with "...", list). Edits apply
  when an entry is left (Return, Tab, a click elsewhere); Escape cancels. The editing without UI moved to
  the core (`entityinspectorcore.cpp`: selected key values, undoable set/delete/clear/spawnflags, camera
  angles, sound browse, attribute types), used by the Qt inspector too. Shader and texture entries
  complete names (see Name completion below). The sizes of the parts are kept in `imgui.ini`.
  Shortcuts: a panel can keep a key from them (`Shortcuts_reserveKey`).
  Beyond the Qt inspector:
  - The parts Class, Description, Keys and Attributes fold (preference `ImGuiEntityInspectorFolded`, bits).
  - Attributes also lists the keys that are set but not described by the class, with an editor chosen by
    the key's name (`EntityKey_kind`). Keys that are not set are dimmed. A right click on a key resets it,
    copies its value or selects the entities with it.
  - Dragging the name of a number or angle changes it (Shift faster, Alt finer); one undo step per drag.
  - Targets: a list of the names in the map, orange when no entity has the name, a button selecting the
    target. Targetnames: a unique name from the class, or a targeted name that is missing
    (`EntityLinks_collect`).
  - Models and sounds are chosen from the game's folders and paks with a filter (`GameFiles_list`); the
    file dialog is behind "Browse the disk...". Colours have a swatch opening a picker.
  - Several entities selected: differing values are marked and shown as "different values"; text typed there
    goes to all. A spawnflag changes only its own bit in each entity; flags the class does not describe are
    kept and shown (Qt gives all the first entity's flags and drops unknown ones).
  - A key defined with short forms ("_castshadows;_cs") edits the form that is set, else the first (Qt: a key
    with that whole text). integer2 / integer3 keys have a text entry (Qt: none). A list value not in the
    list is shown as it is. FGD target_source / target_destination are targetname / target.
- Entity list (`radiant/imgui/entitylist.cpp`): the scene tree sorted by name (`radiant/graphtree.h`,
  moved out of the Qt `treemodel.cpp`), filter with match mode (preference `EntListSearchFromStart`),
  AutoFocus, long primitive lists clipped. A click selects that node alone (Qt: deselects only what the
  list had selected), Cmd+click adds or removes it, Shift+click selects the shown rows from the last
  row clicked without Shift (Cmd+Shift adds them), as Qt's list. Entities with selected primitives are
  shown in the accent colour.
- Compile windows (`radiant/imgui/build.cpp`). Build Messages (Qt: "Q3Map debug window") lists the
  compiler's messages and opens with the first one; a click highlights it (selects the brush, or draws
  the point/winding in the 2D views). The build menu editor (Build > Customize...) is a modal dialog:
  builds (double click: rename, empty name: delete, "+": new, drag: move, Cmd+drag: copy), the commands
  of the selected build (edited in place, empty: delete, drag by the "=" handle), and Build Variables
  (click a constant to copy it; tools are shown evaluated and edited as their definition). Qt used
  Delete/Copy/Paste keys in the lists; here drag and drop and empty names do that. Running a build and
  the build monitoring are core code, unchanged; the compiler output goes to the console.
  `UI_dialog()` runs a modal dialog with any contents.
  A running monitored build (beyond Qt) shows in the status bar in place of the command field: "Compiling
  step/steps (m:ss): command" (paths cut to file names, the full line in the tooltip) with a Stop button.
  Stop disconnects the monitor first (a closed connection would start the next step), then ends the
  step's process. The core keeps it: `BuildMonitor_status()` / `BuildMonitor_stop()` (`watchbsp.h`); a
  step runs with `Q_ExecProcess` (`commandlib.h`): POSIX: `sh -c` in a process group of its own, ended
  with `killpg`, reaped when it ends (Q_Exec's children never were); Windows: the process handle,
  `TerminateProcess` (not built here). Unmonitored builds (a script) are not followed.
  When a monitored build ends the core records how (`BuildMonitor_result()`: finished, failed with the
  compiler's first error line (q3map2's "**** ERROR ****" banner skipped) or why the build could not go
  on (no socket, command not started, no connection in 5 s, lost connection), leaked (the compiler sent
  a leak trail; also when "stop on leak" is off and the build went on), stopped) and says it in the
  console ("=== build finished (m:ss) ==="...; beyond Qt, which wrote nothing). The status bar shows the
  result in place of the command field for a minute (a click hides it; the leak result names the
  Next/Previous leak spot shortcuts); a failure brings the console forward; if the editor is not the
  active application it asks for attention (`glfwRequestWindowAttention`: the Dock icon bounces, the
  taskbar button flashes). Starting a build while one runs now stops the running one's process too (Qt:
  disconnected only). Checked with a stand-in compiler speaking q3map2's stream (the Rust port has no
  `-connect`).
- Surface inspector (`radiant/imgui/surfaceinspector.cpp`, S toggles it; floating, can be docked):
  texture name, shift/stretch/rotation with "-"/"+" buttons by their step and editable steps, flip
  buttons, Match Grid, fit width/height (right click: keep the other side), Reset, Fit with its counts,
  Axial/Ortho/Cam projection, Patch Natural, and for games with `si_flags` the surface and content flags
  and their value, with Unset. Entries apply when left (Return, Tab, a click elsewhere); Escape cancels.
  The texture entry completes names; in the value entries Up / Down step the value by its step, Page Up /
  Page Down by ten steps, applied at once (as Qt's spin boxes). The
  Doom 3 patch tesselation box is at the end of Texturing, as in Qt.
- Patch inspector: upstream NetRadiant-custom has none; its only remainder is the Doom 3 "Fixed
  Tesselation" box of the surface inspector, done there. The patch and prefab dialogs
  (`radiant/imgui/patchdialogs.cpp`): patch density, patch deform, cap (Qt's pictures with the
  names), patch thicken, and the sides of brush prefabs. Return accepts, Escape cancels.
- Preferences (`radiant/imgui/preferences.cpp`, P): the core's pages (`PreferencesDialog_constructTree`)
  recorded by an ImGui `PreferencesPageBuilder` once, as a tree of pages and a page of controls. The
  controls read the current values each time the dialog opens; OK applies them all, saves and asks for a
  restart if needed (as Qt); Clean resets the preferences and quits. The game selection at startup
  (`GameDialog_run`) shows the "Game settings" page. The mod selection (Game page: base game, known mod,
  custom fs_game with a list of the engine path's directories) moved without UI to `gamecombo.h/.cpp`,
  used by the Qt page too. The engine path dialog (first start, missing engine path) shows the "Path
  settings". Qt's Layout page (window layout, detachable menus, built-in group dialog) is not in the
  ImGui editor: View > Layout and the docking replace it.
- File, folder and colour dialogs (`radiant/imgui/filedialog.cpp`), drawn with ImGui over
  std::filesystem (no native dialog: no new dependency). Filters as in Qt: the module file types of the
  requested type ("All supported formats" first when opening) or the explicit "*.ext" patterns; a name
  without extension gets the chosen filter's; another extension is refused; saving over a file asks
  first. Places: home, engine path, editor folder; the path field takes a typed folder. Hidden files
  are not listed. Path preferences have a browse button. The colour dialog is ImGui's colour picker.
- Layers window (`radiant/imgui/layers.cpp`): rows with the current layer mark (on the layer's colour),
  the layer tree, a select button (Cmd: add, Option: deselect, Shift: move the selection there; its
  label follows the modifiers held) and a visibility check box; right click menu (move selection, new,
  delete, rename, colour), New Layer / Show All / Hide All, Shift+Q "move to layer" menu at the mouse,
  Ctrl+Q expands the selection to its layers. The operations moved without UI to `layerops.h/.cpp`,
  used by the Qt window too. Drag and drop: onto the middle of a row, the last sub layer; onto its upper
  or lower quarter, the sibling before or after it (a line shows where); below the list, the last top
  layer. Layers can be collapsed.
- Tool dialogs (`radiant/imgui/tooldialogs.cpp`): arbitrary rotation and scale (windows: Apply keeps them,
  OK closes them, Return/Escape while focused), and the modal Find Entity/Brush, Map Info (sortable entity
  breakdown) and light intensity dialogs.
- Find / Replace textures (`radiant/imgui/texturereplace.cpp`; "Find" button in the texture browser), with
  pictures, beyond Qt: both textures are shown, and below them all textures of the map or of the selection
  with the number of their surfaces. A click there or in the texture browser, or a middle click on a surface
  in the 3D view, picks the marked one of the two; after the first the second is marked. Names can be typed,
  with completion. The Replace button says how many surfaces it changes. Differences from Qt: a Select button
  instead of "empty = search mode", and it selects only what it finds (Qt adds to the selection); it can be
  docked, and takes the browser's clicks only while it can be seen. As Qt: hidden brushes are changed too,
  hidden patches not. The quick bar and this window share the pictures (`texturepictures.cpp`).
- Model browser (`radiant/imgui/modelbrowser.cpp`, the "Models" window, View > Model Browser or "/"): folder
  tree with a Refresh button, the models view with its scroll bar; click, double click, drag to rotate,
  right click to reset and the wheel work as in Qt. Deviation: the folders are scanned when the window is
  first shown, not at startup. The window is hidden at startup.
- Texture browser fix: the tag list is read after the tag file is opened (it was empty, with an XPath
  error in the log).
- CSG tool (`tooldialogs.cpp`, a window): thickness with "Grid->", the exclude modes, caulk and remove
  inner, Shrink / Expand and the four hollows, with Qt's pictures (`UI_iconButton`, the toolbar's SVG
  icons); caulk and remove inner are buttons shown pressed while on.
- Texture directories: one named like a group ("chat" beside "chat_...") is listed in the group; upstream
  shows two entries of the same name.
- Windows outside the main window (`radiant/imgui/viewports.cpp`, ImGui's multi-viewports through its GLFW
  backend): a panel or view dragged out, or a menu or dialog reaching over the edge, gets a system window of
  its own. View > Layout > Windows Outside the Main Window (toggle `DetachedWindows`, preference
  `ImGuiDetachedWindows`; on by default except on Linux, where Wayland does not let windows place themselves).
  Switched off, the windows are pulled into the main window.
  - The views are drawn in the main window's GL context, which is current except while the other windows are
    drawn (`Viewports_render`, after the main window's swap); the windows share its textures.
  - The editor has the focus while any of its windows has it (`UI_focused`, `Viewports_updateFocus`).
  - Stacking: on macOS window levels above the main window (panels, then dialogs, then menus), lowered to
    just above it while another application is active; on Windows the main window owns them (not tested).
  - The pointer is looked at 60 times a second while windows are detached: macOS sends no motion to a window
    without the focus.
  - Locking the pointer (camera) focuses and locks the window the view is in. ImGui does not see the locked
    pointer move: its clicks stay with the view, and the view gets the motion by `Viewports_capturedMotion`.
    Unlocked, the pointer is where it was locked (Qt: leaving the camera's fly mode puts it in the middle of the
    view).
  - Scales: each view is drawn at the scale of its display, with a GL font per scale (`OpenGLFont_setScale`
    picks it before a view is drawn or handles input). Entity names in the views are one texture for all
    views, so they are small on a display of a higher scale than the one they were made for.
  - With viewports on, ImGui's coordinates are the screen's.
  - The default layout is applied only when `imgui.ini` has no windows (before: also when at most one window
    was docked, which undid an arrangement of detached windows at the next start).
- Entity menu of the views (`radiant/imgui/entitymenu.cpp`): right click in a 2D view (or the 3D view's
  command) opens the classes, "prefix_" groups in submenus as in Qt. Click creates; Cmd+click creates and
  keeps the menu open; right click converts the selected entities (Cmd held: the menu stays).
- Command palette (`radiant/imgui/commandpalette.cpp`, Edit > Command Palette..., Option+P / Alt+P; not in Qt):
  finds commands by menu label, menu path or registered name (every typed word must match) and runs them.
  Lists the menu items, also recent maps and builds, and the commands that are in no menu; not the key events
  (camera movement), which need a held key. The last 12 run from it come first (preference
  `ImGuiPaletteRecent`). With panels in windows of their own it gets one too, in front of them. The key that closes it is kept from the shortcuts until released: Return clips and
  Escape deselects.
- Ctrl+Tab (next 2D view type) and Ctrl+Shift+Tab (center): on macOS these shortcuts are Cmd+Tab in Qt, which
  the system takes to switch applications. The ImGui editor takes the Control key for shortcuts with Tab there
  (`heldModifiers` in `shortcuts.cpp`) and shows "Ctrl+Tab"; `shortcuts.ini` is unchanged. ImGui's own window
  switcher on Ctrl+Tab is off.
- Shortcuts dialog (`radiant/imgui/commandlist.cpp`, Help > Shortcuts...): filter by name or keys, Edit or
  double click takes the next key pressed (any key, Escape too; Stop cancels), Clear, Reset, Reset All,
  conflict question as in Qt; changed keys are marked "*" (Qt: an icon). Writes commandlist.txt as Qt.
- Shader file editor (`radiant/imgui/shadereditor.cpp`, texture menu > shader view): scrolled to the shader,
  Save / Cmd+S for files in folders (archives read only), find (Cmd+F, Return, Cmd+G / F3, Shift for
  backwards; ignores case, wraps), asks to save on close or opening another file, external editor command
  as in Qt. The text is the editor's own widget (`radiant/imgui/texteditor.cpp`, ImGui's monospace font,
  tabs every 4 characters, no wrap): the Qt colours, line numbers, current line frame, completion list at
  the cursor (Up/Down, Return/Tab/click, Escape), Cmd+D duplicate, Option+Up/Down move lines, Cmd+X/C
  without a selection take the whole line, Cmd+wheel zoom, undo/redo; the footer links the current
  directive's place in `docs/reference`. The cursor does not blink (frames are drawn on events).
- Install Map Developer's Files (`tooldialogs.cpp`): file list, .description, overwrite and failure
  questions as in Qt. OK copies with the dialog open: copied files get a check mark, the questions and the
  result show over the list, then it closes (as Qt). The list is not redrawn between two files without a
  question (Qt: after each file).
- Status bar (`mainwindow.cpp`): Qt's fields: the command, position and texture share the free width
  (cut with "..." and shown whole in a tooltip when too long), the brush, patch and entity counts with
  their pictures and the grid field (with Qt's G/F/C/L tooltip) have their own width.
- Console (`mainwindow.cpp`): warnings and errors coloured as Qt; its menu has Copy, Copy All, Select
  All and Clear as Qt's. Selection is by whole lines (Qt: by characters): click, Shift+click, drag;
  Cmd+C / Cmd+A while the console has the focus and lines are selected (else they stay the editor's
  shortcuts), Escape deselects.
- OpenGL font: the ImGui file dialog (*.ttf *.otf *.ttc), then the size (4..72). The size is in points
  as in Qt, but the font is made for the views' pixels (`OpenGLFont_setScale`, the font made again when
  it changes): the display's framebuffer scale (2 on Retina; the views are drawn in framebuffer pixels,
  where the font was half size) times `UI_glFontScale`: points count at 96 per inch everywhere (Qt on
  macOS: 72, which made 8 pt 8 pixels, hard to read), scaled as the interface font is against Qt's (16
  px here, 13 px Qt on macOS, 12 elsewhere): 8 pt is 13-14 px, a little under the interface's 16.
  The glyph coverage is raised by a curve (exponent 1/1.45) (stb_truetype's is linear and unhinted: small text came out
  thin and pale). Both editors get the curve; the Qt editor keeps scale 1.
- Fullscreen (F11): GLFW fullscreen on the monitor holding the window; again: back to the window.
- Views and window layouts (`radiant/imgui/mainwindow.cpp`): the camera and three 2D views (the first
  starts as XY, the others as XZ and YZ: `MainFrame`'s XY/XZ/YZ views, as Qt's Floating and Split
  layouts), each a window with a close button; View > Camera View, XY (Top), XZ (Front), YZ (Side)
  View show and hide them (Qt's toggles, `ToggleCamera` Ctrl+Shift+C...; preference `ImGuiViewsShown`).
  View > Layout applies an arrangement at once (Qt: Preferences > Layout, at the next start), rebuilding
  the dock space: Default (this editor's: views left, panels and console right), Regular (Qt: the 2D
  view over the console, the camera over the textures, then the entity inspector), Regular Left (the
  first two columns swapped), Split (camera and side view, top and front view, then the panels and
  console) and Floating views (the four views in undocked windows over the free part, panels docked on
  the right). The 2D views' types are set again (XY, XZ, YZ); the layout sets `MainFrame`'s style as
  Qt's would (Split: 2D frames not coloured by type, Orthographic type commands centre instead; setter
  `SetCurrentStyle`) and is remembered (`ImGuiViewLayout`); at the first start (no imgui.ini) it is
  applied in the third frame, once the work area leaves out the bars. Panels a layout does not place are
  undocked. The menu: `MainMenuStyle::layoutMenu`.
- Maximize view (F12): the texture browser, a 2D view or the camera under the pointer (else the focused
  view, else the first view shown) is drawn over the whole work area; its docked window shows "maximized"; the docking
  layout is not touched. As Qt, which picks the split pane under the pointer.
  "Maximize view, keep panels" (Option+W / Alt+W, as in 3ds Max; not in Qt) draws a view over the space of the
  views only: the largest rectangle of the dock space without docked panels, computed every frame. Floating
  panels stay in front. In the Split layout, where Next view (Ctrl+Tab) centers, it changes to the next 2D view
  while one is maximized. Each of the two commands changes to its way when a view is maximized the other way.
- Shift+Option+drag on the selection with the Drag tool leaves it in place and moves a copy, as one undo step. The
  copy is made as Space makes it, when the drag starts to move. The two keys act on the move (one axis, up and
  down) only after they have been released. In the shared code, so in Qt too.
- Shift while extruding a face (Option+Cmd+drag) extrudes it straight out along its normal instead of continuing the
  slopes of the brush; it can be pressed and released during the drag. In the shared code, so in Qt too.
- View > Isolate Selected (Option+H, `Select_constructIsolate` in `select.cpp`; not in Qt): hides everything but the
  selection, and again shows what it hid. It has its own node flag (`eIsolated`), so objects hidden before stay
  hidden; Show Hidden ends it too. Saving is not affected.
- Cmd+scroll in the 3D view selects through objects (`RadiantSelectionSystem::SelectBehind`; not in Qt): up the
  next object under the pointer behind the selected one, down the one in front, stopping at the ends. Upstream
  zooms as without Cmd; that stays while flying or orbiting, in component modes and with the Clipper and Build
  tools. `wheelStep` (`radiant/imgui/mainwindow.cpp`) turns wheel and touchpad events into steps.
- Corner snapping of dragged faces (`radiant/selection_facesnap.h`, Preferences > Selection > "Snap corners of
  dragged faces to the grid", on by default; not in Qt): dragging brush faces (Option+drag in 3D, dragging beside
  the selection) also stops where a corner gets every coordinate that changes on the grid; upstream snaps only the
  distance, so a face off the grid stays off it. Not for patches, extruding (Option+Cmd+drag), or corners where
  more than three faces meet. Cmd still snaps the bounds.
- Groups (`radiant/groups.cpp`, `radiant/imgui/grouping.cpp`, not in Qt): objects that are selected, moved, copied
  and deleted as one. Edit > Group: Group Selected (Cmd+Shift+G, asks for a name), Ungroup (Cmd+Option+G), Rename,
  Open, Close. A click on any part selects the group; a double click, in 3D or 2D, opens it: the rest is dimmed and
  cannot be selected or painted, and new, pasted and cloned objects go into the group, in the same undo step. Escape
  with nothing selected, or Close in the view, closes it and goes to the group around it. Cmd+click still selects
  single faces of a closed group. A group whose last object goes is deleted. Selecting an object outside by other
  means (entity list, search) closes the group.
  In the map a group is a `func_group` with TrenchBroom's keys (`_tb_type` "_tb_group", `_tb_id`, `_tb_name`); entities
  and groups in it have `_tb_group` with its id. q3map2 compiles it as any `func_group`; func_groups without these
  keys are no groups and work as before. The Qt editor keeps the keys but does not act on them. Groups
  of entities only are empty func_groups, which `mapq3` writes when they have `_tb_type`.
- Linked groups (`radiant/linkedgroups.cpp`, not in Qt): Edit > Group > Make Linked Copy (Cmd+Option+D) copies the
  selected groups; from then on a change to the brushes, patches or entities of one is made in all its copies, in the
  same undo step. Moving, turning, mirroring or scaling a closed copy as a whole changes only its placement; duplicated
  and pasted copies stay linked, and pasted ones get the present contents. Select Linked Copies, Unlink. Keys:
  `_tb_linked_group_id` and `_tb_transformation` (TrenchBroom's). Contents are copied with the texture lock, whatever
  its setting; parts that did not change are left alone, or rounding errors would add up in turned copies. If copies are
  changed in different ways in one command, the open one or else the first wins. A copy that is emptied is deleted, the
  others stay. Axial texture projection cannot hold every turned and then scaled texture.
  - Entities: each copy has its own `targetname`s (TrenchBroom leaves them the same), and `target`, `targetN` and
    `killtarget` follow if they name an entity of the group; those to the outside stay. So has a
    `team` that only the copies use, or double doors would open together in all of them; one that something else uses
    too is shared (for games where `team` is a fixed value, this has to be reconsidered). Other keys that refer to
    names (`scriptname`, `track`) are the same in all copies. Of a changed entity only the keys that changed are copied.
  - Counterparts are found by class and place, as the order of the entities in a map means nothing.
  - Turning or mirroring a closed copy also turns the `angle` of its doors and other brush entities, which Radiant does
    not do elsewhere. Mirrored models that are not turned by a multiple of 90 degrees come out wrong, as in Radiant.
  - Groups in a linked group are not copied: a copy that gets one is unlinked, with a message in the console. Nor are
    entities in Doom 3 maps. `_tb_protected_properties` is kept but has no effect.
- Clipper: a double click on a brush face in the 3D view sets the three points to corners of that face
  (`ClipManipulator::matchFace`, Preferences > Clipper > "DoubleClick on a face in 3D sets the plane to it", on by
  default; not in Qt). Only when its first click placed point 1: upstream (and the preference off) then merges the
  selected brushes with that point, which Return still does. A double click on a point set before cuts, as upstream.
- Mouse hints (`radiant/imgui/viewhints.cpp`, View > Show > Show Mouse Hints, on by default; not in Qt): a strip
  at the bottom of the view under the pointer tells what the mouse does there, by view, tool, selection and
  modifiers held, and during a drag what the modifiers do to it. The texts are written by hand: change them with
  the code that handles the mouse (listed at the top of the file).
- Modifier tracking: `MainWindow_draw` tells `windowobservers.cpp` the modifiers held when they change, before the
  views' mouse events (Qt: `windowobservers_qt.cpp`). It was missing at first: the selection code saw no modifiers.
- Flat shading button in the top right corner of the 3D view (`ViewCallbacks::cornerButton`, not in Qt): switches
  to the flat mode and back to the mode before it. It is submitted before the view, so its clicks do not reach it.
- Grid on brush faces in the 3D view (View > Show > Show Grid on 3D Faces, on by default; not in Qt, which does
  not call `CamWnd_constructFaceGrid`): an extra pass, state `$CAM_FACEGRID`, program `gl/facegrid_*.glsl`.
  The lines are those of the current grid size on the two axes the face lies along, every 8th one stronger, and
  fade out where they get dense. The faces are drawn at once, as all filled faces (see
  "Faster 3D view"). Translucent faces (clip, triggers) have it only while their
  brush is selected; patches, models and the wireframe mode have none.
- Outlines in the 3D view (not in Qt, which never calls `CamWnd_constructOutlines`), each on by default with its
  own setting. View > Show > Show 3D Outlines: the edges of every brush and the border of every patch in all filled
  modes, also in Flatshade and Textured; the face grid is drawn at half strength then. Fade Distant 3D Outlines:
  from 384 to 3072 units away they fade to a fifth (`gl/outline_*.glsl`), the selected do not. Solid 3D
  Selection Outlines: the selected in the camera selection colour, through walls as the same lines at half strength
  with the far edges too, instead of white and grey dashes. `Renderer::addOutline` takes one renderable per
  primitive, so that a shared edge is drawn once; `RENDER_LINEFRONT` scales the lines towards the eye by 0.1%, which
  keeps them clear of the faces without moving them on the screen, and their width follows the display's scale.
- Lighter tint on selected faces in the 3D view (not in Qt, which never calls `CamWnd_constructSelectionTint`): 18%
  instead of 30%, as the outline shows the selection; Preferences > Camera > Selection Tint (%).
- Faster 3D view (both editors): filled brush faces and patches with the same texture are drawn with one call
  instead of one each (`OpenGLRenderable::appendTriangles`, `Renderables_flush`). The vertices of brush faces stay
  in graphics memory (`radiant/trianglestore.*`) and only the list of the visible ones is sent. `Face` marks its copy
  as outdated with every change, also whenever `getWinding()` gives write access. On goldrush (2000x1300, 8x MSAA) a
  frame in the worst direction went from 88 to 24 ms, the median from 16 to 5.5 ms. Lines are
  collected the same way (`appendLines`: brush outlines in the 2D views, the 3D wireframe and textured + wire
  modes): the worst 3D frame with lines went from 45-50 to 20-25 ms, a 2D view of the whole map from 20 to 12.5 ms.
  Still one call each: the outlines of selected objects in the 3D view (`RENDER_OFFSETLINE` works for polygons
  only), models and entity figures. Half of what is left is finding the visible faces.
- Problem list (View > Problems, `radiant/imgui/problemlist.cpp`, not in Qt): broken brushes and patches, objects
  outside the world, brush entities without brushes, unknown classes, targets nobody has, duplicates, unused faces
  and missing textures. The map is checked 0.4 s after the last change while the window is shown (21 ms on
  goldrush). A click selects the object; the fixes (delete, clean up) are one undo step each. The numbers are those
  of the map file and Find Entity/Brush. "Checks" switches kinds off. `target_script_trigger` is left out: its
  target names a trigger in the map's script. A shader without an editor image is not a missing texture.
- Entity browser (View > Entity Browser, `radiant/imgui/entitybrowser.cpp`, not in Qt): the point entities by group,
  to drag into the views; the box is shown where it would go. In 3D it touches the surface under the pointer, on
  the grid along it (`Scene_surfaceAt`); in 2D it goes to the grid point. A double click puts it on the surface in
  the middle of the 3D view. Pictures: "Boxes" are those the views draw, see-through; "Models" are simple ones
  made in code (`entityfigures.cpp`), as ETPack names a game model for only 2 of its 93 point entities. Names are
  matched by their beginning, so other games' `weapon_...` have one too; a class without a model shows its box.
  Entities made of brushes are not listed.
- Entities as models in the 3D view (View > Show > Show Entities as Models, Show See-through Entity Boxes; both on,
  not in Qt): the entity browser's models stand in for the solid boxes, fitted into the entity's bounds and turned by
  its angles; lights are bulbs in their own colour. Real model files still win, and a missing file keeps the warning
  box; an entity with an empty model key (flags, `misc_model`) gets its figure. A click tests the box, not the shape.
  The editor owns the shapes and hands them to the entity module (`EntityCreator::setFigures`, `plugins/entity/figure.h`);
  without them, as in Qt, boxes are solid. Goldrush: about 1 ms more per picture with models.
- Drawing shapes directly (View > Shapes, Brush > Draw Shape; not in Qt, `radiant/drawshape.cpp`, `radiant/imgui/shapes.cpp`):
  the drag that makes a new brush makes stairs, an arch, a cylinder or a hollow cylinder instead, in the 2D and 3D
  views, as one undo step. The editor starts with the box. In the 3D view a shape gets a height in proportion; Option
  changes it from there. Stairs climb the way they are dragged, unless a direction is set. Corners are on whole units
  (exact only where a shape is too small for that). Changing a setting makes the last shape again while it is selected
  and unchanged. After a redo the new brushes are not selected, as for a box.
- Search by property (Edit > Search Entities, `radiant/imgui/search.cpp`, not in Qt): the entities that meet all of some
  conditions (is, contains, is similar to, more than, less than, is set and their opposites; no property: any), in a table sorted by a
  click on a column. The arrows list the properties and values in the map with their counts. A click selects and shows
  the entity, Cmd+click adds it, "Select all" takes all but the hidden ones. It follows typing and changes of the map
  (4 ms on goldrush). A key the entity does not have counts with the class's default; for `light` that is 300, which
  the class only describes in words. "More than" and "less than" need single numbers, so not `origin`. The problem list
  shares `scenenodes.cpp`. The box above the conditions takes whatever is remembered and looks in all properties and their
  names, best matches first: each word may have one typing mistake from 4 letters, two from 6, three from 10; numbers may
  be 10 % off (of a vector's largest part for each part). If no entity has all
  words, those with the most are listed. 10 to 20 ms on goldrush.
- Sweep tool (Brush > Sweep Faces, `radiant/imgui/sweep.cpp`, not in Qt): the selected faces in one plane carried on
  around a bend (arch, pipe), an S-bend or a spiral stair, as one undo step. The views show the outlines while the
  window is shown. The axis lies in the plane of the faces, so all sides are flat and each piece is a convex brush; a
  smooth spiral ramp would have twisted sides, so the spiral has steps only. Corners are exact, not rounded: whole units
  at right angles, fractions between. The sides continue the textures of the source brush; a texture both rotated and
  stretched unequally does not meet exactly, as the classic texture format cannot hold it. New brushes go to the
  source's entity and keep detail.
- UV editor (View > UV Editor, `radiant/imgui/uveditor.cpp`, not in Qt): the last selected face shown flat, seen from its
  front, with its texture. Drag the texture to move it, a line between its repeats to stretch it, the ring to turn it
  around the pivot (the dot, which can be dragged too); right drag and scroll move and zoom the picture. Corners, lines and
  edges snap, with the keys of the UV tool in the 3D view: Shift for one direction, even stretching or 15 degree steps,
  Cmd to always snap; Option to never snap is new. Escape cancels a drag; each drag is one undo step. It uses the UV
  tool's calls (`Face::transform_texdef`), so the views follow during the drag. Only the shown face changes, also by the
  buttons, where the surface inspector changes all selected ones. Not here, but in the UV tool: patches and skewing (which
  the classic texture format cannot hold).
- No "not in the ImGui editor yet" placeholders remain (`notYet` deleted). Phase 3 is complete pending
  the user's check of each panel; the Qt code stays until then.
- Name completion (`radiant/imgui/completion.cpp`, `InputTextCompleted`): the entity inspector's shader and
  texture attributes, the surface inspector's texture and Find / Replace offer the names starting with
  the typed text (ignoring case) in a list under the entry, from the same lists as Qt (moved out of the
  Qt `textureentry.h` into `radiant/texturenames.h`). Up / Down select, Return or a click takes the name
  and leaves the entry; Escape closes the list (the edit stays; typing shows it again), a second Escape
  cancels the edit, as Qt. Difference: the list shows nothing when the text is its only match.
- Dialogs stack: a dialog's contents can open another one with UI_postCall (posted calls run in the
  dialog loop; ImGui modal popups are drawn nested). SIGTERM cancels open dialogs, then quits.

### Phase 4: plugins and removing Qt

Port the Qt dialogs of bobtoolz, brushexport, prtview, sunplug, meshtex and terrain_generator; then remove
Qt from CMake. All eight plugins are kept (decided: shaderplug and ufoaiplug have no dialogs).

Decided: plugins describe dialogs with a toolkit-free form API, drawn by the editor; a plugin may use ImGui
directly through it if a dialog needs more.
- `include/iuiform.h`: `UIForm`, immediate mode: the plugin's draw function runs every frame and each call
  shows one widget bound to the plugin's value (label, separator, groups with an on/off check box,
  disabled sections, button, check box, radio, combo, combo with entry, int/float entry, sliders, text
  and path entries, colour, list, a sortable table with keyboard selection, OK/Cancel); `post()` runs
  modal dialogs after the frame;
  `imguiContext()` gives the ImGuiContext for raw ImGui.
- `_QERFuncTable_1` gained `m_pfnFormDialog` (modal, returns the closing button) and `m_pfnFormWindow`
  (non-modal window by id, with an optional callback when it closes). They are null in the Qt editor: a ported plugin keeps its Qt dialog for the
  Qt editor until Qt is removed, and picks the form when the pointer is set.
- ImGui editor (`radiant/imgui/plugins.cpp`): the form with ImGui, plugin windows (auto-sized, not
  dockable), the plugin API's message/file/folder/colour dialogs (refused with an error when a plugin
  opens one from a draw function), the Plugins menu (rebuilt when shown) and the plugins' shortcuts. The
  plugin manager passes the main window as `void*`; the ImGui editor passes null. Modal dialogs of size
  0 x 0 fit their contents.
- Toolbar (`radiant/imgui/toolbar.cpp`): the main toolbar and the plugins' buttons are described once in
  the core (`radiant/maintoolbar.cpp`, through the toolkit-free `Toolbar`; moved from `mainframe.cpp`,
  `camwidget.cpp`, `plugintoolbar.cpp`, with the hidden-buttons preference from `qtmisc.cpp`), built by
  both editors. ImGui: a strip under the menu bar, wrapping onto more rows in a narrow window; toggle
  buttons show their state; tooltips with the shortcut, as Qt; the toolbar's commands get their
  shortcuts (as Qt: a command only on the toolbar has a working shortcut); right click: the buttons to
  show (preference `ToolbarHiddenButtons`, the same as Qt's). The icons are the SVG files of `bitmaps/`
  and `plugins/bitmaps/`, rasterized with nanosvg (vendored, `libs/nanosvg`, approved) for the display's
  pixel density; a button without an icon shows the command's first letters. Differences: one strip
  (Qt: a main and a plugin toolbar, movable). Plugin toggle buttons are checked by their clicks, not by
  the plugin, as in Qt. With the Light theme the icons get the darker colours of Qt's light icons,
  changed in memory (Qt writes `bitmaps_light/` into the settings folder).
- Filter toolbar: described in the core too (`FilterToolbar_construct`, moved from the Qt `filterbar.cpp`,
  which now only builds it); `Toolbar::rightClick` gives a button a right click action (make
  structural/detail, func_group, Region Off, Show Hidden, a common texture: repeated right clicks cycle
  through the button's textures until the pointer leaves the bar, as Qt). ImGui: a strip on the right
  between the toolbar and the status bar, wrapping onto more columns in a short window; right click
  elsewhere on it: the buttons to show (one menu for all the toolbars, as Qt's). Not movable (Qt's
  toolbars are).
- GUI themes (`radiant/imgui/theme.cpp`, Misc > Theming > GUI Theme): "Radiant" (default: graphite,
  blue for what is active, amber for highlights, rounded, flat toolbar buttons) and ImGui's Dark, Light and
  Classic styles, kept in the preference `ImGuiTheme` (not Qt's `GUITheme`: Qt's seven themes are style
  sheets). Its value 0, once Dark, is the new default, so profiles that kept the old default get it. `Menu::addCallback` gained a check state for the menu's radio items.
- Application name: "Radiant" (`UI_appName`). macOS: the bundle's name (`Radiant.app`, `CFBundleName`,
  executable `Contents/MacOS/Radiant`), shown in the menu bar, Dock and Finder; the window title is the
  map. Windows and Linux: the window title is "Radiant - <map>" (Qt: the map), which the taskbar shows;
  Windows: the version resource's FileDescription/ProductName are "Radiant" (the file stays
  `radiant-imgui.exe`: `Radiant.exe` would be the Qt editor's `radiant.exe` on a case-insensitive disk);
  Linux: WM_CLASS "radiant", "Radiant" and the Wayland app id "radiant".
- Application packaging and icon. macOS: `Radiant.app` (CMake `MACOSX_BUNDLE`; `setup/macos/`:
  the `Info.plist` template and `icns.cmake`, which makes `radiant.icns` from `bitmaps/radiant.ico` with
  the system's `sips` and `iconutil` at build time). The bundle holds only the executable, Info.plist
  and the icon: the data files stay next to it in `build/install/`, and the core's app path is the
  bundle's folder (`environment.cpp`, which now finds the executable with `_NSGetExecutablePath`; it read
  a missing `/proc/curproc/file` and fell back to argv[0]). GLFW keeps the working folder
  (`GLFW_COCOA_CHDIR_RESOURCES` off). Windows: `radiant-imgui.exe` is a GUI program
  (`WIN32_EXECUTABLE`; MSVC links with `/ENTRY:mainCRTStartup` to keep `main`) with the icon as resource
  `GLFW_ICON` (`setup/windows/radiant-imgui.rc.in`), which GLFW's windows take too; not built or tested
  here (no Windows machine). Linux: the window icon from `bitmaps/radiant.ico` (`radiant/imgui/appicon.cpp`,
  `glfwSetWindowIcon`, decoded with stb_image).
- Self-contained macOS application (target `package-macos`, `setup/macos/package.cmake`):
  `build/package/Radiant.app` with the data files, modules, plugins and game packs of `build/install/`
  in `Contents/Resources/` (the app path when `Contents/Resources/modules` exists, `environment.cpp`)
  and the non-system libraries in `Contents/Frameworks/`, found by following `otool -L` from every
  binary; load paths become `@executable_path/../Frameworks/` (`install_name_tool`), every binary is
  signed ad hoc. The Qt editor, `qt.conf` and Qt's `themes/` are left out; the Qt libraries are in it
  while six plugins keep their Qt dialogs (they are not started). Not notarized; code in
  `Contents/Resources` (modules, plugins) would have to move to `Contents/PlugIns` for notarization.
- Maps opened from outside (`radiant/imgui/openfiles.cpp`): a .map dropped on the window opens it (all
  systems; GLFW's drop callback). macOS: the bundle declares .map documents (`Info.plist`: document type
  and the imported type `local.radiant-imgui.map`), so Finder's double click and Open With, a map dropped
  on the Dock icon and the Dock menu's recent maps open it. GLFW's application delegate gets an
  `application:openURLs:` method (Objective-C runtime) before `glfwInit`, where the maps that launch the
  editor arrive; such a map is opened in place of the last map; later ones after the save question, as
  Recent Files. Maps loaded, renamed or saved go to the system's recent documents (NSDocumentController,
  the Dock menu). Qt: none of this (its file opening is the command line).
- A map path on the command line is made absolute (both editors): a relative one was refused ("map path
  is not fully qualified").
- Clipper cursor: in clipper mode the pointer is a hand over the camera and the 2D view, as Qt.
- Wait window (`mainwindow.cpp`): during long operations (loading and saving maps and models, changing
  the game or engine path...) a small window shows the title and the message, centred, as Qt's. The
  operation runs outside the frame loop, so showing or changing it draws a frame there without mouse and
  keyboard input (Qt: an application modal window); held keys count as released afterwards. The views
  are not rendered meanwhile (`ScreenUpdates_Enabled`), as in Qt. The message is no longer printed to
  the console.

All plugin dialogs are ported (form in the ImGui editor, the Qt dialog kept for the Qt editor until the
user confirms the forms; then the Qt code goes):
- sunplug: ET-MapCoordinator.
- prtview: Load .prt (modal; path entry with a file dialog button), Portal Viewer Configuration (window,
  changes apply at once; colours with ImGui's colour editor instead of the colour dialog).
- brushexport: its window (collapse mode, Save / Save As, ignored materials list with Add / Remove and
  Return in the entry, options). The path choice moved to `callbacks::ChooseExportPath`, used by both.
- terrain_generator: its window. The generation moved out of the Qt dialog into `generate( Settings )`
  (with the selection and stored-size helpers), called by both: the Qt dialog fills `Settings` from its
  widgets. The form shows the selection size live (Qt: polled every 250 ms) and follows the texture
  browser's shader each frame (Qt: every 100 ms); rows appear by shape and mode as in Qt.
- bobtoolz: the nine modal dialogs in `dialogs/dialogs-form.cpp` (`Form*Box`, called by the `Do*Box`
  functions when the editor has forms), same defaults and results. Aperture Door Builder: Qt's tab rows
  are radio buttons, each followed by its tab's fields. The door texture lists load through
  `LoadExclusionList` (same file format) instead of the Qt list loader. The vis viewer ("BSP leafs") is a
  window with a sortable table (sorted by surfs visible, as Qt), Up / Down move the selection; closing
  it ends the viewer as in Qt.
- meshtex: Set S/T Scale, Get Info, General Function. `GenericDialog` makes no QDialog when the editor
  has forms: Show / Raise / Hide drive a form window, the base draws OK / Apply / Cancel (their action
  runs after the frame, Apply may show message boxes). Each dialog's settings are a struct that Apply
  reads; the Qt dialog fills it from its widgets first. Get Info's transfer fills Set S/T Scale's values
  and brings it to the front. General Function's T row says "old_T" (Qt: "old_S", an upstream typo).

Status: no Qt feature is known to be missing from the ImGui editor (the deliberate differences are noted
above: window layouts are applied at once and then free docking; fixed toolbars; line selection in the
console). What remains is the user's check of each panel and plugin dialog; each confirmed part's Qt code
is then deleted, and Qt leaves CMake once nothing uses it. The list to go through is
`QT-CHECKLIST.md`.

## Documentation

In `docs/`, for ET: Legacy and the ImGui editor: Markdown, made into HTML by the build (see COMPILING). Each tutorial comes
with its finished map. Own text and pictures: the sites below are sources of subjects and are credited, not copied.
Game facts are checked against ET: Legacy's source, editor facts against this one.

Done: the editor manual, the command reference, and 1, the basic tutorials 1 to 9. The maps were built in the editor by
the steps of the text, compiled without a leak and loaded in the dedicated server. `maps/08-leaks.map` leaks on purpose.
Also 2, the mapping guide (`docs/guide/`). Its numbers and light pictures come from compiled test maps, its script example
ran in the dedicated server. Its two maps were written by a script, not drawn in the editor.
Also 3, the game elements (`docs/game/`). The maps `elements`, `depot` and `tank` were written by a script too. In
the dedicated server a test script played the rounds of `depot` and `tank` until the Allies had won. Nobody has played them yet.
Also 4, the advanced techniques (`docs/advanced/`). The maps were written by a script, the letters made by Blender's own
export. Most pictures are drawn from the compiled maps by a script, as the editor does not show blending or fog. The
machines ran in the dedicated server; what players see has not been looked at in the game.
Also 5, releasing a map (`docs/game/08-release.md`), with the files of `depot`. Its `.pk3` was loaded by the dedicated
server from an empty home path. The tracemap, the menus and the command map have not been looked at in the game.
Also 6: links, shortcuts and the names of menus checked by script, everything read once more.
Also 7, the reference (`docs/reference/`): shader and compiler keywords, surface parameters, entity keys, compiler options and
tools, mouse controls, and what changed from GtkRadiant to NetRadiant, NetRadiant-custom and this editor. It replaces
upstream's wiki pages and shader manual, which are deleted. A script compared it with the sources: every word that ET:
Legacy's renderer, q3map2 and the shader editor know, and every option q3map2 lists, is in it. A change to the
keywords or options has to be entered there. Most of its pictures are from the docs of the Rust port of q3map2.
In a table, a row that begins with `code` can be linked by its first word in small letters (`#q3map_sun`): the shader
editors' links use this.
Also 8, what the original Level Designers Reference has and these pages lacked: weather and grass
(`docs/advanced/06-weather.md`), constructions in stages, campaign files, signs on the command map, the news, test commands,
a list of all script commands and a glossary. A script compared the list with the table in ET: Legacy's `g_script.c`.
`stages` ran in the dedicated server, which broke its wall step by step with `kill`; building it needs a player. A campaign
file was started there too. Rain, signs and news have not been looked at in the game.
Then the reference was read once more from beginning to end and compared item by item with these pages and ET: Legacy's source.
That corrected three statements (the voice list, **ALLIED_ONLY**, `r_showtris`) and added the rest, with a page on the less
common entities. Left out on purpose: what the game no longer does (`objflags`, `misc_constructiblemarker`) and repairing a
tracemap in a paint program. Its sample maps were compared by subject only.
The new script examples (storm, two things to carry) ran in the dedicated server; the rest of the additions comes from the source.

The reference itself is by Splash Damage, all rights reserved, so it is not in this repository. The ET game pack contains
edition 1.00: `install-gamepack.sh` copies it and lets **Help > ET Level Designers Reference** open it, as its web site is
gone. Edition 1.10 is used instead if someone puts its folder `LDR-1.10-offline` into `games/ETPack/docs`.

Sources of subjects for 2 to 5: https://etjump.com/tutorials/ (site source: BSD 3-clause),
http://www.pythononline.co.uk/et/tutorial.htm (no licence given), https://www.simonoc.com/pages/articles.html
(CC BY-NC-SA 3.0: not for commercial use, so its text does not fit this GPL project).

## Current task: terrain tool

Agreed on 2026-12-17: ground that is not flat is made and painted in the editor, outside and inside buildings. Work is on
the branch `imgui-terrain`. Steps 1 to 8 are done (2026-12-17).

What was looked at: the terrain of Fueldump, Goldrush and Oasis is a grid of triangles, mostly 256 units (Fueldump) or 128
units wide. A picture (`_indexmap`) gives each point a texture, and the compiler makes the shader names from it: `name_0` where
a triangle has one texture, `name_0to1` where it has two. EasyGen (`../EasyGen`) makes the same. Its author allows any use: take
the ideas and the shader templates, not the code. Our plugin Terrain Generator makes random shapes once, without editing.

What it shall be:

- A terrain is an object of the map: a grid of heights and a texture for each point. The editor makes ordinary brushes from it
  (detail, triangles on top, caulk elsewhere) in a `func_group`, so that other editors and every q3map2 can use the map.
- A map can have several, each with its own grid size: about 128 outside, 32 or 64 in a room.
- Squares can be switched off: for rooms that are not rectangles, cellars and stairs.
- It can be upside down, as the ceiling of a cave. Planned for from the first step.
- The brushes are detail and do not close the map. On request a structural caulk floor is made under it.
- It stays editable after saving and opening the map again.
- Existing terrain, such as Goldrush's, can be made into one with a menu item.
- Each point has one height: no overhangs. For those see "Tunnels that bend and branch" in the future tasks.

Limits of the compiler (`GetIndexedShader` in q3map2's `surface.cpp`), to plan around:

- A point has exactly one texture, so a fade always runs from one point to the next. Sharper borders need more points there.
- A triangle with three textures shows only the lowest and the highest number. The paint tool has to avoid or report it.
- The picture is stretched over the bounds of the entity, seen from above: nothing else may be in the `func_group`.

Steps, each usable by itself:

1. The object (done): `radiant/terrain.*`, Brush > Terrain > Make Terrain, Terrain Settings. Made of the selected brushes:
   place, size and texture; squares, thickness, floor or ceiling; saved and loaded, undo, move, copy, linked copies.
   Not done: the caulk floor.
2. Sculpting (done): `radiant/imgui/sculpt.*`, Brush > Terrain > Sculpt Terrain. A round brush in the 3D view: raise, lower,
   smooth, flatten, ramp, noise, holes; radius and strength. Only the brushes that change are made again (`TerrainEdit`):
   19 ms a frame with a radius of 1400 units on 8192 brushes. Not done: sculpting in the 2D views.
   For this, requests for a frame now post one event instead of one for each changed object (`wakeUp` in `main.cpp`): macOS
   took seconds for thousands of them.
3. Painting (done): the tool Paint in the Sculpt window; up to 16 textures, each with a scale; by hand or by slope and height.
   `terrainshaders.cpp` writes the picture and the shaders when the map is saved, named after the map, so that two
   versions of a map do not share them. `terrainview.cpp` draws the paint in the camera by the rule of the compiler, over
   brushes with `common/terrain`. Checked against a compiled `.bsp`: shaders, alpha and texture coordinates of all corners.
   The compiler shows only two textures in a triangle: `TerrainData::removeTriples` changes single points after each
   stroke. One triangle is left wherever three regions meet, which no change of single points can avoid (Sperner's lemma);
   a button makes a band of one texture between the others.
   Steps and landmines (done): each texture has them, by default as its own shader has them; they are written as
   `surfaceparm` in the painted shaders. The compiler puts those on the sides of the brushes in the `.bsp` too, as in the
   game's Goldrush, Fueldump and Battery, so the game goes by them and not by `common/terrain`. Not tried in the game.
   The words are not in the code: the `.game` file lists them, `terrain_steps="grasssteps ..."` and
   `terrain_flags="landmine"`, and the window shows a box for what is listed. `install-gamepack.sh` adds them to
   `et.game`. Not done: a region that cuts a painted terrain
   compiles with the paint at the wrong place (the picture is stretched over the brushes that are left).
4. Roads (done): the tool Road in the Sculpt window. `terrainroad.cpp` has the curve (centripetal Catmull-Rom; the heights
   apart, monotone, so that the road has no humps between its points) and brings the ground to it. The points are only in
   the window, not in the file: the terrain keeps no more than heights and paint. The ground before the road is kept until
   something else changes it, so that a road can be made again otherwise.
5. Fewer brushes (done): `terrainmesh.cpp` joins two right triangles to a larger one, again and again, where all points
   between stay within `TerrainData::join` units of it, have one texture and no hole begins. The neighbour on the long side
   must do the same, so there are no cracks. The largest have short sides of 1024 units at most. It is done at every step
   of a stroke: about 2 ms on 64 x 64 squares. Flat ground of that size has 128 brushes instead of 8192. The setting is in
   the file (version 4; older terrain has it off), the heights that were sculpted are kept as they are. Squares divided the
   other way than usual are never joined. Not done: joining where two textures fade evenly.
6. Pictures of heights (done): `terrainpicture.cpp`, Brush > Terrain > Import and Export Height Picture. Reads PNG, TGA, BMP,
   JPEG, PGM (stb_image, 8 or 16 bits) and square 16 bit RAW; writes PNG with 16 bits, with the heights of black and white
   in a text chunk, so that the same ground comes back exactly. North is at the top. Larger pictures are averaged. Not done:
   TIFF, EXR and GeoTIFF (they need a library), a preview, turning the picture, pictures of paint.
7. Existing terrain (done): `terrainimport.cpp`, Brush > Terrain > Make Terrain from Ground. Finds the grid, the heights and
   the diagonals in the surfaces of the selected brushes, and the paint in the picture and the shaders that the `func_group`
   names, also by the old keys `alphamap`, `layers` and `shader`. The picture is read as q3map2 does it: stretched over the
   bounds, so Goldrush's 58 x 43 pixels for 58 x 45 points give the paint that the game has. What does not fit is listed and
   left. Of Goldrush's 2005 brushes 1918 fit; 87 are at steps, beside the grid or half squares. Checked by compiling both
   maps and comparing 7956 places: the same heights within half a unit, textures and blending. Brushes that stay in a painted
   `func_group` get one texture each, as the picture is no longer theirs. Not kept: more stages of the shaders
   (`textures/detail_sd/sanddetail` on Goldrush). Compiled maps have no source to read; a decompiled one is worth a try.
   The Rust port of q3map2 reads `.pcx` pictures since 2026-12-17, with the same result as the original compiler.
8. Textures by slope (done): the choice "By slope" beside "Paint by hand", for each terrain (`TerrainSlope`, file format 5).
   The compiler still gets `_indexmap`, with the same index everywhere, so the brushes keep `textures/common/terrain` and the
   only shader, `name_0`, has both textures and `q3map_alphaMod dotProduct2scale ( 0 0 1 min max )`. The compiler averages the
   normals at each point before that (`SmoothMetaTriangles`, by the 179 degrees of `q3map_terrain`, also without `-meta`);
   the camera does the same. Checked in the .bsp of both compilers: the alpha of all corners is within 1 of 255 of a
   calculation from the brushes; a floor, a ceiling, joined triangles, and a painted terrain above one by slope. One shader
   means one kind of steps for the whole terrain.
9. Manual (done) and a tutorial with an example map (done): `docs/tutorials/09-terrain.md`. Its map was made in the editor by
   the steps of the text (the player start and the two lamps were written into the file): painted ground with a road,
   rocks by slope, a dirt cellar under a house. 1212 brushes, 43 surfaces, no leak, loaded by the dedicated server.
   Open: tests in the game: collision, light, steps, landmines, the fading by slope.

Later, if wanted: a model instead of brushes.

Decided:

- The heights are in `<name>.map.terrain`, beside each map file that is written (also backups, autosaves, recovery copies).
  The group's key `_terrain` has a hash of its data, which is never changed, only replaced: so undo and copies need no
  code of their own. `_terrain_origin` is only for finding the place again when brushes were changed.
- Brushes changed by hand, or a terrain turned or scaled, are noticed by comparing them with what the data gives; the
  editor asks before it makes them again.
- It is part of the editor, not a plugin. The Qt editor keeps the files but has no menu for it.
- A terrain is a group (`groups.h`), so selecting, moving and copying it as a whole came for free.

## Future tasks

Ideas with a plan, not started. Each needs the user's go-ahead first.

### Roads that stay editable

Wished by the user on 2026-12-17, after trying roads ("feels right"). Now the points of a road are only in the Sculpt
window, and gone when the map is closed. To keep them, the `.map.terrain` file would hold for each road its points,
raises, width, sides and texture. The hard part is the ground: to make a road again, the ground without it is needed.
Either the file keeps the heights and the paint from before the roads too, and sculpting changes those, with the roads
made on top each time; or it keeps for each road what it replaced, which is wrong once the ground there was sculpted. The
first is cleaner. Roads would then be listed in the window, to choose, change and delete.

### Windows and Linux

Decided on 2026-12-17: the editor supports macOS, Windows and Linux. Needed before Qt is removed. The user builds and
tests on Windows and Linux; what they find is fixed here. Open besides that:

- The GitHub workflow (`.github/workflows/build.yml`, rewritten on 2026-12-17, not run yet) builds the ImGui editor for all
  three with CMake and `-DRADIANT_QT=OFF`, started by hand. Windows: a zip with the libraries of MSYS2. Linux: a `.tar.xz`
  for systems with the C library of Ubuntu 24.04 or newer. macOS: `package-macos`, Apple silicon, macOS 15 or newer.
- `RADIANT_QT=OFF` leaves out the Qt editor, `libs/qtutil` and, by `#ifdef RADIANT_QT`, the Qt dialogs of the plugins. This
  marks what can be deleted there later.

### Ideas from TrenchBroom

Reimplement the behaviour, copy no code (TrenchBroom is GPL version 3 or later). The agreed order; each is its own
commit and is checked against what Radiant has before it is built. A change to the mouse controls is asked first.
Done: grid on faces, outlines in the 3D view, mouse hints, corner snapping, Cmd+scroll selection, isolate, stamping a face,
duplicating by dragging,
problem list, entity browser, drawing shapes directly, search by property, sweep tool, UV editor, replacing
textures by pictures, matching the clip plane to a face, groups, linked groups.

Last: groups in linked groups.

### Tunnels that bend and branch

For caves where a floor and a ceiling of the terrain tool are not enough: passages in any direction, with branches, shafts and
overhangs. After the terrain tool, with its painting and shaders. Ideas, to be decided then:

- Drawn as curves with a width at each point; the junctions are joined by themselves. Or a block from which rock is carved.
- The surface is made of triangles, not of one height for each point. Brushes for it must be convex, so each triangle gets its
  own thin brush or the result is a model with clip brushes; a caulk hull around it keeps the map closed.
- The picture for the textures is seen from above and cannot tell floor and ceiling apart: the blending needs another way, such as
  `q3map_alphaMod` by slope, or one group for the floor and one for the ceiling.

### Our own game pack for ET

So that the editor can be given to map designers with everything in it. `package-macos` already takes the game packs along,
but ETPack has no licence file and `download-gamepacks.sh` calls it proprietary. Written new, in this repository:

- `et.game`, build menus and shader list: short, plain settings.
- Entity definitions. The source is what ET: Legacy does with each entity: the spawn table (`g_spawn.c`), the keys read with
  `G_Spawn*`, and the `QUAKED` comments, which most entities have. Its licence is the GPL version 3 or later with extra
  terms: text copied from it keeps that licence, so write the descriptions in our own words. Compared on 2026-12-17:
  the present file has 120 definitions, all but `_decal`, `_skybox` and `worldspawn` in the game's table or item list.
  About 40 entities of the spawn table are missing, such as `func_button`, `func_train`, `trigger_push` and
  `target_counter`; check first which of them work in ET. Keys of its own: the game reads `trunkhight` (its spelling) while
  the file offers `trunkheight`, which does nothing.
- Pictures for `textures/common` (clip, trigger, hint, origin...): the game has the shaders, but not the pictures that the
  editor shows. ETPack has them in `common.pk3`.
- Texture tags and the splash picture: new or none.

### The full ETPack for map designers

Beyond the 520 KB that are installed, ETPack (74 MB) has things worth having when building a map: about 150 models that are
not in the game's files (furniture, vases, chandeliers, rocks, trees, vehicles), textures for lights and skies, and the
goldrush source map. Make them easy to get and to use, for example as a download that the editor unpacks and adds to the
Extra Resource Paths.

- The licence has to be cleared first, also for the mappers: as these files are not in the game, a map that uses them has
  to bring them in its own pk3. Ask the people of the GtkRadiant gamepacks project.
- Warn when a map uses files that the game does not have, and name them for the pk3.

### Game extensions, first one: start positions from the ET script

Agreed on 2026-12-17, in three steps:

1. Done: loading extensions by game, and the notifications they need (see "Game extensions" in the deviations).
2. Done: the ET extension `etscript` (see "Start positions" in the deviations).
3. Done: documentation (`docs/manual/12-plugins.md`, the tank tutorial), and tests with goldrush and all example maps.

### MCP server: an AI agent helps build maps

An MCP client (Claude Code or another) works in the running editor alongside the user: "select these and make
them a door". For writing whole maps it is not needed: an agent can write `.map` text and the editor load it.

Connection (proposed):

- The editor has a local socket server: off by default, switched on in a menu, reachable from this machine
  only, perhaps with a token. The console and status bar show that an agent is connected and what it does.
- A small program, `radiant-mcp`, is started by the client over stdio and passes the requests to the editor.
- Requests run on the main thread between frames (`UI_postCall`): the core is not thread-safe.
- Each editing call is one undo step. Files are written only through Save.

Tools:

- Read: summary of the map, entities and keys, selection, brushes in a region with the texture of each face,
  entity classes with keys, spawnflags and descriptions, texture search, camera position. Answers are paged or
  limited to a region, for large maps.
- Screenshots of the camera or a 2D view, for the agent to check its work.
- Edit: brushes from a box or planes, entities and keys, textures, CSG, move, rotate, clone, delete, group,
  select by criteria.
- Any registered command by name (the command palette's list), for the rest.
- Compile: run a build; the result is finished, failed with the error, or leaked with the trail.
- Building blocks: room (wall thickness, textures), doorway, stairs, light grid.

Steps, each usable by itself:

1. The connection, the read tools and screenshots.
2. The editing tools, with undo.
3. Compiling and the building blocks.

Open questions, for the user to decide before the start:

- The `radiant-mcp` program (recommended), or MCP's HTTP transport in the editor: no second program, but an
  HTTP server to write.
- A header-only JSON library, such as nlohmann/json: a new dependency, so it needs approval.

Compile results need a compiler with `-connect`; the Rust q3map2 port had none when this was planned (December 2026).

## Running

Fetch a gamepack (`PACKFILTER=ETPack BATCH=1 sh download-gamepacks.sh`); the build installs packs from
`games/` into `build/install/gamepacks/`. The game directory is asked on first start, or set
`EnginePath` in `et.game/local.pref` in the settings folder (see `COMPILING`).
The build installs only the editor's part of a pack. ETPack's textures (caulk, clip...), shaders and models are found
with `games/ETPack/` as an Extra Resource Path (Preferences > Game > Paths).

## Qt footprint (start of phase 1)

Files using Qt classes: ~115 in `radiant/` and `libs/gtkutil/` (now `libs/qtutil/`), 23 in plugins. Most: `qtdialogs.cpp`,
`entityinspector.cpp`, `mainframe.cpp`, `build.cpp`, `texwindow.cpp`, `surfacedialog.cpp`, `dialog.cpp`,
`layerswindow.cpp`, `select.cpp`, `camwindow.cpp`. Core files without Qt: `brush`, `patch`, `selection*`,
`renderstate`, `undo`, `eclass*`, `referencecache`, `winding`.

## Deviations from upstream

- Settings folder (`radiant/environment.cpp`, both editors): the place the system has for settings, under the editor's
  own name and without a version number: `~/Library/Application Support/Radiant/`, `%APPDATA%\Radiant\`,
  `$XDG_CONFIG_HOME/radiant/`. Upstream: `~/.netradiant/1.6.0/` and `%APPDATA%\NetRadiantSettings\1.6.0\`, where the two
  programs overwrote each other's settings and a new version number started without any. The first start (no `radiant.log`
  in the new folder) copies the former settings and leaves them as they are. Logs and temporary files stay in the same
  folder. Portable: `settings/`, which had a `1.6.0/` in it.
- Paths are UTF-8 on every platform and can have any letters (both editors); upstream refused to start when the settings
  or the editor were in a folder with one outside ASCII. Windows: the manifest of radiant-imgui.exe
  (`setup/windows/radiant-imgui.manifest`) makes UTF-8 the code page of the program, so `fopen`, `getenv` and the `...A`
  functions need no changes. Windows before version 1903 ignores it, and the Qt editor has no manifest: there such a path
  is still refused. Only ASCII letters change case in `string_to_lowercase`, `LowerCase` and the hashes. The bundled font
  has no Chinese, Japanese or Korean letters: such names work, but show as question marks.
- The name is in one place, `RADIANT_APP_NAME` in `CMakeLists.txt` (see `COMPILING`). The first line of the generated
  terrain shaders and the text key in height pictures stay as they are: files are recognised by them.
- The version is of the editor itself and comes from the git tag, `v<year>.<month>.<patch>` (`COMPILING`); upstream's is
  1.6.0. The folders with 1.6.0 in `environment.cpp` are the former ones, from which the settings are copied.
- ImGui editor: messages before its window exists (data files of another version, a path that cannot be used) are shown by
  the system (`radiant/imgui/startupmessage.cpp`; on Linux on stderr only). They crashed the editor.
- First start with ET: the engine path is the folder of ET:Legacy on every platform, if it is found where its packages
  put it.
- Crash recovery (`radiant/recovery.cpp`, both editors): each running editor has a locked record in
  `<settings>/<game>/recovery/`, removed when it closes, which names its map and the newest copy of its unsaved
  changes: the last autosave or snapshot, or the copy the crash handler writes next to the record. The next
  start offers the copy of a record nobody has locked, if it is newer than the saved map. It opens under the
  map's name, as modified. The copies are not deleted. macOS's own question after crashes, about reopening
  windows, is switched off in the ImGui editor (`OpenFiles_install`). Windows: no crash handler, only autosaves (not tested).
- Map compiler (both editors): the q3map2 of Preferences > Build > Map Compiler, else `q3map2.<processor>` next to the
  data files (`-DRADIANT_Q3MAP2=<file>` puts it there, also in the packaged Radiant.app). Every command that runs the
  editor's q3map2 also gets `-fs_homepath` and, for `-light`, `-gpu` (Preferences > Build, on by default; a compiler
  without it warns and lights on the CPU). This is done when the build starts (`build_completeCommand`), so the build
  menus of game packs and users stay as they are. Used for decompiling and auto caulk too. If there is none, a
  message says where to set it. Upstream knows only the one next to the editor.
- Run Engine After Compile (both editors): for ET the engine is ET:Legacy, if it is in the engine path, started with
  `fs_basepath` and `fs_homepath` of the editor. Engine to Run may be a full path. A message says if there is no engine;
  the console warns if the map is not in a `maps` folder the game reads. Upstream ran an empty or missing command.
- Home path (`HomePaths_Realise`, both editors): for ET it is ET:Legacy's folder: `~/Library/Application Support/etlegacy`
  on macOS, `~/.etlegacy` on Linux, `Documents/ETLegacy` on Windows. The `.etwolf` of the game description is used
  only if it exists and ET:Legacy's does not (macOS never creates it). Other games on macOS: `Application Support/<name>`
  is found, upstream lacked a slash. Preferences > Game > Paths > Home Path overrides it all. On a first start on macOS the
  engine path suggested for ET is `/Applications/ETLegacy`, if it exists. Linux and Windows are not tested.
- Leak trail (`radiant/points.cpp`, both editors): Next/Previous leak spot visit every point. Upstream skipped the first
  and never reached the last, so a trail of two points could not be followed; one of a single point was read past its end.
- Scene callbacks (both editors): `addSceneChangedCallback` returns an id and the views unregister in their destructors.
  Quitting with the Vis Viewer open crashed, as the plugin removed its lines after the views were gone.
- The 2D background image shows at once (both editors); it waited for the next redraw of the view.
- Links to a place in a manual page (`radiant/url.cpp`, both editors): macOS drops the `#...` of a `file://` address, so a
  small page in the settings folder (`manual-link.html`) is opened, which leads there.
- ImGui editor: the first preferences page shown is the first one with settings, not an empty heading.
- `model2` (both editors, `plugins/entity/attachedmodel.h`): the model that the games draw with a brush entity is shown
  at its origin: the centre of the `common/origin` brush, else the `origin` key. With `modelscale` for `script_mover`,
  without `angles`, as its brushes are not turned in the editor either. It is only drawn: not in the scene graph, not
  selectable, not part of the bounds. `Renderable::drawsOutsideBounds` keeps it visible when the brushes are out of view.
  The entity modules depend on the brush module for this. Upstream shows nothing. Where the script puts
  them at the start: see "Start positions".
- Game extensions (both editors, `Radiant_loadExtensions` in `radiant/editor.cpp`): plugins in `extensions/` that are loaded
  only if the `.game` file names them, `extensions="one two"`. Otherwise they are ordinary plugins; CMake:
  `radiant_module(name extensions SOURCES ...)`. A missing one is a warning in the console. New in the plugin interface
  (`include/qerplugin.h`): `isMapOpen`, `mapOpenChanged_connect` (a map was opened, or is about to be closed) and
  `editorActivated_connect` (the editor has the focus again, so a file may have been edited elsewhere). Plugins built
  for upstream have to be built again, as before.
- Start positions (both editors, extension `contrib/etscript`, loaded for ET): carries out the `spawn` events of the map's
  script and draws what starts elsewhere than it is in the map as a tinted copy, which cannot be selected. Models are drawn
  with their own renderables through a renderer that moves them; entities of brushes without a `model2` as outlines.
  - Read: `<map>.script` beside the map, else from the files of the game; again when the editor gets the focus.
  - Carried out: `faceangles`, `attachtotag` (tags of MD3 and MDC models), `followspline`, `gotomarker`, `setposition`,
    `setstate` and `trigger` of the entity itself. A move of more than 2 seconds is a drive: the copy stands at its start.
    Conditions and `wait` are ignored. `followpath`, `changemodel` and `create` are named in the console, as are mistakes.
  - Menu Plugins > ETScript: show or hide (remembered), and read again, which also lists the positions.
    `m_pfnQERPlug_GetCommandState` in the plugin table (`include/iplugin.h`) gives a command a tick in the menu.
  - `install-gamepack.sh` adds `extensions="etscript"` to the installed `et.game`; ETPack itself is not changed.
  - Compared with `etlded` on goldrush: within 1 unit, but 4 for `tag_wfront` of the truck, where the server's `.tag`
    file differs from the model that players see.
- Checks by plugins (Problems window, not in Qt): a plugin registers a `MapCheck` through `mapCheck_add` (`include/qerplugin.h`,
  null in the Qt editor); each is one kind in the window and can be switched off. `etscript` uses it for the spawns of the teams
  (`spawncheck.cpp`): no `team_WOLF_objective`, a team without points, or with none active at the start. Points that a `spawn`
  event switches with `alertentity` count as active. The rules are from ET: Legacy's source, not tried in the game.
- Skins of models (both editors): the key `skin` of `misc_gamemodel` is read as in ET, a `.skin` file with one
  `surface,shader` per line (`plugins/entity/skincache.cpp`). Upstream knew only Doom 3 skins there and showed such models
  without textures. Not for `misc_model`: q3map2 does not read the path of a skin file from that key.
- Autosave (both editors): every change counts (`MapFile::changes()`); upstream compared the length of the undo list,
  which missed a change made after an undo, and layer changes. A map without unsaved changes is not autosaved.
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
- Qt UI: the model browser dialog of the entity inspector opens over the main window instead of the
  inspector window.
- `shortcuts.ini` is always written in Qt's portable text ("Ctrl+Z"). Upstream wrote Qt's native text, which
  on macOS is symbols ("⌘Z") that its own reader does not parse.
- A key the `Shortcut` type cannot represent (media keys etc.) is refused in the shortcut editor with a
  warning instead of being stored.
- Preferences that were loaded but that nothing registered are saved back unchanged (upstream dropped
  them). The Qt and ImGui editors register different UI preferences in the same files, and a plugin not
  loaded no longer loses its settings.
- ImGui editor: SIGTERM quits like closing the window, without the save prompt (the map is not saved;
  preferences are). The clipboard holds map clippings as plain text, so copying between the Qt and ImGui
  editors does not work (the Qt editor uses its own clipboard format).
- `shortcuts.ini` entries of commands that the running editor does not have (the other UI's, plugins not
  loaded) are saved back unchanged; upstream dropped them.
- The build menu is rebuilt when it is about to show, not when the build list is edited (a torn-off Qt
  build menu keeps the old list until shown again); the same for Modify > Repeat.
- ImGui editor: two commands on the same shortcut: the first by name runs (Qt runs none and reports an
  ambiguous shortcut). Held keys repeat at ImGui's rate.
- In-tree assimp is linked statically into `assmodel` (upstream: shared `libassimp_`); its `-Werror` is off.
- ImGui editor: changes to layers (new, rename, delete, colour, order, moving objects between them) mark the map as
  changed (`MapFile::setUnsaved`), so closing asks to save them. They have no undo step and were lost silently; the Qt
  layers window still behaves so.
- ImGui editor: the views are opaque and show the background colours of the settings; before, the window colour showed
  through (`viewfbo.h`).
- Shader tags: the search expression was read from a buffer that no longer existed, so tags were missed (both editors).
- Model warnings (`plugins/assmodel/plugin.cpp`, both editors): what assimp reports while a model loads is printed at
  its end, once per message, with the model's name and the count. goldrush had 656 equal lines from two models.
- ImGui editor: HTML in the plugins' message texts (line breaks, links) is shown as plain text; links are not clickable.
  MeshTex's General Function has no step buttons.
- Memory errors found with clang-tidy, fixed for both editors: PCX images with padded lines wrote past their buffer,
  paletted TGA images could read past their palette, scaling an image one pixel high read past it, spawn flags with an
  invalid bit in `.ent`/`.fgd` files were written outside the list. bobToolz: the Aperture Door crashed on a tiny brush,
  Corner Style stairs with one step used a point that does not exist, the Tree Planter ended the wrong model name and
  hung on a settings file without a closing bracket.
