# Sizes and limits

Everything in a map is measured in *units*. The squares of the grid show them: at grid 16, a small square is 16 units
wide. What counts is the size of the player.

![The player, a doorway and stairs](../images/g-sizes.svg)

## The player

| | Wide and deep | High | Needs a space higher than |
|---|---|---|---|
| Standing | 36 | 72 | 72 |
| Crouching | 36 | 48 | 48 |
| Prone | 36 | 40 | 40 |

The eyes of a standing player are 64 units above the floor. The player's box never turns: it always lies along the
grid. In a passage at 45 degrees it therefore needs about 51 units of width, not 36.

| Movement | Units |
|---|---|
| Step that a player walks up without jumping | 18 |
| Height of a jump | about 48 |
| Steepest slope that can be walked up | 45 degrees |
| Running, per second | 256 |
| Sprinting, per second | 352 |

## Good sizes

These are no rules of the game, but they play well:

| What | Size |
|---|---|
| Doorway | 64 wide, 112 high; 96 to 128 wide where many players pass |
| Corridor | 128 wide or more, so that two players pass each other |
| Room | 144 high or more: a jumping player needs 121 |
| Stairs | 16 high, 24 to 32 deep |
| Wall | 16 thick |
| Cover to crouch behind | 56 high |
| Window sill to shoot over | 48 high |

> **Tip:** Keep a brush of 36 x 36 x 72 beside your work, in a layer of its own. Put it wherever you doubt the size.

## Falling

| From about | Health lost |
|---|---|
| 260 units | 10 |
| 320 units | 15 |
| 390 units | 25 |
| 450 units | 50 |
| 510 units | Dead |

Less in water. A thin brush with `common/cushion` on the floor takes the damage away completely.

## The grid

Build on the grid, with the biggest grid that fits: **16** for rooms and walls, **8** for doors and steps, **4** or less
only for small details. Walls off the grid give thin gaps, and gaps leak.

The sides of textures are usually 128, 256 or 512. At a texture scale of 0.25, as in the tutorials, a picture of 512
covers 128 units, so walls of 128, 256 or 384 need no cut tiles.

## Limits

Most maps never reach these. When one does, the compiler or the game stops and names the limit.

| Limit | Value |
|---|---|
| Size of the world | 65536 units from the centre in each direction |
| Brushes in the compiled map | 16384 |
| Entities in the map file | 4096 |
| Entities in the game at one time, with players and shots | 1024 |
| Brush entities (doors, triggers and so on) | 511 |
| Different shaders | 1024 |
| Different models in the game | 256 |
| Different sounds | 256 |
| Fogs | 31 |
| Objectives | 8 |
| Keys of one entity | 64 |

The game limits are reached first: 1024 entities includes the players, everything they fire or drop, and each door,
trigger and speaker of the map. A few hundred in the map leave enough room.

Lights, `func_group` and `misc_model` do not count for the game. The compiler builds them into the world.

Sources: the code of ET: Legacy and q3map2, and [ETJump's tables](https://etjump.com/tutorials/) for jump heights.
