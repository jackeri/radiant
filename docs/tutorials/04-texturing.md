# 4. Texturing

The shape of the hall is done. Now it gets its surfaces: a border along the walls, marble on the stairs, columns without
seams and a carpet.

The finished map is [maps/04-textures.map](maps/04-textures.map). Start with the map of the [last lesson](03-shaping.md)
and save it under a new name.

![The hall with its new textures](../images/t04-hall.png)

## How a texture lies on a side

A texture is a picture that repeats without end. Each side of a brush has its own *shift*, *stretch* and *rotation*. A
stretch of 0.5 is the usual size in ET: a picture of 256 pixels then covers 128 units.

There are two ways to work: with numbers in the **Surface Inspector**, or by copying from side to side in the camera.
Use the numbers for the first side and copy it to the others.

## 1. A border along the walls

`egypt_walls_sd/stucco07f` has a border at the top of the picture. It must be exactly as high as the wall.

1. In the first room, hold **Ctrl** and click the left wall. Only this side is selected.
2. In **Textures**, choose `egypt_walls_sd/stucco07f`.
3. Press **S** for the **Surface Inspector**. Leave the number below **Height** at 1 and click **Height**. The picture
   now fills the wall once from bottom to top, and keeps its proportions.
4. Press **S** to close the window, then **Esc** with the pointer over the camera.

![The picture fits the height of the wall](../images/t04-height.png)

## 2. Carry it around the corners

1. **Middle-click** the wall you just did.
2. Hold **Ctrl** and middle-click the next side around the corner, then the next, and so on: beside the doorway, above
   it, beside it, and on around the room.

![The border goes around the room](../images/t04-around.png)

With **Ctrl**, the texture continues from the last side to the next one. The border runs on without a break, also around
the doorway. Always go from a side to its neighbour.

The three ways to put down a copied texture:

| Keys | What you get | Use it for |
|---|---|---|
| **Shift+middle-click** | The same shift, stretch and rotation | Floors and walls that lie in line |
| **Ctrl+middle-click** | The texture continues across the edge | Corners, columns, rocks |
| **Alt+middle-click** | Only the picture, not its position | Changing your mind |

## 3. Marble on the stairs

1. **Ctrl+click** the upper side of the platform and choose `egypt_floor_sd/marblefloor_c04`. Press **Esc**.
2. Middle-click the platform's upper side, then **Shift+middle-click** every step from above.

![Marble on the platform and the steps](../images/t04-treads.png)

The tiles of the steps and the platform are in line, because all have the same numbers.

## 4. Columns without seams

1. Click one of the columns and choose `egypt_walls_sd/stripedbrick01`. The whole column gets it.
2. Look closely: at each edge the bricks break off, because every side begins the picture anew.
3. Middle-click one side. Then **Ctrl+middle-click** its neighbour and go around the column, side by side.

![The bricks run around the column](../images/t04-column.png)

You can also keep the button pressed and paint over the sides. Do the same with the second column. The texture meets
itself at the last edge, where a small seam remains. Let it face a wall.

## 5. A pattern that fits

1. **Ctrl+click** the front of the altar and choose `egypt_walls_sd/wood_c06`.
2. Press **S**. Beside **Fit** are two numbers: how often the picture repeats across and up. Set the first one to 3.
3. Click **Fit**.

![Three patterns side by side](../images/t04-fit.png)

**Fit** stretches the picture as needed. If it should keep its proportions, use **Width** or **Height** instead.

## 6. A carpet

Thin things lie *on* the floor as flat brushes.

1. Click the floor of the first room in the camera and press **Esc**.
2. Choose `egypt_floor_sd/carpet_c02` and press **6** (grid 32). In the top view, drag from x -64, y 96 to x 64, y -96.
3. Press **Ctrl+Tab** and **1** for a grid of one unit. Zoom in and drag from above the brush downwards until it is 2
   high.
4. Press **Ctrl+F**. This fits the texture without the Surface Inspector.
5. Press **Alt+D**: a carpet is detail.

![The carpet](../images/t04-carpet.png)

This carpet even sounds like one: its shader tells the game to play other footsteps.

### Texture lock

Move the carpet a little. The pattern stays where it is in the world while the carpet slides over it. Press **Ctrl+Z**,
then **Shift+T** to switch **Texture Lock** on, and move it again: now the pattern comes along. Switch it on before you
move finished things, and off when you want to line up new ones.

## 7. Change your mind

The rough brick looks poor beside the marble. Replace it everywhere at once:

1. Click **Find** in the texture browser.
2. In the list **Textures in the map**, click `roughbrick01`. The number below each picture is the number of sides that
   have it.
3. **Replace with** is now active. Click `bigblock02` in the texture browser.
4. Click **Replace on ... surfaces**.

![Replacing one texture by another](../images/t04-replace.png)

Press **F5** to compile, and have a look at your work in the game.

> **Some pictures are missing.** Red textures that say *Shader image missing* have a shader, but the game came without
> the picture. Choose another one.

## If something goes wrong

| What you see | What to do |
|---|---|
| The whole brush changed, not one side | It was selected completely. Press **Esc** and use **Ctrl+click**. |
| A texture you click lands on something you had forgotten | It was still selected. Press **Ctrl+Z**, then **Esc** before you choose textures for new things. |
| **Esc** does not deselect | The pointer is over an entry, such as **Filter**. Move it to a view. |
| The texture is smeared into stripes | It is projected from a bad direction. Select the side and click **Axial** in the Surface Inspector, or **Shift+N**. |
| The texture does not continue at a corner | The two sides do not share an edge, or you started from another side. Middle-click the right one first. |

## What you learned

- Select one side and fit a picture to it
- Copy, align and continue textures with the middle mouse button
- Move finished things with **Texture Lock**
- Replace a texture in the whole map

More about the tools, including the **UV Editor**, is in [Textures](../manual/06-textures.md).
