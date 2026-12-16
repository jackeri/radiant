# The window

![The editor with a small map](../images/m-window.png)

On the left are the **views**: the camera in 3D and a 2D view. On the right are the **panels**: textures, the entity
inspector and the console. The main toolbar is at the top, the filter bar at the right edge, the status bar at the
bottom.

## Arrange the windows

Every view and panel is a window that can be docked anywhere:

- Drag its **tab** to move it. Marks show where it can go: beside another window, or into it as another tab.
- Drag the **border** between two windows to resize them.
- Close it with the cross. **View** opens it again.

The arrangement is kept for the next start.

### Layouts

**View > Layout** arranges everything at once:

| Layout | Arrangement |
|---|---|
| **Default** | Camera over a 2D view, panels on the right |
| **Regular** | 2D view, camera and entity inspector side by side |
| **Regular Left** | The same, with the first two columns swapped |
| **Split (4 views)** | Camera, top, front and side view together |
| **Floating views** | Four free windows |

![The split layout](../images/m-split.png)

**Windows Outside the Main Window** lets you drag a window out of the editor, onto a second screen for example. It is
off at first on Linux.

### More room for a view

- **F12** shows the view or texture browser under the pointer over the whole window. Press it again to go back.
- **Alt+W** does the same but leaves the panels visible. In the split layout, **Ctrl+Tab** then goes to the next 2D
  view.
- **F11** is full screen.

## Panels

| Panel | Key | What it is for |
|---|---|---|
| **Console** | **O** | Messages, and the output of the compiler |
| **Texture Browser** | **T** | [Find and apply textures](06-textures.md) |
| **Surface Inspector** | **S** | [Numbers for how a texture lies on a face](06-textures.md#surface-inspector) |
| **UV Editor** | | [The same with the mouse](06-textures.md#uv-editor) |
| **Entity Inspector** | **N** | [Keys of the selected entity](08-entities.md#entity-inspector) |
| **Entity Browser** | | [Pictures of entities to drag into the map](08-entities.md#entity-browser) |
| **Entity List** | **Shift+L** | [All entities of the map](08-entities.md#find-entities) |
| **Model Browser** | **/** | [Models to place](08-entities.md#models) |
| **Layers Browser** | **L** | [Layers](09-organising.md#layers) |
| **Shapes** | | [Draw stairs, arches and cylinders](05-brushes.md#shapes) |
| **Problems** | | [Mistakes in the map](10-compiling.md#problems) |

The same key closes the panel again.

## Find any command

**Alt+P** opens the **command palette**. Type parts of a name, choose with the arrow keys and press **Enter**. It also
finds recent maps and builds, and shows the key of a command, so you can learn it.

![The command palette](../images/m-palette.png)

**Edit > Shortcuts...** (**Ctrl+Shift+P**) changes keys: select a command, click **Edit** and press the new key. If
another command has it already, you are asked. Changed keys have a star, **Reset** brings back the original.

[Commands and shortcuts](commands.md) lists all of them.

## Toolbars

Point at a button to read its name and key. A right click on the bar chooses which buttons are shown. Undo, the
console and a few others are hidden at first.

### Filter bar

The bar on the right hides kinds of objects, see [Filters](09-organising.md#filters). Many of its buttons also do
something with the selection on a **right click**:

| Button | Right click |
|---|---|
| Structural, Details | Make the selection structural or detail |
| Func_Groups | Make a `func_group` of the selection |
| Caulk, Triggers | Give the selection that texture |
| Clips | `clip`, and again: `weapclip` |
| HintsSkips | `hint`, `hintlocal`, `hintskip` in turn |
| Liquids | `watercaulk`, `lavacaulk`, `slimecaulk` in turn |
| Translucent | `nodraw`, `nodrawnonsolid` in turn |
| Region | Region off |
| Hide Selected | Show everything hidden |

## Status bar

From left to right: the last command or the progress of a build, the position of the pointer, the number of brushes,
patches and entities (of the selection, if there is one), the selected texture with its size, and the grid.

The last field reads like `G:16 F:AP C:14 L:OFF`: grid size, texture format, far clip distance and texture lock. Point
at it for the explanation.

## Console

Click, drag or **Shift+click** to select lines, **Ctrl+C** copies them. The right click menu can also copy or clear
everything. Warnings and errors have colours.

## Colours

**Misc > Theming** chooses the theme of the windows (*Radiant*, *Dark*, *Light*, *Classic*), the colours of the views
and the font in the views.
