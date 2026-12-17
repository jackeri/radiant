# What changed since GtkRadiant

This editor is the fourth in a line. If you know one of the others, or follow a tutorial written for it, this page tells
what is different here.

| Editor | Since | What it is |
|---|---|---|
| **GtkRadiant 1.5** | 2006 | A rewrite of id Software's editor |
| **NetRadiant** | 2008 | Continues 1.5. Made for Nexuiz, later Xonotic, by Rudolf Polzer and others |
| **NetRadiant-custom** | 2017 | Continues NetRadiant. Garux changed nearly every part of it, and moved it from GTK to Qt |
| **This editor** | 2026 | Continues NetRadiant-custom, with a new interface made with Dear ImGui |

GtkRadiant 1.4 and 1.6 are relatives, not ancestors: 1.6 goes on from 1.4, without the rewrite. Most tutorials for
Enemy Territory show 1.4 or 1.5.

For ET they all use the same kind of `.map` file, so a map can be moved between them. Only maps in the Valve 220 format
need NetRadiant-custom or this editor.

## If you come from GtkRadiant

These are the things you notice first. Keys that changed are in **bold**.

| In GtkRadiant | Here |
|---|---|
| Arrow keys move the camera, **,** and **.** sideways | **W A S D** too, as in the game |
| Select with Shift and the left button | A plain click selects. Click again for the object behind |
| Esc deselects | The same, also **C** |
| Backspace deletes, Del zooms in | All three delete: **Backspace**, **Del** and **Z** |
| Ctrl+M makes a brush detail | **Alt+D**. Ctrl+M now moves brushes into an entity |
| Ctrl+Shift+S makes it structural | **Alt+S**. Ctrl+Shift+S now scales by numbers |
| Only in the 2D views can you draw and cut | Everything works in the 3D view too |
| Caulk all, then texture what is seen | The same, or let **F4** put caulk on the faces nobody sees |
| Shift+S opens the patch inspector | Its work is in the **surface inspector** and the **Curve** menu |
| BobToolz for stairs and arches | [Shapes](../manual/05-brushes.md#shapes) and **Sweep Faces**, drawn in the view |
| Compile in a separate window | The status bar shows the progress, **Build Messages** the mistakes |

All keys are in the [command list](../manual/commands.md), the mouse in [Mouse controls](07-mouse.md).

## What NetRadiant added to GtkRadiant 1.5

- **Change shortcuts** in a dialog.
- **Space** copies without changing the names of targets. **Shift+Space** gives new names.
- **Move brushes into an entity** and out of it, without typing its keys again.
- The **clipper** shows with a line which side is cut away.
- **Rotate and scale windows** stay open while you work.
- Lines for `target2`, `target3`, `target4` and `killtarget`, not only `target`.
- Models in **`.obj`** format, with the textures named in their `.mtl`.
- Folders named **`.pk3dir`** are read like a `.pk3`.
- **Portable** settings: a folder `settings` beside the editor keeps them there.
- The settings have their own folder: see [Settings folder](../manual/01-setup.md#settings-folder).

The compiler got the most: floodlight, [smoother light samples](05-compiler-options.md#quality), exposure, blending by
slope with limits, minimaps, a better way back from a compiled map to a `.map`, outlines as in a cartoon, and sRGB
colours.

## What NetRadiant-custom added

Several hundred changes. The most important ones:

**Views and selecting**

- Full work in the **3D view**: draw, cut, move, rotate and stretch there.
- Click again to go **through** the objects under the pointer; paint a selection by dragging.
- **Tab** shows the selection, **Alt+right-drag** turns around a point.
- Smooth edges (MSAA), sharper textures at a distance, skies from shaders.
- Large maps are faster to load, draw and undo.

**Brushes and patches**

- A new **clipper**, whose points catch on corners and edges.
- Edit **corners, edges and faces** freely, with new corners added by a click.
- **Extrude** faces, **merge** anything into one convex brush, a tool for hollow shells.
- **AutoCaulk** for the selection.
- **Thicken** patches, better caps, MeshTex.
- A tool that moves, turns, stretches and slants at once.

**Textures**

- The **UV tool** to place a texture in the view, with lines that catch.
- Copy a texture **seamlessly** around corners and onto patches. Paint textures by dragging.
- Texture lock that also holds when you stretch, slant or move single corners.
- Three **map formats** (axial, brush primitives, Valve 220), changed into each other when you paste.
- Search in the texture browser, tags, a shader editor with colours and completion.

**Entities, order, building**

- A **model browser** and over 40 model formats.
- Connected entities: select what an entity targets, and what targets it.
- **Layers**.
- Build only a **region**, and start the game after a build.

The full list is in the [change log](../changelog-custom.txt). The compiler got a packer for `.pk3` files, sky light for
parts of the sky, light from several different skies, and many corrections.

## What is new in this editor

**The window**

- Every panel can be docked, stacked in tabs, or pulled out of the window onto another screen.
- **View > Layout** changes the arrangement at once, without a restart.
- The **command palette** (**Alt+P**) finds any command by its name.
- A strip at the bottom of each view tells what the mouse does there.
- **Alt+W** shows one view large but keeps the panels.

**Building**

- **Shapes**: draw stairs, an arch, a cylinder or a pipe like a brush, and change the numbers afterwards.
- **Sweep Faces** leads faces around a bend, an S or a spiral stair.
- Dragged faces catch when a corner reaches the grid.
- **Shift+Alt+drag** moves a copy.
- **Isolate** (**Alt+H**) hides all but the selection.

**Textures**

- The **UV editor** shows a face flat, with its texture.
- **Favourites** and the last used textures in a bar over the browser.
- **Find / Replace** shows both textures, and a list of all that the map uses.

**Entities**

- The **entity browser**: drag an entity from its picture into a view.
- Entities are drawn as simple models instead of boxes.
- **Search Entities** by any key and value, also with typing mistakes.
- The inspector edits several entities at once, and offers the names of targets, models and sounds.
- The model in `model2` is shown, and in ET also [where the map script puts things](../manual/12-plugins.md#etscript)
  when the game starts.

**Keeping order**

- **Groups** that can be opened with a double click.
- **Linked copies**: change one, and all change.

**Safety and building the map**

- **Problems** finds mistakes while you work.
- After a crash the editor offers the last unsaved changes.
- The status bar shows the build, with a **Stop** button and the result.
- The compiler that comes with it can use the graphics card for the light.
- ET: Legacy is found and started by itself.

**Seeing**

- Outlines and the grid on faces in the 3D view.
- Faces with the same texture are drawn in one go: a frame in a large map that took 88 ms takes 24.

## What works differently than in NetRadiant-custom

| NetRadiant-custom | Here |
|---|---|
| The window layout is chosen in the preferences, then restart | **View > Layout**, at once; then move panels as you like |
| Toolbars can be moved | They stay in place. Right-click one to choose its buttons |
| Text in the console is selected by letters | By whole lines |
| A double click opens a texture folder (on a Mac) | One click |
| A double click on a brush face merges the brush with the cut point | It puts the cut along that face. **Preferences > Clipper** has the old way |
| Seven colour schemes | Four, in **Misc > Theming** |
| The font of the views is chosen by its name | By its file |
| Layers are lost without a question if you close the map | The editor asks to save them |
| Copy and paste between two open editors | Works between two of these, not between this one and the Qt one |

Groups and linked copies are `func_group` entities with extra keys, the same as TrenchBroom writes. Other editors keep
them, but there a change to one copy stays in that copy.
