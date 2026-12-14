/*
   The small dialogs of the patch and brush prefab commands in the ImGui editor (Qt: qtdialogs.cpp): patch
   density, patch deform, cap, patch thicken and the sides of brush prefabs. Each asks for its values and
   runs the core operation on OK.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "uidialogs.h"
#include "brushmanip.h"
#include "grid.h"
#include "patch.h"
#include "patchmanip.h"
#include "texwindow.h"
#include "xywindow.h"

#include "imgui.h"

#include <algorithm>

namespace
{

/// OK and Cancel; Return accepts and Escape cancels while no entry is edited. Returns eIDOK, eIDCANCEL or 0.
int okCancel(){
	ImGui::Spacing();
	const float width = ImGui::GetFontSize() * 5;
	int result = 0;
	if ( ImGui::Button( "OK", ImVec2( width, 0 ) ) )
		result = eIDOK;
	ImGui::SameLine();
	if ( ImGui::Button( "Cancel", ImVec2( width, 0 ) ) )
		result = eIDCANCEL;
	if ( !ImGui::IsAnyItemActive() ) {
		if ( ImGui::IsKeyPressed( ImGuiKey_Enter ) || ImGui::IsKeyPressed( ImGuiKey_KeypadEnter ) )
			result = eIDOK;
		else if ( ImGui::IsKeyPressed( ImGuiKey_Escape ) )
			result = eIDCANCEL;
	}
	return result;
}

/// an integer entry in [min, max], focused when the dialog opens
void intEntry( const char* label, int& value, int min, int max, int step, bool focus ){
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted( label );
	ImGui::SameLine();
	if ( focus && ImGui::IsWindowAppearing() )
		ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth( ImGui::GetFontSize() * 8 );
	ImGui::PushID( label );
	ImGui::InputInt( "##value", &value, step, step * 10 );
	ImGui::PopID();
	value = std::clamp( value, min, max );
}

/// radio buttons on one line; \p value is the index of the chosen one
void radioRow( const char* const* labels, int count, int& value ){
	for ( int i = 0; i < count; ++i ) {
		if ( i != 0 )
			ImGui::SameLine();
		ImGui::RadioButton( labels[i], &value, i );
	}
}

bool runDialog( const char* title, float width, float height, std::function<void()> draw ){
	return UI_dialog( title, width, height, [&draw](){ draw(); return okCancel(); }, eIDCANCEL ) == eIDOK;
}

} // namespace

void DoNewPatchDlg( EPatchPrefab prefab, int minrows, int mincols, int defrows, int defcols, int maxrows, int maxcols ){
	// the sizes: odd, 3 to 31 (MAX_PATCH_SIZE is 32)
	const auto sizes = []( int min, int max ){
		std::vector<int> v;
		for ( int x = 3; x <= 31; x += 2 )
			if ( x >= min && ( max == 0 || x <= max ) )
				v.push_back( x );
		return v;
	};
	const std::vector<int> widths = sizes( mincols, maxcols ), heights = sizes( minrows, maxrows );
	int width = defcols, height = defrows;
	bool redisperse = false;
	const auto combo = []( const char* label, const std::vector<int>& values, int& value ){
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( label );
		ImGui::SameLine( ImGui::GetFontSize() * 4 );
		ImGui::SetNextItemWidth( ImGui::GetFontSize() * 6 );
		if ( ImGui::BeginCombo( StringStream<32>( "##", label ), StringStream<16>( value ) ) ) {
			for ( int v : values )
				if ( ImGui::Selectable( StringStream<16>( v ), v == value ) )
					value = v;
			ImGui::EndCombo();
		}
	};
	if ( runDialog( "Patch density", 260, 170, [&](){
		combo( "Width:", widths, width );
		combo( "Height:", heights, height );
		if ( prefab != EPatchPrefab::Plane ) {
			ImGui::Checkbox( "Square", &redisperse );
			if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
				ImGui::SetTooltip( "Redisperse columns & rows" );
		}
	} ) ) {
		Scene_PatchConstructPrefab( GlobalSceneGraph(), PatchCreator_getBounds(), TextureBrowser_GetSelectedShader(), prefab,
		                            GlobalXYWnd_getCurrentViewType(), width, height, redisperse );
	}
}

void DoPatchDeformDlg(){
	int deform = 64, axis = 2;
	if ( runDialog( "Patch deform", 300, 140, [&](){
		intEntry( "Max deform:", deform, -9999, 9999, 1, true );
		static const char* const axes[] = { "X", "Y", "Z" };
		radioRow( axes, 3, axis );
	} ) ) {
		Scene_PatchDeform( GlobalSceneGraph(), deform, axis );
	}
}

void DoCapDlg(){
	int type = 0;
	if ( runDialog( "Cap", 0, 0, [&](){ // fits the pictures
		static const char* const types[][2] = { { "cap_bevel", "Bevel" }, { "cap_endcap", "Endcap" }, { "cap_ibevel", "Inverted Bevel" },
		                                        { "cap_iendcap", "Inverted Endcap" }, { "cap_cylinder", "Cylinder" } };
		for ( int i = 0; i < 5; ++i ) {
			ImGui::PushID( i );
			if ( UI_iconButton( "##picture", types[i][0], ImGui::GetFontSize() * 2.5f, type == i, types[i][1] ) )
				type = i;
			ImGui::SameLine();
			ImGui::SetCursorPosY( ImGui::GetCursorPosY() + ( ImGui::GetItemRectSize().y - ImGui::GetFrameHeight() ) / 2 );
			ImGui::RadioButton( types[i][1], &type, i );
			ImGui::PopID();
		}
	} ) ) {
		Scene_PatchDoCap_Selected( GlobalSceneGraph(), TextureBrowser_GetSelectedShader(), static_cast<EPatchCap>( type ) );
	}
}

void DoPatchThickenDlg(){
	const int grid = std::max( GetGridSize(), 1.f );
	int thickness = grid, axis = 3;
	bool seams = true;
	if ( runDialog( "Patch thicken", 320, 170, [&](){
		intEntry( "Thickness:", thickness, -9999, 9999, grid, true );
		static const char* const axes[] = { "X", "Y", "Z", "Normal" };
		radioRow( axes, 4, axis ); // 3: extrude along the normals
		ImGui::Checkbox( "Side walls", &seams );
	} ) ) {
		Scene_PatchThicken( GlobalSceneGraph(), thickness, seams, axis );
	}
}

void DoSides( EBrushPrefab type ){
	int sides = 8, min = 3, max = 1022;
	const char* label = "Sides:";
	switch ( type )
	{
	case EBrushPrefab::Sphere: max = 31; break;
	case EBrushPrefab::Rock: sides = 32; min = 10; max = 1000; break;
	case EBrushPrefab::Icosahedron: sides = 1; min = 0; max = 2; label = "Subdivisions:"; break; // 3 is possible, but buggy
	default: break;
	}
	bool truncate = false;
	if ( runDialog( "Arbitrary sides", 280, 140, [&](){
		intEntry( label, sides, min, max, 1, true );
		if ( type == EBrushPrefab::Icosahedron )
			ImGui::Checkbox( "Truncate", &truncate );
	} ) ) {
		Scene_BrushConstructPrefab( GlobalSceneGraph(), type, sides, truncate, TextureBrowser_GetSelectedShader() );
	}
}
