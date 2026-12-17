/*
   Mouse hints: what the mouse does in the view under the pointer, in a strip at its bottom. They follow the
   view (3D, 2D), the tool, the selection and the modifier keys held; during a drag, they tell what the
   modifiers do to it. A hint here must match the code that handles the mouse: RadiantWindowObserver
   (selection.cpp), the manipulators' testSelect() (selection_mtor_*.cpp), XYWnd::XY_MouseDown (xywindow.cpp),
   the freelook functions (camwindow.cpp) and pastemode_for_modifiers (surfaceinspector.cpp).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "viewhints.h"
#include "sculpt.h"
#include "shapes.h"
#include "grouping.h"
#include "selection.h"
#include "groups.h"

#include "iselection.h"
#include "camwindow.h"
#include "clippertool.h"
#include "commands.h"
#include "importexport.h"
#include "preferencesystem.h"
#include "selection_mtor_drag.h"
#include "stringio.h"
#include "toggleitem.h"
#include "uimenu.h"

#include "imgui.h"

#include <string>
#include <vector>

namespace
{
#if defined( __APPLE__ )
constexpr const char* c_ctrl = "Cmd";
constexpr const char* c_alt = "Option";
#else
constexpr const char* c_ctrl = "Ctrl";
constexpr const char* c_alt = "Alt";
#endif

bool g_shown = true;
ToggleItem g_shownItem{ BoolExportCaller( g_shown ) };

void toggleShown(){
	g_shown ^= true;
	g_shownItem.update();
	UI_requestFrame();
}

struct Hint
{
	std::string input;
	const char* action;
};
typedef std::vector<Hint> Hints;

std::string keyText( const char* name ){
	const auto i = g_shortcuts.find( name );
	return i == g_shortcuts.end() ? std::string() : Shortcut_displayText( i->second.accelerator );
}

void flyHints( Hints& hints ){
	std::string keys;
	for ( const char* name : { "CameraFreeMoveForward", "CameraFreeMoveLeft", "CameraFreeMoveBack", "CameraFreeMoveRight" } )
		if ( const std::string key = keyText( name ); !key.empty() )
			keys += ( keys.empty() ? "" : " " ) + key;
	hints.push_back( { "Mouse", "look around" } );
	if ( !keys.empty() )
		hints.push_back( { keys, "move" } );
	hints.push_back( { "Right-click", "stop flying" } );
}

void sculptHints( Hints& hints ){
	if ( Sculpt_busy() )
		return;
	const SculptHints text = Sculpt_hints();
	const std::string ctrl = c_ctrl;
	hints.push_back( { "Drag", text.drag } );
	if ( text.control != nullptr )
		hints.push_back( { ctrl + "+drag", text.control } );
	if ( text.shift != nullptr )
		hints.push_back( { "Shift+drag", text.shift } );
	hints.push_back( { ctrl + "+scroll", text.scroll } );
	hints.push_back( { "Right-click", "fly" } );
}

/// the left button is held, pressed without modifiers
void dragHints( Hints& hints, const ViewHintsState& state ){
	const std::string ctrl = c_ctrl;
	const SelectionSystem& selection = GlobalSelectionSystem();
	if ( state.newBrush ) {
		hints.push_back( { "Shift", "square" } );
		hints.push_back( { ctrl, "cube" } );
		if ( state.camera )
			hints.push_back( { c_alt, "change the height" } );
		return;
	}
	if ( selection.countSelected() == 0 )
		return;
	switch ( selection.ManipulatorMode() )
	{
	case SelectionSystem::eDrag:
		if ( g_bTmpComponentMode ) { // faces
			hints.push_back( { "Shift", "one axis" } );
			hints.push_back( { ctrl, "snap the bounds to the grid" } );
			break;
		}
		hints.push_back( { "Shift", "one axis" } );
		if ( state.camera ) {
			hints.push_back( { c_alt, "up and down" } );
			hints.push_back( { ctrl, "snap to surfaces" } );
		}
		else {
			hints.push_back( { ctrl, "snap the bounds to the grid" } );
		}
		break;
	case SelectionSystem::eRotate:
		hints.push_back( { "Shift", "15 degree steps" } );
		break;
	case SelectionSystem::eScale:
		hints.push_back( { "Shift", "all axes equally" } );
		hints.push_back( { ctrl, "snap the size to the grid" } );
		break;
	default:
		break;
	}
}

void leftButtonHints( Hints& hints, const ViewHintsState& state ){
	const SelectionSystem& selection = GlobalSelectionSystem();
	const SelectionSystem::EManipulatorMode tool = selection.ManipulatorMode();
	const bool selected = selection.countSelected() != 0;
	const bool components = selection.Mode() == SelectionSystem::eComponent;

	if ( tool == SelectionSystem::eClip ) {
		hints.push_back( { "Click", "place a cut point" } );
		if ( state.camera && Clipper_matchesFaces() )
			hints.push_back( { "Double-click a face", "cut along it" } );
		hints.push_back( { "Drag a point", "move it" } );
		return;
	}
	if ( tool == SelectionSystem::eBuild && ( state.camera || selected ) )
		return;

	if ( ViewHints_startsBrush( state.camera ) ) {
		hints.push_back( { "Drag", Shapes_newText() } );
	}
	else if ( selected ) {
		switch ( tool )
		{
		case SelectionSystem::eDrag:
			if ( components ) {
				const SelectionSystem::EComponentMode mode = selection.ComponentMode();
				hints.push_back( { "Drag", mode == SelectionSystem::eVertex ? "move vertices" : mode == SelectionSystem::eEdge ? "move edges" : "move faces" } );
				return; // a click does not select objects
			}
			hints.push_back( { "Drag the selection", "move" } );
			hints.push_back( { "Drag beside it", "resize" } );
			break;
		case SelectionSystem::eTranslate:
			hints.push_back( { "Drag the arrows", "move" } );
			break;
		case SelectionSystem::eRotate:
			hints.push_back( { "Drag the circles", "rotate" } );
			break;
		case SelectionSystem::eScale:
			hints.push_back( { "Drag the handles", "scale" } );
			break;
		case SelectionSystem::eSkew:
			hints.push_back( { "Drag edges or corners", "skew or rotate" } );
			break;
		default:
			break;
		}
	}
	if ( tool == SelectionSystem::eUV && ( selected || selection.countSelectedComponents() != 0 ) )
		hints.push_back( { "Drag", "move the texture" } );
	hints.push_back( { "Click", "select" } );
	if ( Grouping_isGroupSelected() )
		hints.push_back( { "Double-click", "open the group" } );
	if ( !selected && Groups_getOpen() != nullptr )
		hints.push_back( { "Escape", "close the group" } );
}

void idleHints( Hints& hints, const ViewHintsState& state ){
	const std::string ctrl = c_ctrl;
	const std::string alt = c_alt;
	const SelectionSystem& selection = GlobalSelectionSystem();
	const SelectionSystem::EManipulatorMode tool = selection.ManipulatorMode();
	const bool selected = selection.countSelected() != 0;
	const bool primitives = selection.Mode() == SelectionSystem::ePrimitive;

	if ( state.modifiers == c_modifierNone ) {
		leftButtonHints( hints, state );
		if ( state.camera ) {
			hints.push_back( { "Right-click", "fly" } );
			hints.push_back( { "Middle-click", "copy the texture" } );
		}
		else {
			hints.push_back( { "Right-drag", "pan" } );
			hints.push_back( { "Right-click", "entity menu" } );
		}
		hints.push_back( { "Hold Shift, " + ctrl + " or " + alt, "more" } );
	}
	else if ( state.modifiers == c_modifierShift ) {
		hints.push_back( { "Shift+click", "add or remove" } );
		hints.push_back( { "Shift+right-drag", "select with a box" } );
		if ( state.camera )
			hints.push_back( { "Shift+middle-click", "paste the texture" } );
		else if ( selected )
			hints.push_back( { "Shift+middle-click", "set the pivot" } );
	}
	else if ( state.modifiers == c_modifierControl ) {
		hints.push_back( { ctrl + "+click", state.camera ? "select faces" : "place a cut point" } );
		if ( state.camera && SelectionSystem_canSelectBehind() )
			hints.push_back( { ctrl + "+scroll", "select what is behind" } );
		hints.push_back( { ctrl + "+right-drag", "select faces with a box" } );
		hints.push_back( { ctrl + "+middle-click", state.camera ? "paste the texture seamlessly" : "move the 3D camera here" } );
	}
	else if ( state.modifiers == c_modifierAlt ) {
		if ( tool == SelectionSystem::eDrag && selected && primitives )
			hints.push_back( { alt + "+drag", state.camera ? "move the face under the pointer" : "move vertices or faces" } );
		else if ( selection.Mode() == SelectionSystem::eComponent )
			hints.push_back( { alt + "+click", "select objects" } );
		hints.push_back( { alt + "+right-drag", state.camera ? "orbit" : "zoom" } );
	}
	else if ( state.modifiers == ( c_modifierAlt | c_modifierControl ) || state.modifiers == ( c_modifierAlt | c_modifierControl | c_modifierShift ) ) {
		if ( tool == SelectionSystem::eDrag && primitives && ( selected || selection.countSelectedComponents() != 0 ) ) {
			if ( state.modifiers == ( c_modifierAlt | c_modifierControl ) ) {
				hints.push_back( { ctrl + "+" + alt + "+drag", "extrude the face" } );
				hints.push_back( { "Add Shift", "straight out" } );
			}
			else {
				hints.push_back( { ctrl + "+" + alt + "+Shift+drag", "extrude the face straight out" } );
			}
		}
	}
	else if ( ViewHints_duplicates( state.modifiers ) ) {
		hints.push_back( { "Shift+" + alt + "+drag the selection", "move a copy" } );
	}
	else if ( state.modifiers == ( c_modifierShift | c_modifierControl ) ) {
		if ( state.camera )
			hints.push_back( { ctrl + "+Shift+middle-click", "project the texture" } );
	}
}
} // namespace

bool ViewHints_startsBrush( bool camera ){
	const SelectionSystem& selection = GlobalSelectionSystem();
	const SelectionSystem::EManipulatorMode tool = selection.ManipulatorMode();
	return selection.countSelected() == 0 && tool != SelectionSystem::eClip
	    && ( !camera || ( tool == SelectionSystem::eDrag && selection.Mode() == SelectionSystem::ePrimitive && g_3DCreateBrushes ) );
}

bool ViewHints_duplicates( ModifierFlags modifiers ){
	const SelectionSystem& selection = GlobalSelectionSystem();
	return modifiers_duplicate( modifiers ) && selection.countSelected() != 0
	    && selection.ManipulatorMode() == SelectionSystem::eDrag && selection.Mode() == SelectionSystem::ePrimitive;
}

void ViewHints_draw( ImDrawList& drawList, const ImVec2& min, const ImVec2& max, const ViewHintsState& state ){
	if ( !g_shown )
		return;

	Hints hints;
	if ( state.flying )
		flyHints( hints );
	else if ( state.camera && Sculpt_active() )
		sculptHints( hints );
	else if ( state.dragging )
		dragHints( hints, state );
	else if ( !state.otherButton )
		idleHints( hints, state );

	const float font = ImGui::GetFontSize();
	const float padding = font * .5f, gap = font * 1.25f, space = font * .4f;
	const auto textWidth = []( const char* text ){ return ImGui::CalcTextSize( text ).x; };
	const auto totalWidth = [&](){
		float width = hints.empty() ? 0 : -gap;
		for ( const Hint& hint : hints )
			width += gap + textWidth( hint.input.c_str() ) + space + textWidth( hint.action );
		return width;
	};
	float width;
	while ( ( width = totalWidth() ) > max.x - min.x - padding * 4 ) // too long: without the last ones, but with the one about the keys
		hints.erase( hints.size() > 1 && state.modifiers == c_modifierNone && !state.dragging && !state.flying ? hints.end() - 2 : hints.end() - 1 );
	if ( hints.empty() )
		return;

	const float height = ImGui::GetTextLineHeight() + padding;
	ImVec2 pos( min.x + padding, max.y - padding - height );
	if ( state.camera && g_camwindow_globals.m_showStats )
		pos.y -= 2 * font; // above the renderer's statistics
	if ( pos.y < min.y + height )
		return;
	drawList.AddRectFilled( pos, ImVec2( pos.x + width + padding * 2, pos.y + height ), ImGui::GetColorU32( ImGuiCol_PopupBg, .85f ), ImGui::GetStyle().FrameRounding );
	float x = pos.x + padding;
	const float y = pos.y + padding / 2;
	for ( std::size_t i = 0; i < hints.size(); ++i ) {
		if ( i != 0 )
			x += gap;
		drawList.AddText( ImVec2( x, y ), ImGui::GetColorU32( ImGuiCol_Text ), hints[i].input.c_str() );
		x += textWidth( hints[i].input.c_str() ) + space;
		drawList.AddText( ImVec2( x, y ), ImGui::GetColorU32( ImGuiCol_TextDisabled ), hints[i].action );
		x += textWidth( hints[i].action );
	}
}

void ViewHints_construct(){
	GlobalToggles_insert( "ShowMouseHints", makeCallbackF( toggleShown ), ToggleItem::AddCallbackCaller( g_shownItem ) );
	GlobalPreferenceSystem().registerPreference( "ImGuiMouseHints", BoolImportStringCaller( g_shown ), BoolExportStringCaller( g_shown ) );
}
