# 6. Outdoors

You build a small valley under an open sky: sand dunes around, a house in the middle, and the sun that casts its shadow.

The finished map is [maps/06-outdoors.map](maps/06-outdoors.map).

![The valley, with the invisible walls shown in red](../images/t06-clip.png)

There is no real "outside" in a map. An outdoor area is a closed room like any other. Its walls and its ceiling have a
*sky* texture, and the game draws a far landscape there.

## 1. A box of sky

1. Start with **File > New Map** and save it, for example as `outdoors.map`.
2. In the texture browser, choose `skies_sd/sd_siwasky`. Its tile says **SHADER IMAGE MISSING**: the game has no small
   picture for it. The sky itself works.
3. Press **7** (grid 64) and zoom out in the top view. Draw a brush from x -1024, y 1024 to x 1024, y -1024.
4. Press **Ctrl+Tab** for the front view. Drag the lower side to -64 and the upper side to 448.
5. Press **5** (grid 16) and choose **Brush > CSG > Make Room**, as in the first tutorial.

![The box of sky, seen from inside](../images/t06-sky.png)

Nobody will see the floor of the box, so it needs no sky:

6. In the camera, hold **Ctrl** and click the floor. Choose `common/caulk`. Press **Esc**.

> **Tip:** A sky shader does more than show a picture. This one also holds the sun and a soft light from all sides, so
> the map needs no lights. Another sky gives another time of day.

## 2. A sheet of sand

Ground that is not flat is made with a patch, like the cloth in the last tutorial.

1. Choose `desert_sd/sand_wave_desert` and press **7** (grid 64).
2. In the top view, draw a brush as large as the box: from x -1024, y 1024 to x 1024, y -1024.
3. Press **Ctrl+Tab** and drag its upper side down to 0.
4. Go back to the top view and press **Shift+P**.
5. Choose **9** for **Width** and for **Height** and click **OK**.

![9 by 9 points](../images/t06-density.png)

The brush is now a flat sheet at height 0, with a point every 256 units. More points allow smaller hills, but the game
also has to draw more.

## 3. Dunes

1. Press **Ctrl+Tab** for the front view and **V** to show the points.
2. You look at the sheet from the side, so there are nine points behind each one you see. Hold **Shift** and drag with
   the *right* button around the points at the left end. They turn blue.
3. Drag them up to 192. Press **Esc** once to let go of the points.

![One row is up, the other is selected](../images/t06-row.png)

4. Do the same at the right end.
5. Press **Ctrl+Tab** for **YZ Side**. Draw the box around *all* points at the left end, the low ones and the high ones.
   Drag them up by 128. The corners get higher than the rest.
6. Do the same at the right end.

![All four sides are up](../images/t06-valley.png)

The valley is still too smooth:

7. Press **V** to hide the points and choose **Curve > Deform...**.
8. Enter **24** and press **Enter**. Every point moves up by a random amount, at most 24 units.
9. Press **Ctrl+N** to spread the texture evenly over the new form.

![The ground is uneven](../images/t06-rough.png)

You do not like the result? Press **Ctrl+Z** and deform again.

> **Tip:** Players can walk up slopes of up to about 45 degrees. On steeper ones they slide down.

## 4. A house

A solid block is enough to see the light.

1. Choose `egypt_walls_sd/stucco08a`.
2. In the camera, click a wall of the sky box, then press **Esc**. The next brush gets its height.
3. In the top view, draw from x 192, y 320 to x 448, y 64.
4. Press **Ctrl+Tab** and drag the upper side down to 192.

![The house stands in the ground](../images/t06-house.png)

The house starts at -64, below the sand. The ground is uneven, so a house that starts *on* it would show gaps.

5. Press **Esc**. Right-click in the top view at x -320, y -192 and choose **info > info_player_deathmatch**.
6. Look at it from the front. Its feet must be above the sand, or the player is stuck in the ground. If they are not,
   drag it up.

## 5. Invisible walls

At the moment a player can climb the dunes and walk into the sky. The texture `common/clip` makes walls that stop
players but cannot be seen. Bullets fly through them.

1. In the camera, click a wall of the sky box, then press **Esc**.
2. Choose `common/clip`. In the top view, draw from x -960, y 960 to x 960, y -960.
3. Press **5** (grid 16) and choose **Brush > CSG > Make Room**.

Make Room puts caulk on the outside of the six brushes. Clip brushes should have clip on all sides, or the filter below
does not find them:

4. Press **Shift+A**. It selects all brushes that have the current texture: the six clip brushes.
5. Click `common/clip` in the texture browser once more. Press **Esc**.

Now the walls stand in your view. **Alt+7** hides all clip brushes, and shows them again.

## 6. Compile and play

Press **F5**. The house has a shadow on one side, and the sky shows a landscape above the dunes.

## Why caulk under the sand?

Patches never close a map. If you deleted the floor of the box because the sand covers it, the map would leak. The floor
stays, and caulk keeps it out of the game's work.

## If something goes wrong

| What you see | What to do |
|---|---|
| **Map leaked** | A side of the sky box is missing, also when it is the floor below the sand. |
| Everything is black | No side has the sky texture, or you made only the **BSP** step. |
| Only one point moves | Select the row with **Shift** and the right button first. |
| The points cannot be seen | The sand must be selected. Click it, then press **V**. |
| **Alt+7** hides nothing | The clip brushes have caulk on the outside. See step 4 above. |
| You start stuck in the ground | Move the player start up. |

## What you learned

- Build an outdoor area from a box of sky
- Make ground with hills from a patch
- Move many control points at once
- Keep players inside with clip brushes

For larger grounds that you shape and paint with the mouse, see [Terrain](09-terrain.md).
How to blend sand into rock and make rock walls is in [Ground and rocks](../advanced/01-ground.md).
