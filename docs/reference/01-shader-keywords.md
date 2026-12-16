# Shader keywords

Every word that ET: Legacy and the editor know in a shader. What a shader is, and how to make one, is in the
guide: [Shaders](../guide/04-shaders.md). The words for the compiler have their own pages: [Compiler
keywords](02-compiler-keywords.md) (`q3map_...`) and [Surface parameters](03-surface-parameters.md) (`surfaceparm ...`).

```
textures/mymap/wall
{
	qer_editorimage textures/mymap/wall.tga
	surfaceparm metalsteps
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/mymap/wall.tga
		blendFunc filter
	}
}
```

- Words in the outer braces are for the whole shader. Each inner pair of braces is a **stage**: one picture, drawn over
  the stages before it.
- One word with its values per line. Capital and small letters are the same. `//` starts a comment.
- In the tables, `<...>` is a value that you fill in. Colours go from 0 to 1: divide 0 to 255 by 255.

> **Keep in mind:** The game does not forgive mistakes. One word it does not know, such as a typing mistake or a word of
> another game, and it drops the whole shader. `/developer 1` and `/shaderlist` in the console of the game help to
> find it.

## Limits

| What | At most |
|---|---|
| Stages in a shader | 8 |
| `tcMod` in a stage | 4 |
| `deformVertexes` in a shader | 3 |
| Pictures in `animMap` | 16 |
| Letters in a name, with the folders | 63 |

The sides of pictures must be 16, 32, 64, 128, 256, 512 or 1024. They need not be the same.

## For the editor

The game and the compiler skip these words. The compiler looks at `qer_editorimage` only.

| Word | What it does |
|---|---|
| `qer_editorimage <picture>` | The picture shown in the editor. Its size also sets how large the texture is on a face, so it should have the size of the main picture. Without `q3map_lightimage` the compiler takes the colour of the light from it. |
| `qer_trans <0 to 1>` | See-through in the editor: 0.2 is faint, 1 is solid. For water, fog, clips. |
| `qer_alphafunc <test> <0 to 1>` | Holes in the editor, where the alpha of the picture fails the test: `greater`, `gequal`, `less`, `lequal`, `equal`. For a grating: `qer_alphafunc gequal 0.5`. |
| `qer_nocarve` | **CSG Subtract** leaves brushes with this shader alone. |

## For the whole shader

### What is seen

