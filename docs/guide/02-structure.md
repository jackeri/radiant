# Structure: detail, caulk, hints

The game cannot look at the whole map for every picture. So the compiler works out beforehand which parts can be seen
from where. That is the *vis* step. This page shows how to build so that it works well.

## How vis sees a map

The BSP step cuts the empty space of the map into blocks. The faces of **structural** brushes are the cuts. *Vis* then
asks for each pair of blocks: is there any line from somewhere in one to somewhere in the other? If so, the game draws
the second block whenever the player stands *anywhere* in the first.

Two things follow:

- Many structural brushes make many blocks, and *vis* takes long.
- Big blocks with many lines of sight mean that the game draws too much.

## Structural or detail

**Detail** brushes do not cut the space. They look the same, are solid and cast shadows.

| Structural (**Alt+S**) | Detail (**Alt+D**) |
|---|---|
| Outer walls, floors and ceilings | Stairs, crates, columns, trims, rails |
| Walls between rooms | Small walls and furniture |
| Big buildings that hide what is behind | Anything that hides little |

What it makes out: a hall of 2048 x 2048 units with 100 crates, compiled twice.

| The crates are | Blocks | Time for vis | Triangles drawn |
|---|---|---|---|
| Structural | 373 | 9.8 s | 1012 |
| Detail | 4 | 0.01 s | 1012 |

The picture in the game is the same. The bigger the map, the more it matters.

Press **Ctrl+D** to hide the details. What is left should be a simple, closed shell.

Patches, models and entities such as doors never cut the space and never close a map.

> **Keep in mind:** Only structural brushes seal the map. If it leaks after **Alt+D**, a wall became detail.

## Caulk

`common/caulk` is solid and stops leaks, but is not drawn and gets no light. Put it on every face that no player sees:
the backs of walls, the undersides of crates, the tops of cupboards against the ceiling.

Easiest is to build with caulk from the start: draw everything with `common/caulk`, then **Ctrl+click** the faces that
are seen and texture only those.

> **Keep in mind:** A caulk face that *can* be seen shows garbage in the game: whatever was drawn there before. Walk
> through the finished map and look into the corners.

Behind curved walls and under terrain, put a simple wall of caulk brushes. The patch is what players see; the caulk
closes the map.

## Hints

A hint cuts the space exactly where you want. It is invisible and not solid.

In this example a corridor with a corner joins two rooms. The right room is full of crates. A player in the left room
cannot see them, yet the game draws them:

![What is drawn when the player stands in the left room](../images/g-hints.svg)

Without hints, the left room and the first part of the corridor are *one* block. From the far end of that block you can
see around the corner, so the crates count as seen. A hint in each doorway ends the blocks there.

To make one:

1. Choose `common/skip`.
2. Draw a thin brush that fills the doorway completely, from wall to wall and from floor to ceiling. It may be 8 units
   thick.
3. **Ctrl+click** the side that should cut and choose `common/hint`. The other sides stay `skip`, which does nothing.

![A hint in a doorway](../images/g-hint.png)

The map is [maps/hints.map](maps/hints.map). Where the hints are matters more than how many there are. Measured in this
map, from the left room:

| Hints | Triangles drawn |
|---|---|
| None | 334 |
| In the left doorway only | 146 |
| In both doorways | 60 |
| In the left doorway, and two more at the corner | 146 |

Many guides put hints at the corner. Here that gains nothing, because you can look round the corner from the corner
itself. Think of what can see what, then measure with `r_speeds` (see [Performance](06-performance.md)).

Outdoors, a flat hint above the roofs helps: blocks on the ground on both sides of a house then no longer see each other
through the sky above it.

## Area portals

A hint works all the time. An *area portal* works while a door is closed: the game then draws nothing behind it.

1. Draw a brush *inside* the closed door, thinner than the door. It must touch the walls on both sides, the floor and
   the top of the doorway.
2. Give it `common/nodraw` all round, and `common/areaportal` on **one** big side.
3. Leave it in the world: do not add it to the door.

The door opens and closes it by itself.

> **Keep in mind:** It only works if the door is the *only* way between the two parts. A window, a second door without
> portal, or a gap of one unit beside the brush, and the game draws everything as before. The compiler may not warn
> about it. Check in the game: stand at the closed door and look at `r_speeds`, then open it. The numbers must jump.

## Invisible brushes

Besides these, `textures/common` has brushes that only block. They are made the same way: draw a brush with the texture.

| Texture | Players | Shots | Use |
|---|---|---|---|
| `common/clip` | Stopped | Pass | Smooth walls, edges of the map |
| `common/clipmissile` | Stopped | Bullets pass, grenades and rockets do not | High walls at the edge |
| `common/clipweap` | Stopped | Stopped | A simple solid shape around a model |
| `common/ladder` | Climb on it | Pass | Ladders |
| `common/nodrop` | Pass | Pass | Deep pits: dropped things vanish there |
| `common/origin` | | | The turning point of a brush entity |
| `common/trigger` | | | The brushes of triggers |

Others are for the compiler or for footsteps:

| Texture | Use |
|---|---|
| `common/lightgrid` | Light for players is computed only inside such brushes, see [Light](../reference/03-surface-parameters.md#light) |
| `common/areaportal` | See above |
| `common/hullcaulk` | Like `caulk`, with another picture. For the outer walls, to tell them apart |
| `common/terrain`, `common/terrain_snow` | For ground that the compiler blends from a picture, see [Ground](../reference/04-entity-keys.md#ground-from-a-picture) |
| `common/clip_metal`, `common/clipweap_wood` and similar | Clip brushes that sound of metal or wood under the feet |

Put a ramp of `common/clip` over stairs, and players and wheels glide instead of jolting. Details with many corners also
play better behind a flat clip brush.
