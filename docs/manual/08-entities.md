# Entities

Everything that is not just a wall is an *entity*: lights, player starts, doors, triggers, models. An entity has
*keys* with values, such as `light` `300`. The map's walls belong to the entity `worldspawn`, whose keys count for the
whole map.

There are two kinds. **Point entities** are placed at a spot: lights, starts, items. **Brush entities** are made from
brushes: doors, triggers.

## Create

**A point entity:** right-click in a 2D view with nothing selected and choose its class, or drag it from the entity
browser.

**A brush entity:** select the brushes, right-click in a 2D view and choose the class, for example **func >
func_door**. Brushes for triggers get the trigger texture by themselves.

In the camera, double-click the right button for the same menu.

| In the menu | Effect |
|---|---|
| Click | Create the entity |
| Right-click | Turn the selected entities into this class |
| **Ctrl+click** | Create it and leave the menu open |
| Click `worldspawn` | Turn the selected brushes back into normal walls |

### Entity browser

**View > Entity Browser** shows the point entities as pictures. Drag one into a view: in the camera it stands on the
surface under the pointer. A double click puts it in the middle of the camera view.

![The entity browser](../images/m-entitybrowser.png)

The pictures are simple stand-ins, not the models of the game.

## Entity inspector

**N** shows the selected entity.

![The entity inspector with a light](../images/m-inspector.png)

- **Class**: double-click another class to change it.
- **Description**: what the class does and which keys it knows.
- The check boxes are its *spawnflags*, switches for this class.
- **Keys**: what is set. Click a key to edit it, **Del** removes it. To add one, type it in **Key**, press **Enter**,
  type the value and press **Enter** again.
- **Attributes**: a suitable field for every key of the class: a colour, an angle, a list of models or sounds. Drag
  the name of a number to change it.

With several entities selected, a change goes to all of them.

Press **K** to choose the colour of a light.

## Connect

A button opens a door because its `target` has the same name as the door's `targetname`. To connect two entities:

1. Select the one that acts, the button or trigger.
2. Add the one that reacts with **Shift+click**.
3. Press **Ctrl+K**.

A line with an arrow shows the connection. The name is made up by the editor; you can change it in both places.

The buttons **<-**, **<->** and **->** in the inspector select the entities on the other end.

## Add brushes later

Select the brushes, then the entity, and press **Ctrl+M**: the brushes now belong to it.

## Find entities

**Shift+L** is the **entity list**, with every entity and its brushes. A click selects one; **AutoFocus on Selection**
also shows it in the views.

**Edit > Search Entities...** finds entities by what you remember. Type in the top field: a part of a name, a value or
a number. Typing mistakes are forgiven.

![Searching for a door](../images/m-search.png)

The rows below are exact conditions, such as *light is more than 500*. An entity has to meet all of them. Click a
result to go to it, or **Select all**.

## Models

**/** opens the **model browser** with the models of the game. **Double-click** a model to place it in front of the
camera. Drag a picture to turn it, scroll to move through the list.

To change the model of an existing `misc_model`, select it and click another model once. The button beside its `model`
key in the inspector does the same. After you changed a model file, choose **Misc > Refresh models**.
