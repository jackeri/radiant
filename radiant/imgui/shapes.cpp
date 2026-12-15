/*
   Shapes window: what dragging in the views makes. The settings also change the last shape drawn while it is
   selected and as it was drawn.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "shapes.h"
#include "drawshape.h"
#include "ui.h"

#include "commands.h"
#include "importexport.h"
#include "iselection.h"
#include "preferencesystem.h"
#include "stringio.h"
#include "toggleitem.h"

#include "imgui.h"

#include <algorithm>
#include <cmath>

namespace
{
struct Shape
{
	const char* name;
	const char* newText;
	const char* command;
};
constexpr Shape c_shapes[c_drawShapeCount] = {
	{ "Box", "new brush", "DrawShapeBox" },
	{ "Stairs", "new stairs", "DrawShapeStairs" },
	{ "Arch", "new arch", "DrawShapeArch" },
	{ "Cylinder", "new cylinder", "DrawShapeCylinder" },
	{ "Hollow Cylinder", "new hollow cylinder", "DrawShapeHollowCylinder" },
};

bool g_shown = false;

template<int i>
void exportChosen( const BoolImportCallback& importer ){
	importer( int( g_drawShape.shape ) == i );
}
ToggleItem g_items[c_drawShapeCount] = {
	ToggleItem( FreeCaller<void(const BoolImportCallback&), exportChosen<0>>() ),
	ToggleItem( FreeCaller<void(const BoolImportCallback&), exportChosen<1>>() ),
	ToggleItem( FreeCaller<void(const BoolImportCallback&), exportChosen<2>>() ),
	ToggleItem( FreeCaller<void(const BoolImportCallback&), exportChosen<3>>() ),
	ToggleItem( FreeCaller<void(const BoolImportCallback&), exportChosen<4>>() ),
};

void choose( int shape ){
	g_drawShape.shape = EDrawShape( shape );
	for ( ToggleItem& item : g_items )
		item.update();
	UI_requestFrame();
}

/// from the menu: with the settings
template<int i>
void chooseCommand(){
	choose( i );
	if ( i != 0 )
		g_shown = true;
}

void toggleShown(){
	g_shown = !g_shown;
	UI_requestFrame();
}

void drawIcon( ImDrawList& drawList, EDrawShape shape, const ImVec2& min, float size ){
	const ImU32 fill = ImGui::GetColorU32( ImGuiCol_Text, .25f ), line = ImGui::GetColorU32( ImGuiCol_Text );
	constexpr float pi = 3.14159265f;
	const float thickness = size * .05f;
	const auto at = [&]( float x, float y ){ return ImVec2( min.x + x * size, min.y + y * size ); };
	switch ( shape )
	{
	case EDrawShape::Box:
		drawList.AddRectFilled( at( .15f, .25f ), at( .85f, .85f ), fill );
		drawList.AddRect( at( .15f, .25f ), at( .85f, .85f ), line, 0, thickness );
		break;
	case EDrawShape::Stairs:
		for ( int i = 0; i < 4; ++i )
			drawList.AddRectFilled( at( .1f + i * .2f, .7f - i * .17f ), at( .3f + i * .2f, .87f ), fill );
		for ( int i = 0; i < 4; ++i ) {
			drawList.PathLineTo( at( .1f + i * .2f, .87f - i * .17f ) );
			drawList.PathLineTo( at( .1f + i * .2f, .7f - i * .17f ) );
		}
		drawList.PathLineTo( at( .9f, .19f ) );
		drawList.PathLineTo( at( .9f, .87f ) );
		drawList.PathStroke( line, thickness, ImDrawFlags_Closed );
		break;
	case EDrawShape::Arch:
		drawList.PathArcTo( at( .5f, .55f ), size * .31f, pi, pi * 2, 16 );
		drawList.PathStroke( fill, size * .16f );
		drawList.AddRectFilled( at( .11f, .55f ), at( .27f, .87f ), fill );
		drawList.AddRectFilled( at( .73f, .55f ), at( .89f, .87f ), fill );
		drawList.PathLineTo( at( .11f, .87f ) );
		drawList.PathArcTo( at( .5f, .55f ), size * .39f, pi, pi * 2, 16 );
		drawList.PathLineTo( at( .89f, .87f ) );
		drawList.PathLineTo( at( .73f, .87f ) );
		drawList.PathArcTo( at( .5f, .55f ), size * .23f, pi * 2, pi, 16 );
		drawList.PathLineTo( at( .27f, .87f ) );
		drawList.PathStroke( line, thickness, ImDrawFlags_Closed );
		break;
	case EDrawShape::Cylinder:
		drawList.AddCircleFilled( at( .5f, .53f ), size * .36f, fill, 24 );
		drawList.AddCircle( at( .5f, .53f ), size * .36f, line, 24, thickness );
		break;
	case EDrawShape::HollowCylinder:
		drawList.AddCircle( at( .5f, .53f ), size * .29f, fill, 24, size * .14f );
		drawList.AddCircle( at( .5f, .53f ), size * .36f, line, 24, thickness );
		drawList.AddCircle( at( .5f, .53f ), size * .22f, line, 24, thickness );
		break;
	}
}

/// returns true once a change is complete
bool number( const char* label, int& value, int step, int min, int max ){
	ImGui::InputInt( label, &value, step, step * 4 );
	const bool changed = ImGui::IsItemDeactivatedAfterEdit();
	if ( changed )
		value = std::clamp( value, min, max );
	return changed;
}

bool settings(){
	DrawShapeSettings& s = g_drawShape;
	bool changed = false;
	const char* directions = nullptr;
	ImGui::PushItemWidth( ImGui::GetFontSize() * 13 );
	switch ( s.shape )
	{
	case EDrawShape::Box:
		break;
	case EDrawShape::Stairs:
		changed |= number( "Step height", s.stepHeight, 1, 1, 1024 );
		ImGui::SetItemTooltip( "Adjusted a little if the height is not a multiple of it" );
		directions = "The way you drag\0+X (east)\0-X (west)\0+Y (north)\0-Y (south)\0";
		break;
	case EDrawShape::Arch:
		changed |= number( "Sides", s.archSides, 1, 2, 64 );
		changed |= number( "Thickness", s.archThickness, 1, 1, 4096 );
		changed |= ImGui::Checkbox( "Fill the corners", &s.archFilled );
		ImGui::SetItemTooltip( "A block with an arched opening" );
		directions = "The way you drag\0X\0Y\0";
		break;
	case EDrawShape::Cylinder:
	case EDrawShape::HollowCylinder:
		changed |= number( "Sides", s.cylinderSides, 4, 3, 64 );
		if ( s.shape == EDrawShape::HollowCylinder )
			changed |= number( "Wall thickness", s.wallThickness, 1, 1, 4096 );
		directions = "Upright, or into a side view\0X\0Y\0Z (upright)\0";
		break;
	}
	if ( directions != nullptr )
		changed |= ImGui::Combo( s.shape == EDrawShape::Stairs ? "Climb to" : s.shape == EDrawShape::Arch ? "Span" : "Axis", &s.directions[int( s.shape )], directions );
	ImGui::PopItemWidth();
	return changed;
}

template<int min, int max>
void importClamped( int& self, int value ){
	self = std::clamp( value, min, max );
}
template<int min, int max>
void registerNumber( const char* name, int& value ){
	GlobalPreferenceSystem().registerPreference( name, makeIntStringImportCallback( ReferenceCaller<int, void(int), importClamped<min, max>>( value ) ), IntExportStringCaller( value ) );
}
} // namespace

const char* Shapes_newText(){
	return c_shapes[int( g_drawShape.shape )].newText;
}

void Shapes_construct(){
	GlobalCommands_insert( "ToggleShapes", makeCallbackF( toggleShown ) );
	GlobalToggles_insert( c_shapes[0].command, makeCallbackF( chooseCommand<0> ), ToggleItem::AddCallbackCaller( g_items[0] ) );
	GlobalToggles_insert( c_shapes[1].command, makeCallbackF( chooseCommand<1> ), ToggleItem::AddCallbackCaller( g_items[1] ) );
	GlobalToggles_insert( c_shapes[2].command, makeCallbackF( chooseCommand<2> ), ToggleItem::AddCallbackCaller( g_items[2] ) );
	GlobalToggles_insert( c_shapes[3].command, makeCallbackF( chooseCommand<3> ), ToggleItem::AddCallbackCaller( g_items[3] ) );
	GlobalToggles_insert( c_shapes[4].command, makeCallbackF( chooseCommand<4> ), ToggleItem::AddCallbackCaller( g_items[4] ) );
	// not the shape itself: the editor starts with boxes
	GlobalPreferenceSystem().registerPreference( "ImGuiShapesShown", BoolImportStringCaller( g_shown ), BoolExportStringCaller( g_shown ) );
	registerNumber<1, 1024>( "ShapeStepHeight", g_drawShape.stepHeight );
	registerNumber<2, 64>( "ShapeArchSides", g_drawShape.archSides );
	registerNumber<1, 4096>( "ShapeArchThickness", g_drawShape.archThickness );
	registerNumber<3, 64>( "ShapeCylinderSides", g_drawShape.cylinderSides );
	registerNumber<1, 4096>( "ShapeWallThickness", g_drawShape.wallThickness );
	GlobalPreferenceSystem().registerPreference( "ShapeArchFilled", BoolImportStringCaller( g_drawShape.archFilled ), BoolExportStringCaller( g_drawShape.archFilled ) );
}

void Shapes_draw(){
	if ( !g_shown )
		return;
	const float font = ImGui::GetFontSize();
	ImGui::SetNextWindowSize( ImVec2( font * 22, font * 19 ), ImGuiCond_FirstUseEver );
	if ( ImGui::Begin( "Shapes", &g_shown ) ) {
		const float size = font * 3;
		for ( int i = 0; i < c_drawShapeCount; ++i ) {
			if ( i != 0 )
				ImGui::SameLine();
			ImGui::PushID( i );
			const ImVec2 pos = ImGui::GetCursorScreenPos();
			if ( ImGui::Selectable( "##shape", int( g_drawShape.shape ) == i, 0, ImVec2( size, size ) ) )
				choose( i );
			ImGui::SetItemTooltip( "%s", c_shapes[i].name );
			drawIcon( *ImGui::GetWindowDrawList(), EDrawShape( i ), pos, size );
			ImGui::PopID();
		}
		ImGui::SeparatorText( c_shapes[int( g_drawShape.shape )].name );
		if ( settings() )
			UI_postCall( DrawShape_redrawLast );

		ImGui::Spacing();
		ImGui::PushTextWrapPos();
		if ( DrawShape_lastSelected() ) {
			ImGui::TextDisabled( "The settings also change the selected shape." );
		}
		if ( GlobalSelectionSystem().countSelected() != 0 ) {
			ImGui::TextDisabled( "To draw another, clear the selection:" );
			ImGui::SameLine();
			if ( ImGui::SmallButton( "Clear" ) )
				UI_postCall( [](){ GlobalSelectionSystem().setSelectedAll( false ); } );
		}
		else{
			ImGui::TextDisabled( "Drag in a view to draw it." );
		}
		ImGui::PopTextWrapPos();
	}
	ImGui::End();
}
