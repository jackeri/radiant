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

Terrain is ground made of squares, each divided into two triangles, whose heights the editor remembers. It is
made flat, then shaped with a brush in the 3D view.

1. Draw a brush where the ground shall be and select it.
2. **Brush > Terrain > Make Terrain** asks for the size of the squares: 128 units or more for open ground, 32 or 64 for
   a room. It also shows how many brushes there can be.
3. **Floor** puts the surface at the top of the brush, **Ceiling** at its bottom, looking down, as for a cave.

The terrain replaces the brush and takes its texture. It is a [group](09-organising.md#groups): a click selects all of
it, and it can be moved and copied. **Brush > Terrain > Terrain Settings** changes the squares, thickness, side and
texture later; the heights stay as close as the new squares allow.

**Fewer brushes** joins triangles to larger ones where the ground is flat and has one texture. The number beside it is
how far, in units, the brushes may be from the ground as it was sculpted: 0 joins only where nothing changes, a higher
number makes fewer brushes but loses small bumps. It can be changed at any time, as the sculpted heights are kept. New
terrain has it on, with 1 unit. Terrain from before this setting has it off: turn it on in **Terrain Settings**, which
also shows the number of brushes.

### Sculpt

**Brush > Terrain > Sculpt and Paint Terrain** opens the **Sculpt** window. While it is open, drag over terrain in the
3D view; the terrain need not be selected. The circle shows what the brush reaches.

| Tool | What it does |
|---|---|
| Raise, Lower | as long as the button is held; **Ctrl** does the opposite |
| Smooth | evens out bumps and edges |
| Flatten | brings the ground to the height where the drag starts |
| Ramp | an even slope from where the drag starts to where it ends |
| Noise | random bumps |
| Holes | takes squares out, for cellars and stairs; **Ctrl** fills them again |

- **Shift** smooths, with every tool but Holes and Paint.
- **Ctrl+scroll** changes the radius, **Shift+scroll** the strength.
- Each stroke is one step of **Undo**.
- Where something stands in front of the terrain, the mouse works as always. **Right-click** still flies the camera.
- A red circle: the brushes were changed by hand. A click asks whether to make them again.

Close the window to select and move things on the terrain as usual.

### Paint

Choose **Paint** in the same window. It lists the textures of the terrain; at first there is only one.

1. Select a texture in the texture browser, or middle-click a surface that has it, and press **Add**.
2. Click the texture in the list and drag over the terrain. Textures fade into each other over one square.
3. **Shift+click** on the terrain chooses the texture that is there.

- **Scale** is the size of the texture on the ground.
- **Steps** is the sound of steps on the texture, and the effect of bullets. **Landmine** tells whether engineers can
  plant them there. **As the texture** takes what the shader of the texture has; many textures have nothing there, so
  look at both for grass, sand and snow. Where two textures meet, the steps are those of the lower one in the list, and
  landmines need a Yes of both.
- **By slope and height** is a good start: it paints the whole terrain at once, for example rock where it is steeper
  than 35 degrees.
- **Fill** paints everything with the chosen texture. **Replace** takes another texture for it, **Remove** gives its
  ground to the first one.
- The game can show only two textures in one triangle. After each stroke the editor changes single points so that few
  triangles have three. One is left at each corner where three textures meet, and is red: one of the textures is missing
  there, mostly hard to see. **Separate them** paints a narrow band of one texture between the two others, also along
  the whole border between them.
- Smaller squares make sharper edges. They are set in **Terrain Settings**.
- Textures are laid on from above, so they stretch on very steep slopes.

Saving or building the map writes two more kinds of files for the compiler: `scripts/<map>_terrain.shader` and a picture
`maps/<map>_terrain1.tga` for each painted terrain. Put the `.shader` file in the `.pk3` of your map: the game needs it.
The picture is only for compiling.

### Textures by slope

Instead of painting, the ground can choose between two textures by itself: one where it is flat, one where it is steep.
That suits cliffs, rocks and cave walls.

1. Choose **Paint** in the Sculpt window, and add a second texture if there is only one.
2. Choose **By slope**, and the textures for **Flat** and **Steep**.
3. **Between** has two angles. Flatter ground shows only the first texture, steeper ground only the second; in between
   they fade. 0 is flat, 90 is a wall.

- The textures follow when you change the shape of the ground.
- The brush does not paint while this is on, and roads are not painted. What you painted before is kept:
  **Paint by hand** brings it back.
- The steep texture is laid on from above too, so it stretches on slopes that are nearly walls.
- Steps and landmines are those of the flat texture, everywhere on this terrain.
- Each terrain has its own choice. One can be painted and another go by slope, also when one is above the other, such as
  the floors of a building.

### Roads

Choose **Road** in the same window. It brings the ground along a curve to one height from side to side, and paints it.

1. Click points on the ground. The white line is the middle of the road, the yellow lines are its edges and the ends of
   its sides.
2. Drag a point to move it. Click the line to put a point between two others. **Ctrl+click** (Mac: **Cmd+click**) on a
   point removes it.
3. Set the **Width**, and the **Sides**: the ground beside the road that goes back to what it was. Wider sides make
   gentler banks.
4. Choose the texture, or untick **Paint it with**.
5. Press **Make Road**. Not right yet? Change something and press it again: the road is made anew from the ground that
   was there before.

- **Raise point** puts the chosen point above the ground, for a dam, or with a number below 0 into it, for a cutting.
- **Steepest** is the steepest slope along the road.
- **New Road** takes the points away and leaves the road. The points are not saved with the map, and Undo takes back
  roads, not points.
- A road needs squares smaller than itself: with squares of 128 units the narrowest one is 192 units wide.

### Height pictures

A height picture shows the ground from above, dark where it is low and light where it is high, with north at the top.
Programs such as Gaea and World Machine make them, and there are such pictures of real places.

1. Make a terrain of the size you want and select it.
2. **Brush > Terrain > Import Height Picture** asks for the picture: `.png`, `.tga`, `.bmp`, `.jpg`, `.pgm`, or a square
   `.raw` or `.r16` with 16 bits.
3. **Darkest at** and **Lightest at** are the heights in the map for the darkest and the lightest place of the picture.
4. If the picture has other proportions than the terrain, choose whether to cut off the rest or to stretch it.

- Only the heights change: holes and paint stay. **Undo** brings the old ground back.
- Use pictures with 16 bits if you can. With 8 bits there are only 256 heights, and gentle slopes get steps. **Smooth**
  in the **Sculpt** window helps.
- A picture with more points than the terrain is averaged, so narrow peaks get lower. Smaller squares keep more of them.

**Export Height Picture** writes the ground as a `.png` with 16 bits, one point for each corner of the squares. It tells
which heights black and white stand for. The picture remembers them, but other programs mostly drop that when they save:
then enter them again on import. If you made the ground higher or lower than it was, they are different.

### Ground that is there already

**Brush > Terrain > Make Terrain from Ground** makes terrain of brushes that form ground already, such as those of the
game's own maps or of EasyGen, so that you can sculpt and paint them.

1. Select the brushes. If they are a `func_group`, one of them is enough.
2. The dialog shows the squares it found, the textures, and how many brushes fit. Nothing is changed yet.
3. Press **OK**. Brushes that do not fit stay where they are.

- A brush fits if it has one side that looks up (or down, for a ceiling) with its corners on the grid that most of them
  share, and if the whole square is covered. Terrain has one height at each place, so brushes at a step in the ground do
  not fit.
- **Ground may move by** lets brushes fit that do not quite meet. A large number closes small steps.
- **Select those that stay** shows you the others, without changing anything.
- Ground painted by a picture (the key `alphamap` or `_indexmap`) keeps its paint. The editor needs the shaders, and the
  picture, a `.tga` or `.pcx`, in the game's files or beside the map. Pictures that its shaders lay on top, such as fine
  detail, are left out. Brushes of it that do not fit get one texture each, without fading.
- Ground with ordinary textures gets them as paint, so they fade into each other instead of ending at an edge.
- The new brushes are thin and detail. If the old ones closed the map, put caulk under the terrain.

### Good to know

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
