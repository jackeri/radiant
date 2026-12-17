/*
   The small dialogs of the patch, terrain and brush prefab commands in the ImGui editor (Qt: qtdialogs.cpp): patch
   density, patch deform, cap, patch thicken, terrain settings and the sides of brush prefabs. Each asks for its values and
   runs the core operation on OK.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "uidialogs.h"
#include "brushmanip.h"
#include "grid.h"
#include "patch.h"
#include "patchmanip.h"
#include "terrain.h"
#include "texwindow.h"
#include "xywindow.h"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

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

namespace
{
constexpr char c_terrainMessage[] = "Terrain"; ///< not a title of the dialogs: windows of one title share their size

/// the grid, thickness, side and texture of a terrain; \p width and \p height are the ground to cover
bool terrainDialog( const char* title, TerrainData& data, float width, float height, bool isNew ){
	const std::string browserShader = TextureBrowser_GetSelectedShader();
	bool useBrowserShader = false;
	const std::string shader = data.shader;
	const auto label = []( const char* text ){
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( text );
		ImGui::SameLine( ImGui::GetFontSize() * 7 );
	};
	return runDialog( title, 420, 260, [&](){
		label( "Squares:" );
		std::vector<int> grids{ 16, 32, 64, 128, 256, 512 };
		if ( std::ranges::find( grids, data.grid ) == grids.end() )
			grids.insert( grids.begin(), data.grid );
		ImGui::SetNextItemWidth( ImGui::GetFontSize() * 8 );
		if ( ImGui::BeginCombo( "##grid", StringStream<32>( data.grid, " units" ) ) ) {
			for ( const int grid : grids )
				if ( std::max( width, height ) / grid <= TerrainData::c_maxSquares
				  && ImGui::Selectable( StringStream<32>( grid, " units" ), grid == data.grid ) )
					data.grid = grid;
			ImGui::EndCombo();
		}
		ImGui::SetItemTooltip( "Small squares for rooms, 128 or more for open ground" );
		label( "Thickness:" );
		ImGui::SetNextItemWidth( ImGui::GetFontSize() * 8 );
		ImGui::InputInt( "##thickness", &data.thickness, 8, 64 );
		data.thickness = std::clamp( data.thickness, TerrainData::c_minThickness, TerrainData::c_maxThickness );
		ImGui::SetItemTooltip( "How far the brushes reach behind the surface" );
		int side = data.ceiling;
		label( "Surface:" );
		ImGui::RadioButton( "Floor", &side, 0 );
		ImGui::SameLine();
		ImGui::RadioButton( "Ceiling", &side, 1 );
		data.ceiling = side != 0;
		std::string own = isNew ? Terrain_replacedShader( data.ceiling ) : shader;
		if ( own.empty() )
			own = browserShader;
		label( "Texture:" );
		ImGui::TextUnformatted( ( useBrowserShader ? browserShader : own ).c_str() );
		if ( browserShader != own )
			ImGui::Checkbox( "Use the texture selected in the browser", &useBrowserShader );
		ImGui::Separator();
		const int columns = TerrainData::squaresFor( width, data.grid ), rows = TerrainData::squaresFor( height, data.grid );
		ImGui::TextUnformatted( StringStream<128>( columns, " x ", rows, " squares, ", columns * data.grid, " x ", rows * data.grid,
		                                           " units, up to ", columns * rows * 2, " brushes" ) );
		data.shader = useBrowserShader ? browserShader : own;
	} );
}
} // namespace

void DoNewTerrainDlg(){
	Vector3 mins, maxs;
	if ( !Terrain_canCreate( mins, maxs ) ) {
		ui_messageBox( "Select the brush, or brushes, to make the terrain of.\n\n"
		               "The terrain covers them, with its surface at their top, or at their bottom for a ceiling. It replaces them.", c_terrainMessage );
		return;
	}
	const Vector3 size = maxs - mins;
	const float length = std::max( size[0], size[1] );
	TerrainData data;
	data.grid = length >= 2048 ? 128 : length >= 512 ? 64 : 32;
	while ( length / data.grid > TerrainData::c_maxSquares )
		data.grid *= 2;
	if ( terrainDialog( "Make Terrain", data, size[0], size[1], true ) ) {
		data.create( TerrainData::squaresFor( size[0], data.grid ), TerrainData::squaresFor( size[1], data.grid ) );
		Terrain_create( data, Vector3( std::floor( mins[0] ), std::floor( mins[1] ), std::round( data.ceiling ? mins[2] : maxs[2] ) ) );
	}
}

void DoTerrainSettingsDlg(){
	scene::Node* terrain = Terrain_selected();
	if ( terrain == nullptr ) {
		ui_messageBox( "Select one terrain.", c_terrainMessage );
		return;
	}
	TerrainData data;
	Vector3 origin;
	const ETerrainState state = Terrain_read( *terrain, data, origin );
	if ( state == ETerrainState::Missing ) {
		ui_messageBox( "The heights of this terrain were not found: the file \".terrain\" that belongs beside the map is missing, "
		               "or the terrain was copied from another Radiant.\n\nIts brushes are all there, but they cannot be made again.",
		               c_terrainMessage, EMessageBoxType::Warning );
		return;
	}
	TerrainData changed = data;
	if ( !terrainDialog( "Terrain Settings", changed, data.columns * data.grid, data.rows * data.grid, false ) )
		return;
	const int grid = changed.grid;
	changed.grid = data.grid;
	changed.setGrid( grid );
	if ( state == ETerrainState::Changed ) {
		if ( ui_messageBox( "The brushes of this terrain were changed by hand, or it was turned or scaled.\n\n"
		                    "Making them again loses these changes. Make them again?",
		                    c_terrainMessage, EMessageBoxType::Question, eIDYES | eIDNO ) != eIDYES )
			return;
	}
	else if ( changed == data )
		return;
	Terrain_write( *terrain, changed, origin );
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
