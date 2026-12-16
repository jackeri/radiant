# Teams: spawns, doors, cabinets

## Where the teams start

A team needs two things in its camp:

**Places to stand.** One entity for each player: `team_CTF_redspawn` for the Axis, `team_CTF_bluespawn` for the Allies.
Set both spawnflags, **INVULNERABLE** and **STARTACTIVE**. `angle` is the direction in which the player looks.

- Make 16 to 32 for each team, at least 64 units apart.
- Put them a little above the floor. They drop down by themselves.
- Two ways out of the camp, or the enemy waits at the only one.

**A name for the camp.** One `team_WOLF_objective` in the middle:

| Key | Value |
|---|---|
| `description` | `Axis Spawn`, the name in the limbo menu |
| Spawnflag | **DEFAULT_AXIS** or **DEFAULT_ALLIES** |

Players choose between these names. The game takes the free places nearest to the chosen one. Say in the script which
one is preselected:

```
game_manager
{
	spawn
	{
		wait 500
		setautospawn "Axis Spawn" 0
		setautospawn "Allied Spawn" 1
	}
}
```

The name must be exactly that of `description`, or the map stops with an error.

## Doors for one team

![Two doors, one for each team](../images/e-doors.png)

Any door becomes a team door with one key:

| Key | Value | Who can open it |
|---|---|---|
| `allowteams` | `axis` | Axis |
| `allowteams` | `allies` | Allies |
| `allowteams` | `axis cvops` | Axis, and Allied covert ops in an Axis uniform |

It works for `func_door`, which slides, and `func_door_rotating`, which turns. Show on the door whose it is:
`egypt_door_sd/siwa_door_axis` has a sign.

A door that turns needs a small brush with `common/origin` at its hinge, as part of the entity. `degrees` is how far it
opens.

| What you see | What to do |
|---|---|
| The door turns around its middle or far away | The `common/origin` brush is missing or misplaced |
| It opens to the wrong side | Spawnflag **REVERSE** |
| It is silent | Set `type`: 1 metal, 2 stone, 4 wood |

## Health and ammunition

![The two cabinets](../images/e-cabinets.png)

Each cabinet is a pair: the model, and a trigger around it that does the work.

| Entity | Keys |
|---|---|
| `misc_cabinet_health` | `targetname` `cab_health`, `angle` |
| `trigger_heal` | `target` `cab_health`, `healtotal` `200`, `healrate` `20` |
| `misc_cabinet_supply` | `targetname` `cab_ammo`, `angle` |
| `trigger_ammo` | `target` `cab_ammo`, `ammototal` `10`, `ammorate` `1` |

Draw the trigger so that it reaches 32 units or more in front of the cabinet, or nobody can stand in it.

`healtotal` is how much the cabinet holds. It slowly fills up again, by `healrate` every 10 seconds. The ammunition
fills up by `ammorate` every minute. Without a total, the cabinet never runs empty.

## A machine gun

A fixed MG is one entity, `misc_mg42`. Set `angle`, and how far it turns: `harc` 90 to the sides, `varc` 45 up and down.
Put it 24 units above the floor. A gun that engineers have to build is on [the next page](05-constructions.md).
