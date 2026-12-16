# 3. Shaping brushes

An empty box is not a place yet. You will turn the second room into a small hall with a platform, stairs, a ramp,
columns and an altar, and use a different tool for each.

The finished map is [maps/03-hall.map](maps/03-hall.map). Start with the map of the [last lesson](02-two-rooms.md) and
save it under a new name.

![The finished hall](../images/t03-hall.png)

## 1. The platform

1. In **Textures**, choose `egypt_walls_sd/roughbrick01`.
2. In the top view, click the right wall of the second room and press **Esc**. The next brush will be as high as the
   wall.
3. Press **6** (grid 32) and drag from x 544, y 192 to x 672, y -192.
4. Press **Ctrl+Tab** and drag from just above the brush downwards until its height is 64.

![The platform](../images/t03-platform.png)

## 2. Stairs

A player steps up 18 units without jumping. Steps of 8 to 16 units feel right.

1. Press **Esc**, and **Ctrl+Tab** until you see the top view.
2. Choose **View > Shapes**, click the picture of the stairs and set **Step height** to 8.
3. Drag from x 416, y 64 to x 544, y -64. The stairs climb in the direction in which you drag, and are as high as the
   platform, because that was the last brush you selected.

![Stairs from the Shapes window](../images/t03-stairs.png)

While the stairs are selected, change **Step height** again and watch them follow. Put it back to 8, click the picture
of the **box** to draw normal brushes again, and close the window.

## 3. A ramp

1. Press **Esc**. Click the platform *in the camera*, then press **Esc** again.
2. In the top view, drag from x 416, y 160 to x 544, y 96.
3. Press **Ctrl+Tab** and **X** for the clipper.
4. Click the lower left corner of the brush, x 416 and height 0, then its upper right corner, x 544 and height 64.
5. The line from the middle of the cut should point up and to the left. If not, press **Ctrl+Enter**.
6. Press **Enter**, then **X** and **Esc**.

![The clipper cuts from corner to corner](../images/t03-ramp.png)

> **Why click in the camera?** In the top view a click takes what lies on top, and that is the ceiling. Click again at
> the same place to go through what is below it.

The new face has caulk, as every face that the clipper makes. Middle-click the side of the platform and
Shift+middle-click the ramp to give it the same texture.

> **How steep can it be?** Players can walk up slopes of up to about 45 degrees and slide down steeper ones.

## 4. Columns

1. In the top view, click the right wall again and press **Esc**. The columns will reach from the floor to the ceiling.
2. Press **5** (grid 16) and drag from x 336, y 144 to x 384, y 96.
3. Press **Ctrl+8**. The brush gets eight sides. **Ctrl+3** to **Ctrl+9** work the same way, and **Brush > Prism...**
   asks for a number.
4. Press **Space** for a copy and drag it down to y -120.

![A column with eight sides](../images/t03-column.png)

The sides are made around the direction you look in, so do this in the top view.

## 5. The altar

1. Click the platform in the camera and press **Esc**. Draw a brush from x 592, y 64 to x 656, y -64.
2. Press **Ctrl+Tab**. The brush is inside the platform. Drag it up until it stands on top, then drag from above it
   downwards until it is 48 high.
3. Press **E** for the edges. Each green point is an edge.
4. Drag the upper left point one step to the right and the upper right point one step to the left.
5. Press **E** again to leave.

![The sides lean inwards](../images/t03-edges.png)

**V** shows the corners in the same way, and **F** the sides. Use corners when only one end should change.

> **A brush has no dents.** If a point does not go where you want it, the shape would have a dent there. Make it of two
> brushes.

## 6. Grow a brush out of another

The altar needs a slab on top.

1. Keep the altar selected. In the camera, look down at its upper side.
2. Hold **Ctrl+Alt+Shift** and drag that side up by one step.

![The slab has grown out of the altar](../images/t03-extrude.png)

A new brush has grown out of the face. Without **Shift** it would go on leaning inwards and become a pyramid.

## 7. Make it detail

The compiler works out what can be seen from every place in the map. Only walls that really separate places should take
part in that. Everything else should be **detail**:

1. In the top view, click the right wall and press **Esc**. Draw a brush that fills the whole room: x 288, y 192 to x
   672, y -192.
2. Choose **Edit > Select inside**. The brush disappears and everything that was in it is selected.
3. Press **Alt+D**.
4. Press **Ctrl+D**. This hides all detail.

![Everything in the room is selected](../images/t03-inside.png)

What is left must still be a closed box:

![The room without detail](../images/t03-structural.png)

Press **Ctrl+D** again to see everything. Make this a habit: new things are structural until you change them.

## 8. Compile and play

Press **F5**. Walk up the stairs and the ramp, and jump onto the altar.

## If something goes wrong

| What you see | What to do |
|---|---|
| A new brush has a strange height or lies too high | It takes both from the brush you selected last. Click one that fits, press **Esc**, draw again. |
| Every drag makes stairs | The Shapes window still has them chosen. Click the box in it. |
| The columns have their sides the wrong way | Another 2D view was active. Undo, click in the top view and press the keys again. |
| **Map leaked** after **Alt+D** | A wall of the room became detail. Select it and press **Alt+S**. |
| The player stops at the stairs | A step is higher than 18 units. |

## What you learned

- Draw stairs and other shapes, and change them afterwards
- Cut a slope
- Make round columns
- Drag edges, corners and faces, and extrude
- Select with a brush, and tell detail from structural
