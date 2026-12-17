# 9. Terrain

You build a desert valley with the terrain tool: hills, a road, a wall of rock, and a house whose cellar has a floor of
dirt.

The finished map is [maps/09-terrain.map](maps/09-terrain.map). Its ground is in a second file,
[maps/09-terrain.map.terrain](maps/09-terrain.map.terrain), which must lie beside it. To try it, open the map and choose
**File > Save As...** to save it in the `maps` folder of your game: the compiled
map is written beside it, and the game looks only there.

![The valley, drawn from the compiled map](../images/t09-valley.png)

In [tutorial 6](06-outdoors.md) the ground was a patch, and you moved its points one row at a time. Terrain is made of
brushes, and you shape and paint it with the mouse in the camera. Use it for larger grounds and when textures should
fade into each other.

## 1. Sky and sand

1. Start with **File > New Map** and save it, for example as `valley.map`.
2. Make a box of sky as in [tutorial 6](06-outdoors.md#1-a-box-of-sky): texture `skies_sd/sd_siwasky`, from x -1536, y
   1024 to x 1536, y -1024, from height -256 to 640, then **Make Room** with grid 16. Give the floor `common/caulk`.
3. Press **Esc**. Choose `desert_sd/sand_wave_desert` and press **7** (grid 64).
4. In the top view, draw a brush as large as the box. Press **Ctrl+Tab** and **5** (grid 16), and drag its lower side to
   -16 and its upper side to 0.
5. Choose **Brush > Terrain > Make Terrain...**, set **Squares** to 128 units and click **OK**.

It looks as flat as before. But the sand is now a terrain of 24 by 16 squares.

> **Tip:** Terrain does not close a map. The floor of the sky box does that, so it stays.

## 2. The house

The house has two floors: one at the height of the sand and a cellar below it.

1. Press **Esc**. Choose `egypt_walls_sd/stucco08a`. The grid is still 16.
2. In the top view, draw from x 512, y 640 to x 1024, y 128. These are lines between squares of the terrain, which
   matters in the next step.
3. Press **Ctrl+Tab** and drag the lower side to -208 and the upper side to 192.
4. Choose **Brush > CSG > CSG Tool**. Press **Grid->** for walls 16 units thick, then the fourth picture button,
   **Hollow::wrap**. Close the window.

The block is now a hollow house. Unlike Make Room, this keeps the outside where it was and the texture on both sides.

5. Press **Esc**. For the doorway, draw from x 496, y 448 to x 544, y 320. In the front view, drag its lower side to 0
   and its upper side to 128.
6. Choose **Brush > CSG > CSG Subtract**, then press **Backspace** to delete the block.

![The house on the sand](../images/t09-house.png)

> **Careful:** Subtract cuts everything that the block touches, terrain too. The block must start exactly at 0, not
> below.

## 3. A hole in the ground

The sand still goes through the house.

1. Fly into the house.
2. Choose **Brush > Terrain > Sculpt and Paint Terrain...**. The **Sculpt** window opens. While it is open, the mouse
   works on terrain.
3. Choose **Holes** and set **Radius** to 64. **Ctrl+click** a slider to type the number.
4. Drag over the sand in the house until all 16 squares are gone. Turn around for the corners behind you.

![The sand in the house is gone](../images/t09-hole.png)

Too much? Hold **Ctrl** and drag to fill squares again. **Ctrl+Z** takes back a whole stroke.

5. Close the Sculpt window.

## 4. Floor and ramp

1. Choose `wood/wood_m05a_usat`, grid 16. Press **Esc** before each new brush.
2. Draw the floor from x 656, y 624 to x 1008, y 272, with a height from -16 to 0.
3. Draw a landing behind the door from x 528, y 624 to x 656, y 144, with the same height.
4. Draw a block from x 656, y 272 to x 880, y 144, with a height from -192 to 0.
5. In the front view press **X** for the clipper. Click at x 656, height 0 and at x 880, height -192, and press
   **Enter**. The upper half goes away. Press **X** again and choose the wood once more, as the cut has caulk.

You can now walk from the door down into the cellar. The ramp has 40 degrees; from about 45 on, players slide.

## 5. Dirt in the cellar

1. Press **Esc** and choose `egypt_floor_sd/dirt_cracked_01`.
2. Draw a brush over the whole cellar, from x 528, y 624 to x 1008, y 144, with a height from -192 to -176.
3. Make terrain of it, this time with squares of **32 units**. A room needs a finer ground than a valley.
4. Fly into the cellar and open the Sculpt window. Choose **Noise**, **Radius** 96, **Strength** 40 %, and drag over the
   dirt once. A little is enough.

Now some rubble along the walls:

5. Choose **Paint**. The list shows the textures of this terrain, so far only the dirt.
6. Choose `egypt_floor_sd/siwa_rubble_1` in the texture browser and press **Add**.
7. Set **Radius** to 56 and drag along the walls.

![Rubble on the dirt](../images/t09-cellar.png)

The two textures fade into each other. This works on every floor of a building, as each terrain has its own paint.

## 6. Hills

Fly out of the house and up, so that you see the valley.

1. Choose **Raise**, **Radius** 512 and **Strength** 50 %.
2. Hold the button and drag along the south side of the valley, there and back. The ground rises as long as you hold.
3. Set **Radius** to 360 and do the same at the east side, behind the house.
4. Leave the ground flat around the house and in the middle, where the road will be. Hills at the wall of the house
   would hide it, or leave a gap under it.
5. Choose **Noise**, **Radius** 400, **Strength** 30 %, and drag over the hills once.

![Hills at two sides](../images/t09-hills.png)

Is a hill too pointed? Hold **Shift** while you drag: that smooths, whichever tool is chosen.

## 7. A road

1. Choose `desert_sd/road_dirty_gravel` in the texture browser.
2. Choose **Road** in the Sculpt window and press **Add**. Click the new texture in the list.
3. Set **Width** to 320 and **Sides** to 256.
4. Click points on the sand, from the west side of the valley to the door of the house. Six are enough. Drag a point to
   move it.
5. Press **Make Road**.

![The road to the door](../images/t09-road.png)

The tool also makes the ground level from side to side, so a road can go over hills. If you do not like it, move the
points and press **Make Road** again.

> **Tip:** The sand has squares of 128 units, so the edge of the road fades over about that distance. For sharper edges,
> choose smaller squares in **Brush > Terrain > Terrain Settings...**.

## 8. Rocks

Rock should show where the ground is steep, and sand where it is flat. The editor can do that by itself. But a terrain
is either painted or goes by slope, and the sand has a painted road. So the rocks are a terrain of their own.

1. Close the Sculpt window and press **Esc**. Choose `desert_sd/sand_wave_desert` again.
2. Draw a brush in the north-west corner, from x -1536, y 1024 to x 0, y 512. Press **4** (grid 8) and give it a height
   from -32 to -16.
3. Make terrain of it, with squares of **64 units**.

It lies 16 units below the sand, so its edge will not be seen. For the same reason you cannot reach it yet:

4. Press **Esc**, click the sand and press **H**. This hides it.
5. Open the Sculpt window. Choose **Raise**, **Radius** 170, **Strength** 100 %, and drag along the middle of the new
   ground until it is about 300 units high. Keep away from the front edge, which must stay low.
6. Choose **Noise**, **Radius** 250, **Strength** 60 %, and drag over it once.
7. Choose **Paint**. Choose `desert_sd/rock_edged_smooth` in the texture browser and press **Add**.
8. Choose **By slope**.

![Steep ground is rock, flat ground is sand](../images/t09-rocks.png)

**Flat** is the sand and **Steep** the rock. Between 25 and 45 degrees they fade; you can change both numbers.

![The choices for By slope](../images/t09-slope.png)

9. Choose **Raise** again and pull up another peak. The rock follows.
10. Close the window and press **Shift+H** to show the sand again.

## 9. Light and player

The sky lights the valley, but not the house.

1. Put a **light** in the room at x 768, y 448, height 140. Press **N** and set its key `light` to 400.
2. Put another in the cellar at x 800, y 430, height -50, with `light` 360.
3. Put an **info_player_deathmatch** on the road, at x -1250, y -330, height 40. Set `angle` to 15, so that the player
   looks along the road.

## 10. Compile and play

Save and press **F5**.

![The cellar, drawn from the compiled map](../images/t09-below.png)

This map has about 1200 brushes, most of them in the terrain. That sounds like many, but the compiler joins what is seen
into about 40 surfaces, and terrain is *detail*, so it does not slow down **vis**.

Players can still climb the hills and touch the sky. [Tutorial 6](06-outdoors.md#5-invisible-walls) shows how to keep
them in.

## Files that belong to the map

| File | Who needs it |
|---|---|
| `maps/valley.map.terrain` | The editor. Keep it beside the map, or the ground can no longer be sculpted |
| `scripts/valley_terrain.shader` | The game. Put it in the `.pk3` when you [release](../game/08-release.md) the map |
| `maps/valley_terrain1.tga` and so on | Only the compiler |

The last two are written anew each time you save or build.

## If something goes wrong

| What you see | What to do |
|---|---|
| The circle is red | The brushes were changed by hand, for example by Subtract. Press **Ctrl+Z** until it is white. |
| The mouse selects nothing on the ground | The Sculpt window is open. Close it. |
| Dragging draws a brush | The Sculpt window is closed, or you dragged beside the terrain. |
| **Add** is grey | The terrain has this texture already, or none is chosen in the browser. |
| The wrong textures are in the list | It shows the terrain you worked on last. Click the other one with the brush. |
| **Map leaked** | Terrain does not close the map. A side of the sky box is missing, perhaps its floor. |
| The ground has no proper texture in the game | The `.shader` file is missing. Save the map and compile again. |

## What you learned

- Make ground from a brush and shape it with the mouse
- Cut a hole for a cellar, and put a second ground in it
- Paint textures and make a road
- Let the slope choose between sand and rock

Everything else the tool can do, such as pictures of heights and ground of older maps, is in the
[manual](../manual/05-brushes.md#terrain). You now have the tools for a first map of your own.
