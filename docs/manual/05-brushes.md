# Brushes

A brush is a solid block with flat sides. It is always *convex*: it has no dents. A shape with a dent needs several
brushes.

## Draw

With nothing selected, drag in a view. In a 2D view the height is the one of the brush you selected last; in the
camera the brush starts on the surface that you drag on. While you drag:

- **Shift** makes it square, **Ctrl** a cube,
- **Alt** in the camera changes its height.

The brush gets the texture that is selected in the texture browser.

## Resize

- **Drag beside** the selected brush: the side on that side moves.
- **Alt+drag a face** in the camera: the face under the pointer moves. A face that was off the grid comes back onto
  it.
- **Ctrl+Alt+drag a face**: *extrude*. A new brush grows out of the face. Add **Shift** to keep its sides straight.

## Vertices, edges and faces

**V**, **E** and **F** show the corners, edges or faces of the selected brushes as points to drag. Press the key again
to leave.

![Vertices of a brush](../images/m-vertices.png)

Select several points with **Shift+click** and move them together. If a move would give the brush a dent, it is made
convex again, so a point may vanish.

## Clipper

The clipper cuts brushes along a line or a plane.

1. Select the brushes and press **X**.
2. Click two points in a 2D view. The part that will go is shown.
3. Press **Enter** to cut, or **Shift+Enter** to keep both parts. **Ctrl+Enter** swaps the sides.

![A cut in the top view](../images/m-clipper.png)

Points can be dragged until you cut. In the camera, double-click a face to cut along it: this continues a wall or a
slope through another brush. The new faces get the caulk texture.

## Shapes

**View > Shapes** chooses what the mouse draws: a box, stairs, an arch, a cylinder or a hollow cylinder. Choose one
and drag in a view.

![Stairs drawn in the top view](../images/m-shapes.png)

While the new shape is selected, changing a setting draws it again, so you can try step heights or the number of
sides. Stairs climb the way you drag. Press **Esc** before you draw the next one, and choose the box when you are
done.

> **Players step up 18 units** at most. Use steps of 8 to 16.

The Brush menu also turns the selected brush into a **Prism**, **Cone**, **Sphere**, **Rock** or **Icosahedron**.
**Ctrl+3** to **Ctrl+9** make a prism with that many sides, seen from the active 2D view.

## Sweep

**Brush > Sweep Faces...** carries the selected faces on around a bend, an S-bend or a spiral stair. Select a face
with **Ctrl+click**, set the numbers, watch the yellow outline and click **Create**.

![A bend before it is created](../images/m-sweep.png)

The end of a hollow cylinder becomes a bent pipe this way, and the end of a corridor a curved corridor.

## Terrain

Terrain is ground made of squares, each divided into two triangles, whose heights the editor remembers. For now it
is made flat: tools to shape and paint it come next.

1. Draw a brush where the ground shall be and select it.
2. **Brush > Terrain > Make Terrain** asks for the size of the squares: 128 units or more for open ground, 32 or 64 for
   a room. It also shows how many brushes there will be.
3. **Floor** puts the surface at the top of the brush, **Ceiling** at its bottom, looking down, as for a cave.

The terrain replaces the brush and takes its texture. It is a [group](09-organising.md#groups): a click selects all of
it, and it can be moved and copied. **Brush > Terrain > Terrain Settings** changes the squares, thickness, side and
texture later; the heights stay as close as the new squares allow.

- The brushes are detail, so terrain does not close the map. Put a structural floor under it, such as one of caulk.
- The heights are in a file beside the map, `name.map.terrain`. Keep the two together. Without it the map still
  compiles, but the terrain is only brushes.
- If you change the brushes by hand or turn the terrain, the settings ask before they make the brushes again, as that
  loses the change. **Edit > Group > Ungroup** makes ordinary brushes of it.

## Combine brushes

All of these are in **Brush > CSG**:

| Command | Key | What it does |
|---|---|---|
| **CSG Subtract** | **Shift+U** | Cuts the selected brush out of the ones it touches |
| **CSG Merge** | | Makes one brush of several, if together they are convex |
| **CSG Wrap Merge** | **Ctrl+U** | Makes one brush that encloses all selected ones |
| **CSG Intersect** | **Ctrl+Shift+U** | Keeps what the selected brushes have in common |
| **Make Room** | | Makes walls around the brush, as thick as the grid |
| **CSG Tool** | | Opens a window for shells and for growing and shrinking brushes |

![The CSG tool](../images/m-csgtool.png)

The CSG tool works with the thickness in the field; **Grid->** takes it from the grid. The first two buttons below
shrink and expand the brush. The other four make a shell of it and differ in how the walls meet at the corners:
diagonally, wrapped around each other, or with whole faces pushed outwards or inwards.

> **Use Subtract sparingly.** It cuts every brush it touches, often into many small ones. For a window or a doorway
> the clipper gives cleaner walls.

## Detail and structural

Walls that close the map and separate rooms are **structural**: the compiler uses them to work out what can be seen
from where. Everything else (stairs, crates, pillars, trims) should be **detail**, or compiling takes very long.

- **Alt+D** makes the selection detail, **Alt+S** structural.
- **Ctrl+D** hides all detail brushes. What is left should still be a closed box.

Detail brushes do not stop leaks.

## Caulk

Faces that no player can see should have the texture `common/caulk`. It is solid but not drawn.

Besides Make Room and the clipper, **F4** helps: **AutoCaulk Selected** has the map compiler find the hidden faces of
the selection and caulks them. First put the camera near the selection, where a player could stand and not in a brush.
