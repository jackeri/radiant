# Common mistakes

## In the compiler

| Message | Cause | What to do |
|---|---|---|
| **leaked** | The map is open | [Finding a leak](../tutorials/08-leaks.md) |
| *leaked*, but the walls are closed | An entity is outside the walls | Move it in or delete it |
| *Entity in solid* | An entity is in a wall. A light there gives no light | Move it out; markers may stay |
| *Error opening ... .prt* in the *vis* step | There was a leak | Close it first |
| A brush is named as broken | Points were moved badly | **View > Problems** finds it. Draw it anew |
| *Couldn't find image for shader* | No such texture, or shader not listed | [Shaders](04-shaders.md#your-own-shader) |
| *MAX_...* exceeded | A limit | See [Limits](01-sizes.md#limits) |

## In the game

| What you see | Cause | What to do |
|---|---|---|
| Garbage, or the picture smears | You see caulk | Texture this face |
| Black squares with an orange edge | The texture is missing | Put your own files into `etmain` |
| The map is completely bright | No light step, or no light entity | Compile with *light* |
| Black places | No light reaches them | [Too dark](03-lighting.md#too-dark) |
| Dark or bright spots on a wall | Brushes overlap there | Let brushes meet, not overlap |
| A surface flickers | Two faces at the same place | Move one by a unit, or caulk one |
| Sparkling dots along edges | Edges that do not quite meet | Build on the grid |
| Players get stuck on a wall | Small ledges | Put `common/clip` over them |
| A door does not open | It is built into a brush, or `angle` points the wrong way | Select it and look at its arrow |
| The door opens into the room | It has no `angle` | Set the direction; -1 is up, -2 is down |
| A trigger does nothing | No `target`, or nobody has that `targetname` | **View > Problems** |
| You start under the floor, or are dead at once | A start stands in a brush | Lift it a little |
| A model is black | It stands in a brush, or its origin does | Move it out a little |
| The light of a lamp is missing | The light entity is inside the lamp's brush | Move it in front |
| Rooms behind walls are drawn | Open layout, no hints | [Structure](02-structure.md) |

## Before you start a big map

- Draw a plan on paper first: the way of the attackers, the places of the objectives, where each team starts.
- Build the whole map roughly, with plain boxes and one texture. Run through it with others. Then make it beautiful.
- Save under a new name at each big step: `mymap_01`, `mymap_02`.
- Compile often. When something breaks, the cause is among the last things you did.
- Keep names short, in small letters, without spaces.

## Before you give it away

1. Compile with the final entry of the Build menu, without a leak.
2. **View > Problems** shows nothing that you cannot explain.
3. Walk along every wall. Try to get out of the map, and into places from which you cannot get back.
4. Play it once on a server with others, both teams.
5. Try it on a computer that has only the game, so that you notice missing files.

How to make the `.pk3` is in [Release a map](../game/08-release.md).
