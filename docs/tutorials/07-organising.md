# 7. Organising a map

The map from the last tutorial has only a few objects, and already a click in the top view selects the sky instead of
what you want. You learn to put things out of the way, and to build something once and use it many times.

Continue with your valley, or open [maps/06-outdoors.map](maps/06-outdoors.map). The finished map is
[maps/07-crates.map](maps/07-crates.map).

![Three piles of crates](../images/t07-crates.png)

## 1. A layer for the sky

Layers divide a map by subject. The sky box and the clip brushes go into a layer of their own, so that you can hide
them.

1. Press **L** to open the **Layers** panel. Everything is in the layer **0**.
2. Click **New Layer**, enter `outside` and press **Enter**.
3. Choose `common/clip` in the texture browser, and press **Shift+A** to select all brushes with this texture.
4. In the Layers panel, hold **Shift**: the **Sel** buttons become arrows. Click the arrow beside **outside**. The
   selection moves into this layer.

![With Shift held, the buttons move the selection](../images/t07-move.png)

5. Click into the camera background and press **Esc** until nothing is selected.
6. Do the same with the sky: choose `skies_sd/sd_siwasky`, press **Shift+A**, hold **Shift** and click the arrow. Press
   **Esc**.

> **Tip:** Make sure that nothing is selected before you choose a texture. Otherwise the selection gets that texture.

The blue dot marks the *current* layer, where new objects go. A new layer becomes the current one, so change that:

7. Click the dot beside **0**.
8. Clear the check box beside **outside**.

![The sky and the invisible walls are gone](../images/t07-hidden.png)

Only the sand, the house and the player are left. Press **L** to close the panel.

> **Tip:** Hidden layers are still in the map. They are saved and compiled.

## 2. A group

1. Choose `egypt_wood_sd/wood1a` and press **5** (grid 16).
2. In the top view, draw a crate from x -64, y 64 to x 0, y 0. It may come out very high, because it takes its height
   from the brush you selected last.
3. Press **Ctrl+Tab**. Drag its upper side to 48 and its lower side to -16, a little into the sand.
4. Press **Esc** and go back to the top view. Draw a second crate from x 16, y 64 to x 64, y 16. In the front view, drag
   its upper side down to 32.
5. In the top view, hold **Shift** and click the first crate. Both are selected.
6. Press **Ctrl+Shift+G**, enter `crates` and press **Enter**.

![The two crates are a group](../images/t07-group.png)

A click on one crate now selects both. They are moved, copied and deleted together.

## 3. Linked copies

1. With the group selected, press **Ctrl+Alt+D**. The copy lies exactly on the original, so nothing seems to happen. The
   text at the top of the view says **linked, 2 copies**.
2. Drag it to another place, for example to the right and down.
3. Press **Ctrl+Alt+D** again and drag the third one above the first.

![Three linked copies](../images/t07-copies.png)

What is special about *linked* copies? Change one:

4. **Double-click** the first pile. The group opens: the rest of the map turns grey.
5. Click the large crate, press **Esc** once, and draw a small crate on it: from x -48, y 48 to x -16, y 16.
6. Press **Ctrl+Tab**. Drag the small crate up until it stands on the large one, at 48. Drag its upper side down to 80.

![The small crate appears on all piles](../images/t07-open.png)

It appears on the other piles at the same time.

7. Press **Esc** until nothing is selected, and once more to close the group.

You may also turn or mirror a copy; it stays linked. **Edit > Group > Unlink** makes one independent, so that you can
change it alone.

Use groups for everything that occurs more than once: windows, lamps, columns, fences. When you find a better form
later, you change it in one place.

## 4. Filters

A layer holds what *you* put into it. A filter hides a *kind* of thing in the whole map. The buttons at the right edge
of the window are filters. Try some, each key shows the things again:

- **Alt+7**: clip brushes. Show the layer **outside** first to see it.
- **Ctrl+P**: patches. The sand disappears, and you see the caulk floor below.
- **Alt+2**: entities, such as the player start. Groups stay, because their parts are normal brushes.

**Reset filters**, the red button, shows everything.

And for a moment's work: **H** hides the selection, **Shift+H** shows all hidden objects again.

## 5. Before you compile

Open the Layers panel and click **Show All**, so that you see what you compile. Save, and press **F5**. The crates are
solid, and each has a shadow.

## If something goes wrong

| What you see | What to do |
|---|---|
| Something is missing | Look at three places: **Show All** in the Layers panel, **Reset filters**, and **Shift+H**. |
| New brushes disappear at once | The current layer is hidden. Click the dot of another one. |
| A click selects one crate, not the group | The group is open. Press **Esc** until it closes. |
| You cannot select anything outside the group | It is open, see above. |
| The copy did not change | It was made with **Space**, which makes a normal copy. Use **Ctrl+Alt+D**. |

## What you learned

- Put objects into layers, and hide them
- Select everything with the same texture
- Make groups, open them and change them
- Use linked copies
- Hide kinds of things with filters

All details are in [Organising a map](../manual/09-organising.md).
