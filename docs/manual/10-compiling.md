# Compiling

The compiler, *q3map2*, makes the `.bsp` that the game loads. It works in three steps:

| Step | What it does | Without it |
|---|---|---|
| **BSP** (`-meta`) | Builds the world from the brushes | Nothing works |
| **vis** | Finds what can be seen from where | The game draws everything and is slow |
| **light** | Computes light and shadow | No shadows: everything is bright |

## Build menu

Each entry runs one or more of the steps. The map is saved first.

| Entry | Use it for |
|---|---|
| **(single)** ... | One step alone |
| **(test)** ... | A quick look |
| **(final)** ... | The finished map: better light, but slower |

**F5** repeats the last build.

The status bar shows the progress, with **Stop** to end it. The output is in the console. At the end the status bar
says **Build finished**, **Map leaked** or what failed.

### Play after the build

Tick **Run Engine After Compile** in **Preferences > Settings > Build**, and the game starts in your map. For ET:
Legacy it gets the paths of the editor. **Engine to Run** may be another file; **Engine Arguments** are passed to it.

## Leaks

A map must be closed: walls on all sides of the space where the players are. A gap to the outside is a *leak*. Then
**vis** cannot work.

![The red line leads to the hole](../images/m-leak.png)

The red line starts at an entity inside and goes out through the hole. Follow it:

- **Ctrl+Shift+K** and **Ctrl+Shift+L** move the camera along it, from the outside to the entity and back.
- The hole is where the line goes through a wall, or over it. Here the ceiling is missing.

Close it with a *structural* brush, and compile again. Patches, detail brushes and entities such as doors do not close
a map. Also an entity *outside* the walls makes a leak: move it in or delete it.

**File > Pointfile** shows and hides the line.

## Build messages

Other mistakes that have a place are listed in **Build Messages**. Click one to see it in the views.

## Problems

**View > Problems** checks the map while you work, without compiling.

![Three mistakes in a map](../images/m-problems.png)

It finds broken brushes and patches, objects outside the world, doors and triggers without brushes, unknown classes,
targets that nobody has, duplicates and missing textures. Click a line to select the object; some have a button to
mend it. **Checks** switches kinds off.

For ET maps it also checks the [spawns of the teams](../game/04-teams.md#where-the-teams-start): each team needs points
to start at, some of them with **STARTACTIVE**, and the map a `team_WOLF_objective`. Without them the game stops when a
player joins, or all players start at the same point. A map with only an `info_player_deathmatch` is fine for trying it
out, so it is not listed.

Look at it before you compile. Not every line is a mistake: a map script can use names that the editor does not know.

## Change the build menu

**Build > Customize...** edits the entries.

![The build menu editor](../images/m-customize.png)

- Double-click an entry to rename it. An empty name deletes it, **+** adds one. Drag to move, **Ctrl+drag** to copy.
- Below are the commands of the selected entry, run one after the other.
- **Reset** brings back the entries of the game pack.

Commands use variables. The most important ones:

| Variable | Stands for |
|---|---|
| `[q3map2]` | The compiler with the settings for this game |
| `[MapFile]` | The map, or the region |
| `[BspFile]` | The compiled map |
| `[MapName]` | Its name |
| `[EnginePath]` | The engine path of the preferences |

For example, a fast build without light:

```
[q3map2] -meta "[MapFile]"
[q3map2] -vis -fast "[MapFile]"
```

All switches are in the [compiler options](../reference/05-compiler-options.md).

## Light on the graphics card

The compiler that comes with this editor can compute the light on the graphics card, with **Light on the GPU**, which
is on. Other versions of q3map2 ignore the switch with a warning.
