# Compiler keywords

Every `q3map_` word. They go into the outer braces of a shader. The game skips them, so after a change you have to
compile again. Words about light only need the **light** step, all others the **BSP** step too.

In the tables, `<...>` is a value that you fill in. Colours may go from 0 to 1 or from 0 to 255: only the proportions
count, the brightness has its own value.

> **Keep in mind:** The compiler reads only the shader files that are named in `scripts/shaderlist.txt`. A word it
> does not know gives the warning `Unknown q3map_* directive`, and the rest of the shader still works.

## Giving light

| Word | What it does |
|---|---|
| `q3map_surfaceLight <number>` | The surface gives light. The number is for its size: a large panel needs less, a small lamp 1000 to 10000. |
| `q3map_lightRGB <r> <g> <b>` | The colour of that light. Without it, the middle colour of the picture. |
| `q3map_lightImage <picture>` | Take the colour from this picture. Also for holes in shadows, coloured shadows and thrown back light. Write it before `qer_editorimage`. |
| `q3map_backSplash <percent> <units>` | Light on the wall around the lamp, from a point in front of it. 5 and 23 if not given, `0 0` for none. |
| `q3map_lightSubdivide <units>` | Cuts the surface into pieces for its light. 999 if not given. Small numbers take very long. |
| `q3map_sun <r> <g> <b> <strength> <direction> <height>` (`sun`) | A sun, in the shader of a sky. Strength about 100. Direction in degrees: 0 is east, 90 north. Height: 90 is straight above. |
| `q3map_sunExt ... <spread> <samples>` | The same with two more values for soft shadows: spread in degrees, 2 or 3 looks good, with 16 samples. |
| `q3map_skyLight <strength> <steps>` | Soft light from the whole sky. Strength 50 to 200, steps 3 to 5. |
| `q3map_skyLight <strength> <steps> <low> <high> <colours>` | Only from a part of the sky, in degrees: 0 to 90 is all of it, -90 to 90 also from below. `<colours>` 1 takes the colours from the sky's pictures, 0 one colour. |
| `q3map_lightStyle <number>` | Its light belongs to this style, to flicker. See [Entity keys](04-entity-keys.md#flickering-light) |
| `q3map_flare <shader>` (`q3map_flareShader`) | Puts a glow on the lamp, if you compile with `-flares` |
| `q3map_floodLight <r> <g> <b> <distance> <strength> <direction>` | Even light for this surface, by how open the space before it is |
| `q3map_noFast` | `-fast` does not leave out its faint light |

A shader with a sun or a sky light is a sky: `surfaceparm sky` is set by itself. Several suns or sky lights in one
shader are added up.

![The same lamp with 800, 2500 and 8000](../images/ref-surfacelight_value.png)

*The same lamp with 800, 2500 and 8000.*

![Backsplash: none, as usual, and 40 percent at 48 units](../images/ref-backsplash.png)

*Backsplash: none, as usual, and 40 percent at 48 units.*

![Where the numbers of a sun point](../images/ref-sun.svg)

![A sun, the same with soft shadows, and a lower one from the north-west](../images/ref-sun.png)

*A sun, the same with soft shadows, and a lower one from the north-west.*

![Sky light in 2, 3 and 5 steps](../images/ref-skylight.png)

*Sky light in 2, 3 and 5 steps.*

## Getting light

| Word | What it does |
|---|---|
| `q3map_lightmapSampleSize <units>` | How fine the shadows are: one dot for this many units. 16 if not given. 4 is sharp, 32 coarse. |
| `q3map_lightmapSampleOffset <units>` | How far off the surface the light is measured. 1 if not given. 2 to 8 removes dark spots on ground. |
| `q3map_lightmapFilterRadius <own> <given>` | Blurs the light on this surface, and the light that it gives. Write it before the sun and sky lines, as it counts only for those after it. |
| `q3map_lightmapSize <w> <h>` | Size of the light picture, such as 512 512. More than 128 makes separate files. |
| `q3map_lightmapMergable` | One light picture for a whole hill, so there are no seams |
| `q3map_lightmapAxis <x, y or z>` | Lays the light picture on from this side. `z` for ground, not for caves |
| `q3map_lightmapBrightness <factor>` (`q3map_lightmapGamma`) | Brighter or darker. Both names do the same |
| `q3map_shadeAngle <degrees>` | Smooth light over edges flatter than this. 120 to 179 for round things |
| `q3map_nonPlanar` | Lets pieces that do not lie in one plane share their light. With `q3map_shadeAngle`, for ground |
| `q3map_bounceScale <factor>` (`q3map_bounce`) | How much light it throws back with `-bounce`. 1 if not given, 0 for none |
| `q3map_noDirty` | `-dirty` does not darken it |
| `q3map_normalImage <picture>` | Bumps in the light, from a normal map |
| `q3map_splotchFix` | Covers black spots on models. Try `q3map_lightmapSampleOffset` first |
| `q3map_patchShadows` | Patches with it throw shadows, without `-patchshadows` |
| `q3map_vertexScale <factor>` | Brighter or darker light at the corners |
| `q3map_noVertexLight` | No light at the corners. Keeps the colours you set yourself, see [below](#colour-and-alpha-of-the-corners) |
| `q3map_onlyVertexLighting` | The same as `surfaceparm pointlight` |
| `q3map_styleMarker` | Where the compiler puts in the stages for flickering light: after the stage with `$lightmap` |
| `q3map_styleMarker2` | The same for gratings, whose light has `depthFunc equal` |

![A column without and with shade angle](../images/ref-shadeangle.png)

*A column without and with shade angle.*

![Light thrown back by the floor: 0, 1 and 3](../images/ref-bouncescale.png)

*Light thrown back by the floor: 0, 1 and 3.*

![Sky light without and with a filter radius](../images/ref-filterradius.png)

*Sky light without and with a filter radius.*

## Shape

| Word | What it does |
|---|---|
| `q3map_tessSize <units>` (`tessSize`) | Cuts brush faces into pieces of this size, so that `deformVertexes` can move them. Take the largest that looks right. |
| `q3map_forceMeta` | Models get a lightmap too. The same as flag 4 of a `misc_model` |
| `q3map_clipModel` | Makes models solid. The same as flag 2 of a `misc_model` |
| `q3map_noClip` | Keeps faces whole, where they would be cut at other brushes |
| `q3map_noTJunc` | Does not add corners where other faces meet it |
| `q3map_offset <units>` | Pushes the surface out, or in below 0 |
| `q3map_invert` | Turns it inside out |
| `q3map_fogDir ( <x> <y> <z> )` | For fog: from which side it is looked into. `( 0 0 1 )` is from above. Without it the compiler looks for an open side |
| `q3map_noFog` | Not in fog |

## Colour and alpha of the corners

They set what `rgbGen vertex` and `alphaGen vertex` read. This is how ground goes from grass to rock by itself.
Examples are in [Ground and rocks](../advanced/01-ground.md).

| Word | What it does |
|---|---|
| `q3map_alphaMod <how>` (`q3map_alphaGen`) | Changes alpha |
| `q3map_colorMod <how>` (`q3map_colorGen`, `q3map_rgbMod`, `q3map_rgbGen`) | Changes the colour |

Several lines work one after the other. `<how>` is one of these:

| After the word | What it does |
|---|---|
| `set <a>` or `set ( <r> <g> <b> )` | Sets it. Also `const` |
| `scale <a>` or `scale ( <r> <g> <b> )` | Multiplies it |
| `dotProduct ( <x> <y> <z> )` | By the slope: 1 where the surface looks that way, 0 at a right angle to it |
| `dotProduct2 ( <x> <y> <z> )` | The same with a narrower border |
| `dotProductScale ( <x> <y> <z> <from> <to> )` | With limits: 0 at `<from>`, 1 at `<to>` |
| `dotProduct2scale ( <x> <y> <z> <from> <to> )` | The same for `dotProduct2` |
| `volume` | For a brush that changes everything inside it. The other lines of the shader say how |

`( 0 0 1 )` is up. The limits are the cosine of the slope; for `dotProduct2scale` the square of it:

| Slope | `dotProductScale` | `dotProduct2scale` |
|---|---|---|
| 0 degrees, flat | 1 | 1 |
| 15 | 0.966 | 0.933 |
| 30 | 0.866 | 0.75 |
| 45 | 0.707 | 0.5 |
| 60 | 0.5 | 0.25 |

So `q3map_alphaMod dotProduct2scale ( 0 0 1 0.25 0.933 )` is all grass up to 15 degrees and all rock from 60.

![Grass over rock with dotProduct, dotProduct2 and dotProduct2scale](../images/ref-alphamod.png)

*Grass over rock with dotProduct, dotProduct2 and dotProduct2scale.*

A brush with this shader halves the alpha of what it touches. In a `func_group` with other brushes, only theirs:

```
textures/mymap/alpha_50
{
	qer_trans 0.5
	surfaceparm nodraw
	surfaceparm nonsolid
	surfaceparm trans
	q3map_alphaMod volume
	q3map_alphaMod scale 0.5
}
```

## Where the texture lies

These are fixed when the map is compiled. To move a texture in the game, use `tcMod`.

| Word | What it does |
|---|---|
| `q3map_tcGen ivector ( <x> 0 0 ) ( 0 <y> 0 )` | From above, repeated every `<x>` and `<y>` units, however it was placed in the editor. For ground |
| `q3map_tcGen vector ( <x> 0 0 ) ( 0 <y> 0 )` | The same with 1 divided by the units: 0.0078125 for 128 |
| `q3map_tcMod scale <s> <t>` | 2 is half as large |
| `q3map_tcMod rotate <degrees>` | Turns it. Hides that the texture repeats |
| `q3map_tcMod translate <s> <t>` | Moves it by this share of the picture. Also `shift`, `offset` |
| `q3map_globalTexture` | Makes moving textures meet at the edges of brushes. For water with `tcMod scale` or `turb` |
| `q3map_textureSize <w> <h>` | The size of the picture, for shaders that have none |

![As placed, rotate 30, scale 2 2, and ivector](../images/ref-tcmod.png)

*As placed, rotate 30, scale 2 2, and ivector.*

## One shader from another

| Word | What it does |
|---|---|
| `q3map_baseShader <shader>` | Takes over all that the compiler knows of that shader. Write it first; the other must come earlier |
| `q3map_remapShader <shader>` | The compiler uses this shader, the game draws the other one. For several lamps that look the same and are not equally bright |
| `q3map_deprecateShader <shader>` | This one is old: the other is used instead |
| `q3map_backShader <shader>` | Another shader for the inside of the brush: water seen from below |
| `q3map_cloneShader <shader>` | Every surface gets a second one on top with that shader |
| `q3map_fur <layers> <units> <fade>` | Copies of the surface, one over the other, each fainter. For fur or moss, with `q3map_cloneShader` |

A name that ends in `:q3map` is for the compiler only. `textures/mymap/floor:q3map` gives the plain texture
`textures/mymap/floor` metal steps, for example, without writing stages for it.

## Things that grow on it

| Word | What it does |
|---|---|
| `q3map_foliage <model> <scale> <units> <chance> <alpha>` | Grass on the surface, one try every `<units>`, kept by `<chance>` from 0 to 1. `<alpha>` 0: where alpha is high, 1: where it is low, 2: everywhere. The game fades it with `distanceCull`. See [Grass](../advanced/06-weather.md#grass) |
| `q3map_surfaceModel <model> <units> <chance> <small> <large> <from> <to> <lean>` | Models scattered over the surface, between two sizes and two angles. `<lean>` 1 tilts them with the ground. They are part of the map, with their own light. |

## Ground from a picture

| Word | What it does |
|---|---|
| `q3map_terrain` | The old ground of id Software: a picture says which texture is where. It sets eight other words by itself |
| `q3map_indexed` | The same without those. The keys are in [Entity keys](04-entity-keys.md#ground-from-a-picture) |

Today, blending by slope is easier.

## Others

| Word | What it does |
|---|---|
| `q3map_material <name>` | Material in other games. ET has none |
| `q3map_forceSunlight`, `q3map_vertexShadows`, `q3map_noVertexShadows` | Are read but do nothing any more |
| `q3map_<parameter>` | Any [surface parameter](03-surface-parameters.md): `q3map_nodraw` is `surfaceparm nodraw` |

The compiler also looks at some words for the game: `cull none` (light from both sides), `deformVertexes autosprite`
(gives light like a point), `skyParms`, `fogParms`, `polygonOffset`, and the first picture.
