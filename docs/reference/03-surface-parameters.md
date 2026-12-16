# Surface parameters

`surfaceparm <word>` in a shader says what a surface *is*: water, ladder, invisible, loud to walk on. A shader can have
several, one per line. The compiler writes them into the map, so compile again after a change.

Some are about the whole brush, such as `water`. Put such a shader on *all* its faces, or it is unclear what the brush
is.

## Solid or not

| Word | What it does |
|---|---|
| `nonsolid` | Players and shots go through |
| `playerclip` | Stops players, not shots |
| `clipmissile` | Stops grenades, rockets and other things that fly, not players or bullets |
| `monsterclip` | Stopped monsters in the single player game. Nothing in ET: Legacy |
| `ladder` | Can be climbed |
| `slick` | Slippery as ice |
| `nodamage` | A fall on it does not hurt |

Invisible walls for both are in the game already: `common/clip`, `common/clipweap` and their relatives,
see [Structure](../guide/02-structure.md).

## Liquids

| Word | What it does |
|---|---|
| `water` | Swim in it |
| `slag`, `slime` | A thick liquid that slows down, without harm. Both are the same in ET |
| `lava` | Burns |
| `nodrop` | Nothing is left lying in it: no packs, no bodies. For deep pits |

## Seen or not

| Word | What it does |
|---|---|
| `nodraw` | Not drawn |
| `trans` | You can look through: does not hide what is behind it, and throws no shadow. For glass, gratings, water |
| `sky` | Shows the sky, and lets its light in |
| `fog` | The brush is full of fog, see [Fog](../advanced/03-fog.md) |
| `nomarks` | No bullet holes. For everything that moves, or the holes hang in the air |
| `noimpact` | Shots vanish without a bang or a mark, as in the sky |
| `nodlight` | Not lit by shots and explosions |

## Light

| Word | What it does |
|---|---|
| `nolightmap` | No light is computed. For surfaces without a `$lightmap` stage: sky, glow, water |
| `pointlight` | Light only at the corners, not in between. Saves space, but has no shadows |
| `alphashadow` | Its shadow has the holes of the picture. For gratings and leaves |
| `lightfilter` | Light takes on its colour when it goes through. For stained glass |
| `lightgrid` | The soft light for players is computed only inside such brushes. Saves space in maps with a lot of empty sky |

![A grating: trans alone, with alphashadow, and with finer light on the floor](../images/ref-alphashadow.png)

*A grating: trans alone, with alphashadow, and with finer light on the floor.*

![Plain glass, and glass with lightfilter](../images/ref-lightfilter.png)

*Plain glass, and glass with lightfilter.*

![A floor with a lightmap, and with pointlight](../images/ref-pointlight.png)

*A floor with a lightmap, and with pointlight.*

## For the compiler

| Word | What it does |
|---|---|
| `detail` | Never divides the map. For small things |
| `structural` | Always divides the map, also if it is see-through |
| `hint` | Divides the map here first. `common/hint` |
| `skip` | The other faces of such a brush, which do nothing. `common/skip` |
| `areaportal` | Closes off what is behind a door, while it is closed. `common/areaportal` |
| `antiportal` | Nothing is seen through it, but you can walk and shoot through. For two places that cannot see each other |
| `origin` | The middle of the brush is the point around which the entity turns. `common/origin` |
| `trigger` | The space of a trigger. `common/trigger` |

What they are good for is in [Structure](../guide/02-structure.md).

## Sounds and marks

| Word | What you hear |
|---|---|
| `metalsteps` | Steps on metal |
| `woodsteps` | Wood |
| `grasssteps` | Grass |
| `gravelsteps` | Gravel |
| `snowsteps` | Snow |
| `roofsteps` | Roof tiles |
| `carpetsteps` | Carpet |
| `splash` | Splashing, as in a puddle. `ceramic` is the same in ET |
| `nosteps` | Nothing |
| `glass` | Bullets sound as on glass |
| `metal` | The same as `metalsteps` |
| `rubble` | Known, but ET: Legacy does nothing with it |

Give a surface only one of them. Without any, steps sound like stone.

| Word | What it does |
|---|---|
| `landmine` | Landmines can be laid here. They also can on `grasssteps`, `gravelsteps` and `snowsteps` |
| `monsterslick` | Bodies slide on it. |
| `monsterslicknorth`, `monsterslickeast`, `monsterslicksouth`, `monsterslickwest` | Were to push them that way, but do nothing |

## Without effect in ET: Legacy

The compiler accepts them, and you see them in old shaders.

| Word | What it was for |
|---|---|
| `clusterportal`, `botclip` | Computer players of Quake III |
| `donotenter`, `donotenterlarge` | Places they should avoid |
| `ai_nosight`, `ai_nopass`, `ai_nopasslarge` | Soldiers of the single player game |
| `clipshot` | Stopped shots only |
| `flesh`, `dust`, `noob`, `ob` | Quake III and its mods |

The bots of ET: Legacy, *Omni-bot*, use files of their own.

## Your own

A mod can have more of them. Write them in `scripts/custinfoparms.txt` and compile with `-custinfoparms`, in the
BSP and the light step:

```
{
	quicksand 0x00400000
}
{
	mud 0x00020000
}
```

First those for the whole brush, then those for a surface, each with the number that the mod gives it.
