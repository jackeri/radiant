# Entity keys

The keys that the *compiler* reads. Those that the *game* reads are different for each entity. They are in the
**entity inspector** (**N**), with a description for each.

Most names begin with `_`. Where a row has several names, they mean the same, and the first wins.

## Worldspawn

For the whole map. Select any brush of the world to see its keys.

| Key | What it does |
|---|---|
| `_minlight` | Nothing gets darker than this, 0 to 255. Also sets the next two |
| `_minvertexlight`, `_mingridlight` | The same only for light at corners, or only for players and models |
| `_maxlight` | Nothing gets brighter |
| `_ambient` (`ambient`) | Adds this much light everywhere. It makes shadows flat, so `_minlight` is often better |
| `_color` | The colour of these |
| `_floodlight` | Light by how open a place is: `<r> <g> <b> <distance> <strength> <direction>`, such as `240 240 255 1024 128 1` |
| `_noshadersun` | `1`: no suns from sky shaders. For a night version of a map |
| `gridsize` | How close the points are that light players and models. `64 64 128` if not given |
| `_style1rgbGen`, `_style1alphaGen` | How light of style 1 flickers, see [below](#flickering-light). The same for other numbers |
| `_fog` (`fog`) | Fog in the whole map: the name of a fog shader |
| `_foghull` | The shader seen behind the fog, without `textures/` |
| `_farplanedist` (`fogclip`, `distancecull`) | Nothing is drawn beyond this distance. For maps with dense fog. A letter after the number chooses how it is measured: `o`, `r` or `e` |
| `_blocksize` (`blocksize`, `chopsize`) | The map is divided at least every so many units. 1024 if not given; one number or three. More for large open maps |
| `_ignoreleaks` (`ignoreleaks`) | `1`: go on in spite of a leak. Only for tests |
| `_celshader` | A shader for outlines as in a cartoon, without `textures/` |
| `_keepLights`, `_keepModels` | `1`: leave the `light` and `misc_model` entities in the finished map |
| `_q3map2_cmdline`, `_q3map2_version` | Written by the compiler: with what the map was made |

![One lamp: alone, with _ambient, with _minlight, with _floodlight](../images/ref-ambient.png)

*One lamp: alone, with `_ambient`, with `_minlight`, with `_floodlight`.*

Keys from the next part also work here, and then are for the whole world.

## Groups of brushes

For `func_group`, for doors and other entities made of brushes, and for `misc_model`. To change the light of only
one room, put its brushes into a `func_group` and give it the key.

| Key | What it does |
|---|---|
| `_lightmapscale` (`lightmapscale`, `_ls`) | 0.5 makes shadows twice as fine, 2 twice as coarse |
| `_lightmapsamplesize` (`_samplesize`, `_ss`) | The same in units for one dot of the lightmap |
| `_castShadows` (`_cs`) | `0`: throws no shadow. `1`: throws one. The world does, doors do not if not given. Other numbers: see below |
| `_receiveShadows` (`_rs`) | `0`: no shadows fall on it. `1`: all do |
| `_shadeangle` (`_smoothnormals`, `_sn`, `_sa`, `_smooth`) | Smooth light over edges flatter than this many degrees |
| `_ambient`, `_color` | Light added only here |
| `_celshader` | Outlines only here |

**Shadows for some only.** With `_castShadows` `2` the group throws shadows on everything, and belongs to group 2. With
`-2` it throws them only on things with `_receiveShadows` `2`. Those get shadows from things with 1, 2 or -2.

### Only for entities made of brushes

| Key | What it does |
|---|---|
| `_patchMeta` (`patchMeta`) | `1`: turns its patches into triangles, as `-patchmeta` does for all |
| `_patchQuality` (`patchQuality`) | 2 makes its patches twice as fine |
| `_patchSubdivide` (`patchSubdivide`) | The same in units: how far a patch may be off the true curve |
| `_clonename` | A name under which others can copy its brushes |
| `_clone` (`_ins`, `_instance`) | Takes the brushes of the entity with this `_clonename` |
| `_targetname` | A name for `misc_model`, to join it to this entity. Unlike `targetname` the game does not see it |
| `min`, `max` | Written by the editor for ground from a picture: the space over which it lies |

### A model for brushes

| Key | What it does |
|---|---|
| `model2` | A model that the game draws with the brushes. It moves and turns with them |

This key is read by the game, not by the compiler. The brushes stay what players and shots hit, and the model is what
players see. A truck, for example, is a rough form of brushes with `common/clipweap_metal`, and `model2` is its body.
The game itself uses `model` for the brushes, so the model needs a key of its own.

- It is drawn at the *origin* of the entity: the middle of its brush with `common/origin`. Without such a brush it
  stands at 0 0 0 of the map.
- It works with doors, `func_rotating`, `func_static` and others, in Quake 3 also with `func_button` and `func_train`.
  In Enemy Territory also with `script_mover`, see [A tank](../game/07-tank.md).
- `modelscale` and `modelscale_vec` change its size only for `script_mover`.
- A script may move it when the game starts. The editor shows that place in turquoise, see
  [ETScript](../manual/12-plugins.md#etscript). Another model from `changemodel` is not shown.
- You cannot click the model. Click the brushes.

### Ground from a picture

A `func_group` whose shader has `q3map_terrain` or `q3map_indexed` chooses its textures from a picture.

| Key | What it does |
|---|---|
| `_indexmap` (`alphamap`) | The picture, seen from above. Each grey stands for a texture |
| `_layers` (`layers`) | How many textures there are |
| `_shader` (`shader`) | The first part of their names, without `textures/`: `mymap/ground` for `ground_0`, `ground_1`, and `ground_0to1` between them |
| `_offsets` (`offsets`) | Lifts each texture by so many units, such as `0 4 8` |

## Lights

For `light`. What the light of a lamp looks like is in [Light](../guide/03-lighting.md).

| Key | What it does |
|---|---|
| `light` (`_light`) | How strong. 300 if not given |
| `_color` | Colour, three numbers from 0 to 1. **K** chooses one |
| `scale` | Multiplies the strength |
| `fade` | More than 1: fades sooner. Not with `spawnflags` 1 |
| `target` | Makes a spotlight that points at this entity, usually an `info_null` |
| `radius` | How wide the cone of the spotlight is at its target. 64 if not given |
| `_sun` | `1` with a `target`: a sun shining that way |
| `_deviance` (`_deviation`, `_jitter`) | The size of the lamp in units, for soft shadows. Needs `_samples` |
| `_samples` | How many points of the lamp are used, such as 16. They share its strength |
| `_filterradius` (`_filteradius`, `_filter`) | Blurs its light by this many units. Faster than `_deviance` |
| `_anglescale` | How much it matters at what angle light falls on a surface |
| `_extradist` | Takes away the bright spot on a wall next to the lamp: as if it was this much farther away |
| `style` (`_style`) | A number from 1 to 31, for flickering |
| `_flare` | `1`: a glow in the place of the light. Compile with `-flares` |
| `_flareshader` | The shader of that glow |

`lightJunior` has the same keys, but lights only players and models.

![A spotlight with radius 32, 64 and 128](../images/ref-spot.png)

*A spotlight with radius 32, 64 and 128.*

![A hard shadow, and one with _deviance 24 and _samples 16](../images/ref-deviance.png)

*A hard shadow, and one with `_deviance` 24 and `_samples` 16.*

`spawnflags` of a light. Add the numbers of those you want:

| Number | What it does |
|---|---|
| 1 | Fades as in nature: bright close to it, quickly darker. Normal lights in ET fade evenly instead |
| 2 | Light that falls at a low angle is weaker |
| 16 | Does not light players and models |
| 32 | `_color` also changes the strength: `0.5 0.5 0.5` is half as bright |
| 64 | Fades with distance in any case |

![Light 300 without and with spawnflags 1](../images/ref-falloff.png)

*Light 300 without and with spawnflags 1.*

### Flickering light

1. Give the light the key `style` with a number, such as `1`.
2. Give `worldspawn` the key `_style1rgbGen` with a [wave](01-shader-keywords.md#waves): `wave noise 0.5 0.5 0 5`.
3. Compile with light.

All lights with the same number flicker together. A surface can have light of at most three such styles.

This makes the compiler add stages to the shaders that the light falls on. It puts them in after the stage with
`$lightmap`. Where that is wrong, `q3map_styleMarker` in the shader says where.

## Models

`misc_model` becomes part of the map when it is compiled. How to place one is in
[Entities](../manual/08-entities.md).

| Key | What it does |
|---|---|
| `model` | The file. Choose it in the model browser (**/**) |
| `angle`, `angles` | How it is turned |
| `modelscale` | 2 is twice as large |
| `modelscale_vec` | The same for each direction, such as `1 1 2` |
| `_frame` (`frame`) | Which picture of its movement, for models that have one |
| `_skin` (`skin`) | A `.skin` file with other textures |
| `_remap` | `from;to` exchanges a shader; `*` for all. Several with other endings: `_remap1`, `_remap2` |
| `target` (`_target`) | Joins it to the door or other brush entity of this name, and it moves along |
| `_clipdepth` | How thick the clips are that `spawnflags` 2 makes. 2 units if not given |

All keys of [groups of brushes](#groups-of-brushes) for light and shadow work too.

`spawnflags` of a model. Add the numbers:

| Number | What it does |
|---|---|
| 2 | Makes it solid, with clip brushes after its shape |
| 4 | Gives it a lightmap, so shadows fall on it. Without it, light only at its corners |
| 32 | Uses its colours as alpha, to mix textures |
| 64 | Keeps its edges hard |

Number 2 for a tree or a crate is fine. For a model with a lot of triangles, build the clip yourself from a few brushes.
If players get stuck, one of these with the 2 changes the form of the clips:

| Number | Form of the clips |
|---|---|
| 2 + 8 | Straight back from each triangle |
| 2 + 16 | Straight down: for ground |
| 2 + 128 | Along the smooth surface |
| 2 + 256 | Pyramids: the fewest hidden edges |
| 2 + 512, 2 + 1024 | Down, up |
| 2 + 2048 | As deep as the model |
| 2 + 4096 | With a straight back |

`-debugclip` in the BSP step shows them in the game.

## Decals over several brushes

`_decal` throws a texture on whatever is behind it, also around corners.

1. Make a flat patch in front of the wall, with the decal shader.
2. Turn it into a `_decal` entity.
3. Place an `info_null` *behind* the wall, and connect them: select the decal first, then the `info_null`, **Ctrl+K**.

It sticks to all surfaces between the two, except those with `surfaceparm nomarks`.

## A sky with a landscape

`_skybox` makes a small closed room with a model landscape the far view of the sky. It must be outside the space where
the players are, and closed.

| Key | What it does |
|---|---|
| `_scale` | How much larger it is than built. 64 if not given |
| `angle`, `angles` | How it is turned |
