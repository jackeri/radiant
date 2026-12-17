# Radiant documentation

How to make maps for **ET: Legacy** (and Wolfenstein: Enemy Territory) with the Dear ImGui version of Radiant.

## Tutorials

Do them in order: most continue the map of the one before. Each one comes with its finished map.

1. [A first room](tutorials/01-first-room.md): draw a room, texture it, light it, compile it and walk in it
2. [Two rooms and a door](tutorials/02-two-rooms.md): cut a doorway and make a door that opens
3. [Shaping](tutorials/03-shaping.md): stairs, a ramp, columns, detail and structural brushes
4. [Texturing](tutorials/04-texturing.md): fit, align, copy and replace textures
5. [Curves](tutorials/05-curves.md): a round corner, an arch, a barrel and a cloth
6. [Outdoors](tutorials/06-outdoors.md): sky, sun, sand dunes and invisible walls
7. [Organising a map](tutorials/07-organising.md): layers, groups, linked copies and filters
8. [Finding a leak](tutorials/08-leaks.md): make one, find it, close it
9. [Terrain](tutorials/09-terrain.md): hills, a painted road, rocks by slope, a cellar with a floor of dirt

## Game elements

What a map for ET: Legacy is made of. Pages 1 to 5 belong to one example map where you can try everything, pages 6 and 7
are small complete maps. Page 8 packs one for others.

1. [Things that break](game/01-breakable.md): a window, crates, a gate that needs dynamite
2. [Ladders and water](game/02-ladder-water.md)
3. [Models and sounds](game/03-models-sounds.md): trees, barrels, barbed wire, sounds of the surroundings
4. [Teams](game/04-teams.md): spawns, doors for one team, cabinets, a machine gun
5. [Constructions](game/05-constructions.md): a ramp, a machine gun nest, a command post, a wall in stages
6. [A small objective map](game/06-objective-map.md): flag, gate, documents, the end, limbo menu, voices
7. [A tank](game/07-tank.md): repair it, escort it, stop it with a barrier
8. [Release a map](game/08-release.md): command map, tracemap, loading picture, campaign, the finished `.pk3`

## Advanced techniques

Each page has an example map with everything it needs.

1. [Ground and rocks](advanced/01-ground.md): sand that turns into rock, a track, a rock wall, smooth edges
2. [Machines](advanced/02-machines.md): a lift, a door in two halves, a code lock, a lamp that changes
3. [Fog](advanced/03-fog.md): over the whole map, in a pit, and painted on the walls
4. [Several skies](advanced/04-skies.md): day and night in one map
5. [Letters from Blender](advanced/05-letters.md): a name on a wall
6. [Rain, snow and grass](advanced/06-weather.md): weather that stops under a roof, a meadow with tufts

## Mapping guide

What to know about maps for this game, whichever editor you use.

- [Sizes and limits](guide/01-sizes.md): the player, doors, stairs, falls, what the game can hold
- [Structure](guide/02-structure.md): detail, caulk, hints, area portals, invisible brushes
- [Lighting](guide/03-lighting.md): how far lights reach, sun, sharper shadows, dark places
- [Shaders](guide/04-shaders.md): your own textures, a grating, a lamp, moving water
- [Map scripts](guide/05-scripting.md): a gate with a button, events, actions, finding mistakes
- [Performance](guide/06-performance.md): measure and improve
- [Common mistakes](guide/07-mistakes.md): what you see and what to do

## Editor manual

- [Setup](manual/01-setup.md): paths, opening maps, safety copies
- [The window](manual/02-window.md): layouts, panels, command palette, toolbars
- [The views](manual/03-views.md): camera, 2D views, grid
- [Selecting and moving](manual/04-selecting.md)
- [Brushes](manual/05-brushes.md): draw, cut, shapes, sweep, combine, detail, caulk
- [Textures](manual/06-textures.md): browser, copy and paste, surface inspector, UV editor
- [Patches](manual/07-patches.md): curves
- [Entities](manual/08-entities.md): create, keys, connect, find, models
- [Organising a map](manual/09-organising.md): filters, groups, linked copies, layers, regions
- [Compiling](manual/10-compiling.md): Build menu, leaks, problems
- [Preferences](manual/11-preferences.md): every setting
- [Plugins](manual/12-plugins.md)
- [Troubleshooting](manual/13-troubleshooting.md)
- [Commands and shortcuts](manual/commands.md): the complete list

## Reference

- [Shader keywords](reference/01-shader-keywords.md): what the game and the editor read
- [Compiler keywords](reference/02-compiler-keywords.md): every `q3map_` word
- [Surface parameters](reference/03-surface-parameters.md): water, ladders, footsteps
- [Entity keys](reference/04-entity-keys.md): what the compiler reads
- [Compiler options](reference/05-compiler-options.md): BSP, vis and light
- [Compiler tools](reference/06-compiler-tools.md): pack, convert, change finished maps
- [Mouse controls](reference/07-mouse.md)
- [What changed since GtkRadiant](reference/08-differences.md)
- [Script commands](reference/09-script-commands.md): every event and action of a map script
- [Entities](reference/11-entities.md): the less common ones, what each is for
- [Glossary](reference/10-glossary.md): the words of mapping in one line each

## Tutorials on other sites

They were written for GtkRadiant, so menus and keys differ, but the game and the techniques are the same.

- [2Bit's ET mapping tutorial](http://www.pythononline.co.uk/et/tutorial.htm): from the first brush to a complete
  objective map, with scripts, command posts, constructions and a tank
- [Simon O'Callaghan's articles](https://www.simonoc.com/pages/articles.html): terrain, texture blending, rock walls,
  phong shading, scripted doors and lifts
- [ETJump's tutorials](https://etjump.com/tutorials/): sizes and limits, fog, several skyboxes, letters from Blender

## Keys in this documentation

Keys are written as on Windows and Linux. On a Mac, **Ctrl** is **Cmd** and **Alt** is **Option**. The one exception is
**Ctrl+Tab**, which is the real Ctrl key on a Mac too. The menus always show the keys of your computer.
