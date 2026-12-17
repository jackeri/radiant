# Map scripts

A *map script* says what happens in a map: the gate opens, the bridge is built, the Allies win. It is a text file beside
the map, with the same name: `maps/gate.map` has `maps/gate.script`.

Without a script a map runs, but it has no objectives and no winner. After a change you need not compile: load the map
again.

## An example

A button opens a gate, which closes again after three seconds. After the third time all players get a message.

![The gate with its button](../images/g-gate.png)

The finished files are [maps/gate.map](maps/gate.map) and [maps/gate.script](maps/gate.script). Copy both to
`etmain/maps` of your home path.

### In the map

| Entity | Keys | Does |
|---|---|---|
| `func_button` | `target` `gate_button` | Calls the next entity when pressed |
| `target_script_trigger` | `targetname` and `scriptname` `gate_button`, `target` `run` | Passes it on to the script |
| `script_mover` | `scriptname` `gate`, spawnflag **SOLID** | The gate |
| `path_corner_2` | `targetname` `gate_down` | Where the gate is when closed |
| `path_corner_2` | `targetname` `gate_up` | Where it goes |
| `script_multiplayer` | `scriptname` `game_manager` | Holds the rules of the game. There may be only one |

The gate contains a small brush with `common/origin` in its middle. That point is what moves onto the markers, so
`gate_down` is at the same place as the origin brush.

`targetname` and `scriptname` are different things: other *entities* find an entity by its `targetname`, the *script* by
its `scriptname`.

### In the script

```
gate
{
	spawn
	{
		accum 0 set 0			// 0 closed, 1 open or moving
	}

	trigger open
	{
		accum 0 abort_if_not_equal 0	// it is moving already
		accum 0 set 1
		trigger game_manager count_opened
		gotomarker gate_up 100 wait
		wait 3000
		gotomarker gate_down 60 wait
		accum 0 set 0
	}
}
```

- `gate` is the `scriptname`. Everything in its braces belongs to this entity.
- `spawn` and `trigger open` are *events*: when this happens, do that.
- The lines inside are *actions*, done from top to bottom, one per line.

Read `trigger open`: if the gate is moving, stop here. Note that it is moving. Tell the `game_manager`. Go to the upper
marker at 100 units per second and wait until it is there. Wait 3000 milliseconds. Go down at 60. Note that it is
closed.

## Events

| Event | Happens when |
|---|---|
| `spawn` | The map starts |
| `trigger <name>` | Somebody calls `trigger <scriptname> <name>` |
| `activate` | The entity is used; `activate axis` and `activate allies` for one team |
| `death` | The entity is destroyed or used up |
| `built final`, `buildstart final` | An engineer has finished or begun a construction |
| `destroyed final`, `decayed final` | A construction is gone |
| `dynamited`, `defused` | Dynamite was set or taken away |
| `trigger stolen`, `returned`, `captured`, `dropped` | For the papers or gold of an objective |

`trigger` has a second meaning as an action: it calls such an event of any entity.

This and the next tables show what you need most. Everything else is in the list of all
[script commands](../reference/09-script-commands.md).

## Actions you need most

| Action | Example |
|---|---|
| Wait, in milliseconds | `wait 3000` |
| Move to a marker | `gotomarker gate_up 100 wait` |
| Turn | `setrotation 0 90 0`, stop with `stoprotation` |
| Use an entity by its `targetname` | `alertentity explosion1` |
| Show, hide | `setstate crate default`, `setstate crate invisible` |
| Play a sound | `playsound sound/movers/doors/door2_open.wav` |
| Switch a sound placed with `/editspeakers` in the game | `enablespeaker alarm`, `disablespeaker alarm` |
| Call an event | `trigger game_manager gate_open` |
| Message to all | `wm_announce "The gate is open!"` |
| Make an entity disappear for good | `remove` |

These belong to the `game_manager`. Team 0 is Axis, 1 is Allies:

| Action | Sets |
|---|---|
| `wm_axis_respawntime 30`, `wm_allied_respawntime 20` | Seconds between reinforcements |
| `wm_set_round_timelimit 20` | Length of the round in minutes |
| `wm_number_of_objectives 3` | Number of objectives, up to 8 |
| `wm_set_defending_team 0` | Who defends |
| `wm_setwinner 1` | Who wins when the round ends |
| `wm_endround` | Ends the round now |

Use `wm_setwinner` at the start for the team that wins when the time is up.

## Remembering

Each entity has ten numbers, `accum 0` to `accum 9`. All entities share ten more with `globalaccum`.

| Action | Effect |
|---|---|
| `accum 1 set 5` | It is 5 now |
| `accum 1 inc 1` | Add 1 |
| `accum 1 abort_if_equal 0` | Stop this event here if it is 0 |
| `accum 1 abort_if_not_equal 0` | ... if it is not 0 |
| `accum 1 abort_if_less_than 3` | ... if it is below 3 |
| `accum 1 abort_if_greater_than 3` | ... if it is above 3 |

There is no "else". Make two events and call both: each stops itself when it is not its turn.

## An event can interrupt another

An entity does one event at a time. If a second one comes while the first is waiting, and the second waits too, the
first is *never* finished. If the second ends at once, the first goes on.

That is why the gate asks `accum 0` first. Without that line, pressing the button again would start the event from the
beginning in the middle of the movement.

## Finding mistakes

| What you see | Cause |
|---|---|
| The map stops with an error and a line number | A brace is missing or a word misspelt, there or just before |
| *can't find entity with "targetname"* | The marker in `gotomarker` is missing, or spelt otherwise |
| *trigger has unknown name* | No entity has this `scriptname` |
| `setstate` does nothing | It wants the `targetname`, not the `scriptname` |
| Nothing happens at all | Is the file named like the map? Has the entity a `scriptname`? |

The editor reads the script too. It shows where things are when the map starts, and the console names some mistakes
before you build: see [ETScript](../manual/12-plugins.md#etscript).

To see every step, start the map with `/devmap gate` and type in the console:

```
/set g_scriptDebug 1
/set g_scriptDebugTarget gate
```

The game now writes each event and action with its time. The second line limits that to one entity.

> **Tip:** Write a script in small pieces and try each. The scripts of the six original maps are in `pak0.pk3` under
> `maps/`: the best examples there are.
