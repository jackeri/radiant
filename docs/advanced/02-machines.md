# Machines

A lift, a door in two halves, a code lock and a lamp that changes colour: all with a map script. Read
[Map scripts](../guide/05-scripting.md) first. It explains the gate with a button, which everything here builds on.

The example is [maps/machines.map](maps/machines.map) with [maps/machines.script](maps/machines.script) and
[maps/machines.shader](maps/machines.shader).

![The vault with its code lock](../images/a-lock.png)

## Try it

1. Put the map and the script in `etmain/maps` and the shader file in `etmain/scripts` of your home path.
2. Add a line `machines` to `etmain/scripts/shaderlist.txt`.
3. Open the map and press **F5**. The code is at the end of this page, in case you want to find it yourself.

## How the parts are connected

It is always the same chain:

> `func_button` → `target_script_trigger` → a block of the script → `script_mover`

| Entity | Keys |
|---|---|
| `func_button` | `target`: the name of the next entity. `angle`: the direction in which it is pushed in |
| `target_script_trigger` | `targetname` and `scriptname`: its name. `target`: the event to call, here `run` |
| `script_mover` | `scriptname`, `targetname`, spawnflag **SOLID**, and a brush with `common/origin` |
| `path_corner_2` | `targetname`: a place to go to |

In the script the button needs a short block that passes the call on:

```
lift_button
{
	trigger run
	{
		trigger lift go
	}
}
```

## The simple lift

Often no script is needed. Draw the platform in its **upper** position, right-click and choose **func > func_plat**. It
waits at the bottom, goes up when somebody steps on it, and comes down again when they leave.

| Key | Does |
|---|---|
| `height` | How far it goes. Without it: the height of the brush, less 8 |
| `speed` | Units per second, 200 without the key |
| `dmg` | Damage to a player in its way, 2 without the key. The lift then turns around |

Make it at least 96 by 96 units: only its middle notices players. It cannot stop on the way,
and nobody can call it. For that you need the next one.

## The scripted lift

![The lift and its gallery](../images/a-lift.png)

Press a button and you have one second to step on. Press again and it comes back. One button is at the bottom, the other
on the gallery. Both call the same `target_script_trigger`.

![In the editor: both buttons lead to one entity](../images/a-lift-editor.png)

1. Draw the platform in its lower position, with a small brush of `common/origin` in its middle. Select both and
   right-click **script > script_mover**.
2. Put a `path_corner_2` exactly on the origin brush: `lift_down`. Copy it up by the height of the gallery: `lift_up`.
3. Make the two buttons and their `target_script_trigger`.

```
lift
{
	trigger go
	{
		accum 0 abort_if_not_equal 0	// it moves already
		accum 0 set 1
		wait 1000
		trigger self up
		trigger self down
	}

	trigger up
	{
		accum 1 abort_if_not_equal 0	// it is not at the bottom
		gotomarker lift_up 60 wait
		accum 1 set 1
		accum 0 set 0
	}
```

`accum 1` remembers where the lift is. `go` calls both `up` and `down`, and the one that does not fit stops itself. That
is how a script chooses between two things.

Why does `down` not run right after `up`? Because `up` waits. An event that waits replaces the one that called it, so
the last line of `go` is never reached.

> **Keep in mind:** A `script_mover` never stops. Whoever is under the lift when it comes down is killed. Build a
> shaft with walls around it, or leave so much room below that a player fits there. The same goes for doors.

For three floors, let `accum 1` count the floors, and give each button its own event: `trigger lift to_2`.

## The door in two halves

Each half is a `script_mover` of its own with three markers: shut, back and side.

```
vault_left
{
	trigger open
	{
		gotomarker left_back 16 wait
		gotomarker left_side 48 wait
	}

	trigger close
	{
		gotomarker left_back 48 wait
		gotomarker left_shut 16 wait
	}
}
```

The first movement takes the door back by the thickness of the wall, the second slides it behind the wall. With `wait`
the second begins when the first has ended. Any path can be made of such steps.

The markers must be as far from each other as the door shall move. Copy the marker and move the copy: then only one
number changes.

- `accel` after the speed starts slowly, `deccel` stops slowly: `gotomarker left_side 48 wait deccel`.
- `faceangles 0 90 0 2000` turns the entity around its origin brush to these angles, here within 2 seconds. Put the
  origin brush at the hinge and you have a gate that swings.

## The code lock

Three buttons must be pressed in the right order. A wrong one starts again.

All three call one block, `lock`. It belongs to a `target_script_trigger` that no button uses. A script block must
belong to an entity, and this one costs nothing.

```
	trigger key3
	{
		accum 2 set 0
		trigger self is_second
		trigger self judge
	}

	trigger is_second
	{
		accum 1 abort_if_not_equal 1
		accum 2 set 1
	}
```

1. `accum 1` counts the right buttons so far, `accum 2` says whether this one is right.
2. `key3` first assumes that it is wrong. `is_second` corrects that if exactly one button was right before.
3. `judge` then calls `wrong` and `right`. The first resets the count, the second adds one, and opens the door at three.

To change the code, change which button calls `is_first`, `is_second` and `is_third`. For a longer code add `is_fourth`
and raise the number in `right`.

The order of the lines matters. Nothing in this part waits, so all of it happens at once, even when two players press at
the same time.

## The lamp

```
	remapshader "textures/machines/lamp_red" "textures/machines/lamp_green"
	remapshaderflush
```

The game now shows the second shader wherever the first one is used, in the whole map. Use a shader of your own for such
a lamp, or all the others change too. To go back, replace it by itself:

```
	remapshader "textures/machines/lamp_red" "textures/machines/lamp_red"
	remapshaderflush
```

`remapshaderflush` sends the change to the players. Several changes need it only once, at the end.

- Only the picture changes. The light in the map was worked out by the compiler and stays.
- The new shader must not need a light map of its own. The lamps here have `surfaceparm nolightmap`.
- The player's computer needs the second picture too: do not forget it in the `.pk3`.

## If something goes wrong

| What you see | What to do |
|---|---|
| A button moves but nothing happens | No entity has the `scriptname` of the block. The game does not warn you. |
| The mover jumps to another place | The marker is not where the origin brush is. |
| It goes through the player | The spawnflag **SOLID** is missing. |
| It works once and never again | An event ended before the line that sets its `accum` back to 0. |
| The lamp stays red | A typing error in one of the names, or `remapshaderflush` is missing. |
| A moving brush is black | Its light is worked out where it stands in the editor. Light that place. |

To see each step of the script, use `g_scriptDebug`: see
[Finding mistakes](../guide/05-scripting.md#finding-mistakes).

## The code

Counted from the left, the order is 2, 3, 1.
