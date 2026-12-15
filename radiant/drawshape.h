#pragma once

#include "math/aabb.h"

#include <vector>

/// What a drag in the views makes: a box, or a shape of several brushes fitted into the same bounds.

namespace scene
{
class Node;
}

enum class EDrawShape
{
	Box,
	Stairs,
	Arch,
	Cylinder,
	HollowCylinder,
};
constexpr int c_drawShapeCount = 5;

struct DrawShapeSettings
{
	EDrawShape shape = EDrawShape::Box;
	int stepHeight = 8;
	int archSides = 8;          ///< of the half circle
	int archThickness = 16;
	bool archFilled = false;    ///< a block with an arched opening
	int cylinderSides = 16;
	int wallThickness = 16;     ///< of the hollow cylinder
	int directions[c_drawShapeCount]{}; ///< 0: from the drag. Stairs climb to +X, -X, +Y, -Y; an arch spans X, Y; a cylinder's axis is X, Y, Z
};
extern DrawShapeSettings g_drawShape;

struct ShapeDrag
{
	AABB bounds;
	Vector3 drag;      ///< from the first point to the pointer
	int viewAxis = -1; ///< a 2D view's axis of depth; -1: the 3D view
};

typedef std::vector<scene::Node*> ShapeNodes;

/// makes \p nodes (empty at the start of a drag) the selected brushes of the shape
void DrawShape_update( ShapeNodes& nodes, const ShapeDrag& drag );
/// the height the shape gets in the 3D view until it is changed; 0: one grid unit, as a box
float DrawShape_height( const Vector3& drag );

/// whether exactly the last shape drawn is selected, unchanged, and is of the kind chosen
bool DrawShape_lastSelected();
/// makes the last shape again with the settings changed since
void DrawShape_redrawLast();
