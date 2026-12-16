# Selecting and moving

![A selected brush](../images/m-select.png)

## Select

| Do this | To |
|---|---|
| Click | Select one object. Click again at the same place for the one behind it. |
| **Shift+click** | Add or remove an object |
| **Shift+drag** | Paint: add everything the pointer touches |
| **Shift+right-drag** | Select with a box |
| **Ctrl+click** in the camera | Select a single face |
| **Ctrl+drag** in the camera | Paint faces |
| **Ctrl+scroll** in the camera | Go to the object behind or in front |
| **Esc** or **C** | Select nothing |
| **I** | Swap selected and not selected |

![One selected face](../images/m-face.png)

### Select by what it is

- **Shift+A** selects all entities of the same class as the selected one. With no entity selected, it takes all
  brushes and patches with the texture that is selected in the texture browser.
- **Ctrl+Shift+A** selects all faces with the selected texture.
- **Shift+E** extends the selection to the whole entity. **Ctrl+E** does the reverse and selects only its brushes.
- **Ctrl+Shift+E** adds the entities that are connected with the selected one.
- **Edit > Select inside** selects everything inside the selected brush and deletes that brush: draw one around things
  to select them. **Select touching** selects what touches it, and keeps the brush.

## Move

With the normal tool (**Q**):

- **Drag the selection** to move it.
- **Drag beside it** to move its nearest side. This [resizes](05-brushes.md#resize) it.

Hold a key *after* you start to drag:

| Key | Effect |
|---|---|
| **Shift** | Only along one axis |
| **Alt** in the camera | Up and down |
| **Ctrl** in a 2D view | Put the edges on the grid, even if they were not on it before |
| **Ctrl** in the camera | Put the selection against the surface under the pointer |

**Alt** and the arrow keys move the selection by one grid step, **Num +** and **Num -** move it up and down.

## Copy

| Do this | To |
|---|---|
| **Space** | Make a copy in place |
| **Shift+Alt+drag** | Leave the original and move a copy |
| **Shift+Space** | Copy, and give the entities in it new names, so that a copied door does not listen to the old button |
| **Ctrl+C**, **Ctrl+V** | Copy and paste, also into another map |
| **Shift+V** | Paste in front of the camera |
| **Ctrl+R** | Copy and repeat the last moves and turns. Good for stairs and rows of pillars. |
| **Z**, **Backspace** or **Del** | Delete |

**Ctrl+Z** takes back the last step and **Ctrl+Shift+Z** does it again.

## Tools

| Tool | Key | What it does |
|---|---|---|
| **Resize** | **Q** | Moves and resizes; the normal tool |
| **Transform** | **Q** again | Scales, skews and turns at the edges and corners of the box |
| **Translate** | **W** | Moves with arrows, one axis at a time |
| **Rotate** | **R** | Turns with circles |
| **Scale** | (toolbar) | Scales with handles |
| **Clipper** | **X** | [Cuts brushes](05-brushes.md#clipper) |
| **UV** | **G** | [Moves the texture](06-textures.md#uv-tool) |

![The rotate tool](../images/m-tool-rotate.png)

Hold **Shift** to turn in steps of 15 degrees, or to scale all axes equally. **Shift+middle-click** in a 2D view sets
the point to turn around.

For exact numbers use **Modify > Arbitrary rotation...** (**Shift+R**) and **Arbitrary scale...** (**Ctrl+Shift+S**).
Modify also has turns by 90 degrees and mirroring; so has the toolbar.

> **Turned brushes leave the grid.** After a turn that is not a multiple of 90 degrees, corners have fractions and
> neighbours may no longer meet. Turn decoration, not the walls that keep the map closed.
