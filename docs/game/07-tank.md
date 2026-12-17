# A tank

A tank that the Allies repair and escort, as in Gold Rush. It is the largest of the game elements, because the game has
no ready-made tank. It is a thing that moves, some models that hang on it, and a script.

![The tank at its start](../images/e-tank-tank.png)

The example is a small complete map. The Allies repair the tank and walk beside it to a gate, which it shoots down. The
Axis damage it and build a barrier.

| File | Holds |
|---|---|
| [maps/tank.map](maps/tank.map) | The map |
| [maps/tank.script](maps/tank.script) | What happens |
| [maps/tank.objdata](maps/tank.objdata) | The texts of the limbo menu |

> **Tip:** Do not build a tank from nothing. Copy the parts of this map and its script into yours, keep the names, and
> change only the way.

## How it works

1. A trigger moves along with the tank. While an Ally stands in it, the tank gets the message `pushed`.
2. The way is made of short stretches. The tank drives one, then looks again: is somebody there? Is it whole? Is the
   barrier open? If so, it drives the next one. If not, it stops.
3. So it never stops in the middle of a stretch. It drives to the next point first.

## The way

![The way, with a bend](../images/e-tank-way.png)

Each point is an `info_train_spline_main` on the ground. Connect them with **Ctrl+K**, from the first to the last:

| Key | Value |
|---|---|
| `targetname` | `way1`, `way2`, `way3` and so on |
| `target` | The next point |
| `control` | Only for a bend: the name of an `info_train_spline_control`. More go into `control2`, `control3` and `control4` |

- 200 to 250 units between two points are good. At a speed of 50 that takes 4 to 5 seconds.
- **A bend:** put the control point where the two straight lines would meet. The tank rounds off this corner. The editor
  draws a straight line there. The game drives the curve.
- One control point is enough for a bend. Four is the most between two points, and a map has at most 512 points.
- The tank is at the second point when the map starts. The first one only says in which direction it looks.
- Keep 200 units free on each side of the way, for the tank and the people beside it. Whoever it catches against a wall
  dies.

## The tank itself

It is a `script_mover` made of brushes with `common/clipweap_metal`, in the rough form of the tank. These are what shots
and players hit. A small brush with `common/origin` in the middle at the height of the ground is the point that follows
the way.

| Key | Value | Means |
|---|---|---|
| `targetname`, `scriptname` | `tank` | |
| `model2` | `models/mapobjects/tanks_sd/jagdpanther_africa_tracks.md3` | What players see |
| `health` | `1200` | How much it bears |
| `description` | `Tank` | Its name when you aim at it |
| `tagent` | `tank_shell` | What the machine gun sits on |
| `spawnflags` | `190` | See below |

190 is the sum of these spawnflags:

| Number | Flag | Means |
|---|---|---|
| 2 | **SOLID** | Nobody walks through it |
| 4 | **EXPLOSIVEDAMAGEONLY** | Bullets do nothing to it |
| 8 | **RESURECTABLE** | It can be repaired |
| 16 | **COMPASS** | Shown on the command map |
| 32 | **ALLIED** | Only the Axis can damage it |
| 128 | **MOUNTED_GUN** | Allies can use its machine gun |

