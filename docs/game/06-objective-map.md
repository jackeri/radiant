# A small objective map

A whole map with everything that belongs to one: two teams, four objectives, a winner.

![The map from the Allied camp](../images/e-depot-all.png)

The story: the Allies capture a bunker, blow up the gate of a depot, steal documents and bring them to their radio. The
Axis win if they hold out for 15 minutes.

| File | Holds |
|---|---|
| [maps/depot.map](maps/depot.map) | The map |
| [maps/depot.script](maps/depot.script) | What happens |
| [maps/depot.objdata](maps/depot.objdata) | The texts of the limbo menu |

Copy all three to `etmain/maps` of your home path, open the map in the editor and look at each place while you read.

## 1. The plan

Draw it on paper first. From west to east:

| Place | What is there |
|---|---|
| Allied camp | Spawns, and the radio where the documents must go |
| Open ground | Crates to hide behind |
| Bunker | The flag with spawns for both teams, two cabinets |
| Gate | The only way into the depot. Needs dynamite |
| Depot | Axis spawns, and the office with the documents |

The way of the Allies is long and that of the Axis is short. To make up for it, the Allies spawn more often, and the
bunker brings them closer. A real map needs at least two ways to each objective.

## 2. The flag

![The bunker](../images/e-depot-bunker.png)

The flag is a `team_WOLF_checkpoint`. Who touches it has the bunker.

| Key | Value |
|---|---|
| `scriptname` | `bunker_flag` |
| `target` | `bunker_spawns` |
| Spawnflag **SPAWNPOINT** | on |

All spawns around it have the `targetname` `bunker_spawns`. Those of the Axis have **STARTACTIVE**, those of the Allies
do not: the flag switches them. In the middle is the `team_WOLF_objective` with `description` `Bunker` and
`targetname` `bunker_blob`.

```
	trigger allied_capture
	{
		accum 0 abort_if_equal 1
		accum 0 set 1
		alertentity bunker_blob
		wm_announce "The Allies have captured the Bunker!"
		wm_objective_status 1 0 2
		wm_objective_status 1 1 1
		setautospawn "Bunker" 1
		setautospawn "Depot" 0
	}
```

`alertentity bunker_blob` gives the name in the limbo menu to the other team. It changes sides *each* time, so it must
run only when the flag really changes hands. That is what `accum 0` is for.

**Is the bunker to stay with the Allies** once they have it? Take the flag away, so nobody can touch it again:

```
	trigger allied_capture
	{
		...
		wait 50
		remove
	}
```

If something else decides, such as a wall that is blown up, the spawns have to change hands without a touch:
`alertentity bunker_spawns` switches them all, `alertentity bunker_blob` the name. Do that only if the Axis have the
flag at that moment, then remove it.

> **Keep in mind:** The spawnflag **ALLIED_ONLY** does not do this. With it no Axis flag goes up, but an Axis player who
> touches the pole still takes the spawns.

## 3. The gate

