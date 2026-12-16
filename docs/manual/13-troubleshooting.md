# Troubleshooting

The messages of the editor are in the **Console** (**O**) and, for the last start, in `radiant.log` in the [settings
folder](01-setup.md#settings-folder).

## Editor

| What you see | What to do |
|---|---|
| Hardly any textures | The editor does not find the game's `pak0.pk3`. Check **Engine Path** and **Home Path**. |
| Caulk and clip have no picture | Add the `ETPack` folder as an **Extra Resource Path**. |
| *Shader not found* or *Shader image missing* | The file for this texture is in none of the paths. **View > Problems** lists them. |
| Something is missing in the views | A filter, a hidden layer, a region or hidden objects. Try **Reset filters**, **Shift+H** and **View > Region > Off**. |
| Nothing can be selected | A group may be open: press **Esc** twice. Or a tool is on: press **Q**. |
| A window is gone | Open it from the View menu. **View > Layout > Default** puts everything back. |
| Windows arranged badly, even after that | Quit and delete `imgui.ini` in the settings folder. |
| A key does nothing | A text field has the keyboard: click in a view. Or the key was changed: look in **Edit > Shortcuts...** |
| Objects move in wrong steps | Look at the grid in the status bar and press **5** for 16. |
| Slow in a big map | Filter details and models, use **Ctrl+\**, lower **MSAA** in the camera preferences. |

## Brushes and patches

| What you see | What to do |
|---|---|
| A brush disappears when points are dragged | The points would give no solid shape. **Ctrl+Z**. |
| A patch cannot be seen | You see its back: **Ctrl+I**. |
| The texture slides when a brush is moved | Switch on **Texture Lock** (**Shift+T**). |
| A clicked texture goes onto everything | The whole brush was selected. Use **Ctrl+click** for one face. |

## Compiling and playing

| What you see | What to do |
|---|---|
| **There is no map compiler** | Set it in **Preferences > Settings > Build**. |
| **Map leaked** | Follow the red line, see [Leaks](10-compiling.md#leaks). |
| The map is one bright colour, no shadows | There is no light entity, or the *light* step did not run. |
| The map is black | There are lights, but none reaches the place. Add one. |
| The game does not find the map | Save it in `etmain/maps` of the home path and compile again. The console of the editor warns about this. |
| Missing textures in the game only | Your own textures or shaders have to be in `etmain` of the home path as well. |
| *vis* takes very long | Too much is structural. Make details of it with **Alt+D**. |

## Restore a map

1. After a crash, accept the copy that the editor offers.
2. Open `mymap.autosave.map` beside the map.
3. Look in the `snapshots` folder, if you had switched snapshots on.

Then use **File > Save as...** to give it its name back.

## Report a mistake in the editor

Write down what you did, step by step, and add `radiant.log` and the map, as small as possible. Remember that the log
contains the paths of your computer.
