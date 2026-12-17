# The views

The strip at the bottom of a view tells what the mouse does there. It changes with the tool, the selection and the
keys you hold. **View > Show > Show Mouse Hints** switches it off.

## Camera

### Move around

| Do this | To |
|---|---|
| Right-click | Fly: the mouse looks around, **W A S D** move. Right-click again to stop. |
| Scroll | Move forward and back, towards the pointer |
| Right-drag | Slide sideways, up and down |
| **Alt+right-drag** | Orbit around the point you clicked |
| **Tab** | Look at the selection. While flying: turn around it smoothly. |
| **End** | Make the camera level again |
| **PgUp**, **PgDown** | Go to the next floor above or below |
| **Shift+Num +**, **Shift+Num -** | Fly faster or slower |

In a 2D view, **Ctrl+middle-click** puts the camera at that place, and a middle click turns it towards the place.

### What it shows

- **Shift+]** and **Shift+[** change between *wireframe*, *flatshade*, *textured* and *textured with wires*.
- The button in the top right corner of the view switches to plain colours and back. Use it to see shapes without
  their textures.
- **Ctrl+\** cuts off everything beyond a distance, which **Ctrl+[** and **Ctrl+]** change. This makes large maps
  faster and clearer.

The camera does not show the light of the finished map. For that you have to compile.

## 2D views

| Do this | To |
|---|---|
| Right-drag | Move the view |
| Scroll | Zoom at the pointer |
| **Alt+right-drag** | Zoom |
| **Ctrl+Tab** | Change between top (XY), front (XZ) and side (YZ) |
| **`** | Show the selection |
| **Ctrl+Shift+Tab** | Centre on the selection |

In the split layout **Ctrl+Tab** centres on the selection, as all three directions are visible there.

X goes to the east, Y to the north and Z up. The numbers at the edges are map units.

**Misc > Set 2D Background image...** puts a picture behind the view: a floor plan to draw after, for example. First
select a brush of the size that the picture should have. The picture must be of a kind that the game reads: TGA or JPG
for Enemy Territory.

## Grid

Everything you draw and move snaps to the grid.

- **1** to **9** set it to 1, 2, 4, 8, 16, 32, 64, 128 and 256 units.
- **[** and **]** halve and double it.
- **0** hides it.
- **Ctrl+G** moves the corners of the selection to the grid.

The Grid menu has finer sizes below 1 as well. Work on the largest grid that will do: walls that meet exactly do not
leak.

> **Tip:** use 16 or 32 for rooms, 8 for details, and 1 only when there is no other way.

## Show and hide helpers

**View > Show** has switches for names, angles, light radiuses, boxes and connections of entities, for sizes, axes and
outlines, and for the grid on faces in the 3D view. **J** shows or hides the sizes in the 2D view.

**Show Entities as Models** replaces the boxes of entities that have no model in the game with simple figures: a bulb
for a light, a soldier for a player start. They are there for you only and change nothing in the map.
