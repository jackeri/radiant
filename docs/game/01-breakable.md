# Things that break

Glass, crates and gates are the same entity: `func_explosive`. Its keys say what it takes to break it.

Everything on this page is in [maps/elements.map](maps/elements.map), with its script
[maps/elements.script](maps/elements.script). Copy both to `etmain/maps` of your home path to try them.

## A window

![A window with crates behind it](../images/e-glass.png)

1. Build a wall with an opening.
2. Fill the opening with a thin brush, 4 units thick. Texture: `sfx/glass`.
3. Right-click in a 2D view and choose **func > func_explosive**.
4. Set the keys:

| Key | Value | Means |
|---|---|---|
| `type` | `glass` | What flies around, and the sound |
| `health` | `1` | One shot is enough |
| `mass` | `100` | How many pieces |

## Crates

The same with a crate, `type` `wood` and `health` 40 to 60.

Add `dmg` `120` and the crate explodes: everybody near it is hurt, up to 160 units away. Use it for barrels and
ammunition.

| `type` | Pieces of |
|---|---|
| `wood`, `glass`, `metal`, `brick`, `rock`, `fabric` | What the word says |

> **Tip:** Make every breakable thing an entity of its own. Two crates in one entity break together.

## A gate that needs dynamite

![The gate](../images/e-gate.png)

This is the classic task for an engineer. It takes two entities.

**The gate** is a `func_explosive`:

| Key | Value | Means |
|---|---|---|
| `targetname` | `gate` | So that the trigger below finds it |
| `scriptname` | `gate` | So that the script can react |
| `constructible_class` | `3` | Only dynamite breaks it. With `2` a satchel charge is enough too |
| `type` | `metal` | |
| `mass` | `600` | |

**The area for the dynamite** is a `trigger_objective_info`. Draw a brush around the gate, with room in front of it and
behind it:

| Key | Value | Means |
|---|---|---|
| `target` | `gate` | What the dynamite destroys |
| `track` | `the Gate` | For the message "You are near the Gate" |
| `shortname` | `Gate` | Name on the command map |
| Spawnflag **AXIS_OBJECTIVE** | on | It belongs to the Axis: only Allied dynamite counts |
| Spawnflag **IS_OBJECTIVE** | on | Shown on the command map |

In the script, `death` happens when the gate is gone:

```
gate
{
	death
	{
		wm_announce "The Gate has been destroyed!"
		wm_objective_status 1 0 2
		wm_objective_status 1 1 1
	}
}
```

The trigger gets its own events, if it has a `scriptname`: `dynamited` when a charge is set and `defused` when it is
taken away. The [objective map](06-objective-map.md) uses them for the voice of the headquarters.

## When it does not work

| What you see | What to do |
|---|---|
| The map stops: *has a missing target* | `target` of the trigger and `targetname` of the gate differ |
| Dynamite goes off, the gate stays | Set outside the trigger, no `constructible_class`, or the spawnflag of the wrong team |
| Any grenade breaks the gate | `constructible_class` is missing |
| The glass cannot be shot | `health` is 0. Then only a trigger or a script can break it |
| A shadow stays where the crate was | Entities throw no shadow unless you set `_castShadows`. Remove it |
