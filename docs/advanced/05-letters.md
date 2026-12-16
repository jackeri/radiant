# Letters from Blender

A name on a wall, made of real letters that throw shadows. The free program
[Blender](https://www.blender.org) makes them in a few minutes. Nothing has to be added to it.

![Letters on a wall](../images/a-letters.png)

The example is [maps/letters.map](maps/letters.map) with its model [maps/depot.obj](maps/depot.obj) and
[maps/depot.mtl](maps/depot.mtl). Put the two model files in `etmain/models/mapobjects/letters` of your home path.

The steps were tried with Blender 5.3.

## In Blender

1. Choose **File > New > General**. Press **A**, then **X**, to delete everything.
2. Press **Shift+A** and choose **Text**. Press **Tab**, delete the word, type yours, and press **Tab** again.
3. In the properties on the right, open the tab **Data** (the green letter) and set:

| Setting | Value | Why |
|---|---|---|
| **Font Size** | `64` | One unit in Blender is one unit in the map |
| **Extrude** | `4` | Makes the letters 8 units thick |
| **Resolution U** | `3` | Round letters get fewer triangles. The default of 12 is too fine |
| **Horizontal**, **Vertical Alignment** | **Center** | The model hangs on its middle |

4. Choose **Object > Convert > Mesh**.
5. Press **R**, **X**, type `90`, press **Enter**. The letters stand up.
6. Press **Ctrl+A** and choose **Rotation**.

Now the texture:

7. In the tab **Material**, press **New**. Double-click its name and write the name of a texture, such as
   `textures/desert_sd/sand_gravels_bright`. No file ending. Nothing else about the material matters.
8. Press **Tab**, then **A**. Press **U** and choose **Cube Projection**. In the small panel at the lower left, set
   **Cube Size** to `64`. Press **Tab**.

And out:

9. Choose **File > Export > Wavefront (.obj)**. Save it as `etmain/models/mapobjects/letters/depot.obj`. Leave **Forward
   Axis** and **Up Axis** as they are, or the letters lie on their back.

> **Keep in mind:** Fonts have owners, like pictures. Use one that you may pass on. The one that comes with Blender is
> free.

## In the map

1. Right-click in the top view and choose **misc > misc_model**. Choose `depot.obj`.
2. Move it to the wall. The letters are read from the south. For another wall, turn them with the key `angle`.
3. Leave 1 or 2 units between letters and wall.

| Key | Effect |
|---|---|
| `spawnflags` `4` | Light from lightmaps, with sharper shadows on the letters. The example has it |
| `modelscale` `0.5` | Half the size |
| `_remap` `*;textures/egypt_floor_sd/block-16sq` | Another texture, without Blender |

The compiler builds the letters into the map. Players need neither the `.obj` nor the `.mtl`: leave them out of the
`.pk3`.

## How much they cost

The five letters of the example have 320 triangles. With the default resolution they would have 896, and a font with
serifs has many more. One such sign is no problem, twenty are.

For a small sign far away, a picture of the word on a flat brush looks the same and costs nothing.

## If something goes wrong

| What you see | What to do |
|---|---|
| The letters lie flat | The axes in the export were changed, or the rotation was not applied. |
| Tiny letters, or a giant | **Font Size** is not the height in units you want. Or use `modelscale`. |
| No texture | The name of the material differs from the texture. A `.001` at the end is a common cause. |
| The texture is stretched | Step 8 was left out, or done before step 4. |
| Letters are there but black | They are inside the wall, or no light reaches the wall. |

## More

[Making letters in Blender](https://etjump.com/tutorials/making-letters-in-blender/) by Fate does the same with `.md3`
models. Those need an extra program part in Blender, but the game can also load them by itself, as `misc_gamemodel`.
