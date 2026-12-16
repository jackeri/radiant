# Compiler options

Every option of the three steps that make a map. What the steps are, and how to change the entries of the **Build**
menu, is in [Compiling](../manual/10-compiling.md). What else the compiler can do is in [Compiler
tools](06-compiler-tools.md).

In the tables, `<n>` is a number.

## Lines that work

`[q3map2]` and `[MapFile]` are filled in by the editor.

**To look at the rooms**, in seconds:

```
[q3map2] -meta -mv 1024 -mi 6144 "[MapFile]"
[q3map2] -vis -fast "[MapFile]"
[q3map2] -light -faster -external -lightmapsize 256 "[MapFile]"
```

**While you work on the light:**

```
[q3map2] -meta -mv 1024 -mi 6144 "[MapFile]"
[q3map2] -vis -saveprt "[MapFile]"
[q3map2] -light -fast -samples 2 -external -lightmapsize 256 "[MapFile]"
```

**For the release:**

```
[q3map2] -meta -patchmeta -mv 1024 -mi 6144 "[MapFile]"
[q3map2] -vis -saveprt "[MapFile]"
[q3map2] -light -fast -samples 3 -bounce 4 -dirty -patchshadows -external -lightmapsize 256 "[MapFile]"
```

`-fast` is fine for the release in the *light* step, as it leaves out only light too faint to see. In the *vis* step
it is for tests only.

> **Keep in mind:** With `-external` the light is in files: pack the folder `maps/<your map>` and
> `scripts/q3map2_<your map>.shader`, if there are any, with the map. See [Release a map](../game/08-release.md).

## For every step

The variable `[q3map2]` has the first three in it already.

