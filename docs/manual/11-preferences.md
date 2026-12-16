# Preferences

**P** opens them. **OK** saves; some settings ask for a restart. **Clean** resets *everything* to the defaults and
closes the editor.

## Global > Game

| Setting | Meaning |
|---|---|
| **Select the game** | The game pack to use |
| **Show Global Preferences** | Ask for the game at every start |

## Game

The mod to make maps for: the base game, or a folder of your own (*fs_game*).

### Paths

See [Setup](01-setup.md#the-first-start).

## Interface

| Setting | Meaning |
|---|---|
| **Shader Editor Command** | The program for **Open Shader Externally** |

## Display > Textures

| Setting | Meaning |
|---|---|
| **Texture Quality** | Smaller textures save graphics memory |
| **Texture Gamma** | Brightness of the textures in the editor only |
| **Texture Render Mode** | How textures are smoothed. *Trilinear* looks best, *Nearest* shows the pixels. |
| **Hardware Texture Compression** | Saves memory, looks slightly worse |
| **Anisotropy** | Sharper floors at a flat angle |

## Display > Patches

| Setting | Default | Meaning |
|---|---|---|
| **Patch Subdivide Threshold** | 4 | Smaller is smoother |

## Display > Entities

| Setting | Meaning |
|---|---|
| **Names Display Distance (3D)** | From how far names are shown in the camera |
| **Names Display Ratio (2D)** | The same for 2D views, by zoom |
| **Entity Names = Targetnames** | Show the `targetname` instead of the class |

## Settings

| Setting | Default | Meaning |
|---|---|---|
| **Load last map at startup** | on | Otherwise the editor starts with an empty map |
| **Nudge selected after duplication** | off | **Space** puts the copy beside the original |

## Settings > Undo

| Setting | Meaning |
|---|---|
| **Undo Queue Size** | How many steps can be taken back, 512 at first |

## Settings > Selection

| Setting | Default | Meaning |
|---|---|---|
| **Selector size** | 12 | How close to a point or line a click has to be, in pixels |
| **Prefer point entities in 2D** | on | A click takes a light rather than the wall under it |
| **Create brushes in 3D** | on | Dragging in the camera draws brushes |
| **Snap corners of dragged faces to the grid** | on | Faces off the grid come back onto it |
| **Move style in 3D** | XY plane | Drag along the floor, or along the screen |

## Settings > Brush

| Setting | Default | Meaning |
|---|---|---|
| **Default texture scale** | 0.5 | Size of textures on new brushes |
| **New map Brush Type** | | How textures are stored in a new map |
| **Always use caulk for new brushes** | off | Start with caulk and texture only what is seen |
| **Snap plane points to integer grid** | off | Leave it off: it can break brushes |

## Settings > Clipper

| Setting | Default | Meaning |
|---|---|---|
| **Caulk Clipper Cuts** | on | Cuts get caulk |
| **Reset Flipped State** | on | Every cut begins with the same side |
| **Reset Points on Split** | on | The points go after a cut |
| **2 Points in 2D Views** | on | Two points are enough in 2D |
| **On DoubleClick do** | Clip | What a double click on a point does |
| **DoubleClick on a face in 3D sets the plane to it** | on | Cut along a face |

## Settings > Grid

| Setting | Default | Meaning |
|---|---|---|
| **Default grid spacing** | 16 | The grid at the start |
| **Max grid coordinate** | | How large a map may be |

## Settings > Camera

| Setting | Default | Meaning |
|---|---|---|
| **Movement Speed** | 500 | Speed of flying |
| **Time to Max Speed** | 200 | In milliseconds |
| **Scroll Move Speed** | 100 | One step of the mouse wheel |
| **Strafe Speed** | 1 | Speed of right-dragging |
| **Mouse Sensitivity** | 3 | Speed of looking around |
| **Invert mouse vertical axis** | off | |
| **Zoom to Mouse pointer** | on | Scroll towards the pointer, not the middle |
| **Discrete movement** | on | Arrow keys move in steps when not flying |
| **Enable far-clip plane** | off | Hide what is far away |
| **Colorize selection**, **Selection Tint** | | Colour on selected faces, and how strong |
| **Selected faces wire** | on | Lines on selected faces |
| **Render Mode** | | Wireframe to textured |
| **MSAA** | 8 | Smooth edges. Lower it on a slow computer. |
| **Strafe Mode** | Both | What up and down does while right-dragging |
| **Field Of View** | 100 | Angle that the camera sees |

## Settings > Orthographic

The 2D views.

| Setting | Default | Meaning |
|---|---|---|
| **Solid selection boxes** | on | Lines without dashes |
| **Chase mouse during drags** | on | The view follows when you drag past its edge |
| **Zoom to Mouse pointer** | on | |
| **MSAA** | 8 | Smooth lines |

## Settings > Build

| Setting | Default | Meaning |
|---|---|---|
| **Map Compiler** | built in | Another q3map2 |
| **Light on the GPU** | on | Use the graphics card for light |
| **Enable Build Process Monitoring** | on | Progress, errors and leaks in the editor |
| **Stop Compilation on Leak** | on | Do not waste time on a map with a hole |
| **Run Engine After Compile** | off | Start the game |
| **Engine to Run**, **Engine Arguments** | | What to start, and how |
| **Dump non Monitored Builds Log** | | Write the output to a file when monitoring is off |
| **Region Box Shader** | | Texture of the box around a region |

## Settings > Texture Browser

| Setting | Meaning |
|---|---|
| **Texture scrollbar** | Show it |
| **Texture Thumbnail Scale** | Size of the pictures |
| **Thumbnails Max Size**, **Min Size** | Limits for it |
| **Mousewheel Increment** | One step of the mouse wheel |
| **Load Shaders at Startup** | Nothing, or the common textures |
| **Hide nonShaders in common folder** | Hide pictures there that have no shader |

## Settings > Model Browser

| Setting | Meaning |
|---|---|
| **Model View Size** | Size of the pictures |
| **List of folders to load** | Folders with models, each with the depth to search, such as `*models/99*` |

## Settings > Autosave

| Setting | Default | Meaning |
|---|---|---|
| **Enable Autosave** | on | |
| **Autosave Frequency** | 15 | In minutes |
| **Save Snapshots** | off | A new file each time, see [Setup](01-setup.md#safety-copies) |
