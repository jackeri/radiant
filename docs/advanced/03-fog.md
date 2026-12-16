# Fog

Haze over the whole map, fog in a pit, and painted fog that looks right from every distance.

The example is [maps/twoskies.map](maps/twoskies.map) with [maps/twoskies.shader](maps/twoskies.shader). The same map
shows [two skies](04-skies.md). Copy the files to `etmain/maps` and `etmain/scripts`, and add a line `twoskies` to
`shaderlist.txt`.

![Two pits from far away. Left: a fog brush. Right: painted fog.](../images/a-fog-far.png)

The pictures here are drawn from the compiled map with the formula of the game.

## The whole map

1. Press **Esc**, then **N**: with nothing selected you see the keys of `worldspawn`.
2. Add the key `_fog` with the name of a fog shader, such as `textures/radar/fog`.
3. Compile all steps.

Your own fog shader:

```
textures/mymap/fog
{
	qer_editorimage textures/sfx/fog_grey1.tga
	surfaceparm nodraw
	surfaceparm nonsolid
	surfaceparm trans
	surfaceparm fog
	fogparms ( 0.42 0.45 0.45 ) 4096
}
```

The three numbers are red, green and blue from 0 to 1. The last one is the distance at which
nothing can be seen any more. Take the colour of the sky near the horizon, or the edge of the map stands out.

> **Tip:** The game does not draw what lies behind this distance. Fog makes a large open map faster, and it hides where
> the map ends.

Fog that is too thick annoys players: they get shot by somebody they cannot see. Radar has 3192, and that is at night.

### Changing it in the game

A [map script](../guide/05-scripting.md) can change the fog of the whole map:

| Action | Does |
|---|---|
| `setglobalfog 0 0 0.3 0.3 0.3 1500` | New fog: colour and distance |
| `setglobalfog 1 0` | Back to the fog of the map |

The second number is a time for a slow change. Leave it at 0: with a time, the game makes the fog eight times
thinner than you ask for, and it stays like that. This is from the source code of the game, the original one too.

> **Keep in mind:** Use this only in a map with the key `_fog`. Without it the game has no fog to change, and can crash.

## A pit full of fog

1. Draw a brush that fills the pit up to the height of the fog. It must be a plain box.
2. Give all its sides the fog shader `textures/twoskies/pit_fog`.

Its `fogparms` has 384 at the end. The fog gets thicker with the depth, and with the distance of the player.

![The same pits from near the edge](../images/a-fog-near.png)

From near, the left pit fades into the deep. But anything in the fog that is farther away than 384 units is *completely*
hidden, no matter how deep it is. The bottom already shows it as a flat patch. In the first picture the whole pit looks
like it has a lid.

A larger number moves that distance away, but then the fog is thin from near. A fog brush is good where players are in
the fog or close to it: a trench, water, a cellar.

## Painted fog

For a pit that is seen from far, paint the fog on the walls instead. It is the trick from
[Ground and rocks](01-ground.md#how-blending-works) again: the alpha of each point says how strong the fog is there.

```
textures/twoskies/wall_fog
{
	qer_editorimage textures/egypt_walls_sd/stucco01.tga
	surfaceparm nomarks
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/egypt_walls_sd/stucco01.tga
		blendFunc filter
		rgbGen identity
	}
	{
		map $whiteimage
		blendFunc blend
		rgbGen const ( 0.42 0.45 0.45 )
		alphaGen vertex
	}
}
```

The first two stages are a normal wall with its light. The third lays a plain colour over it. `$whiteimage` is built
into the game, so no picture is needed. `nomarks` stops bullet holes, which would show in front of the fog.

![In the editor: the thin brush around the upper edge of the right pit](../images/a-fog-editor.png)

1. Give the four walls of the pit `wall_fog`. Every point has full alpha now: only fog.
2. Give the bottom `bottom_fog`, the plain colour.
3. Draw a thin brush around the *upper* edge and give it `no_fog`. It sets the alpha of the points inside it to 0.

Between the upper and the lower points the fog gets stronger evenly. For a wall that is clear down to the middle, cut it
there with the [clipper](../manual/05-brushes.md) and include the middle points in the `no_fog` brush.

Painted fog does not cover what falls into it. A player in the pit stays clearly visible. So let nobody get there: the
pits of the example have a lid of `common/clip`.

| | Fog brush | Painted fog |
|---|---|---|
| From far away | A flat lid | Right |
| Players and objects inside | Hidden | Clearly visible |
| Player inside the fog | Right | Sees no fog |
| Models in the pit | Fogged | Need a shader of their own |

## If something goes wrong

| What you see | What to do |
|---|---|
| No fog at all | `fogparms` or `surfaceparm fog` is missing, or you compiled only the light. |
| The fog brush is a solid block | `surfaceparm nonsolid` and `trans` are missing. |
| The sky has no fog | Most skies of the game switch it off with `fog off`. Choose a fog colour that fits them. |
| Painted walls are one plain colour | The `no_fog` brush contains no point of the wall. |
| The floor around the pit is foggy | It has the wall's shader too. Only the walls of the pit should have it. |

## More

The idea of painted fog comes from [Fake directional fog](https://etjump.com/tutorials/fake-directional-fog/) by Aciz.
That tutorial also shows fog that glows, fog with moving clouds, and objects that stand in it.