| Word | What it does |
|---|---|
| `cull <side>` | Which side is drawn. `front` is normal. `back` (also `backside`, `backsided`) shows only the back. `none` (also `disable`, `twosided`) shows both, for gratings, leaves and water. |
| `sort <when>` | When the surface is drawn, after others or before. Only for faults between see-through surfaces, see [Order](#order). |
| `polygonOffset` | Draws the surface a little in front of what it lies on. For every decal: without it, it flickers. |
| `portal` | The surface is a mirror or a window to another place. Needs a `misc_portal_surface` close to it. |
| `distanceCull <full> <gone> <least>` | Fades models of `q3map_foliage` with the distance: solid up to `full` units, gone at `gone`. They vanish at once when their alpha falls below `least`. |
| `noPicMip` | Always the full picture, also if the player has set coarse textures. For signs and small writing. |
| `noMipMaps` (`noMipMap`) | No smaller versions for the distance, and no coarse ones. The picture stays sharp far away, but flickers. |
| `allowCompress`, `noCompress` | Whether the graphics card may compress the pictures. `noCompress` for smooth gradients that get stripes. |
| `entityMergable` | Lets the game draw many sprites at once, such as smoke. |
| `clampTime <seconds>` | Movements of the shader stop after this time. Used by effects of the game. |

### Pictures without stages

With these words you need not write the stages: the game takes the picture with its light. They are used a lot in ET.
`-` as the picture means the one with the name of the shader.

| Word | What it does |
|---|---|
| `implicitMap <picture>` | Solid, like a plain texture |
| `implicitMask <picture>` | With holes, where alpha is below one half. Both sides are drawn |
| `implicitBlend <picture>` | See-through by its alpha. Both sides are drawn |

```
textures/mymap/fence
{
	qer_editorimage textures/mymap/fence.tga
	surfaceparm alphashadow
	surfaceparm trans
	implicitMask textures/mymap/fence.tga
}
```

### Sky

| Word | What it does |
|---|---|
| `skyParms <far box> <height> <near box>` | Makes the surface a sky. A box is the first part of the names of six pictures: `env/mymap/day` reads `day_rt.tga`, `_lf`, `_ft`, `_bk`, `_up` and `_dn`. `-` is none. `<height>` bends the layer of clouds, which are the stages: 512 is usual, less bends more. The near box is drawn over the clouds. |
| `sunShader <shader>` | The picture of the sun in the sky |
| `skyFogVars ( <r> <g> <b> ) <density>` | Fog for the sky alone, density from 0 to 1 |

`q3map_sun` is read by the game too: it takes the place of the sun from there.

### Fog

| Word | What it does |
|---|---|
| `fogParms ( <r> <g> <b> ) <distance>` | Fog in this colour, which hides everything at `<distance>` units. For a brush with `surfaceparm fog`, or for `_fog` in the worldspawn. |
| `noFog` | Fog does not colour this surface |
| `fogVars ( <r> <g> <b> ) <far>` | Fog over the whole map. More than 1: distance in units. Less than 1: density. |
| `waterFogVars ( <r> <g> <b> ) <far>` | Fog under water, with the same values. One for the whole map. |

How to use them is in [Fog](../advanced/03-fog.md).

### Shape that moves

`deformVertexes` moves the corners of the surface in every frame. Only the picture moves: players still walk on the
brush as it was built. A brush face has corners only at its edges. `q3map_tessSize` cuts it into pieces that can move.

| Word | What it does |
|---|---|
| `deformVertexes wave <spread> <wave>` | Moves the corners in and out. `<spread>` is how far apart the crests are, 100 to 500 for water. |
| `deformVertexes move <x> <y> <z> <wave>` | Moves the whole surface that way and back |
| `deformVertexes bulge <width> <height> <speed>` | A bump that runs along the texture, as in a pumping pipe |
| `deformVertexes normal <strength> <speed>` | Changes only how light falls on it. Try 0.1 to 0.5 and 1 to 4 |
| `deformVertexes autosprite` | A square that always turns to the player: a glow |
| `deformVertexes autosprite2` | Turns to the player around its long side only: a flame, a beam of light |
| `deformVertexes projectionShadow`, `text0` to `text7` | For the game itself |

`<wave>` is described in [Waves](#waves).

![Wave, bulge and move](../images/ref-deform.svg)

![Autosprite turns to every side, autosprite2 around its long side](../images/ref-autosprite.svg)

### Other words

| Word | What it does |
|---|---|
| `tessSize <units>` | The same as `q3map_tessSize`. Only for the compiler. |
| `light <number>` | Old word for a flare. The game skips it. |
| `lightGridMulAmb <factor>` | Makes the soft light on players and models brighter, in the whole map |
| `lightGridMulDir <factor>` | The same for the light on them that has a direction |

## Stages

### Picture

| Word | What it does |
|---|---|
| `map <picture>` | The picture, repeated over the surface |
| `map $lightmap` | The light from the compiler. Always with `rgbGen identity` |
| `map $whiteimage` (`map *white`) | Plain white, to show a colour alone |
| `clampMap <picture>` | Not repeated: outside, the last row of pixels goes on. Leave an empty border around the content. |
| `animMap <per second> <picture> <picture> ...` | Several pictures in turn. Name one twice to hold it longer. |
| `videoMap <film.roq>` | A film from the folder `video`, over and over |
| `lightmap <picture>` | A light picture from a file. The compiler writes this for large lightmaps. |
| `mapComp`, `mapNoComp`, `animMapComp`, `animMapNoComp` | Like `map` and `animMap`, but only if pictures are compressed, or are not. Write both, one after the other. |
| `map $dlight` | Light from shots and explosions. For the game itself |
| `map16`, `map32` | The same for screens with 16 or 32 bits of colour. Not needed today. |

![map repeats, clampMap does not](../images/ref-clampmap.svg)

### How it is mixed with what is below

| Word | What it does |
|---|---|
| `blendFunc filter` | Multiplies: makes darker. For light and dirt |
| `blendFunc add` | Adds: makes brighter, black is invisible. For glow and fire |
| `blendFunc blend` | See-through by the alpha of the picture |
| `blendFunc <factor> <factor>` | Any other mixture, see below |
| `alphaFunc GE128` | Only where alpha is at least one half. The usual one for gratings and leaves |
| `alphaFunc GT0` | Wherever alpha is more than nothing |
| `alphaFunc LT128` | Only where alpha is *less* than one half |
| `depthWrite` | The stage also hides what is behind it. Needed with `alphaFunc`, before `depthFunc equal`. |
| `depthFunc equal` | Draws only where a stage before has drawn. Keeps the light out of the holes of a grating. |
| `detail` | The player can switch this stage off with `r_detailtextures 0` |
| `fog on`, `fog off` | Only with `noFog` in the shader: `on` gives this stage fog all the same |

The first stage needs no `blendFunc`; all others do, or they cover everything below.

![What blend functions do](../images/ref-blendfunc.svg)

The new colour is *this picture × first factor + what is there × second factor*:

| Factor | Worth | First | Second |
|---|---|---|---|
| `GL_ONE` | 1 | yes | yes |
| `GL_ZERO` | 0 | yes | yes |
| `GL_SRC_COLOR` | the colour of this picture | | yes |
| `GL_ONE_MINUS_SRC_COLOR` | 1 minus that | | yes |
| `GL_DST_COLOR` | the colour that is there | yes | |
| `GL_ONE_MINUS_DST_COLOR` | 1 minus that | yes | |
| `GL_SRC_ALPHA` | the alpha of this picture | yes | yes |
| `GL_ONE_MINUS_SRC_ALPHA` | 1 minus that | yes | yes |
| `GL_DST_ALPHA`, `GL_ONE_MINUS_DST_ALPHA` | the alpha that is there | yes | yes |
| `GL_SRC_ALPHA_SATURATE` | the smaller of alpha and 1 minus the alpha there | yes | |

Two pairs worth knowing:

- `blendFunc GL_DST_COLOR GL_SRC_COLOR` makes darker *and* brighter: medium grey changes nothing. For fine grain over a
  coarse texture, with `detail` and `tcMod scale 8 8`.
- `blendFunc GL_ZERO GL_ONE_MINUS_SRC_COLOR` darkens by a white picture on black. For decals in fog, where `filter`
  would show a frame.

![alphaFunc has hard edges, blend has soft ones](../images/ref-alphafunc.svg)

### Colour

The picture is multiplied with this colour.

| Word | Colour |
|---|---|
| `rgbGen identity` | White: the picture as it is. With `$lightmap`, and wherever light is already in |
| `rgbGen identityLighting` | White, made to fit the brightness of the game. For pictures that shine by themselves |
| `rgbGen const ( <r> <g> <b> )` | Always this colour |
| `rgbGen wave <wave>` | Brighter and darker, see [Waves](#waves) |
| `rgbGen vertex` | The light at the corners, from the compiler. For models and `surfaceparm pointlight`. Takes alpha from there too, if there is no `alphaGen`. |
| `rgbGen exactVertex` | The same without fitting the brightness |
| `rgbGen oneMinusVertex` | The opposite of it |
| `rgbGen lightingDiffuse` | The light where the object is now. For things that move |
| `rgbGen entity`, `rgbGen oneMinusEntity` | A colour that the game gives the object, or the opposite |

Without `rgbGen` the game takes `identityLighting`, or `identity` in a stage that multiplies.

![Examples of rgbGen](../images/ref-rgbgen.svg)

### Alpha

| Word | Alpha |
|---|---|
| `alphaGen const <0 to 1>` | Always the same |
| `alphaGen wave <wave>` | Comes and goes |
| `alphaGen vertex`, `alphaGen oneMinusVertex` | From the corners, or the opposite. Mixes two grounds: see [Ground and rocks](../advanced/01-ground.md) |
| `alphaGen portal <units>` | For portals: the view fades out up to this distance |
| `alphaGen normalZFade <alpha> <from> <to>` | By how far the surface leans, between two values from -1 (looks down) to 1 (looks up) |
| `alphaGen lightingSpecular` | A bright spot, as on polished things |
| `alphaGen entity`, `alphaGen oneMinusEntity` | What the game gives the object, or the opposite |
| `alphaGen identity` | 1 |

Without `alphaGen` it is the alpha of the picture.

### Where the picture lies

| Word | What it does |
|---|---|
| `tcGen base` | As it was placed in the editor. The normal case, also `tcGen texture`. `texGen` is the same word as `tcGen` |
| `tcGen environment` | By the direction you look from: a false reflection, for glass and metal |
| `tcGen lightmap` | As the lightmap lies |
| `tcGen vector ( <x> <y> <z> ) ( <x> <y> <z> )` | From the place in the map. `( 0.01 0 0 ) ( 0 0.01 0 )` repeats every 100 units to the east and to the north |
| `tcGen firerisenv` | Like `environment`, for burning players |

### How the picture moves

They work in the order they are written. Put `scroll` last.

| Word | What it does |
|---|---|
| `tcMod scroll <s> <t>` | Moves by this share of the picture per second |
| `tcMod scale <s> <t>` | 2 is half as large, so twice as often |
| `tcMod rotate <degrees>` | Turns around the middle, per second |
| `tcMod turb <base> <strength> <phase> <speed>` | Wavy, like water. Strength 0.05 to 0.25 |
| `tcMod stretch <wave>` | Larger and smaller from the middle |
| `tcMod transform <a> <b> <c> <d> <s> <t>` | Any mixture of turning, stretching and moving |
| `tcMod swap` | Exchanges across and down |
| `tcMod entityTranslate` | Moves as the game says |

![Scroll, scale, rotate and turb](../images/ref-tcmod.svg)

`scale` and `turb` do not meet at the edge of two brushes, unless the shader has `q3map_globalTexture`.

## Waves

Words with `<wave>` take five values: `<form> <middle> <strength> <phase> <speed>`.

| Value | Meaning |
|---|---|
| form | `sin`, `triangle`, `square`, `sawtooth`, `inverseSawtooth`, or `noise` for chance |
| middle | The value around which it swings |
| strength | How far it goes up and down from there |
| phase | Where it starts, 0 to 1. Give two lamps different ones, and they do not flicker together |
| speed | How often per second. 0.5 is once in two seconds |

`rgbGen wave sin 0.7 0.3 0 0.5` goes from 0.4 to 1 and back every two seconds. Colours stop at 0 and 1.

![The forms of waves](../images/ref-waveforms.svg)

## Order

`sort` takes a word or a number. Small numbers are drawn first.

| Word | Number | For |
|---|---|---|
| `portal` | 1 | Mirrors |
| `sky` | 2 | Sky |
| `opaque` | 3 | Solid surfaces: what you get without `sort` |
| `decal` | 4 | Things on walls: what you get with `polygonOffset` |
| `seeThrough` | 5 | Gratings: what you get with `blendFunc` and `depthWrite` |
| `banner` | 6 | See-through things close to a wall |
| `underwater` | 8 | What must be seen through water |
| | 9 | See-through surfaces: what you get with `blendFunc` |
| `additive` | 10 | Glow |
| `nearest` | 16 | Always in front |

## Words of other games

They are in shaders from the internet, and make the shader fail in ET: `clampAnimMap`, `fogOnly`, `damageShader`, and
`map` with more than one picture. Take them out.
