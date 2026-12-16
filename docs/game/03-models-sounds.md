# Models and sounds

## Models

![A palm, bushes, a barrel and barbed wire](../images/e-models.png)

There are two ways to place one:

| | `misc_model` | `misc_gamemodel` |
|---|---|---|
| What happens | The compiler builds it into the map | The game loads it |
| Light and shadow | Like a wall | Like a player |
| Can be shown, hidden and moved by the script | No | Yes |
| Counts as an entity in the game | No | Yes |
| The file must be with the player | No, only its textures | Yes |
| Players stop at it | With spawnflag 2 | No |

Use `misc_model` for everything that just stands there: trees, furniture, lamps, barrels.

1. Right-click in a 2D view and choose **misc > misc_model**.
2. Choose the file, such as `models/mapobjects/barrel_sd/barrel.md3`.
3. Place and turn it. The key `modelscale` makes it bigger or smaller.

### A tree

The palm is two models, trunk and leaves: `palm_trunk2.md3` and `palm_leaves2.md3` in `tree_desert_sd`. Their centre is
in the middle, so the trunk is at a height of 51 and the leaves are at 104.

Players walk through leaves, but not through a trunk. Put a thin brush with `common/clipweap` into it. That is better
than the spawnflag, which makes a solid copy of every triangle.

> **Tip:** Trees cost much. Use few good ones near the paths, and simple ones far away.

### Barbed wire

The wire is only a picture. What hurts is a `trigger_hurt` brush around it:

| Key | Value |
|---|---|
| `dmg` | `10` |
| Spawnflag **SLOW** | on, once per second. Without it the damage comes many times per second |

### Blue models in the editor

Some models, such as the crates with tools and the radios, have no textures of their own but a *skin* file. Set the key
`skin` to the file that belongs to it, such as `models/mapobjects/radios_sd/compostaxisopened.skin`. Write it in full,
with `.skin` at the end. The model then looks in the editor as in the game.

This works for `misc_gamemodel`. The compiler does not read such a file for a `misc_model`, so there it stays blue, and
it is wrong in the game too.

## Sounds

Sounds of the surroundings (wind, water, a radio) are placed in the game, where you can hear them:

1. Start the map with `/devmap mymap`.
2. Type `/editSpeakers` in the console.
3. Go to the place and type `/dumpSpeaker`. Then change it with `/modifySpeaker`, and take it back with
   `/undoSpeaker`.
4. Type `/editSpeakers` again when you are done.

The sounds are saved in `sound/maps/mymap.sps`. It belongs into the `.pk3`. It is a text file, so you can write it
yourself as well:

```
speakerScript
{
	speakerDef {
		noise "sound/world/water_01.wav"
		origin 1096.00 304.00 0.00
		looped "on"
		broadcast "no"
		volume 127
		range 600
	}

	speakerDef {
		noise "sound/world/radio_axis.wav"
		origin 1440.00 -400.00 48.00
		targetname "compost_axis_sound"
		looped "off"
		broadcast "no"
		volume 127
		range 600
	}
}
```

| Word | Means |
|---|---|
| `looped` | `on` plays all the time, `off` waits for the script, `no` plays once |
| `broadcast` | `no` near it, `nopvs` also behind walls, `global` everywhere in the map |
| `range` | How far it is heard, in units |
| `wait`, `random` | For sounds that repeat after a pause, in milliseconds |
| `targetname` | For `enablespeaker` and `disablespeaker` in the script |

Good ones to begin with are in `sound/world/`: `wind_city`, `desert`, `crickets_01`, `water_01`, `fire_01`,
`machine_01`, `war`. The whole file for the example is [maps/elements.sps](maps/elements.sps).
