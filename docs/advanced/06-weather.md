# Rain, snow and grass

Rain that stops under a roof, and a meadow with tufts of grass.

The example map is [maps/weather.map](maps/weather.map). It needs [maps/weather.shader](maps/weather.shader) and the
model [maps/weather_grass.obj](maps/weather_grass.obj).

![A meadow with grass, a path and a shelter](../images/a-weather.png)

This picture is drawn from the compiled map by a script. The rain is not in it: only the game makes rain.

## Try it

1. Put `weather.map` in `etmain/maps`, `weather.shader` in `etmain/scripts` and `weather_grass.obj` in
   `etmain/models/weather` of your home path.
2. Add a line `weather` to `etmain/scripts/shaderlist.txt`.
3. Open the map and press **F5**. You see the grass, but no rain yet.
4. Make the [tracemap](../game/08-release.md#4-the-tracemap), copy it to `etmain/maps` and load the map again.
5. Type `/cg_atmosphericEffects 1` in the console.

> **Keep in mind:** ET: Legacy shows no rain or snow until the player switches it on, with that command or with
> **Atmospheric Effects** in the options. Do not build a map that needs the rain to look right.

## Rain and snow

One key of the `worldspawn` makes the weather. Deselect everything and enter it in the entity inspector:

| Key | Value |
|---|---|
| `atmosphere` | `T=RAIN,B=5 10,C=0.5 2,G=0.5 2,BV=30 50,GV=150 200,W=1 2,D=2000` |

The map needs `mapcoordsmins` and `mapcoordsmaxs` too, as for the [command map](../game/08-release.md).

The weather changes between two states: calm, and gusts of wind. The parts are separated by commas, without spaces
around them. `T` comes first. The rest can be left out:

| Part | Sets | If left out |
|---|---|---|
| `T` | `RAIN` or `SNOW` | It must be there |
| `B` | How long it is calm: shortest and longest time in seconds | `5 10` |
| `C` | How long the change takes, also in seconds | `1 1` |
| `G` | How long a gust lasts | `0 2` |
| `BV` | Wind when it is calm: speed along X and along Y | `0 0` |
| `GV` | Wind in a gust | `100 100` |
| `W` | Width of a drop: calm, gust | `0.7 1.5` |
| `D` | Number of drops around the player: calm, gust | `300 300` |
| `H` | Drops start at most this high above the player. `0` is no limit | `0` |

If you give one number where there are two, it counts for both. The whole text may have up to 127 characters; what is
longer is cut off.

More than 4000 drops are never drawn. For snow, the width `W` means nothing.

The original maps are good to start from:

| Map | Value |
|---|---|
| Radar | `T=RAIN,B=5 10,C=0.5,G=0.5 2,BV=50 50,GV=200 200,W=1 2,D=2000` |
| Railgun | `T=SNOW,B=5 10,C=0.5,G=0.3 2,BV=20 30,GV=25 40,W=3 5,D=2400` |

> **Tip:** Is the sky very high? Then most drops are far above the player, and it looks like a drizzle. `H=512` brings
> them down.

### Where it falls

The game does not test every drop against the walls. It looks into the tracemap, which holds the height of the sky and
of what lies below it. A roof is *what lies below the sky*, so it stays dry underneath. Where there is no sky, there is
no rain.

The tracemap has 256 × 256 points over the whole map. In a map of 8192 units they are 32 units apart. At the edge of a
roof the rain can therefore be one step too far in or out. Make roofs stand out a little over the walls.

Rain is only a picture: nobody gets wet, and it makes no sound. Put a looping sound of rain outside, see
[Models and sounds](../game/03-models-sounds.md).

### Thunder and lightning

Lightning is a `dlight` high above the map, a light that the game switches on for a moment:

| Key | Value |
|---|---|
| `targetname` | `lightning1` |
| `stylestring` | `zawkd`: how bright it is from moment to moment, `a` is dark and `z` is full |
| Spawnflags **STARTOFF** and **ONETIME** | It waits for the script, then flashes once |

Thunder is a sound with a `targetname` and `looped` `"no"`, made as in
[Models and sounds](../game/03-models-sounds.md#sounds). `broadcast` `"global"` makes it heard everywhere. Any entity
with the `scriptname` `storm`, such as a `target_relay`, starts them by chance:

```
storm
{
	spawn
	{
		wait 1000
		trigger self next
	}

	trigger next
	{
		accum 0 random 2
		accum 0 trigger_if_equal 0 storm flash1
		accum 0 trigger_if_equal 1 storm flash2
		wait 25000
		trigger self next
	}

	trigger flash1
	{
		alertentity lightning1
		togglespeaker thunder1
	}

	trigger flash2
	{
		alertentity lightning2
		togglespeaker thunder2
	}
}
```

`random 2` gives 0 or 1. Radar does it in this way, with five flashes.

## Grass

Grass is not placed by hand. The compiler plants it on every surface with a certain shader:

```
textures/weather/meadow
{
	qer_editorimage textures/temperate_sd/grass_dense1.tga
	surfaceparm grasssteps
	surfaceparm landmine
	q3map_foliage models/weather/weather_grass.obj 1.0 64 0.5 2
	{
		map textures/temperate_sd/grass_dense1.tga
		rgbGen identity
	}
	{
		map $lightmap
		blendFunc filter
		rgbGen identity
	}
}
```

The line with `q3map_foliage` has five values:

| Value | Here | Means |
|---|---|---|
| Model | `weather_grass.obj` | What is planted. Its origin stands on the ground |
| Size | `1.0` | Times the size of the model |
| Distance | `64` | The ground is divided into triangles with sides up to this long. Each is one try |
| Chance | `0.5` | Half of the tries give a tuft |
| Alpha | `2` | `2`: everywhere. `0`: only where the alpha of the ground is high. `1`: only where it is low |

Use several such lines with different models, sizes and chances: the same tuft everywhere looks artificial.

With `0` and `1` the grass follows a painted ground: see [Ground and rocks](01-ground.md) for how the alpha gets there.
On steep ground, from 60 degrees, nothing grows.

### The model

Keep it small: two sheets that cross are enough. The example map has nearly 3000 tufts. The game needs only the finished
`.bsp`, not the model, so the model need not be in the `.pk3`. Its *shader* is needed:

```
textures/weather/grass
{
	qer_editorimage models/foliage/grassfoliage1.tga
	nopicmip
	cull disable
	distanceCull 512 1536 0.49
	sort seethrough
	surfaceparm pointlight
	surfaceparm trans
	surfaceparm nonsolid
	surfaceparm nomarks
	{
		map models/foliage/grassfoliage1.tga
		alphaFunc GE128
		rgbGen exactVertex
		alphaGen vertex
	}
}
```

- `cull disable` shows the sheets from both sides.
- `distanceCull 512 1536 0.49` fades a tuft between 512 and 1536 units and drops it below 0.49, so here at about 1000
  units. Without this line the game draws all the grass of the map, however far away.
- `alphaFunc GE128` cuts the blades out of the picture.
- `rgbGen exactVertex` lets every tuft take the light of its place.

The game has more pictures for this: `models/foliage/grassfoliage1` to `3`.

> **Keep in mind:** Grass grows through everything that stands on the meadow. Leave it out under floors, as under the
> shelter in the example, and give paths a texture without `q3map_foliage`.

## If something goes wrong

| What you see | What to do |
|---|---|
| No rain at all | Is `/cg_atmosphericEffects` set to `1`? Is the tracemap in `maps`, with the name of the map? |
| *Atmospheric effect must start with a type* | `T=` is not the first part |
| *Unknown effect key* | A letter is wrong, or a comma is followed by a space |
| Rain falls through a roof | The tracemap is older than the roof. Make it again |
| No grass | The shader file is not in `shaderlist.txt`, or the compiler does not find the model: read the console |
| Grass only in some places | The last value is `0` or `1`, and the alpha is not high or low enough there |
| Grass appears suddenly | Give `distanceCull` larger numbers |
| The map has become slow | Larger distance between the tufts, smaller numbers in `distanceCull` |
