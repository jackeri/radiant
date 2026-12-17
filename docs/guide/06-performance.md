# Performance

A map must run well on other computers than yours, with many players at once. Measure early: a bad layout is hard to
change later.

## Measure

Start the map with `/devmap mymap`. This allows the test commands. Type them in the console:

| Command | Shows |
|---|---|
| `/r_speeds 1` | What is drawn, at every moment |
| `/r_showtris 2` | The edges of all triangles that are drawn, also behind walls. `1` shows only those you can see |
| `/r_lockpvs 1` | Keeps what is drawn now. Walk on and see what was drawn from there |
| `/noclip` | Fly through walls |
| `/viewpos` | Where you are, to find the place in the editor |
| `/cg_drawFPS 1` | Pictures per second |

The same command with `0` switches it off.

More commands for testing, also after `/devmap`:

| Command | Does |
|---|---|
| `/god`, `/nofatigue` | Nothing hurts you; you can sprint for ever |
| `/give all` | All weapons and ammunition |
| `/setviewpos 100 200 64 90` | Puts you at this place. The last number is the direction |
| `/cg_thirdPerson 1` | Shows you from behind. `/cg_thirdPersonRange 200` goes further away, `/cg_thirdPersonAngle 90` to the side |
| `/r_lightmap 1` | Only the light, without textures. Shows coarse shadows and dark corners |
| `/r_showNormals 1` | Which way the light thinks a surface faces. For smooth edges |
| `/r_drawFoliage 0` | Hides the [grass](../advanced/06-weather.md#grass), to see what it costs |
| `/timescale 0.3` | Slow motion, to watch a lift or an explosion. `1` is normal |
| `/cg_draw2D 0` | Hides everything that lies over the picture |
| `/con_notifytime 30` | Messages at the top stay for 30 seconds |
| `/timelimit 0` | The round does not end by time |
| `/logfile 2` | Writes everything from the console into `etconsole.log` in the home path, to read it in peace |
| `/map_restart` | Starts the round again, with the script |

`r_speeds 1` writes lines such as `45/210 shaders/surfs 130 leafs 9000 verts 4200/9100 tris`. Look at `tris`, the
triangles, and at `surfs`, the number of surfaces. The second number of `tris` counts those with several layers more
than once. Models and players are in it as well.

Compare with the original maps on the same computer: walk through `goldrush` and note the numbers. They are a better
measure than any fixed limit.

> **Tip:** `r_showtris 2` at a wall shows in a second whether the game draws the rooms behind it. If it does, you need a
> better layout, a hint or an area portal.

## What to do

In this order:

1. **Layout.** Nothing helps as much as corners and houses that block the view. Avoid one point from which everything
   can be seen.
2. **Details.** Make small things detail, big walls structural. See [Structure](02-structure.md).
3. **Caulk.** Every hidden face costs. The lightmap gets smaller too.
4. **Hints and area portals**, where the measurement shows that too much is drawn.
5. **Simpler curves.** A pipe that nobody gets near needs few points.
6. **Fog and a farthest distance**, outdoors. With `_farplanedist` on `worldspawn`, what is farther away is not drawn.
   Fog must hide the edge.

## What costs how much

| Thing | Cost |
|---|---|
| Light in the map | Nothing in the game, only time for compiling |
| Shader with many stages | Each stage draws the surface once more |
| Transparent surfaces behind each other | High: smoke, glass, leaves |
| Trees and bushes | Many triangles, each transparent |
| Different textures in one room | Each needs a draw of its own |
| Mirrors | The room is drawn twice. One at most |
| Moving entities | Each is sent to the players over the net |
| Models | Their triangles. A model cannot be hidden in parts |

## Compiling takes too long

| Step | Reason | Remedy |
|---|---|---|
| **BSP** | Rarely slow | |
| **vis** | Too much is structural | Make details. `-vis -fast` for trials |
| **light** | Fine lightmaps, many samples, `-bounce`, soft lights | `-light -fast` without the rest for trials |

Compile only a part with **View > Region** while you work on it. Compile everything with the final entry of the Build
menu before you give the map away: after `-vis -fast` the game draws far too much.
