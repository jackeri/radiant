# Lighting

The compiler computes all light and shadow beforehand and stores it as pictures on the walls, the *lightmaps*. So light
costs nothing in the game, but a change needs a new compile.

## Light entities

Right-click in a 2D view and choose **light**. The important keys:

| Key | Means | Without it |
|---|---|---|
| `light` | Brightness, and with it the reach | 300 |
| `_color` | Colour; **K** opens the chooser | White |
| `fade` | How fast it gets darker; 2 halves the reach | 1 |
| `target` | Makes a spotlight that shines at the target | Shines all round |
| `radius` | Width of the spotlight at the target | 64 |

In Enemy Territory the light gets darker *evenly* with the distance. The brightness at a place is about

`light` x 15/16 - distance

where 255 is as bright as a lightmap gets. So the default light of 300 reaches 280 units, and one of 600 reaches 560 but
is too bright within 300 units. These pictures show a floor of 768 x 768 units, from above, with the light 64 units
over it:

![The same floor with four lights](../images/g-lights.png)

The last one has the spawnflag for *nonlinear* light. It is bright in the centre, then thin and wide, as real light is.
It looks good at lamps, but needs more `light` to fill a room.

### What works well

- Many weak lights look better than a few strong ones. Aim for places that are bright *and* places that are dark.
- Put each light where a lamp could be, a little away from the wall or ceiling. A light inside a brush gives nothing.
- Colours close to white: `1 0.9 0.7` for a bulb, `0.7 0.8 1` for moonlight. Strong colours soon look wrong.
- Players and models are lit too, from a coarse grid in the air. `lightJunior` lights only them.

## Lamps that shine

A lamp model or a bright texture does not light a room by itself. Either put a light entity in front of it, or use a
shader with `q3map_surfacelight`; see [Shaders](04-shaders.md#a-lamp-that-lights-the-room).

## Sun and sky

Outdoors the sky shader gives the light: `q3map_sun` is the sun with colour, strength, direction and height,
`q3map_skylight` the soft light from all sides. The game's skies have both; see the [Outdoors
tutorial](../tutorials/06-outdoors.md). Choose the sky first and add lights only where it stays too dark.

The light comes out of every face that has the sky texture. A forgotten sky face in a cellar lights the cellar.

## Sharper shadows

A lightmap has one point of light every 16 units. Thin shadows get lost between them. Fewer units give sharper shadows,
here for a room with four columns:

![One point of light every 16, 8 and 4 units](../images/g-samplesize.png)

Each halving needs up to four times the space and time. So set it only where it shows: select the brushes, right-click,
choose **func_group**, and give it the key `_lightmapscale` with `0.5` (or `0.25`). For the whole map, add
`-samplesize 8` to the `-meta` command in **Build > Customize...**.

## Better light for the final map

| Switch after `-light` | Effect |
|---|---|
| `-fast` | Leaves out light too weak to see. Quick, nearly the same picture |
| `-samples 2` (or 3) | Smooths the steps at the edges of shadows |
| `-filter` | Blurs the light a little |
| `-bounce 8` | Light is thrown back by walls and takes on their colour |

![Edges of shadows: plain, smoothed, and with a soft light](../images/g-soft.png)

Real lamps have a size, so their shadows get softer with the distance. The keys `_deviance` (size of the lamp, such as
12) and `_samples` (such as 32) do that for one light. Each sample counts as a light of its own, so compiling takes
longer.

## Too dark

![A wall throws a shadow: plain, with bounce, with least light](../images/g-bounce.png)

A place that no light reaches is completely black. That is rarely wanted. The ways out, best first:

1. Add a weak light there, for example `light` 120.
2. Use `-bounce 8`. It brightens what is near lit walls, but not a place round two corners.
3. Give `worldspawn` the key `_minlight` with a value of 10 to 30. Nothing gets darker than this, but places in shadow
   look flat.

> **Tip:** Judge the light in the game, not in the editor, and at normal screen brightness.
