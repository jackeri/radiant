# Compiler tools

The compiler, *q3map2*, does more than make maps. These tools run in a terminal or in an entry of the
**Build** menu, see [Change the build menu](../manual/10-compiling.md#change-the-build-menu).

In a terminal, go to the folder of the compiler and give it the game:

```
./q3map2.arm64 -game et -fs_basepath "/games/ET" -info "/games/ET/etmain/maps/mymap.bsp"
```

On Windows it is `q3map2.exe`. The options in [For every step](05-compiler-options.md#for-every-step) work here too.
`-help` lists all, `-help -light` those of one step or tool.

> **Keep in mind:** Work on a copy. `-scale`, `-shift` and `-mergebsp` write a new file, but `-import` and
> `-onlyents` change the map itself.

| Task | Tool |
|---|---|
| Pack a map to give it away | [`-pk3`](#pack-a-map), [`-repack`](#pack-several-maps) |
| Get a `.map` back from a `.bsp` | [`-convert`](#from-a-finished-map-back-to-a-map) |
| Make a model from brushes | [`-convert`](#make-a-model-from-brushes) |
| Change entities without compiling | [`-exportents`](#change-only-the-entities) |
| Paint over the light | [`-export`, `-import`](#light-as-pictures) |
| A picture of the map from above | [`-minimap`](#picture-from-above) |
| Facts about a map | [`-info`](#facts) |
| Larger, smaller, moved, joined | [`-scale`, `-shift`, `-mergebsp`](#larger-moved-joined) |

## Pack a map

> **Keep in mind:** This is made for Quake III. For ET, pack by hand: [Release a map](../game/08-release.md) shows how.
> The tool forgets the script, the texts and the command map, misses textures with `implicitMap` and its relatives, and
> packs textures of the game too. But its list helps to find out what your map needs.

`-pk3 mymap.bsp` finds textures, shaders, models and sounds of the map. The console lists them with `++`, and what is
missing with `~fail`. It writes `mymap_autopacked.pk3` into the folder that contains `etmain`. If something is
missing, the name is `mymap_FAILEDpack.pk3`.

| Option | What it does |
|---|---|
| `-complevel <n>` | 0 does not compress, 9 the most. 10 is smaller still, but not every program can read it |
| `-png` | Also takes `.png` pictures, before others |
| `-dbg` | Lists all it has found |

What belongs to the game, and stays out, is read from a file beside the compiler: `quake3.exclude` for Quake III. There
is none for ET. You can write `et.exclude` in the same way.

### Pack several maps

`-repack first.bsp second.bsp` makes one `.pk3` for several maps. It writes a new shader file with only the shaders that
they use: `mymap_repacked.pk3`. Instead of the maps you can give a `.txt` file with their names. Files named in
`repack.exclude` are left out.

It has the options of `-pk3`, and `-analyze`, which only lists what the maps use.

## From a finished map back to a map

```
-convert -format map mymap.bsp
```

writes `mymap_converted.map`: to learn from a map, or if you have lost your own file. Ask before you use the work of
others.

You do not get the same file back. Lights, models, groups and hint brushes are gone, and textures on faces that nobody
sees. This compiler finds some of it again:

| Option | What it does |
|---|---|
| `-format <name>` | `map`, or `map_bp` and `map_220` for the other map formats |
| `-recovermodels` | Finds models again, if you have their files |
| `-estimatelights` | Guesses lamps from the light in the map |
| `-fast` | Does not work out how textures lie |
| `-modelclip` | Also the automatic clips of models |
| `-wtf` | Marks faces whose texture it could not find out with `common/WTF` |
| `-cppcompat` | Like the original compiler, without the improvements of this one |
| `-readbsp`, `-readmap` | What the file is, if the name does not tell |

### Make a model from brushes

```
-convert -readmap -format ase mything.map
```

Save the brushes as a map of their own, around the origin. `-format obj` makes the other common kind.

| Option | What it does |
|---|---|
| `-shadersasbitmap` | Writes the names of the shaders so that `misc_model` finds them. Use it for models that go back into a map |
| `-meta`, `-patchmeta` | Joins faces, includes patches |
| `-lightmapsastexcoord` | Light instead of textures |
| `-deluxemapsastexcoord` | Directions of light instead of textures |
| `-ne <n>`, `-de <n>` | How exact, as in the BSP step |

`-format` can also be the name of a game: it changes a `.bsp` into that of another game, as far as they are alike.

## Change only the entities

`-exportents mymap.bsp` writes all entities into the text file `mymap.ent`.

In your own map, change the entity in the editor and compile with `-onlyents`. That takes a second and keeps the light.

`-fixaas mymap.bsp` then makes the `.aas` file fit again, for games whose bots use one. ET: Legacy does not.

## Light as pictures

| Step | What it does |
|---|---|
| `-export mymap.bsp` | Writes the light into the folder `mymap`, as `lightmap_0000.tga` and so on |
| `-import mymap.bsp` | Reads them back, after you painted over them |

Only for light that is in the map itself. With `-external` the files are there already.

## Picture from above

`-minimap mymap.bsp` draws the map from above: high places bright, low ones dark. ET does not use it as it is, but it is
a good start for the picture of the command map, see [Release a map](../game/08-release.md#3-the-command-map). The
picture is `mymap.tga`, beside the map.

| Option | What it does |
|---|---|
| `-o <file>` | Where to write it |
| `-size <n>` | Width and height. 512 if not given |
| `-minmax <6 numbers>` | Which part: the lowest x, y and z, then the highest. Take those of `mapcoordsmins` and `mapcoordsmaxs` |
| `-border <n>` | Empty border, as a part of the size. For ET there is none |
| `-samples <n>`, `-random <n>` | Smoother edges, in fixed or random places |
| `-sharpen <n>` | Sharper |
| `-boost <n>` | More contrast in dark parts |
| `-brightness <n>`, `-contrast <n>` | As they say |
| `-autolevel`, `-noautolevel` | Chooses these two by itself, or not |
| `-keepaspect`, `-nokeepaspect` | Keeps the proportions, or fills the square |
| `-gray`, `-black`, `-white` | White on black; black on nothing; white on nothing |

## Larger, moved, joined

| Tool | What it does |
|---|---|
| `-scale 2 mymap.bsp` | Makes a finished map twice as large: `mymap_s.bsp`. Also with three numbers. `-tex` leaves the textures as large as they were, `-spawn_ref <n>` lifts spawn points |
| `-shift 0 0 128 mymap.bsp` | Moves it: `mymap_sh.bsp` |
| `-mergebsp main.bsp other.bsp` | Puts the entities of the second map into the first: `main_merged.bsp` |
| `-mergebsp -world main.bsp other.bsp` | Also its brushes, as detail |
| `-mergebsp -fixnames main.bsp other.bsp` | Changes names that both have |

If you have the `.map`, do this in the editor.

## Facts

| Tool | What it does |
|---|---|
| `-info mymap.bsp` | How many brushes, surfaces, entities and so on. Several maps at once are possible |
| `-json -unpack mymap.bsp` | Writes the whole map as text files, to look at or change |
| `-json -pack mymap.bsp` | Makes a map of them again |
| `-analyze mymap.bsp` | Guesses what is in a file of an unknown kind. `-lumpswap` reads its numbers the other way round |

With `-json -pack`, `-useflagnames` finds the numbers of surface parameters by their names, for another game, and
`-skipflags` leaves out names that it does not know.

## Directions of light for a finished map

`-adddeluxe mymap.bsp` works out where light comes from, for a map of which you only have the `.bsp`. It writes
`mymap_deluxe.pk3` and leaves the map as it is. `-keep` keeps the files it made on the way. It is for games that can use
them; ET: Legacy does not yet.

## Other games

`-game` takes these names. It decides about the kind of file, the surface parameters and how light fades.

| Name | Game |
|---|---|
| `et` | Wolfenstein: Enemy Territory, ET: Legacy |
| `etut` | Urban Terror, the version made from ET |
| `wolf` | Return to Castle Wolfenstein |
| `quake3` | Quake III Arena, OpenArena (with `-fs_basegame baseoa`) |
| `quakelive` | Quake Live |
| `nexuiz`, `xonotic` | Nexuiz, Xonotic |
| `tremulous`, `unvanquished` | Tremulous, Unvanquished |
| `qfusion` | Warsow, Warfork |
| `darkplaces`, `tenebrae` | Quake with these engines |
| `ef` | Star Trek: Elite Force |
| `jk2`, `ja` | Jedi Outcast, Jedi Academy |
| `sof2` | Soldier of Fortune II |
| `dq`, `prophecy`, `reaction` | Dark Quest, Prophecy, Reaction |
