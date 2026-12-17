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

A **small flag** beside them shows from afar which team builds here. It moves in the wind:

| Key | Value |
|---|---|
| `model` | `models/mapobjects/cmarker/cmarker_flag.md3` |
| `skin` | `models/mapobjects/cmarker/allied_cflag.skin`, or `axis_` or `neutral_` |
| `modelscale` | `0.4` |
| `frames` | `190` |
| Spawnflag 2 | Starts moving at once |

Give it the `targetname` of the crates. Then the script shows and hides both together.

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

> **Keep in mind:** Whoever stands in the place when it is finished dies. Do not build across a narrow way, and let the
> trigger and the crates reach beyond the place, so that engineers can build from the side.

The game warns those who stand in the way. If other entities belong to the construction, such as a gun, give them and
the `func_constructible` the same `track`, such as `nest_parts`. Then the game looks at their places as well. It must
not be the `track` of the trigger, which is a text for the players.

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
		repairmg42 nest_mg
		setstate nest_materials default
	}
}
```

`repairmg42` is needed because the gun can be broken before the nest is. Without it, the next nest gets the broken gun.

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

## A wall in stages

![The three stages of the wall, then the two damaged forms](../images/e-stages.png)

Large things can be built step by step, and fall apart step by step. The example is [maps/stages.map](maps/stages.map)
with [maps/stages.script](maps/stages.script).

**1.** Build the finished wall as before: a `func_constructible` with its trigger and its crates.

**2.** Build each earlier stage at the same place, and make each a `func_brushmodel` with its own `targetname`. Do the
same for the damaged forms. They all stand inside each other in the editor: give each its own
[layer](../manual/09-organising.md), and hide those you do not work on.

**3.** Name them in the `func_constructible`. There is a `;` after *every* name, the last one too:

| Key | Value | Means |
|---|---|---|
| `constages` | `wall_1;wall_2;` | What stands after the first and the second step. The wall itself is the last one |
| `desstages` | `wall_d1;wall_d2;` | What is left after damage. The *most broken* form comes first |

| Happens | What stands there | Event |
|---|---|---|
| Built | `wall_1` | `built stage1` |
| Built | `wall_2` | `built stage2` |
| Built | The wall | `built final` |
| Blown up | `wall_d2` | `destroyed final` |
| Blown up again | `wall_d1` | `destroyed stage2` |
| Blown up a third time | Nothing | `death` |

`buildstart` and `decayed` have the same names. Only the stage that was begun decays; the finished ones stay.

- For *two* steps, put one name in each list. The events are then `stage1` and `final`.
- Do you want to see the stages side by side in the editor? Give each of them *and* the `func_constructible` a small
  brush with `common/origin`, at the same spot of the wall. The game then puts them all where the wall is. But their
  light is that of the place where you drew them.
- There must be as many names in `desstages` as in `constages`, or the map does not start.
- With `desstages` there can be two names in each list. Without it there can be three in `constages`, and the whole
  thing is gone with the first charge.
- Engineers can go on building a damaged wall. It continues with the next stage.
- Every stage takes the full time and the full charge of its class. Three stages of class 2 take 15 seconds. The next
  section shows how to change that.

> **Keep in mind:** Do not use `construct` in the script for a construction with stages. If it is to stand from the
> beginning, use **START_BUILT**.

## Fine settings

A class is a set of six values:

| Action in the script | Class 1 | Class 2 | Class 3 |
|---|---|---|---|
| `constructible_duration`, milliseconds | `2500` | `5000` | `7500` |
| `constructible_chargebarreq`, `1` is a full charge bar | `0.5` | `1` | `1.5` |
| `constructible_weaponclass`, what destroys it | `1` | `2` | `3` |
| `constructible_health` | `350` | `100` | `100` |
| `constructible_constructxpbonus`, points for building | `5` | `7.5` | `10` |
| `constructible_destructxpbonus`, points for destroying | `5` | `7.5` | `10` |

Choose the class first, then change single values after it:

```
	spawn
	{
		wait 400
		constructible_class 2
		constructible_duration 3000
		constructible_chargebarreq 0.5
	}
```

The example wall uses these lines: each of its three stages takes three seconds and half of the charge. An
engineer whose bar is empty has to wait until it fills, or needs help from another one.

> **Tip:** `/set g_debugConstruct 1` lets you build with half of a charge bar, whatever the construction needs.

## When it does not work

| What you see | What to do |
|---|---|
| *does not have a team that can build it* | Set one of the two team spawnflags |
| *has a missing target* | `target` of the trigger and `targetname` of the construction differ |
| No progress when building | The player is not inside the trigger. Make it bigger |
| It stands there from the beginning | **START_BUILT** is set |
| The gun hangs in the air before it is built | `setstate nest_mg invisible` is missing in `spawn` |
| Grenades destroy everything | `constructible_class` is missing in the script |
| *has ... entries in the desstages and ... targets in the constages key* | The lists differ in length, a `;` is missing at the end, or a name is wrong |
| *entry doesn't target a 'func_brushmodel'* | Something else has this `targetname` |
