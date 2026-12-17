# Script commands

Every event and every action that a map script can use in ET: Legacy. How to write a script is explained in
[Map scripts](../guide/05-scripting.md).

In the tables, `<...>` is a value you have to give, and `[...]` can be left out. Teams are numbers: `0` is Axis, `1` is
Allies. Times are in milliseconds unless it says otherwise.

## Events

| Event | Happens when |
|---|---|
| `spawn` | The map starts |
| `trigger <name>` | Somebody calls it, see the table below |
| `activate [axis or allies]` | A player uses the entity |
| `pain <low> <high>` | It was hit and has between `<low>` and `<high>` health |
| `death` | It was destroyed or used up |
| `rebirth` | A destroyed `script_mover` with the spawnflag **RESURRECTABLE** is used, for example by `alertentity`. It is whole again |
| `buildstart <stage>` | An engineer begins. `<stage>` is `stage1`, `stage2`, `stage3` or `final` |
| `built <stage>` | The stage is finished |
| `decayed <stage>` | Nobody went on building for 30 seconds, and what was begun is gone |
| `failed` | Together with `decayed` |
| `destroyed <stage>` | A stage was blown up: `stage2`, `stage3` or `final`. For the last one it is `death` |
| `dynamited`, `defused` | Dynamite was set, or taken away |
| `mg42 mount`, `mg42 unmount` | Somebody took or left the gun of a tank |
| `playerstart` | A player spawns. It is called for the player, not for an entity of the map |
| `exploded` | A construction that gives 5 points for building blew up. Added for the bots |

`stopcam` and `message` are words the game accepts but never calls.

The game itself calls these names with `trigger`:

| `trigger` | In the block of | When |
|---|---|---|
| `stolen`, `dropped`, `returned`, `captured` | The papers or the gold | Something happens to them |
| `allied_object_stolen`, `allied_object_dropped`, `allied_object_returned` | `game_manager` | The same, for a `team_CTF_redflag` |
| `axis_object_stolen`, `axis_object_dropped`, `axis_object_returned` | `game_manager` | The same, for a `team_CTF_blueflag` |
| `axis_capture`, `allied_capture` | A `team_WOLF_checkpoint` | That team takes the flag |
| `timelimit_hit` | `game_manager` | The time is up |

## Order and time

| Action | Does |
|---|---|
| `wait <time>` | Waits before the next line |
| `wait random <shortest> <longest>` | Waits for a time between the two |
| `trigger <scriptname> <name>` | Calls the event `trigger <name>` there |
| `trigger self <name>` | ... of this entity |
| `trigger global <name>` | ... of every entity that has it |
| `trigger player <name>` | ... of every player |
| `resetscript` | Ends what this entity was still doing |
| `abortifwarmup` | Stops this event during the warm-up |
| `abortifnotsingleplayer` | Always stops this event |

`trigger activator <name>` is accepted but does nothing.

## Counters

`accum` has the numbers `0` to `9` for each entity, `globalaccum` another ten for the whole map. Both know:

| Action | Does |
|---|---|
| `accum <n> set <value>` | Sets it |
| `accum <n> inc <value>` | Adds. A negative value subtracts |
| `accum <n> random <value>` | A random number from 0 to one less than the value |
| `accum <n> bitset <bit>`, `bitreset <bit>` | Switches a single bit, for many yes or no answers in one number |
| `accum <n> abort_if_equal <value>` | Stops this event if it is the value |
| `accum <n> abort_if_not_equal <value>` | ... if it is not |
| `accum <n> abort_if_less_than <value>`, `abort_if_greater_than <value>` | ... if it is below or above |
| `accum <n> abort_if_bitset <bit>`, `abort_if_not_bitset <bit>` | ... if the bit is on or off |
| `accum <n> trigger_if_equal <value> <scriptname> <name>` | Calls an event if it is the value |
| `accum <n> wait_while_equal <value>` | Waits as long as it is the value |
| `accum <n> set_to_dynamitecount <targetname>` | How many charges of dynamite are at this entity. Not for `globalaccum` |
| `printaccum <n>`, `printglobalaccum <n>` | Writes it to the console |

