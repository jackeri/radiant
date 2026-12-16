# Constructions

Engineers build and repair: bridges, ramps, machine gun nests, command posts. All work in the same way, and all need the
map script.

The examples are in [maps/elements.map](maps/elements.map) and [maps/elements.script](maps/elements.script).

## A ramp

![The ramp and the crates with tools](../images/e-ramp.png)

**1. The finished thing.** Build the ramp from brushes and make it a `func_constructible`:

| Key | Value | Means |
|---|---|---|
| `targetname` | `ramp` | |
| `scriptname` | `ramp` | |
| Spawnflag **ALLIED_CONSTRUCTIBLE** | on | Who builds it. One of the two teams must be set |

Other spawnflags: **START_BUILT** is there from the beginning, **INVULNERABLE** cannot be destroyed.

**2. The area.** Draw a brush around it and make it a `trigger_objective_info`. Engineers build from inside:

| Key | Value |
|---|---|
| `target` | `ramp` |
| `track` | `the Ramp` |
| `shortname` | `Ramp` |

**3. The crates** show where something can be built. They are a `misc_gamemodel`:

| Key | Value |
|---|---|
| `model` | `models/mapobjects/cmarker/cmarker_crates.md3` |
| `skin` | `models/mapobjects/cmarker/allied_crates.skin` |
| `targetname` | `ramp_materials` |

**4. The script:**

```
ramp
{
	spawn
	{
		wait 400
		constructible_class 2
	}

	built final
	{
		setstate ramp_materials invisible
		wm_announce "The Ramp has been built."
	}

	decayed final
	{
		setstate ramp_materials default
	}

	death
	{
		setstate ramp_materials default
		wm_announce "The Ramp has been destroyed."
	}
}
```

The class says how long it takes and what destroys it:

| `constructible_class` | Time to build | Destroyed by |
|---|---|---|
| `1` | 2.5 seconds | Grenades and everything stronger |
| `2` | 5 seconds | Satchel charge or dynamite |
| `3` | 7.5 seconds | Dynamite only |

The `wait 400` is needed: the game sets its constructions up shortly after the start of the map.

The events:

| Event | Happens when |
|---|---|
| `buildstart final` | An engineer begins |
| `built final` | It is done |
| `decayed final` | Nobody went on, and what was begun is gone again |
| `death` | It was destroyed |

> **Keep in mind:** Whoever stands in the place when it is finished dies. Do not build across a narrow way.

## A machine gun nest

![The nest of the Axis](../images/e-nest.png)

This adds the gun. The walls are the `func_constructible` `nest`, made by the Axis. The gun is a `misc_mg42` with the
`targetname` `nest_mg`. It appears together with the walls:

```
nest
{
	spawn
	{
		wait 400
		constructible_class 2
		setstate nest_mg invisible
	}

	buildstart final
	{
		setstate nest_mg underconstruction
	}

	built final
	{
		setstate nest_mg default
		setstate nest_materials invisible
	}

	decayed final
	{
		setstate nest_mg invisible
	}

	death
	{
		setstate nest_mg invisible
		setstate nest_materials default
	}
}
```

`setstate` has three values: `default` is there, `invisible` is away, `underconstruction` is see-through. With them
anything can be part of a construction: wire, lamps, a closed door.

## A command post

Both teams can build it, one at a time. It speeds up the charge bar of the team that has it.

| Entity | Keys |
|---|---|
| `func_constructible`, Axis | `targetname` `compost`, `scriptname` `compost_axis`, **AXIS_CONSTRUCTIBLE** |
| `func_constructible`, Allies | `targetname` `compost`, `scriptname` `compost_allied`, **ALLIED_CONSTRUCTIBLE** |
| `misc_gamemodel` radio of the Axis | `targetname` `compost_axis_model`, `compostaxisopened.md3` |
| `misc_gamemodel` radio of the Allies | `targetname` `compost_allied_model`, `compostalliedopened.md3` |
| `misc_gamemodel` closed radio | `targetname` `compost_neutral`, `compostneutralclosed.md3` |
| `trigger_objective_info` | `target` `compost`, **IS_COMMANDPOST** |

- Both constructions have the **same** `targetname`. That tells the game that only one of them can stand.
- They are brushes with `common/clip` at the place of the radio. What players see are the models, from
  `models/mapobjects/radios_sd/`. Each needs its `skin`.

![The command post](../images/e-compost.png)

All three radios stand in the same place, so the editor shows them inside each other. In the game the script hides two.

The script has a part for each team. What is new in it:

```
	trigger on
	{
		setchargetimefactor 0 soldier 0.75
		setchargetimefactor 0 lieutenant 0.75
		setchargetimefactor 0 medic 0.75
		setchargetimefactor 0 engineer 0.75
		setchargetimefactor 0 covertops 0.75
		sethqstatus 0 1
	}
```

The first number is the team, the last one the time that charging takes: 0.75 is a quarter faster. `trigger off` sets
all back to 1. `enablespeaker` switches the sound of the radio on, see [Sounds](03-models-sounds.md#sounds).

Copy both parts from [maps/elements.script](maps/elements.script). They fit into any map if you keep the names.

## When it does not work

| What you see | What to do |
|---|---|
| *does not have a team that can build it* | Set one of the two team spawnflags |
| *has a missing target* | `target` of the trigger and `targetname` of the construction differ |
| No progress when building | The player is not inside the trigger. Make it bigger |
| It stands there from the beginning | **START_BUILT** is set |
| The gun hangs in the air before it is built | `setstate nest_mg invisible` is missing in `spawn` |
| Grenades destroy everything | `constructible_class` is missing in the script |
