# 8. Finding a leak

Sooner or later every mapper reads **Map leaked**. Here you make a leak on purpose, find it and close it. After that you
will not be afraid of it.

Start with your map from the second tutorial, or open [maps/02-two-rooms.map](maps/02-two-rooms.map). Save it under
another name with **File > Save As**, so that the good map stays as it is.

![The red line leads out of the room](../images/t08-leak.png)

## What is a leak?

The compiler pours "water" into the map at every entity: at each light, each player start. If the water stays inside the
walls, all is well. If it gets outside, the map has a leak. Then the compiler cannot tell inside from outside, and
**vis** is not possible: the game would draw everything, always.

## 1. Make a gap

1. Press **Ctrl+Tab** for the front view and **5** (grid 16).
2. Click the wall at the right end of the second room.
3. Drag its upper side down by one grid step, to 176. Press **Esc**.

![There is a gap below the ceiling](../images/t08-gap.png)

In the camera you can see it as a dark strip below the ceiling. In a large map you would not notice it.

4. Choose **Build > Q3Map2: (test) BSP -meta**. This step alone is quick and finds every leak.

The status bar says **Map leaked**, and a red line appears in the views.

## 2. Follow the line

The line starts at an entity, here the light of the second room, and takes the way of the water to the outside.

1. Look at the line in the top view *and* in the front view. Where does it go through a wall?
2. Or let the camera fly: **Ctrl+Shift+K** goes to the next point of the line, **Ctrl+Shift+L** goes back.

![The camera in the gap](../images/t08-follow.png)

The camera starts at the *outer* end of the line. After two steps it is in the gap. With many points, press the key
again and again and watch when the camera comes into the room.

## 3. Close it

1. Click the wall and drag its upper side up to 192 again.
2. Build once more. The status bar says **Build finished** and the line is gone.

Always close the *hole*. Do not put a big box around the whole map: the compiler is content, but then all the outer
sides of your map count as inside. The map gets slow, and the next mistakes stay hidden.

## 4. An entity outside

The walls are closed now. Make another mistake:

1. In the top view, right-click outside the second room, at x 832, y 0. Choose **light** and press **Enter**.
2. Build.

![The line starts outside](../images/t08-entity.png)

The map leaks again. This line does not go through any wall, because it *starts* outside. No wall is wrong, the light
is.

3. Select the light and press **Delete**. Build again.

## 5. Find three mistakes

Open [maps/08-leaks.map](maps/08-leaks.map). It has three leaks. The compiler shows only one at a time, so repair it,
build, and look at the next one.

Try it alone first. If you need help:

- One entity is where it should not be.
- One wall is too low.
- One wall *looks* right. Press **Ctrl+D**, which hides all detail brushes, and look again.

The third is the mistake that costs most time. Detail brushes do not stop the water, so a wall must not be detail.
Select it and press **Alt+S** (*make structural*).

## What closes a map, and what does not

| Closes | Does not close |
|---|---|
| Structural brushes | Detail brushes |
| Caulk and sky on structural brushes | Patches |
| | Models |
| | Doors and other entities made of brushes |
| | Clip, hint, trigger and water brushes |

## If something goes wrong

| What you see | What to do |
|---|---|
| The line is gone, but you need it | **File > Pointfile** shows it again. |
| The line goes through a wall that has no hole | The wall is detail, or it belongs to an entity. |
| The line goes through a corner | The brushes do not meet there. Zoom in and look at the numbers at the grid. |
| After a repair there is a line again | It is another leak. Look where it starts and where it goes out. |

## What you learned

- Read the red line and follow it with the camera
- Tell a hole from an entity outside
- Find walls that are detail by mistake

You now have the tools for a first map of your own. The [manual](../README.md) explains each of them in full.
