# Organising a map

A map soon has thousands of objects. These tools keep it workable.

## Hide

| Do this | To |
|---|---|
| **H** | Hide the selection |
| **Alt+H** | Hide everything *but* the selection, and show it again |
| **Shift+H** | Show everything that is hidden |

Hidden objects are still in the map: they are saved and compiled.

## Filters

Filters hide a whole kind, such as lights, clips, triggers, caulk or detail. Use the bar at the right edge or **View >
Filter**. The most useful ones:

- **Ctrl+D**: details. What is left should be a closed box.
- **Alt+7**: clips, which often cover what you want to see.
- **Alt+6**: caulk.
- **Alt+0**: lights.

**Reset filters** shows everything again. Remember them when something seems to be missing.

## Groups

A group is selected, moved, copied and deleted as one object.

1. Select its parts and press **Ctrl+Shift+G**.
2. Enter a name.

A click on any part now selects the whole group. **Double-click** to open it: the rest is dimmed and you can work on
the parts. What you draw meanwhile belongs to the group. **Esc** with nothing selected closes it.

Groups can contain other groups. **Ctrl+Alt+G** takes a group apart. **Ctrl+click** selects a single face, also in a
closed group.

### Linked copies

Make a window once and change all windows at the same time:

1. Select the group and press **Ctrl+Alt+D** for a linked copy. It lies exactly on the original.
2. Move it where you want it. You can also turn or mirror it.
3. Open any copy and change it. All others change too.

![A linked group](../images/m-group.png)

**Edit > Group > Unlink** makes a copy independent. Entities in linked copies get their own names, so each copied door
works with its own button.

A linked copy cannot contain another group: putting one in unlinks it.

> Groups are stored as `func_group`, so the game and the compiler do not notice them. They use the same keys as
> TrenchBroom's.

## Layers

Layers divide the map by subject, such as *terrain*, *house* or *lights*. **L** opens them.

![Three layers](../images/m-layers.png)

- The dot marks the current layer. New objects go there.
- The check box shows or hides the layer.
- **Sel** selects what is in it. **Ctrl** adds it to the selection, **Alt** takes it away, **Shift** moves the
  selection into the layer.
- Right-click for renaming, colours and deleting. Drag a layer onto another to put it inside.

**Shift+Q** moves the selection to a layer from a menu at the pointer. **Ctrl+Q** selects everything in the layers of
the selection.

Changes to layers cannot be undone with **Ctrl+Z**.

## Region

A region limits the editor *and the compiler* to a part of the map, to test one room quickly. **View > Region** has:

- **Set XY**: what the 2D view shows
- **Set Brush**: the inside of the selected brush, which is deleted
- **Set Selection** (**Ctrl+Shift+R**): the selected objects
- **Off**: the whole map

While a region is set, the Build menu compiles only this part. The compiler closes the region with a box. Switch it
off before the final build.

## Numbers

**M** shows how many brushes, patches and entities the map has. **Misc > Find Entity/Brush...** goes to the number
that a compiler message names.
