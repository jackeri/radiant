# 5. Curves

Brushes have flat sides only. Round things are made of **patches**: surfaces that bend between *control points*. You
will round off a corner, build an arch into the doorway, make a barrel and hang up a cloth.

The finished map is [maps/05-curves.map](maps/05-curves.map). Start with the map of the [last lesson](04-texturing.md)
and save it under a new name.

![The cloth above the stairs](../images/t05-cloth.png)

Every patch begins as a brush of the size you want. A command in the **Curve** menu turns the brush into the curve.

## 1. A rounded corner

1. In the top view, click a wall of the first room and press **Esc**, so that the new brush gets its height.
2. Choose `egypt_walls_sd/stucco07f` and press **6** (grid 32).
3. Draw a brush in the upper left corner of the first room, from x -256, y 192 to x -192, y 128.
4. Choose **Curve > Bevel**. The brush is replaced by a quarter circle.
5. Press **S** and click **Height** in the Surface Inspector, as for the walls. Press **S** again.
6. The border is at the bottom? Press **Shift+I** to turn the texture upside down.

![The bevel in the corner](../images/t05-bevel.png)

> **The form depends on the 2D view.** A bevel is round in the view you are working in and straight in the direction you
> look. For a column or a corner use the top view, for an arch a view from the side.

## 2. An arch

A half circle above the door makes the doorway look built, not cut.

1. Choose `egypt_walls_sd/stucco07b`, the same plaster without the border.
2. Click the wall above the door in the camera and press **Esc**. In the top view, draw a brush that fills the doorway:
   from x 256, y 64 to x 288, y -64.
3. Press **Ctrl+Tab** twice to look from the side (**YZ Side**). The brush is above the doorway. Drag it down by 64,
   into the upper half of the opening.
4. Choose **Curve > End cap**.

![The end cap in the doorway](../images/t05-endcap.png)

Only its outline can be seen. A patch is visible from one side, and this one shows itself to the outside.

5. Press **Ctrl+I** to turn it around. Now you see it from below.

There are still two open corners between the curve and the wall. They are closed with *caps*:

6. Press **Shift+C**, choose **Inverted Endcap** and click **OK**.

![The forms of a cap](../images/t05-cap.png)

The picture beside each choice shows which part gets filled. For an arch it is the part *outside* the curve.

![The finished arch](../images/t05-arch.png)

The door still slides, through the arch. Patches do not stop moving things.

## 3. A barrel

1. Choose `egypt_wood_sd/wood1a` and press **5** (grid 16).
2. In the top view, draw a brush from x 160, y -112 to x 208, y -160.
3. Press **Ctrl+Tab** and drag its upper and its lower side until it stands on the floor, from 0 to 64.
4. Press **Ctrl+Tab** twice for the top view and choose **Curve > Cylinder**.
5. Press **Shift+C**, choose **Cylinder** and click **OK**. This makes a lid and a bottom.
6. Click the bottom in the camera from below, or leave it: it costs little.

![The barrel with its lid](../images/t05-barrel.png)

## 4. A cloth

Here you move the control points yourself.

1. Choose `egypt_props_sd/siwa_canvas1` and press **6** (grid 32).
2. In the top view, draw a brush across the hall, from x 384, y 192 to x 448, y -192.
3. Press **Ctrl+Tab** and move its upper side to a height of 160. A flat patch lies in the upper side of the brush.
4. Go back to the top view and press **Shift+P**. Leave both numbers at 3 and click **OK**. You now have a flat sheet
   with 3 by 3 points.
5. Press **Ctrl+Tab** until you see **YZ Side**, then **4** (grid 8) and **V** to show the points.
6. Behind the middle point lie two more, so select them with a box: hold **Shift** and drag with the *right* button
   around the point. All three turn blue.
7. Drag them down to 128.
8. Press **V** again, then **Ctrl+N** to spread the texture evenly.

![The middle points pull the cloth down](../images/t05-points.png)

The cloth does not go all the way down to the point. A green point lies on the surface, a pink one only *pulls* it. So
for a sag of 16 units you drag the point down by 32.

The shader of this texture makes the cloth visible from both sides and lets it move in the wind.

## 5. Compile and play

Press **F5**. Look at the curves from near and from far: the game draws far curves with fewer pieces.

Patches are always detail. They never close a map: behind every curve must be a solid wall. Behind the rounded corner,
for example, are still the two straight walls of the room.

## If something goes wrong

| What you see | What to do |
|---|---|
| The curve lies on its side | The wrong 2D view was active. Undo, press **Ctrl+Tab** and choose the form again. |
| The patch is invisible | You look at its back. Select it in a 2D view and press **Ctrl+I**. |
| The caps fill the wrong part | Undo and choose another form. The pictures in the window show them. |
| The texture is stretched or squeezed | **Ctrl+N**, or **Fit** in the Surface Inspector. |
| **Map leaked** beside a curve | There is no wall behind it. Draw a brush with caulk there. |

## What you learned

- Turn brushes into bevels, arches and cylinders
- Turn a patch around and close its ends
- Shape a surface with its control points

More forms and keys are in [Patches](../manual/07-patches.md). **Brush > Sweep Faces...** and the arch in the **Shapes**
window make curves of brushes instead.
