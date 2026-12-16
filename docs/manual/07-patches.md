# Patches

A patch is a curved surface, held in shape by a grid of *control points*. Use patches for arches, pipes, hills and
cloth. They are only a surface: they do not keep the map closed, and they are always detail.

## Make one

Draw a brush of the size you want, then choose a form in the **Curve** menu. It replaces the brush.

| Form | Good for |
|---|---|
| **Simple Patch Mesh...** (**Shift+P**) | A flat sheet with as many points as you like: terrain, cloth |
| **Bevel** | A rounded corner, a quarter circle |
| **End cap** | A half circle, an arch |
| **Cylinder**, **Cone**, **Sphere** | Round shapes |
| **Exact Cylinder...** and so on | The same, with a chosen number of sides |

![A bevel made from a brush](../images/m-patch.png)

The form follows the direction of the active 2D view. Not the way you wanted? Undo, change the view with **Ctrl+Tab**
and try again.

## Shape it

Press **V** for the control points and drag them. Green points lie on the surface; the others pull it towards
themselves without being on it.

![The control points](../images/m-patch-points.png)

- **Ctrl+Num +** inserts two rows, **Ctrl+Shift+Num +** two columns. With **Num -** they are removed.
- **Ctrl+W** and **Ctrl+Shift+W** smooth the rows and columns.
- **Curve > Deform...** moves the points by chance, for uneven ground.

## Which side can be seen

A patch has one visible side. If it is invisible from where you look, **Ctrl+I** turns it around.

## Finish it

- **Shift+C** closes the open ends with caps.
- **Ctrl+T** (**Thicken...**) makes a curved wall with an inner, an outer and side surfaces.
- **Ctrl+N** spreads the texture naturally, **Shift+N** resets it. **Shift+I** and **Ctrl+Shift+I** mirror it.

For curves of brushes instead see [Sweep](05-brushes.md#sweep) and [Shapes](05-brushes.md#shapes).

> **Put solid brushes behind patches.** Behind a round wall goes a brush with caulk: it closes the map and hides what
> is behind it.
