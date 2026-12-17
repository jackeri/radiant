# Glossary

| Word | Means |
|---|---|
| Alpha | A number from 0 to 1 beside the colour: how solid something is, or how two textures of the ground mix |
| Area portal | A brush in a door or window. While it is closed, the game does not draw what lies behind |
| Brush | A solid block with flat sides. Walls and floors are made of them |
| `.bsp` | The compiled map. The game reads this, not the `.map` |
| Caulk | A texture that is not drawn. For sides nobody sees |
| Clip | An invisible brush that stops players, but not shots |
| Cluster, leaf | Pieces into which the compiler divides the space of a map |
| Command map | The map of the battlefield that players open in the game |
| Console | The window in the game for commands. Also the panel of the editor with messages |
| Detail | A brush that does not divide the space of the map. For everything small. The opposite is *structural* |
| Entity | Everything with a function: lights, doors, spawns, sounds |
| Foliage | Grass that the compiler plants on a surface |
| Func group | Several brushes held together in the editor. In the game they are part of the world |
| Gamepack | The files that tell the editor about a game: its entities, its textures, its compiler |
| Grid | The raster on which points move in the editor |
| Hint | A brush that tells the compiler where to divide the space |
| Home path | The folder where the game and the editor keep *your* files |
| Key, value | A setting of an entity: `light` is the key, `300` the value |
| Leak | A hole through which the inside of the map is connected with the empty space around it |
| Lightmap | The light of the map as pictures, made by the light step |
| Limbo menu | The menu with teams, classes and objectives |
| `.map` | The map as you edit it: a text file |
| Objdata | The text file with the descriptions of the objectives |
| Origin | The point that counts as the place of an entity. Doors turn around it |
| Patch | A curved surface with points that pull it |
| `.pk3` | A `.zip` with another ending. Maps are given away in it |
| Portal | The opening between two leaves. What can be seen is calculated through them |
| PVS | What the game draws from a place, as calculated in the vis step |
| Shader | A text that says how a surface looks and behaves: shine, move, burn, sound like wood |
| Skybox | The six pictures of the sky far away |
| Spawnflag | A setting of an entity that is on or off |
| Structural | A brush that closes the map and divides its space |
| `targetname`, `target` | The name of an entity, and whom another one calls |
| Texture | The picture on a surface |
| Tracemap | A picture with the heights of the ground and sky. For rain and artillery |
| Trigger | A brush that nobody sees. Something happens when a player touches it |
| Unit | The measure of the editor. A player is 72 units high |
| Vis | The step of compiling that finds out what can be seen from where |
| Worldspawn | The entity that is the map itself. It holds all brushes that belong to no other |
