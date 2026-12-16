# 1. A first room

You will draw a room, give it a floor, a light and a place to start, compile it and walk around in it. This touches
every step that a big map needs too.

The finished map is [maps/01-firstroom.map](maps/01-firstroom.map).

## Before you start

Open **Edit > Preferences** and check **Game > Paths**:

- **Engine Path**: the folder of the game, on a Mac `/Applications/ETLegacy/`
- **Home Path**: leave it empty to use the game's own home folder. `etmain` in one of these two folders must hold the
  game's `pak0.pk3`.
- **Extra Resource Path**: the editor's game pack (the `ETPack` folder). It has the pictures of the tool textures, such as
  *caulk*.

On the **Settings > Build** page of the same window, tick **Run Engine After Compile** to have the game start by itself.

Now choose **File > New Map**, then **File > Save as...** and save the map as `firstroom.map` in the folder that the
dialog opens: `etmain/maps` in the home folder. The game looks for maps there and nowhere else.

> **Tip:** use lowercase names without spaces for maps.

## The window

The **Camera** shows the map in 3D. Below it is a **2D view**, which looks at the map from the top (XY), the front (XZ)
or the side (YZ). The textures and the entity inspector are on the right, the console is below them.

The line at the bottom of a view tells what the mouse does there at the moment. Hold Shift, Ctrl or Alt to see more.

## 1. Choose a texture

A new wall gets the texture that is selected, so choose one first.

1. In **Textures**, click the arrow beside `egypt`, then click `egypt_walls_sd`.
2. Type `stucco01` in **Filter** and click the first texture. A red frame marks it.
3. Empty the filter again.

![The texture browser with stucco01 selected](../images/t01-texture.png)

## 2. Draw a block

Maps are made of **brushes**: solid blocks. The room starts as one block with the size of its inside.

1. Click in the 2D view and press **6**. This sets the grid to 32 units; the status bar shows `G:32`.
2. Scroll down a little to zoom out.
3. Drag from x -256, y 192 to x 256, y -192. The block's size is written beside it: 512 by 384.

![A brush of 512 by 384 units in the top view](../images/t01-draw.png)

A player is 36 units wide and 72 units tall, so this is a room of comfortable size.

> **Wrong size?** Press **Ctrl+Z** and draw it again, or drag from *beside* the block to move its nearest side.

## 3. Give it a height

The top view cannot show the height. Press **Ctrl+Tab** to look from the front.

1. Drag the block *itself* upwards until its bottom is at 0.
2. Drag from just *above* the block upwards until its height, `z`, is 192.

![The block from the front, from 0 to 192](../images/t01-height.png)

Remember the difference: dragging the selection **moves** it, dragging beside it **resizes** it.

## 4. Make it a room

1. Press **5** for a grid of 16 units. The walls will be as thick as the grid.
2. Choose **Brush > CSG > Make Room**.

![Make Room in the Brush menu](../images/t01-make-room.png)

The block is now six brushes: floor, ceiling and four walls around the space that the block had. Their outer sides got the
*caulk* texture. Caulk is solid but never drawn, so it costs the game nothing. Use it on every side that no player can see.

Press **Ctrl+Tab** twice to return to the top view.

## 5. Look inside

Right-click in the camera to fly: look with the mouse, move with **W A S D**. Right-click again to stop. Fly into the
room and turn towards a corner.

![The inside of the room](../images/t01-room.png)

## 6. Change the floor

1. Hold **Ctrl** and click the floor in the camera. Only that side is selected.
2. In **Textures**, click `egypt_floor_sd`, then `block-16sq`. Clicking a texture puts it on what is selected.
3. Press **Esc** to select nothing.

![The floor with its new texture, still selected](../images/t01-floor.png)

## 7. Add a light

A map without lights compiles to a black room or a fully bright one, so add one now.

1. In the top view, right-click in the middle of the room and choose `light`.

   ![The entity menu in the top view](../images/t01-entity-menu.png)

2. Press **Enter** to accept the intensity, 300.
3. Press **Ctrl+Tab** and drag the light up to 160, below the ceiling.

Press **N** to see it in the **Entity Inspector**. Everything that is not a wall is an *entity* with *keys*: here
`light` is the brightness and `origin` the position. You can type other values there.

![The light and its keys](../images/t01-light.png)

## 8. Add a start position

1. Press **Ctrl+Tab** twice for the top view and **Esc** to deselect the light.
2. Right-click in the left part of the room and choose **info > info_player_deathmatch**.
3. Press **Ctrl+Tab** and drag the figure down until it stands just above the floor, at a height of 32 in `origin`.

![The player start above the floor](../images/t01-player-start.png)

> **Keep it out of the walls.** A player who starts inside a floor or a wall is stuck there.

One such start is enough to try a map with either team. Real ET maps have starts for each team and a spawn objective.

## 9. Compile

The game cannot read the `.map` file. The compiler, *q3map2*, makes a `.bsp` from it in three steps: **BSP** builds the
world, **vis** finds out what can be seen from where, and **light** computes the shadows.

Choose **Build > Q3Map2: (final) BSP -meta, -vis, -light -fast -filter -samples 2**. The map is saved first.

![The Build menu](../images/t01-build-menu.png)

The status bar shows the progress and then **Build finished**. This map takes a few seconds. **F5** repeats the last
build.

## 10. Play

With **Run Engine After Compile** the game starts in your map. Otherwise start it and type in its console:

```
/devmap firstroom
```

Join a team and look around. `devmap` allows cheats: `/noclip` lets you fly through the walls.

The game reports that the map has no script and no command map. Both are normal for a map this small.

## If something goes wrong

| What you see | What to do |
|---|---|
| **Map leaked**, and a red line in the views | There is a gap in the walls. Follow the line from the light or the player to the hole and close it. |
| **There is no map compiler** | Set its path in **Preferences > Settings > Build > Map Compiler**. |
| **The game was not found** | Check the **Engine Path**, or set **Engine to Run** in **Preferences > Settings > Build**. |
| The game does not find the map | Save the map in `etmain/maps` in the home folder and compile it again. |
| Red textures that say *Shader image missing* | The game has a shader but not its picture. Choose another texture. |
| The floor did not change | The floor was not selected. Hold **Ctrl** while you click it. |

## What you learned

- Draw, move and resize brushes, and switch the 2D view
- Make a sealed room with caulk on the outside
- Texture one side of a brush
- Add entities and read their keys
- Compile and play
