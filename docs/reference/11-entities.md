# Entities

What the less common entities are for. Their keys are in the **entity inspector** (**N**), with a description for each.

These have pages of their own:

| You want | See |
|---|---|
| Doors, spawns, cabinets, guns | [Teams](../game/04-teams.md) |
| Things that break | [Things that break](../game/01-breakable.md) |
| Constructions | [Constructions](../game/05-constructions.md) |
| Flags, things to carry, limbo cameras | [A small objective map](../game/06-objective-map.md) |
| Things that move by script | [Machines](../advanced/02-machines.md), [A tank](../game/07-tank.md) |
| Lights of the compiler, decals, a landscape in the sky | [Entity keys](04-entity-keys.md) |

> **Tip:** A map script can do much of what is listed here. The older entities are handy when no script is needed.

## Light and effects

| Entity | What it does |
|---|---|
| `corona` | A glow around a lamp. It gives no light itself. `scale` makes it bigger, `_color` colours it |
| `dlight` | A light that flickers in the game. Costs time while drawing, so use few. `style` 1 to 19 is a ready rhythm |
| `target_smoke` | Smoke. `alertentity` switches it on and off. `start_size` and `end_size` say how it grows |
| `target_effect` | A single bang with debris, fire or smoke, as the flags say |
| `target_explosion` | Throws pieces of a material: `type` is `wood`, `glass`, `metal`, `brick`, `rock` and others |
| `target_rumble` | Shakes the view for a time |
| `misc_beam` | A bolt of lightning between two points, `target` and `target2` |
| `func_debris` | A brush that flies towards its `target` when the script says `spawnrubble` |
| `props_skyportal` | The point from which a small landscape in the sky is seen |

## Brushes that move by themselves

All need a `common/origin` brush if they turn.

| Entity | What it does |
|---|---|
| `func_rotating` | Turns all the time: a fan, a radar. `speed` is in degrees per second |
| `func_bobbing` | Goes up and down: a buoy. `height` is how far, `speed` how many seconds it takes |
| `func_pendulum` | Swings: a lamp on a chain. `speed` is how many degrees to each side |
| `func_plat` | A simple lift that goes up when somebody stands on it |
| `func_static` | Does not move, but a trigger or the script can make it vanish |

## Triggers

| Entity | What it does |
|---|---|
| `trigger_multiple` | Uses its `target` when somebody is inside. `wait` is the pause. Flags limit it to a team or a class |
| `trigger_once` | The same, a single time |
| `trigger_hurt` | Hurts who is inside: fire, a deep pit. `dmg` each moment, with **SLOW** only each second |
| `func_invisible_user` | Where a player presses the key for using. Its `target` gets it. For buttons made of models |
| `func_timer` | Uses its `target` again and again, every `wait` seconds |

## Passing it on

| Entity | What it does |
|---|---|
| `target_script_trigger` | Runs `trigger <target>` in the script of the block `scriptname`. From a trigger into the script |
| `target_relay` | Passes it on, if you like only for one team, or to one `target` by chance |
| `target_delay` | Passes it on after `wait` seconds |
| `target_counter` | Passes it on after it was used `count` times. The editor does not list it: type its name |
| `target_kill` | Destroys its `target` |
| `target_push` | Throws the player who set it off into the air |
| `target_speaker` | A sound. For sounds of the surroundings, use [speakers](../game/03-models-sounds.md#sounds) instead |
| `target_fog` | Changes the fog of the map |

## The rest

| Entity | What it does |
|---|---|
| `shooter_mortar`, `shooter_rocket`, `shooter_grenade` | Fires at its `target` whenever it is used |
| `misc_spawner` | Makes the object in `spawnitem` appear |
| `misc_landmine` | A mine that is there from the beginning. Set the team, and put it on ground where mines can be laid |
| `misc_vis_dummy` | Where this can be seen, the game also sends its `target`. For a far tower that would vanish |
| `misc_vis_dummy_multiple` | The same the other way round: several may target one |
| `path_corner`, `path_corner_2` | A place for `gotomarker`. The second does not count against the limit of entities |

`trigger_push`, `trigger_concussive_dust` and `target_location` do nothing any more. `trigger_always` works, but a
script does it better.