`cvar <name>` takes the same tests for a setting of the server, such as `cvar g_gametype abort_if_not_equal 2`. Do not
change settings with it: `inc` always adds 1, whatever you write, and `set` does nothing.

## Moving

These are for a `script_mover`, unless it says otherwise.

| Action | Does |
|---|---|
| `gotomarker <target> <speed> [accel] [deccel] [turntotarget] [wait]` | Moves to a `path_corner_2` or an entity with this `targetname`. `turntotarget` takes over its angles. With `wait`, the next line comes after the arrival |
| `gotomarker ... relative <target>` | Moves by the distance between the two markers instead |
| `followspline <0 or 1> <spline> <speed> [wait] [length <n>] [roll <from> <to>] [dampin] [dampout]` | Drives along a curve. `1` drives backwards. `length` is the distance between the axles |
| `followpath <0 or 1> <spline> <speed> [wait] [length <n>]` | The same over several curves in a row |
| `attatchtotrain <target> <length>` | Follows another entity at this distance, as a wagon. It is really written like this |
| `attachtotag <target> <tag>` | Sits on a tag of a model from now on |
| `setposition <target>` | Is there at once |
| `setspeed <x> <y> <z> [gravity]` | Flies off with this speed. `gravity` makes it fall, `lowgravity` more slowly |
| `setrotation <pitch> <yaw> <roll>` | Turns all the time, in degrees per second |
| `stoprotation` | Ends that |
| `faceangles <pitch> <yaw> <roll> <time> [accel] [deccel]` | Turns to these angles. `gototime` instead of the time: as long as the movement takes |
| `halt` | Stops moving and turning |
| `abortmove` | Ends a movement along a curve |

In `followspline` you can write `accum <n>` or `globalaccum <n>` instead of the `0` or `1`: then the counter decides
whether it drives backwards.

## Showing and changing

