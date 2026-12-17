#pragma once

#include "terrain.h"

class CamWnd;
struct ImDrawList;
struct ViewMouseEvent;
struct ViewWheelEvent;
class ImGuiViewWindow;

/// Sculpting and painting of terrain (radiant/terrain.h) with a round brush in the 3D view, while the Sculpt window is shown.

/// registers the command "ToggleSculpt" and the preferences
void Sculpt_construct();
void Sculpt_draw();

/// the camera's input, before it is used otherwise; true if it belongs to the tool
bool Sculpt_mousePress( CamWnd& cam, const ViewMouseEvent& event );
bool Sculpt_mouseMotion( CamWnd& cam, const ViewMouseEvent& event );
bool Sculpt_mouseRelease( const ViewMouseEvent& event );
bool Sculpt_wheel( const ViewWheelEvent& event );
/// draws the brush over the camera's picture; \p hovered: the pointer is over it and free
void Sculpt_drawCursor( ImDrawList& drawList, const ImGuiViewWindow& window, bool hovered );
/// the left button sculpts where the pointer is
bool Sculpt_active();
/// a stroke is being made: no commands then, they would end up in its undo step
bool Sculpt_busy();
/// what the left button does now, and with Shift and Control
struct SculptHints
{
	const char* drag;
	const char* shift;   ///< null: nothing else
	const char* control; ///< null: nothing else
	const char* scroll;  ///< with Control
};
SculptHints Sculpt_hints();

/// Tells why the brushes of a terrain in this state cannot be changed; true if they may be made again nevertheless.
bool Terrain_askRemake( ETerrainState state );
