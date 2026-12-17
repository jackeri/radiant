# Release a map

Your map is finished, and others want to play it. They need one file, a `.pk3`, with everything in it. This page makes
one of [A small objective map](06-objective-map.md).

![The plan from the compiler, the command map, the loading picture](../images/e-pack.png)

## 1. What belongs in it

A `.pk3` is a zip archive with another ending. In it are the same folders as in `etmain`:

| File | What for | Without it |
|---|---|---|
| `maps/depot.bsp` | The compiled map | No map |
| `maps/depot.script` | What happens | No objectives and no winner |
| `maps/depot.objdata` | Texts of the limbo menu | No texts |
| `maps/depot_tracemap.tga` | Heights of ground and sky | No rain or snow, and an error in the console |
| `levelshots/depot_cc.tga` | Picture of the command map | No map in the limbo menu and on the screen |
| `scripts/depot.shader` | Tells the game how to draw it | The same |
| `levelshots/depot.jpg` | Loading picture | The logo of the game |
| `scripts/depot.arena` | Name and description | The map is not in the menus. `/map depot` works |

And all that you have made or got from elsewhere and that is not in the game: textures with their shaders, models,
sounds, `sound/maps/depot.sps`, `sound/scripts/depot.sounds`.

**Not** in it: `.map`, `.prt`, `.srf` and `.lin`, `shaderlist.txt`, and nothing out of `pak0.pk3`. Models placed as
`misc_model` are built into the `.bsp`: only their textures are needed. A folder `maps/depot` with `lm_0000.tga` and
so on, if the compiler has made one, does belong in it.

The example files are [maps/depot.arena](maps/depot.arena), [maps/depot.shader](maps/depot.shader),
[maps/depot_cc.tga](maps/depot_cc.tga) and [maps/depot.jpg](maps/depot.jpg). The steps below make them.

> **Tip:** Write all names in small letters, without spaces. On Linux, `Depot.tga` and `depot.tga` are two files, and
> most servers run Linux.

## 2. The area of the command map

The game has to know which part of the world the picture shows. Two keys on `worldspawn` say it:

| Key | Value | Corner |
|---|---|---|
| `mapcoordsmins` | `-1792 1792` | Upper left: smallest X, largest Y |
| `mapcoordsmaxs` | `1792 -1792` | Lower right: largest X, smallest Y |

**Plugins > SunPlug > ET-MapCoordinator** enters them for you: press **Get optimal mapcoords**.

The area must be a *square*, or the tracemap is refused. Compile after changing it, and do not change it later: the
picture and the tracemap would no longer fit.

## 3. The command map

