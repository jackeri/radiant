# Several skies

A map can have more than one sky: a sunny yard, and a door to a night. Give the yards different sky textures, and
that is all.

The example is the map of the last page, [maps/twoskies.map](maps/twoskies.map). It uses two skies of the game:
`skies_sd/sd_siwasky` in the west and `skies/sd_goldrush` in the east.

![Both yards from above, only the light. Top: as compiled. Bottom: with -onesky.](../images/a-two-skies.png)

## What each sky lights

The compiler knows which sky each place can see, and only that sky shines there. In the upper picture the west has warm
sunlight from one side, and the east has weak blue moonlight from the other. Each pillar has one shadow. A little light
comes through the doorway.

This was different once. Older compilers let every sky shine wherever *any* sky could be seen. The lower picture shows
that: two suns everywhere, two shadows, and far too much light. NetRadiant-custom changed it in 2025. If somebody
with an older compiler builds your map, it will look like the lower picture. The option `-onesky` brings the old way
back.

## Rules

- A sky is a closed box, like a room. Between two skies there must be a wall.
- A view that shows both skies at once looks wrong. Put a corner, a tunnel or a door between them.
- The sun itself, the bright disc, can exist only once in a map: the game keeps the `sunshader` of one sky. The light on
  the ground is not affected.
- Fog that a sky sets with `fogvars` is for the whole map too, not only under that sky.

## Your own sky

Copy the shader of a sky you like into your own shader file, give it a name of your own, and change the light:

| Line | Meaning |
|---|---|
| `q3map_sun 0.75 0.70 0.6 135 199 49` | Colour, strength, direction and height of the sun |
| `q3map_skylight 75 3` | Soft light from the whole sky: strength and quality |
| `q3map_surfacelight 30` | The older kind of soft light. Use one of the two |

The direction counts from the east against the clock: at 90 the sun stands in the north. The height is 0 at the
horizon and 90 straight above.

> **Keep in mind:** Do not call your file `skies.shader`. The game has one of that name, and yours would replace it: all
> skies in it are gone, without a warning.

## More

[Using multiple skyboxes on a map](https://etjump.com/tutorials/using-multiple-skyboxes-on-a-map/) by Aciz explains the
way around the problem for older compilers: take the light out of all skies but one.