| Option | What it does |
|---|---|
| `-game <name>` | The game: `et`. The other names are [here](06-compiler-tools.md#other-games) |
| `-fs_basepath <folder>` | The folder that contains `etmain`. May be given several times |
| `-fs_game <folder>` | Also the files of a mod, such as `legacy` |
| `-fs_basegame <folder>` | Another name for `etmain` |
| `-fs_homepath <folder>` | Your own folder of the game |
| `-fs_home <folder>`, `-fs_homebase <folder>` | The same in two parts, on Linux |
| `-fs_pakpath <folder>` | One more folder with files |
| `-fs_forbiddenpath <name>` | Leaves out files and folders with this name, such as `pak?.pk3` |
| `-threads <n>` | How many processor cores. All if not given |
| `-v` | Tells more |
| `-connect <address>` | Sends messages to the editor. It does this itself |
| `-subdivisions <n>` | 2 makes all patches twice as fine |
| `-maxmapdrawsurfs <n>` | Room for more surfaces, if the compiler says `MAX_MAP_DRAW_SURFS`. 131072 if not given |
| `-force` | Reads damaged or unknown maps. May crash |

## BSP

Builds the world. Writes `.bsp`, `.srf` with notes for the light step, and `.prt` for vis. `-bsp` itself is not needed:
it is what the compiler does without another step.

### Usual

| Option | What it does |
|---|---|
| `-meta` | Joins faces with the same texture. Always use it: the map is drawn faster and lit better |
| `-patchmeta` | Turns patches into triangles, so they join too. They stay equally fine at a distance |
| `-samplesize <n>` | One dot of light for this many units. 16 if not given; 8 makes shadows finer, the files four times larger |
| `-minsamplesize <n>` | Never finer than this, whatever shaders and entities say |
| `-mv <n>` | Corners in one surface. ET takes up to 1024 |
| `-mi <n>` | Three for each triangle. ET takes up to 6144 |
| `-leaktest` | Stops at a leak |
| `-onlyents` | Changes only the entities in a finished `.bsp`. Fast, after you changed a key or moved a spawn point. Not for lights or brushes |
| `-flares`, `-noflares` | With or without glow on lamps |
| `-custinfoparms` | Reads [your own surface parameters](03-surface-parameters.md#your-own) |

### Seldom

| Option | What it does |
|---|---|
| `-altsplit` | Divides the map in another way, which may be drawn faster |
| `-deep` | Lets detail brushes divide the map too, last of all |
| `-maxarea` | Another way to cut faces: larger triangles |
| `-snap <n>` | Puts the hidden bevels of brushes on this grid |
| `-np <degrees>` | Smooth light over all edges flatter than this, in the whole map |
| `-clipdepth <n>` | How thick automatic clips of models are. 2 if not given |
| `-celshader <shader>` | Outlines as in a cartoon |
| `-flat` | All faces in one brightness. For `-celshader` |
| `-globalflag <parameter>` | Gives every surface this parameter. May be given several times |
| `-keeplights`, `-keepmodels` | Leaves `light` and `misc_model` entities in the map |
| `-metagoodscore <n>`, `-metaadequatescore <n>` | How choosy `-meta` is when it joins triangles |
| `-ne <n>`, `-de <n>` | How exact directions and distances are. Leave them |
| `-nobrushsnap` | Does not round corners |
| `-notjunc` | Leaves cracks between faces. Do not use it |
| `-nosubdivide` | Ignores `q3map_tessSize`: water does not move any more |
| `-skyfix` | For a fault of old graphics cards |
| `-rename`, `-noob` | For other games |
| `-tempname <file>` | Reads the map from this file. For programs |
| `-autocaulk` | Only finds faces that nobody sees. The editor uses it |

### To find a fault

| Option | What it does |
|---|---|
| `-nodetail` | Without detail brushes. Is there still a leak, or slow vis? |
| `-fulldetail` | Detail brushes count as structural |
| `-nocurves`, `-nofog`, `-nowater`, `-nohint` | Without patches, fog, liquids or hint brushes |
| `-debugportals` | Shows in the game where the map is divided |
| `-debugsurfaces` | Each surface in its own colour |
| `-debugclip` | Shows automatic clips of models |
| `-debuginset` | Shrinks triangles, so you see them |
| `-fakemap` | Writes `fakemap.map` with the brushes as the compiler sees them |
| `-verboseentities` | With `-v`: tells more about entities only |

## Vis

Finds out which parts can be seen from which. `-vis` starts this step. Without options the result is best.

| Option | What it does |
|---|---|
| `-fast` | Very fast, and bad: the game draws far too much |
| `-saveprt` | Keeps the `.prt` file, so that vis can run again, and the editor can show it |
| `-fastthreads` | Faster with many cores. The result can differ a little each time |
| `-mergeportals` | Joins small passages. Often much faster, seldom worse |
| `-merge` | Joins more of them. Faster, but cruder |
| `-hint` | Joins all except those of hint brushes |
| `-nopassage`, `-passageOnly` | Only one of the two ways to compute it |
| `-nosort` | Does not begin with the simple parts. Usually slower |
| `-v -v` | Tells about every part |

If vis takes hours, options are not the answer. Make small things detail: see
[Performance](../guide/06-performance.md).

## Light

Computes light and shadow. `-light` starts this step.

### Quality

| Option | What it does |
|---|---|
| `-fast` | Leaves out light too faint to see. Use it always |
| `-faster` | Faster, but lamps reach less far. To try things |
| `-samples <n>` | Computes the edges of shadows more finely. 2 or 3 is enough |
| `-super <n>` (`-supersample`) | Computes *everything* more finely. 2 takes four times as long |
| `-samplessearchboxsize <n>` | How far from an edge `-samples` still looks, 1 to 4 |
| `-randomsamples` | Samples at random places. Takes away steps, may look grainy |
| `-filter` | Blurs a little. Good with coarse shadows |
| `-patchshadows` | Patches throw shadows. Without it, they do not |
| `-shade`, `-shadeangle <degrees>` | Smooth light over edges. Better in the shader, with `q3map_shadeAngle` |
| `-samplescale <n>` | 2 makes all shadows coarser, without a new BSP step |
| `-samplesize <n>`, `-minsamplesize <n>` | Set these in the BSP step instead |
| `-dark` | Darkens the seams between lightmaps |
| `-trisoup` | Light only at corners, for all brush faces |

![Sample size 32, 16 and 4](../images/ref-samplesize.png)

*Sample size 32, 16 and 4.*

### Light thrown back, dark corners

| Option | What it does |
|---|---|
| `-bounce <n>` | Surfaces throw light back, so often. 1 or 2 gives most of it; each takes as long as the first |
| `-bouncescale <n>` | How much of it |
| `-bouncecolorratio <0 to 1>` | How much it takes on the colour of the texture |
| `-bouncegrid` | It also lights players and models |
| `-fastbounce` | `-fast` only for this part |
| `-nobouncestore` | Writes the file once at the end, not after each time |
| `-dirty` | Darkens corners and places under things |
| `-dirtdepth <n>` | How far it looks for something near. 128 if not given |
| `-dirtscale <n>` | How dark. 1 if not given |
| `-dirtgain <n>` | More than 1: only close to the corner |
| `-dirtmode 0`, `-dirtmode 1` | In fixed directions, or in random ones |
| `-floodlight` | Light by how open a place is. Looks fair without any lamp |
| `-lowquality` | Less exact floodlight |
| `-backsplash <factor> <units>` | The light behind lamps, see `q3map_backSplash` |

![Direct light, with -bounce 2, with -dirty](../images/ref-bounce.png)

*Direct light, with `-bounce` 2, with `-dirty`.*

### Brightness

| Option | What it does |
|---|---|
| `-brightness <n>` | 1.2 makes the whole map a fifth brighter |
| `-gamma <n>` | More than 1 makes dark places brighter, bright ones hardly |
| `-compensate <n>` | Divides all light by this, at the end |
| `-exposure <n>` | Very bright places keep their colour, and do not turn white. Try 200 |
| `-contrast <n>` | -255 to 255, 0 is as it was |
| `-saturation <n>` | 0 is grey, 1 as it was, more is colourful |
| `-scale <n>` | All sources of light |
| `-pointscale <n>` (`-point`) | All `light` entities |
| `-spotscale <n>` (`-spot`), `-sphericalscale <n>` (`-spherical`) | Only spotlights, or only the others |
| `-areascale <n>` (`-area`) | Light from shaders with `q3map_surfaceLight` |
| `-skyscale <n>` (`-sky`) | Sun and sky |
| `-vertexscale <n>` | Light at corners |
| `-gridscale <n>` | Light on players and models |
| `-gridambientscale <n>` | Only the part of it that comes from all sides |
| `-griddirectionality <n>`, `-gridambientdirectionality <n>` | How much it comes from one side. 1 and 0 if not given |
| `-extradist <n>` | Takes away bright spots next to lamps, as `_extradist` |
| `-wolf`, `-q3` | How light fades: evenly, as usual in ET, or as in Quake III |
| `-lightanglehl 1`, `-lightanglehl 0` | Softer shading of round things, on or off |
| `-onesky` | All suns shine from every sky. As it was before |

### Colours as in photographs

`-sRGB` computes with light as in nature, where twice the number is not twice as bright. The three parts can be
switched one by one: `-sRGBtex` for pictures, `-sRGBcolor` for colours in shaders and lamps, `-sRGBlight` for the
result. `-nosRGB`, `-nosRGBtex`, `-nosRGBcolor` and `-nosRGBlight` switch them off. ET is made without.

The options for pictures and colours are also in the BSP step. Give both steps the same.

### Files

| Option | What it does |
|---|---|
| `-lightmapsize <n>` | The size of the light pictures: 128, 256, 512, 1024. More than 128 are written as files |
| `-external` | Files also for 128 |
| `-lightmapdir <folder>` | Where they go. The folder `maps/<your map>` if not given |
| `-extlmhacksize <n>` | Large ones for games that cannot do this by themselves |
| `-rawlightmapsizelimit <n>` | No surface gets more dots than this |
| `-fill` | Fills empty parts, so that the files pack better |
| `-nocollapse` | Keeps equal ones twice |
| `-nolightmapsearch`, `-lightmapsearchpower <n>`, `-lightmapsearchblocksize <n>`, `-slowallocate` | How they are put together |
| `-nostyle` (`-nostyles`), `-style` (`-styles`) | Without or with flickering light |
| `-export` | Also writes the light as pictures, see [Compiler tools](06-compiler-tools.md#light-as-pictures) |
| `-deluxe` (`-deluxemap`) | Also writes where light comes from. For games that can use it |
| `-deluxefiles` | The same in files of its own |
| `-deluxemode 0`, `-deluxemode 1` | Two ways to write it |
| `-nodeluxe` (`-nodeluxemap`) | Without it |
| `-custinfoparms` | As in the BSP step |

### Speed

| Option | What it does |
|---|---|
| `-gpu` | Uses the graphics card. The editor adds it, if **Light on the GPU** is on |
| `-cpuformfactor` | With `-gpu`: leaves one part to the processor, which is a little more exact |
| `-exacttrace` | Exactly like the original compiler, and slower |
| `-fastgrid`, `-cheapgrid` | Less exact light for players and models |
| `-cheap` | Stops at white for light at corners |
| `-approx <n>` | Light only at corners, where this looks the same up to `<n>` steps |
| `-thresh <n>` | When faces are cut for light at corners |
| `-nofastpoint` | Slower way for lamps |
| `-lomem` | Less memory, more time |

`-gpu`, `-cpuformfactor`, `-exacttrace`, `-deluxefiles` and `-fastthreads` are only in the compiler that comes with this
editor. Others say that they do not know them.

### To find a fault

| Option | What it does |
|---|---|
| `-bounceonly`, `-sunonly` | Only the light thrown back, or only the sun |
| `-notrace` | No shadows |
| `-nosurf` | Shadows only from the shape of the world |
| `-nogrid` | Players and models fully bright |
| `-nolm` | No lightmaps |
| `-novertex` | No light at corners. With a number from 0 to 1: the same everywhere |
| `-border` | Red lines around lightmaps |
| `-fillpink` | Empty parts in pink |
| `-debugsamplesize` | Names every surface that is too large for its light |
| `-debugsurfaces` (`-debugsurface`), `-debugaxis`, `-debugcluster`, `-debugorigin` | Colours by surface, side, part of the map, place |
| `-debugnormals`, `-normalmap` | Colours by direction |
| `-debugdeluxe` | Shows where light comes from |
| `-debug` | Colours by how each dot was found |
| `-dirtdebug` (`-debugdirt`) | Shows only the darkening of `-dirty` |
| `-dump` | Writes the light thrown back as `.map` files |
| `-trianglecheck`, `-extravisnudge` | Do not work |
| `-cpma` | For another game |
