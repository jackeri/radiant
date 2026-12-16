# Plugins

Everything here is in the **Plugins** menu. The commands also appear in the command palette and can have keys.

## bobToolz

| Command | What it does |
|---|---|
| **Stair Builder...** | Turns a brush into stairs of several styles |
| **Door Builder...** | Makes a door with trim from a brush |
| **Aperture Door...** | Makes a round door of blades that open like a lens |
| **Polygon Builder** | Turns a brush into a prism, with a border if you like, or into a hole of that shape |
| **PitOMatic** | Makes a pit for players to fall into from a brush |
| **Make Chain...** | Makes a row of connected spline points, the path of a train |
| **Reset Textures...** | Replaces textures or sets their scale, shift and turn, in the selection or the map |
| **Caulk Selection** | Gives the selected brushes and patches caulk |
| **Intersect...** | Selects brushes that are inside one another |
| **Find Duplicates** | Selects brushes that are there twice |
| **Brush Cleanup** | Removes useless planes from all brushes |
| **Merge Patches**, **Split patch...** | Joins two patches, or splits one |
| **Flip terrain** | Turns the diagonal between two terrain triangles |
| **Tree Planter** | While it is on, places models where you click, with random size and turn. **Drop Entity** lowers the selected entities to the ground. |
| **Explode Entity** | Makes one entity for each brush of the selected entity |
| **Path Plotter...** | Shows the flight path of a `trigger_push` |
| **Plot Splines** | Shows the paths of trains |
| **Vis Viewer** | Shows which parts of the compiled map can be seen from the selection or the camera |

For simple stairs, [Shapes](05-brushes.md#shapes) are easier: they can be changed while you look at them.

## Terrain Generator

Makes ground of many small brushes: flat, hills, craters, ridges, slopes, valleys or tunnels, smooth or rough. It
takes the size from the selected brush, or from numbers, and the texture from the texture browser.

## MeshTex

For the textures of patches. **Set S/T Scale...** sets the size, **Get Info...** shows it, and the **Align** commands
move and stretch the texture so that it ends exactly at the edges. *S* runs along the rows, *T* along the columns.

## Portal viewer (prtview)

Shows the *portals* that the compiler makes between the parts of a map. Compile with **vis** first, then choose **Load
.prt file**. Use it to find out why too much of a map is drawn at once.

## SunPlug

**ET-MapCoordinator** enters the area of the command map for Enemy Territory in `worldspawn` (`mapcoordsmins` and
`mapcoordsmaxs`). **Get optimal mapcoords** takes it from the size of the map. What it is
for: [Release a map](../game/08-release.md#2-the-area-of-the-command-map).

## Others

- **brushexport2** saves the selection as an `.obj` model.
- **ShaderPlug** makes the file for the [tags](06-textures.md#tags) from the shaders of the game.
- **UFO:AI** is only for the game of that name.