As in [Things that break](01-breakable.md#a-gate-that-needs-dynamite). Beside it, the walls of the depot go up to the
sky with `common/clipmissile`, so nobody throws or climbs over.

## 4. The documents

![The documents in the office](../images/e-depot-docs.png)

What is carried is a `team_CTF_redflag`: red belongs to the Axis, so the Allies steal it. For the other way round, use
`team_CTF_blueflag`.

| Key | Value |
|---|---|
| `model` | `models/multiplayer/secretdocs/secretdocs.md3` |
| `message` | `the Documents` |
| `scriptname` | `documents` |

Its events are `trigger stolen`, `trigger returned` and `trigger captured`. When the carrier dies, the documents lie
there. An Axis player who touches them brings them back, and after 30 seconds they go back by themselves.

**Where they go** is a `trigger_flagonly_multiple` around the radio, with the spawnflag **RED_FLAG** and the
`scriptname` `radio`. Its `death` event means that the documents have arrived:

```
radio
{
	death
	{
		wm_objective_status 4 0 2
		wm_objective_status 4 1 1
		trigger game_manager allies_win
	}
}
```

**Two things to carry**, such as two crates of gold? Two ways:

- Two `team_CTF_redflag`, each with its own `scriptname`. Each gets its own events, so the script knows which one is
  gone. Nobody can carry both at once.
- One `team_CTF_redflag` with `count` `2`: players can take two from the same place.

The round must not end with the first one. The `death` event of the radio comes for each, so let it count:

```
radio
{
	spawn
	{
		accum 1 set 0
	}

	death
	{
		accum 1 inc 1
		accum 1 abort_if_not_equal 2
		trigger game_manager allies_win
	}
}
```

Show what has arrived: put a copy of the crate there as a `misc_gamemodel` and make it visible with `setstate`.

## 5. The end

```
	trigger allies_win
	{
		wm_setwinner 1
		wm_announce "The Allies have sent the Documents!"
		wait 1500
		wm_endround
	}
```

And if the time runs out? `wm_setwinner 0` in `spawn` made the Axis the winner from the start. Nothing else is needed.

After the round, the game shows the map from an `info_player_intermission`. It targets an `info_notnull` at the place to
look at.

## 6. The limbo menu

**The list of objectives.** `wm_number_of_objectives 4` says how many. `wm_objective_status 2 1 1` means: objective 2,
for team 1 (Allies), is 1 (done). The states are 0 open, 1 done, 2 failed. What is done for one team has failed for the
other, so set both.

**The texts** are in `depot.objdata`:

```
wm_mapdescription allied "The Axis keep secret documents in a desert depot. ..."
wm_objective_allied_desc	2	"Primary Objective:**Destroy the Depot Gate with dynamite."
```

A `*` starts a new line.

**The pictures** are cameras: `info_limbo_camera`, each with a `target`.

| Camera for | `objective` | `target` |
|---|---|---|
| The map as a whole | `0` | An `info_notnull` at the place to look at |
| Objective 1 to 4 | `1` to `4` | An `info_notnull` |
| A spawn | None | The `team_WOLF_objective` of the spawn |
| Something that moves | Its number | The `script_mover`, such as a tank |

A camera that targets a `script_mover` turns with it. Put several along the way, all with the same `objective` and
`target`: the game shows the view of the one that is nearest.

> **Keep in mind:** A camera without a `target`, or with a wrong one, stops the map with an error.

## 7. The voice of the headquarters

```
wm_teamvoiceannounce 1 "allies_hq_objective_taken"
wm_addteamvoiceannounce 1 "allies_hq_need_engineer"
wm_removeteamvoiceannounce 1 "allies_hq_need_engineer"
```

The first is said once, to everybody in the team. The second says nothing now: it puts the sentence on a list that each
player hears when they *join* the team. So somebody who comes later learns what is to be done. The third takes it off
the list.

Use them together: when something has happened, say it, add what comes next and remove what is done. The list holds 16
sentences for each team.

The sentences are in `sound/scripts/vo_allies.sounds` and `vo_axis.sounds` in `pak0.pk3`. Useful in every map, for the
Axis with `axis_hq_` in front:

| Name | Says that |
|---|---|
| `allies_hq_need_engineer` | An engineer is needed |
| `allies_hq_dynamite_planted`, `..._dynamite_defused` | Our dynamite was set; we have defused theirs |
| `allies_hq_dynamite_planted_axis`, `..._dynamite_defused_axis` | The same for the enemy |
| `allies_hq_objective_taken`, `..._lost`, `..._secure` | We have taken it; lost it; it is safe |
| `allies_hq_objective_destroyed` | The objective is destroyed |
| `allies_hq_const_completed`, `..._const_destroyed` | Something was built; destroyed |

**The news.** In the limbo menu a button plays a report on the map, as in the old newsreels. It is the sound
`news_depot`, in the file `sound/scripts/depot.sounds`:

```
news_depot
{
	sound sound/vo/depot/news_depot.wav
	voice
	streaming
}
```

Without it the button does nothing.

## 8. Signs on the command map

Every `trigger_objective_info` has a sign there, such as a bundle of dynamite. You can choose the picture:

| Key | Sets |
|---|---|
| `customimage` | The sign for both teams, for example `gfx/limbo/cm_radarbox` |
| `customaxisimage`, `customalliesimage` | The sign for one team |

The game brings pictures of doors, gold, trucks and guns: all begin with `gfx/limbo/cm_`. A picture of your own is a
`.tga` with transparency, 64 × 64 is enough. Leave out the ending in the key.

A map can have at most 18 `trigger_objective_info`. Constructions, gates and command posts all need one, so count them
early.

**Cabinets** have no trigger of this kind, so they need one to be on the map:

1. Place a `misc_commandmap_marker` at the cabinet, with a `targetname`.
2. Draw a `trigger_objective_info` there, with this `target`, the first two spawnflags (Axis and Allies) and
   **IS_HEALTHAMMOCABINET**.
3. Set `customimage` to `gfx/limbo/cm_healthammo`, and `track` to `the Health and Ammo Cabinets`.

The marker can show anything else too. It has no picture of its own, so `customimage` is needed. `setstate` with
`invisible` hides it.

The **main objective** of a team has a yellow sign. The script says which one it is: `wm_set_main_objective gate 1`
makes it the gate, for the Allies. The name is the `target` of its `trigger_objective_info`.

## 9. Try it

1. Compile it and start it with `/devmap depot`.
2. Join the Allies as an engineer. Capture the bunker, set dynamite at the gate, get the documents, run back.
3. Then try to break it: capture the flag twice, drop the documents, change the team.

`/set g_scriptDebug 1` shows every event. See [Map scripts](../guide/05-scripting.md#finding-mistakes).

## Now you

- Let the Axis build a machine gun nest in the bunker. See [Constructions](05-constructions.md).
- Make a second way into the depot: a tunnel, or a ramp that the Allies build at the wall.
- Put a command post into the bunker.
- Add the sound of wind.

For a map that others can play, the command map is still missing, and everything has to go into one file. See
[Release a map](08-release.md).
