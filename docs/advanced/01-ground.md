# Ground and rocks

Sand that turns into rock where it gets steep, a bare track through it, and a rock wall that does not look like a box.

The example map is [maps/land.map](maps/land.map). It needs its shader file [maps/land.shader](maps/land.shader).

![Sand on flat ground, rock on slopes and on the track](../images/a-land.png)

This picture is drawn from the compiled map. The editor shows sand everywhere, because the compiler does the blending.

## Try it

1. Put `land.map` in `etmain/maps` and `land.shader` in `etmain/scripts` of your home path.
2. Add a line `land` to `etmain/scripts/shaderlist.txt`, as in [Shaders](../guide/04-shaders.md#your-own-shader).
3. Start the editor, open the map and press **F5**.

## How blending works

The ground has one shader with two pictures. Every point of the ground also carries a number, its *alpha*: at 0 you see
only the lower picture, at 1 only the upper one, in between a mixture. The game blends smoothly from point to point.

```
textures/land/sand_rock
{
	qer_editorimage textures/desert_sd/sand_wave_desert.tga
	q3map_nonplanar
	q3map_shadeangle 120
	q3map_alphaMod dotProduct2scale ( 0 0 1 0.55 0.85 )
	{
		map textures/temperate_sd/rock_grayvar.tga
		rgbGen identity
	}
	{
		map textures/desert_sd/sand_wave_desert.tga
		blendFunc blend
		rgbGen identity
		alphaGen vertex
	}
	{
		map $lightmap
		blendFunc filter
		rgbGen identity
	}
}
```

- The first stage is the **rock**, the second the **sand** on top. `alphaGen vertex` takes the alpha from the points.
- The light comes last, so it falls on both.
- `q3map_alphaMod` lets the compiler set the alpha, here from the slope.
- `q3map_nonplanar` and `q3map_shadeangle` are for ground made of brushes. See [Smooth edges](#smooth-edges).

### Rock on slopes

`0 0 1` means "up". The compiler compares it with the direction each point faces. The result is 1 on flat ground and 0
on a vertical wall. The last two numbers say where the blending happens: at `0.55` and less there is only rock, at
`0.85` and more only sand.

| Slope | Value | With `0.55 0.85` |
|---|---|---|
| Flat | 1 | Sand |
| 20 degrees | 0.88 | Sand |
| 30 degrees | 0.75 | Two thirds sand |
| 40 degrees | 0.59 | Nearly all rock |
| 45 degrees and more | 0.5 and less | Rock |

Both numbers higher: rock begins on gentler slopes. The numbers closer together: a harder border.

### A track

Sometimes you want to decide yourself. A *blend brush* sets the alpha of all points inside it:

```
textures/land/blend_0
{
	qer_editorimage textures/common/trigger.tga
	qer_trans 0.40
	surfaceparm nodraw
	surfaceparm nonsolid
	surfaceparm trans
	q3map_alphaMod volume
	q3map_alphaMod set 0
}
```

Draw a brush around the part of the ground and give it this texture. Here it covers a long strip in the middle: only
rock. The file also has `blend_50` (half and half) and `blend_100` (only sand).

![The blend brush in the editor. Nobody sees it in the game.](../images/a-blend-brush.png)

Only points count, not the surface between them. If a blend brush seems to do nothing, no point is inside it. Select
the ground and press **V** to see them.

> **Tip:** A blend brush changes every blended surface it touches. To limit it, select the brush *and* the ground and
> group them with **Ctrl+Shift+G**. A blend brush that is alone in a group does nothing.

### Make your own

Copy the file under the name of your map, and change `land` to that name in it. Then replace the two pictures. Two
things decide how it looks:

- **Colour.** Pictures of a similar brightness blend best. Snow on black rock shows every triangle.
- **Number of points.** The blending happens between two points. The example has one every 128 units, so the edge of the
  track is about that wide.

Each shader blends two pictures. For a third, make a second shader, such as sand and grass, and use it on the
neighbouring piece. Along the border both must show the same picture: put a `blend_100` brush over it.

## Ground

The ground of the example is a patch with 17 by 17 points, made as in
[the outdoor tutorial](../tutorials/06-outdoors.md#2-a-sheet-of-sand). A patch has at most 31 by 31.
For more, put several next to each other with the same points along the border.

The **Terrain Generator** ([Plugins](../manual/12-plugins.md#terrain-generator)) makes ground of brushes instead. The
shader works on it in the same way.

| | Patch | Brushes |
|---|---|---|
| Change it later | Easy: drag points | Slow: many brushes |
| Keeps the map closed | No | Only when structural, which is slow to compile |
| In the game | Coarser from far away, if players set it so | Always the same |

The editor's own [terrain](../tutorials/09-terrain.md) is made of brushes too, but you shape and paint it with the
mouse, and it writes its shaders itself.

## A rock wall

A standing patch, bent and shaken.

![The rock of the example](../images/a-rock.png)

1. Draw a brush where the wall shall stand, as wide and as high as the rock. Let it begin 48 units *below* the ground.
2. Choose the shader. Make the front view active, with **Ctrl+Tab**, and press **Shift+P**. The example has 9 by 5
   points.
3. Press **V**. In the top view, pull the points at both ends back, so that the rock curves into the hill.
4. In the side view, pull the upper two rows back. Straight walls look like houses.
5. Choose **Curve > Deform...**, enter **36** and choose the axis that points into the rock: **Y** here. Deform a second
   time with **20** and **Z**.
6. Press **Ctrl+N** to spread the texture. If the rock is invisible from the front, press **Ctrl+I**.

Deform only moves towards higher numbers. If that brings the rock *out* of the hill, move it back as a whole afterwards.

With the blended shader, sand collects on the ledges by itself, as soon as they are flat enough.

> **Keep in mind:** Behind the rock you can see into nothing. Hide its edges in the ground or in other rocks, and put a
> brush with caulk behind it. That brush also stops the compiler from seeing through the rock. It must not stick out
> anywhere: caulk is not drawn.

Players get caught on uneven walls. Where they run along, put a smooth `common/clip` brush in front.

## Smooth edges

Both pillars have eight flat sides. The right one looks round.

![Left: plain. Right: smoothed. Only the light is drawn, without textures.](../images/a-smooth.png)

Light usually stops at each edge. The compiler can let it run over the edge instead, which is called *phong shading*.
The shape stays the same: look at the outline.

1. Select the brushes. Right-click and choose **func_group**.
2. Press **N** and give the group the key `_shadeangle` with the value `60`.

Edges with a smaller angle become smooth. The sides of the pillar meet at 45 degrees, so 60 is enough. The edge to the
top has 90 degrees and stays sharp.

| Shape | Good angle |
|---|---|
| Pillar with 8 sides | 60 |
| Pillar with 6 sides | 75 |
| Ground and rocks made of brushes | 90 to 120 |

Patches are always smooth. In a shader of your own, `q3map_shadeangle 60` does the same for every face with it.
Put `q3map_nonplanar` next to it. Many stone and wall textures of the game have both already. For those the key changes
nothing.

## If something goes wrong

| What you see | What to do |
|---|---|
| Only sand, no rock | The map was compiled before the shader was in `shaderlist.txt`. Compile all steps again. |
| Only rock | The numbers in `q3map_alphaMod` are too high for this ground, or a blend brush covers it. |
| A pattern instead of the ground | The game does not find the shader: is the file in `scripts`? |
| Jagged border between the pictures | Too few points. Insert some, or choose pictures with similar brightness. |
| A hard line where two patches meet | Their points along the border differ. Move them onto each other. |
| Light still shows the edges of a pillar | The angle is too small, or the texture is missing in the group. |
| Holes beside a rock | Caulk sticks out, or the edge of the patch is not in the ground. |

## More

[Simon O'Callaghan's articles](https://www.simonoc.com/pages/articles.html) on terrain, blending, rock walls and phong
shading show these techniques in real Quake III maps, with much larger landscapes.
