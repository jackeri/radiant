# Ladders and water

Both are in [maps/elements.map](maps/elements.map).

## A ladder

![A ladder to a ledge](../images/e-ladder.png)

What players see and what they climb are two different things:

1. Build the ladder you see: two posts and rungs, or a thin brush with `alpha/ladder`. Make it detail (**Alt+D**).
2. Draw a thin brush with `common/ladder` directly in front of it, 4 units thick and as wide as the ladder. It begins at
   the floor and ends 8 units **above** the edge on top.
3. Try it in the game: climb up, step off, climb down again.

| What you see | What to do |
|---|---|
| You cannot get over the edge | Make the `common/ladder` brush higher |
| You fall when climbing down from the top | It must reach to the edge, without a gap |
| You get stuck under the ledge | Cut an opening of 48 x 48 or more, or let the ladder stand free in front |

## Water

![A pool with steps](../images/e-pool.png)

Water is a brush too:

1. Build a pool: a floor and four walls below the ground.
2. Draw a brush that fills it, up to the height of the water.
3. Give it `common/nodrawwater` on all sides, then **Ctrl+click** the top and choose a water texture, such as
   `liquids_sd/siwa_water`.

Only the top is drawn, but the whole brush is wet. Players swim in it, and drown if they stay below too long.

- The surface should be a little lower than the edge, 16 units here.
- Give players a way out: steps, a ramp or a ladder. They get over a low edge by themselves, but not over a high one.
- Pictures from below need a water shader that shows both sides. Those of the game do.
- Water does not hide what is behind it, so a lake lets the game see far.

A river is the same: one long brush of water with walls and a bed around it. Shallow water of 16 to 24 units
splashes, but players can run through.
