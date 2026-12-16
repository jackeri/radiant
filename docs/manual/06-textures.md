# Textures

## Texture browser

The list on the left has the folders of the textures. Click one to load and show it; names with an arrow are groups.

| Do this | To |
|---|---|
| Click a texture | Select it, and put it on everything selected |
| Middle-click | Select it without changing the map |
| Double-click | Show the folder it belongs to |
| Right-click | Copy its name, open its shader, select everything that has it, make it a favourite |
| Scroll or right-drag | Move through the textures |

**Filter** shows only the names that contain the text. The button before it switches to names that *start* with it.

A green frame marks textures that the map uses. **U** hides all others, **Ctrl+A** shows them again. A dashed frame
means that the texture has a shader; the selected one has a red frame.

The bar above the textures holds your **favourites** and the ones you used last. Click to apply.

The **View** button can hide shaders or plain pictures, show all at the same size, and switch the bar and the tags on.
**Refresh** reads the shaders and pictures again after you changed them outside the editor.

## Texture one face or everything

- **Ctrl+click** a face in the camera, then click the texture: only that face changes.
- Select whole brushes, then click the texture: all their faces change.

Give a wall caulk on all sides first and the real texture only on the side that can be seen.

## Copy and paste in the camera

This is the fastest way to texture a room. No selection is needed.

| Do this | To |
|---|---|
| Middle-click | Copy the texture with its position, size and turn |
| **Shift+middle-click** | Paste all of it |
| **Alt+middle-click** | Paste only the texture |
| **Ctrl+middle-click** | Paste it so that it continues from the face you copied, without a seam |
| **Ctrl+Shift+middle-click** | Project it from the copied face |

Keep the button pressed and drag to paint over many faces. With **Ctrl**, go from each face to its neighbour around a
corner, and the texture runs on.

## Surface inspector

**S** opens it. It shows the numbers for the selected faces.

![The surface inspector](../images/m-surface.png)

- **Shift** moves the texture, **Stretch** sets its size, **Rotate** turns it. The buttons and the arrow keys **Up**
  and **Down** change a value by its **Step**; the small **-** buttons mirror the texture.
- **Match Grid** sets the steps so that the texture moves by one grid unit.
- **Fit** puts the texture on the face as many times as the two numbers say. **Width** and **Height** fit one
  direction and keep the proportions; a right click keeps the size of the other direction.
- **Axial**, **Ortho** and **Cam** project the texture along the nearest axis, the 2D view or the camera.
- **Natural** gives a patch a texture without distortion.

Keys without the window: **Shift+arrows** move, **Ctrl+arrows** stretch, **Shift+PgUp** and **Shift+PgDown** turn,
**Ctrl+F** fits, **Shift+N** resets.

## UV editor

**View > UV Editor** shows the last selected face flat, with its texture.

![The UV editor](../images/m-uv.png)

- Drag the texture to move it.
- Drag a line to stretch it. **Lines** sets how many there are.
- Drag the ring to turn it, around the dot. The dot can be dragged as well.

Everything snaps to corners and edges. **Shift** keeps to one direction or turns in steps of 15 degrees, **Alt**
switches the snapping off.

## UV tool

**G** puts similar handles on the selected face or patch in the camera. It can do more than the window: it also
handles patches.

## Find and replace

**Find** in the texture browser opens a window with every texture of the map and how many faces have it.

![Find and replace](../images/m-replace.png)

Click the texture to find, then the one to put in its place, here, in the texture browser or with a middle click in
the camera. **Replace** changes them, **Select** only selects the faces. **Within the selection only** leaves the rest
of the map alone.

## Keep textures in place

**Texture Lock** (**Shift+T**, the padlock in the toolbar) makes textures move and turn with their brush. Without it
they stay where they are in the world and the brush slides under them. It is off at first.

**Texture Vertex Lock** does the same while you drag vertices.

## Shaders

A *shader* is a text that describes a surface: transparent, shining, animated, or water. **Shift+click** a texture to
open its shader in the editor's own text editor. It has colours, completes keywords while you type and links to the
[reference](../reference/01-shader-keywords.md) for the keyword at the cursor.

Shaders inside a `.pk3` can be read only. Put your own in `etmain/scripts` in the home path, then click **Refresh**.

## Tags

Tags are your own labels for textures, such as *floor* or *trim*. Switch on **View > Tags GUI** in the browser; a
**Tags** tab appears. Select a texture and tick its tags. Double-click a tag to show everything that has it.