Now a picture of exactly this area, seen from above, north at the top. The compiler draws a plan. Add an entry with one
command in **Build > Customize...** (see [Compiling](../manual/10-compiling.md#change-the-build-menu)):

```
[q3map2] -minimap -size 1024 -samples 4 -border 0 -nokeepaspect -sharpen 0 -autolevel
    -minmax -1792 -1792 0 1792 1792 1000 "[MapFile]"
```

All of it is *one* line. The numbers after `-minmax` are smallest X, Y and Z, then largest X, Y and Z. X and Y are
those of your `mapcoords`. The two Z have to be there, but with `-autolevel` they change nothing.

Compile the map, then run the entry. `depot.tga` appears beside the map, in `etmain/maps`.

The plan is bright where there is much *solid* above one another: walls white, crates grey, the floor dark. Patches,
models, doors and other entities are missing. So it is a drawing aid, not the finished picture.

Then, in a paint program:

1. Put the plan on the lowest layer and paint over it. Give the ground, the inside of buildings and the walls a colour
   each. A *gradient map* does that in one step: that is how the example was made.
2. Draw what is missing: ways, water, bridges.
3. Leave out names and arrows. The game draws the objectives, spawns and players itself, and a grid with letters and
   numbers.
4. Scale it to 512 × 512 and save it as `levelshots/depot_cc.tga`, with 24 bits.

In the round map on the screen only a part is visible, so thin lines disappear. Strong colours and few
details read best.

The shader file says how the picture is drawn, once for the large map and once for the round one. Copy
[depot.shader](maps/depot.shader) to `scripts` and replace `depot` by the name of your map, in four places.

**Maps with several floors** can have a picture for each. `worldspawn` gets `cclayers` `2`, and the upper limit of each
floor: `cclayerceil0` `128`, `cclayerceil1` `1024`. The pictures are then `depot_0_cc.tga` and `depot_1_cc.tga`, each
with two shaders: `levelshots/depot_0_cc_trans`, `levelshots/depot_0_cc_automap` and so on.

## 4. The tracemap

The game makes it. Start the map and open the console:

```
/devmap depot
/developer 1
/generateTracemap
/developer 0
```

It counts up to 100 % three times. Then `depot_tracemap.tga` is in `maps`, but in the folder of the *mod*, not in
`etmain`: for ET: Legacy it is `legacy/maps` in the home path.

The file holds the height of the ground and of the sky at 256 × 256 points. Rain and snow fall between them, and mortar
shells and artillery use them too. It is not a picture to edit: the paint program would destroy the numbers in the first
pixels.

> **Keep in mind:** Make it again when you have changed the ground, the sky or the `mapcoords`.

How to make it rain is in [Rain, snow and grass](../advanced/06-weather.md).

## 5. The loading picture

It is shown while the map loads and in the menus.

1. Start the map, go to a place that shows what the map is about.
2. `/cg_draw2d 0` and `/cg_drawgun 0` remove everything that is in the way. Afterwards set both to `1` again.
3. `/screenshot` saves it in `screenshots`, again in the folder of the mod.
4. Cut out a part with the proportions 4 to 3.
5. Scale that to 512 × 512. It looks too narrow now. The game stretches it to 4 to 3 again.
6. Save it as `levelshots/depot.jpg`.

Those of the original maps are grey, with a white border.

## 6. The arena file

A text file, `scripts/depot.arena`. The menus of the game read it:

```
{
	map			"depot"
	longname		"Depot"
	type			"wolfmp wolfsw"
	timelimit		15
	axisrespawntime		20
	alliedrespawntime	15
	briefing		"The Axis keep secret documents in a desert depot. ..."
}
```

| Key | Meaning |
|---|---|
| `map` | Name of the `.bsp` without ending |
| `longname` | The name that is shown |
| `type` | `wolfmp` for objective and map voting, `wolfsw` for stopwatch, `wolflms` for last man standing |
| `timelimit`, `...respawntime` | Only shown in the menu. What counts is the map script |
| `briefing` | The description. A `*` starts a new line. At most 1023 characters |

Enter `wolflms` only if you have also made `depot_lms.script` and `depot_lms.objdata`. The key `lmsbriefing` holds its
description.

### A campaign of several maps

In a campaign the maps follow each other, and players keep their skills. It is a text file of its own,
`scripts/desertdays.campaign`:

```
{
	name		"Desert Days"
	shortname	"desertdays"
	description	"Two battles in the desert. ..."
	maps		"depot;tank"
	mapTC		374 374
	type		"wolfmp"
}
```

| Key | Meaning |
|---|---|
| `name`, `description` | What the menu shows. A `*` starts a new line |
| `shortname` | The name for the console, without spaces |
| `maps` | The maps in their order, with `;` between them, no spaces. At most 10. Each needs its arena file |
| `mapTC` | Which part of the large map of Europe and Africa the menu shows: its left and upper edge |
| `type` | `wolfmp` |

Two more keys in the *arena* files place a pin for each map on that large map: `mapposition_x` and `mapposition_y`.

To start it, type in the console of the server:

```
/set g_gametype 4
/map depot
/listcampaigns
/campaign desertdays
```

The second line is needed: the game reads the campaign files only when a map starts with game type 4. Without it you get
*Can't find campaign*.

## 7. Compile it for the last time

Use a **(final)** entry of the Build menu, and look at the console: no leak, no missing pictures. See also
[Common mistakes](../guide/07-mistakes.md).

Decide on the name *before* this. Testers get `depot_b1`, then `depot_b2`, and everybody the final one. The name is in
all these files, and in the shader and the arena file inside them.

> **Keep in mind:** Never give out two different files with the same name. Players who have the old one cannot join a
> server with the new one, or have to download it again, and nobody sees why.

## 8. Pack it

Make an empty folder `release` and copy the files into it, in the folders `maps`, `scripts` and `levelshots`. Pack the
*contents* of `release`, not the folder itself.

**Mac and Linux**, in a terminal in the folder `release`:

```
zip -r -X ../depot.pk3 maps scripts levelshots -x "*.DS_Store"
```

Add your other folders, such as `textures` and `sound`. On a Mac, **Compress** in the Finder adds hidden files that
nobody needs.

**Windows**: mark the three folders and pack them with [7-Zip](https://www.7-zip.org) as *zip*. Then rename `depot.zip`
to `depot.pk3`. The Explorer has to show file endings for that.

Look inside: `maps/depot.bsp` must be at the top, not `release/maps/depot.bsp`.

The compiler can pack too, with `-pk3`. It is made for Quake 3: it forgets the script, the texts and the command map,
and packs the textures of the game as well.

## 9. Test it as a stranger

On your computer everything is there, so you do not notice what is missing in the `.pk3`. Therefore start the game with
an empty home path:

1. Make a new folder, for example `ettest`, with a folder `etmain` in it.
2. Copy `depot.pk3` into `etmain`. If `pak0.pk3`, `pak1.pk3` and `pak2.pk3` are in your home path and not in the folder
   of the game, copy these too.
3. Start the game with it. In a terminal on a Mac:

```
"/Applications/ETLegacy/ET Legacy.app/Contents/MacOS/ET Legacy" +set fs_homepath ~/ettest +map depot
```

On Windows and Linux use the program of the game there, with the same words behind it.

Walk through the whole map. What is missing shows as a black pattern with orange lines, as an error in the console or as
silence. `/map` instead of `/devmap` is right here: it is the way in which others play it.

> **Keep in mind:** Take `depot.pk3` out of your own `etmain` before you go on working on the map, or you may see
> the old map in the game instead of your changes.

Then, with a second person: does the command map show both of you in the right place?

## 10. On a server

Put `depot.pk3` into `etmain` of the server and start it with `map depot`. For players without the file:

| Setting | Effect |
|---|---|
| `sv_allowDownload 1` | Players get it from the server |
| `sv_wwwDownload 1` with `sv_wwwBaseURL "https://..."` | They get it from a web server, which is much faster |

The web server needs the same folders: `https://.../etmain/depot.pk3`.

Add a short text file for people: what the map is called, who has made it, whose textures, models and sounds are in
it, and what others may do with it. Pack only things that you may pass on.

## When it does not work

| What you see | What to do |
|---|---|
| Your changes do not show in the game | An old `depot.pk3` is in `etmain` |
| No command map, or a pattern in its place | The name in the shader file and that of the picture differ |
| Command map upside down or shifted | The picture shows another area than `mapcoords`, or north is not at the top |
| *Mapcoords need to be square* | Width and height differ. **Get optimal mapcoords** makes a square |
| *Can only generate a tracemap in developer mode* | `/developer 1` first, and start with `/devmap`, not `/map` |
| *No tracemap found for map* | `depot_tracemap.tga` is not in `maps`, or has another name |
| The map is not in the menu | The arena file is missing, or not in `scripts`, or a `{` or `"` is missing in it |
| Works for you, not for others | Something is only on your computer. Test it as a stranger |

## More

[2Bit's tutorial](http://www.pythononline.co.uk/et/tutorial.htm), lessons 34 to 37, does the same with older
programs. It also shows how to get the crooked white border of the original loading pictures.