| Action | Does |
|---|---|
| `setstate <targetname> <state>` | `default` is visible and solid, `invisible` is neither, `underconstruction` is half transparent |
| `remove` | Removes this entity for good |
| `alertentity <targetname>` | Uses the entity, as a button would |
| `kill <targetname>` | Destroys it. A construction loses one stage. If it has no `desstages`, its `death` event does not run |
| `changemodel <model>` | Another model for this entity |
| `setmodelfrombrushmodel <targetname> [useoriginforpvs] [nonsolid]` | Takes the form of a `func_brushmodel` |
| `remapshader <old> <new>`, then `remapshaderflush` | Another shader on the whole map. Only the second line shows it |
| `startanimation <first> <frames> <per second> [norandom] [nolerp] [noloop]` | Plays the frames of a model |
| `playanim <first> <last> [looping <until>] [rate <per second>]` | The same for a `script_mover`. `<until>` is `forever`, `untilreachmarker` or a time |
| `freezeanimation`, `unfreezeanimation` | Stops the model, lets it go on |
| `spawnrubble <targetname>` | Throws the `func_debris` with this name |
| `setglobalfog <0 or 1> <time> [<r> <g> <b> <distance>]` | Changes the fog. Read [Fog](../advanced/03-fog.md#changing-it-in-the-game) first |
| `setdamagable <targetname> <0 or 1>` | Whether it can be hurt |
| `repairmg42 <targetname>` | Repairs a broken gun. Use it when its [nest](../game/05-constructions.md#a-machine-gun-nest) is destroyed |

Three actions with keys and values in braces, as in the editor:

```
create
{
	classname "target_smoke"
	origin "128 64 32"
	targetname "smoke1"
}
```

| Action | Does |
|---|---|
| `create { ... }` | Makes a new entity |
| `delete { ... }` | Removes all entities that have all these keys and values |
| `set { ... }` | Changes keys of this entity |

They are from ETPro. ET: Legacy knows them, the original game does not.

## Sound

| Action | Does |
|---|---|
| `playsound <sound> [looping] [volume <0 to 255>]` | Plays a file or a sound script from the place of this entity |
| `stopsound` | Ends a looping sound of this entity |
| `enablespeaker <name>`, `disablespeaker <name>`, `togglespeaker <name>` | Switches sounds placed with `/editspeakers` |
| `mu_start <file> <time>` | Starts music that gets loud within this time |
| `mu_play <file>` | Plays music once |
| `mu_queue <file>` | Plays this when the present music ends |
| `mu_fade <0 to 1> <time>` | Changes its volume |
| `mu_stop [<time>]` | Ends it |
| `fadeallsounds <up or down> <time>` | All sounds of the game |

## The round

These belong to the `game_manager`, but work everywhere.

| Action | Does |
|---|---|
| `wm_axis_respawntime <seconds>`, `wm_allied_respawntime <seconds>` | Time between reinforcements |
| `wm_set_round_timelimit <minutes>` | Length of the round |
| `wm_number_of_objectives <1 to 8>` | Objectives in the limbo menu |
| `wm_objective_status <number> <team> <state>` | `0` open, `1` done, `2` failed |
| `wm_set_main_objective <target> <team>` | Shown in yellow on the command map. `<target>` is the `target` of a `trigger_objective_info` |
| `wm_set_defending_team <team>` | Who defends |
| `wm_setwinner <team>` | Who wins when the round ends. `-1` is nobody |
| `wm_endround` | Ends it |
| `setautospawn <description> <team>` | Where the team spawns if a player has chosen nothing |
| `setchargetimefactor <team> <class> <factor>` | `0.5` charges twice as fast. Classes: `soldier`, `medic`, `engineer`, `lieutenant`, `covertops` |
| `sethqstatus <team> <0 or 1>` | Tells the game that the team has a command post. Its players are then warned of enemy mines nearby |

## Messages

| Action | Does |
|---|---|
| `wm_announce "<text>"` | To everybody, on the screen |
| `wm_announce_icon <number> "<text>"` | The same with a small picture |
| `wm_teamvoiceannounce <team> <sound>` | The headquarters says it once |
| `wm_addteamvoiceannounce <team> <sound>` | Puts it on the list that players hear when they join the team. 16 at most |
| `wm_removeteamvoiceannounce <team> <sound>` | Takes it off the list |
| `wm_voiceannounce <team> <message>` | One of the built-in messages of the game |

## Constructions and tanks

| Action | Does |
|---|---|
| `constructible_class <1 to 3>` | Sets all of the following, see [Constructions](../game/05-constructions.md#fine-settings) |
| `constructible_duration <time>` | How long building takes |
| `constructible_chargebarreq <part>` | How much charge it needs: `1` is a full bar |
| `constructible_health <n>` | How much it stands |
| `constructible_weaponclass <1 to 3>` | What destroys it |
| `constructible_constructxpbonus <n>`, `constructible_destructxpbonus <n>` | Points for building and for destroying |
| `construct <targetname>` | Builds it at once. Not for one with stages |
| `allowtankenter <on or off>`, `allowtankexit <on or off>` | Whether players may take or leave the gun of the tank |
| `settankammo <targetname> <n>` | Ammunition of a tank |
| `addtankammo <targetname> <n> [<most>]` | Adds some, up to `<most>` |

## Finding mistakes

| Action | Does |
|---|---|
| `print <text>` | Writes to the console of the server |
| `print /<level> <text>` | Only if `g_scriptDebugLevel` is at least this |
| `setdebuglevel <n>` | Sets that |
| `entityscriptname <name>` | Sets the setting `g_scriptName`. Maps do not need it |
| `disablemessage` | Does nothing any more |

This list was made from the source code of ET: Legacy. The original game has all of it except `create`, `delete`, `set`
and the additions for bots.
