#pragma once

#include "math/aabb.h"

class View;
class ImGuiViewWindow;
struct ImDrawList;

/// follows the entity definitions; before they are loaded
void EntityBrowser_attachClasses();
void EntityBrowser_detachClasses();
/// registers the command and preference
void EntityBrowser_construct();
/// frees the pictures
void EntityBrowser_destroy();
void EntityBrowser_draw();
/// After the item of the view \p window: while an entity is dragged over it, shows where it would go; a drop
/// creates it.
void EntityBrowser_dropTarget( const ImGuiViewWindow& window, ImDrawList& drawList );
/// Origin of an entity with \p bounds that stands on the surface at ( \p x, \p y ) (0..1 from the top left),
/// or 256 units away if there is none.
Vector3 EntityBrowser_originOnSurface( const View& view, float x, float y, const AABB& bounds );
