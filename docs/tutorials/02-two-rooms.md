# 2. Two rooms and a door

You will add a second room to the [first one](01-first-room.md), cut a doorway between them and put a sliding door in
it.

The finished map is [maps/02-two-rooms.map](maps/02-two-rooms.map). Start with your own room, or open
[maps/01-firstroom.map](maps/01-firstroom.map). Save it under a new name with **File > Save as...**, for example
`tworooms.map` in `etmain/maps`.

## 1. Draw the second room

1. In **Textures**, choose `egypt_walls_sd/stucco01`.
2. In the top view, click the room's right wall to select it, then press **Esc** to deselect it. A new brush is as high
   as the brush that was selected last, so this one will fit the first room.
3. Press **6** for a grid of 32 units.
4. Drag from x 288, y 192 to x 672, y -192.

![The new block beside the first room](../images/t02-draw.png)

The gap between the block and the room is 32 units. It leaves space for two walls of 16 units, one for each room.

5. Press **5** for a grid of 16 units and choose **Brush > CSG > Make Room**.
6. Press **Esc**.

## 2. Cut the walls

The two walls between the rooms stand back to back. You will cut both at once, with the **clipper**. It cuts the
selected brushes along a line between two points.

1. Press **6** for a grid of 32 units, and zoom in on the two walls.
2. Click the left wall near its upper end, then hold **Shift** and click the right one. Both are selected.
3. Press **X** to start the clipper.
4. Click on the left side of the walls at x 224, y 64, then on their right side at x 320, y 64. A line shows the cut.
5. Press **Shift+Enter**. This *splits* the brushes and keeps both parts.
6. Do the same at y -64: click at x 224 and x 320, then press **Shift+Enter**.
7. Press **X** to leave the clipper, then **Esc** until nothing is selected.

![The clipper's two points beside the walls](../images/t02-cut.png)

Each wall now has three parts. The middle one is 128 units wide: that will be the doorway.

> **Why not CSG Subtract?** It can cut a hole too, but it decides by itself where the cuts go and often leaves thin or
> needless pieces. With the clipper you decide. See [Brushes](../manual/05-brushes.md).

## 3. Open the doorway

The middle parts should stay above the doorway and go away below it.

1. Select both middle parts: click one, then **Shift**+click the other.
2. Press **Ctrl+Tab** to look from the front, and **X** for the clipper.
3. Click at x 224 and at x 320, both at a height of 128.
4. One side of the cut will be thrown away. A thin line runs from the middle of the cut towards that side. It should run
   down. If it runs up, press **Ctrl+Enter** to swap the sides.
5. Press **Enter** to cut.
6. Press **X**, then **Esc** until nothing is selected.

![The cut above the doorway](../images/t02-lintel.png)

Fly up to the doorway: you can look into the second room.

![The doorway with caulk on its inner sides](../images/t02-hole.png)

Two things are left to repair. The sides of the doorway have caulk on them, and there is no floor between the rooms.

> **Caulk you can see is a mistake.** In the game it is not drawn at all, and you would look through it.

## 4. Close the floor

1. Click the floor of the first room in the camera.
2. In the front view, drag from just right of the floor 32 units to the right, until it touches the other floor.
3. Press **Esc**.

## 5. Texture the doorway

Choosing every side and then a texture works, but copying a texture from its neighbour is faster:

- **Middle-click** a side in the camera to *take* its texture.
- **Shift+middle-click** another side to *put* it there.

1. Middle-click the wall beside the doorway.
2. Shift+middle-click both inner sides of the doorway and its top, on both walls. There are six small faces.
3. Middle-click the floor of the first room, then Shift+middle-click the floor of the second one.

![The doorway without caulk](../images/t02-textured.png)

## 6. Make the door

1. Press **Ctrl+Tab** until you are back in the top view, and **4** for a grid of 8 units.
2. Click the wall beside the doorway and press **Esc**, as before.
3. In **Textures**, choose `egypt_door_sd/door_c05`.
4. Draw a brush in the middle of the doorway: from x 264, y 64 to x 280, y -64. It is 16 units thick, and 8 units of
   wall stay free on both sides.
5. Press **Ctrl+Tab**. Drag from just above the door down to a height of 128.
6. Press **S** for the **Surface Inspector** and click **Fit**. The picture now fills each side of the door exactly
   once. Press **S** again to close it.

![The door with its picture fitted](../images/t02-fit.png)

> **Why thinner than the wall?** This door will slide into the wall. If its sides were level with the wall, the two
> would flicker through each other while it is open.

## 7. Make it move

So far the door is an ordinary wall. An *entity* makes it work:

1. Keep the door selected. In the top view, right-click and choose **func > func_door**.
2. Press **N** for the **Entity Inspector**. The keys are below the class list and its description. Click the titles
   **Class** and **Description** to fold them away.
3. In **Key** type `angle`, press **Enter**, in **Value** type `90` and press **Enter**.
4. Set `type` to `4` in the same way.

![The keys of the door](../images/t02-keys.png)

`angle` is the direction in which the door moves: 0 is right, 90 up, 180 left and 270 down in the top view. -1 moves it
up to the ceiling and -2 down into the floor. An arrow in the view shows it. `type` chooses the sound, here that of a
wooden door. Without it the door is silent.

Some more keys to try:

| Key | Meaning | Without the key |
|---|---|---|
| `speed` | Units per second | 400 |
| `wait` | Seconds until it closes, -1 to stay open | 2 |
| `lip` | How much of it remains visible when open | 8 |
| `dmg` | Damage to a player who blocks it | 2 |

The editor's description mentions other default values. These are the ones that ET: Legacy uses.

## 8. Light the second room

1. Press **Esc**. In the top view, click the light in the middle of the first room.
2. Press **Space**. This makes a copy.
3. Drag the copy to the middle of the second room.

![The copy of the light in the second room](../images/t02-light.png)

## 9. Compile and play

Press **F5** to repeat the last build, or choose one in the **Build** menu. In the game, walk to the door and press the
*activate* key, **F**. The door slides into the wall and closes after two seconds.

## If something goes wrong

| What you see | What to do |
|---|---|
| **Map leaked** | Most likely the floor does not reach the other room. See step 4. |
| The door does not move | It is not a `func_door`, or it has `targetname`. A door with a name that something targets waits for that. |
| The door moves the wrong way | Change `angle`. |
| The whole room moves | More than the door was selected when you made the `func_door`. Press **Ctrl+Z** and try again. |
| You look through a side of the doorway | It still has caulk. See step 5. |
| The cut went through the wrong brush | Only selected brushes are cut. Press **Ctrl+Z** and check the selection. |

## What you learned

- Split and cut brushes with the clipper
- Copy textures between sides with the middle mouse button
- Fit a picture to a side
- Turn a brush into an entity and set its keys
- Copy things with **Space**