`model2` is only the lower part with the tracks. The upper part and the turret are the two models below, which are
entities of their own. More about the key is in [Entity keys](../reference/04-entity-keys.md#a-model-for-brushes).

## What hangs on it

Each of these has `attachtotag` in its script. From then on it moves with the tank:

| Entity | Name | Hangs on |
|---|---|---|
| `misc_gamemodel` `jagdpanther_africa_shell.md3` | `tank_shell` | `tank`, at `tag_tank` |
| `misc_gamemodel` `jagdpanther_africa_turret.md3` | `tank_turret` | `tank_shell`, at `tag_turret` |
| `target_smoke` | `tank_smoke` | `tank_shell`, at `tag_smoke` |
| `trigger_multiple`, spawnflag 2 for Allies only | `tank_trigger` | `tank_shell`, at `tag_turret` |
| `trigger_objective_info` for the engineers | `tank_toi` | `tank_shell`, at `tag_turret` |

```
tank_trigger
{
	spawn
	{
		wait 500
		attachtotag tank_shell tag_turret
	}
}
```

The two triggers are brushes, so each needs a `common/origin` brush. It must be where the tag is: 83 units in front of
the middle of the tank and 97 above the ground. Otherwise the trigger moves beside the tank.

## The messages

| Entity | Does |
|---|---|
| `tank_trigger` | Uses `tank_pushed` twice a second, while an Ally is there |
| `tank_pushed`, a `target_script_trigger` | Sends `pushed` to the tank |
| `func_timer`, `wait` 1, spawnflag **START_ON** | Uses `tank_second` every second |
| `tank_second`, a `target_script_trigger` | Sends `second` to the tank |

The tank counts the seconds. `pushed` sets the number back to 0. If it gets to 3, nobody is there any more.

## The script of the tank

It remembers everything in four numbers. They are explained at the beginning of [maps/tank.script](maps/tank.script):

| Number | Holds |
|---|---|
| `accum 0` | At which point of the way it is |
| `accum 1` | Yes or no: is it driving, broken, is the barrier built, is it at the end |
| `accum 2` | Seconds since somebody was there |
| `accum 3` | 1 if it has to stop |

The heart of it are three events:

```
	trigger next
	{
		trigger self may_go
		accum 3 trigger_if_equal 1 tank stop
		accum 3 abort_if_equal 1

		accum 0 trigger_if_equal 2 tank drive2
		accum 0 trigger_if_equal 3 tank drive3
	}

	trigger drive2
	{
		followspline 0 way2 50 wait length 32
		trigger self arrived
	}

	trigger arrived
	{
		accum 0 inc 1
		trigger self next
	}
```

`followspline 0 way2 50 wait length 32` drives from `way2` to the point after it, forward (0), with a speed of 50.
`length 32` lets it look at the way 32 units ahead, so it turns softly.

### Where it starts

The event `spawn` puts the tank on its first place with a very fast drive:

```
		followspline 0 way1 50000 wait length 32	// put it on point 2
```

In this map the tank already stands there. Write `way5` instead of `way1`, save the script and go back to the editor. A
turquoise tank now shows where it would start, with everything that hangs on it. More about this:
[ETScript](../manual/12-plugins.md#etscript). If the tank shall really start there, also write
`accum 0 set 6`: it stands on point 6 then.

### Change the way

1. Add your points in the map.
2. Write one `drive` event for each stretch, and one line for each in `next`.
3. The number in the line with `at_the_gate` is the last point.
4. The number in `stop_if_barrier` is the last point before the barrier. The gun reaches 220 units in front of the
   middle of the tank, so this point is 300 units or more away from the barrier.
5. `trigger barrier gone` belongs in the `drive` event that begins at that point.

## Damage and repair

| What happens | How |
|---|---|
| The Axis damage the tank | Event `death`. It remembers it, and stops at the next point |
| It stands there broken | `show_damage`: other model, smoke, and `kill tank_construct` |
| Engineers repair it | They build `tank_construct`, a `func_constructible` |
| That is done | Its event `built final` has `alertentity tank`, and the tank gets the event `rebirth` |

`tank_construct` is only there so that engineers have something to build. Nobody sees its brush: it is `common/clip`,
high up in a corner of the sky. Do not put it where players can be. They would die when it is built.

At the start of the map the script breaks the tank once, so the Allies have to begin with a repair.

## The barrier

![The barrier on the way](../images/e-tank-barrier.png)

A `func_constructible` of the Axis, as in [Constructions](05-constructions.md). When it is built or destroyed, it tells
the tank:

```
	built final
	{
		trigger tank barrier_built
	}
```

Leave gaps of more than 36 units between the blocks, so that players can get through. Once the tank drives over the
place, the script takes the barrier away for good.

## At the gate

The gate is a `func_explosive` with `health` 0, so no player can destroy it. At the last point the tank shoots and the
script uses `alertentity gate`. The `death` event of the gate ends the round.

## When it does not work

| What you see | What to do |
|---|---|
| The map stops: *can't find spline* | A name in `followspline` does not exist in the map |
| The tank is there but does not move | It is broken, or the trigger has no spawnflag 2, or it is not at the tag |
| It stops at one point for ever | The line for this number is missing in `next`, or the barrier is built |
| It jumps | The points are not connected in the order of their numbers |
| It drives beside the way, or in the ground | Put the `common/origin` brush of the tank in its middle, on the ground |
| Engineers cannot repair it | `tank_toi` needs the spawnflags 2, 4 and 8, and `target` `tank_construct` |
| It starts at the wrong place | Look at the turquoise tank in the editor: [Where it starts](#where-it-starts) |
| It is not where the trigger is | The `common/origin` brush of the trigger is in the wrong place |

`/set g_scriptDebug 1` writes every event into the console. Walk beside the tank and read which one comes last.

## Other tanks

The game has more: `churchhill.md3` and the Jagdpanther in other colours, in `models/mapobjects/tanks_sd/`. A truck
works in the same way. What differs are the tags, the numbers of the pictures in `startanimation` and the names in
`remapshader`, which move the tracks. Look them up in the scripts of the official maps, in `maps/` in `pak0.pk3`.
