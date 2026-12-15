#pragma once

/// The shapes to drag out in the views (drawshape.h): a window to choose one and set it up.

/// registers the commands "ToggleShapes" and "DrawShape..." and the preferences
void Shapes_construct();
void Shapes_draw();
/// what a drag in the views makes: "new brush", "new stairs"...
const char* Shapes_newText();
