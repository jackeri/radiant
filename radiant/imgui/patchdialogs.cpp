/*
   The small dialogs of the patch, terrain and brush prefab commands in the ImGui editor (Qt: qtdialogs.cpp): patch
   density, patch deform, cap, patch thicken, terrain settings and the sides of brush prefabs. Each asks for its values and
   runs the core operation on OK.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "sculpt.h"

#include "uidialogs.h"
#include "brushmanip.h"
#include "grid.h"
#include "map.h"
#include "patch.h"
#include "patchmanip.h"
#include "terrain.h"
#include "texwindow.h"
#include "xywindow.h"

#include "os/path.h"
#include "stream/stringstream.h"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <tuple>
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
	const TerrainData ground = data; // as it is
	std::pair<std::pair<int, int>, std::size_t> counted; // brushes for grid and join
	const std::string shader = data.textures[0].shader;
	const auto label = []( const char* text ){
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( text );
		ImGui::SameLine( ImGui::GetFontSize() * 7 );
	};
	return runDialog( title, 0, 0, [&](){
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
		bool join = data.join != TerrainData::c_joinNone;
		label( "Fewer brushes:" );
		if ( ImGui::Checkbox( "##join", &join ) )
			data.join = join ? 1 : TerrainData::c_joinNone;
		ImGui::SetItemTooltip( "Joins triangles to larger ones where the ground is flat and of one texture" );
		if ( join ) {
			ImGui::SameLine();
			ImGui::SetNextItemWidth( ImGui::GetFontSize() * 10 );
			ImGui::SliderInt( "##units", &data.join, 0, TerrainData::c_maxJoin, data.join == 1 ? "within %d unit" : "within %d units", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp );
			ImGui::SetItemTooltip( "How far the brushes may be from the ground as it was sculpted.\n0 joins only where nothing changes, more makes fewer brushes." );
		}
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
		if ( data.painted() ) {
			ImGui::TextUnformatted( StringStream<64>( data.textures.size(), " textures, see the Sculpt window" ) );
		}
		else {
			ImGui::TextUnformatted( ( useBrowserShader ? browserShader : own ).c_str() );
			if ( browserShader != own )
				ImGui::Checkbox( "Use the texture selected in the browser", &useBrowserShader );
			data.textures[0].shader = useBrowserShader ? browserShader : own;
		}
		ImGui::Separator();
		const int columns = TerrainData::squaresFor( width, data.grid ), rows = TerrainData::squaresFor( height, data.grid );
		ImGui::TextUnformatted( StringStream<128>( columns, " x ", rows, " squares, ", columns * data.grid, " x ", rows * data.grid,
		                                           " units" ) );
		if ( isNew ) {
			ImGui::TextUnformatted( StringStream<64>( "Up to ", columns * rows * 2, " brushes" ) );
		}
		else {
			if ( counted.first != std::pair( data.grid, data.join ) ) {
				TerrainData sample = ground;
				sample.join = data.join;
				sample.setGrid( data.grid );
				counted = { { data.grid, data.join }, sample.triangles().size() };
			}
			ImGui::TextUnformatted( StringStream<64>( counted.second, " brushes" ) );
		}
	} );
}

/// the selected terrain with its data, or null after a message
scene::Node* terrainWithData( TerrainData& data, Vector3& origin, ETerrainState& state ){
	scene::Node* terrain = Terrain_selected();
	if ( terrain == nullptr ) {
		ui_messageBox( "Select one terrain.", c_terrainMessage );
		return nullptr;
	}
	state = Terrain_read( *terrain, data, origin );
	if ( state == ETerrainState::Missing ) {
		Terrain_askRemake( state );
		return nullptr;
	}
	return terrain;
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
	data.join = 1;
	data.grid = length >= 2048 ? 128 : length >= 512 ? 64 : 32;
	while ( length / data.grid > TerrainData::c_maxSquares )
		data.grid *= 2;
	if ( terrainDialog( "Make Terrain", data, size[0], size[1], true ) ) {
		data.create( TerrainData::squaresFor( size[0], data.grid ), TerrainData::squaresFor( size[1], data.grid ) );
		Terrain_create( data, Vector3( std::floor( mins[0] ), std::floor( mins[1] ), std::round( data.ceiling ? mins[2] : maxs[2] ) ) );
	}
}

void DoTerrainFromGroundDlg(){
	const TerrainImport ground;
	if ( !ground.error().empty() ) {
		ui_messageBox( ground.error().c_str(), c_terrainMessage );
		return;
	}
	int tolerance = 1, shown = -1;
	TerrainImport::Found found;
	std::size_t triangles = 0;
	const auto text = []( const std::string& line ){
		ImGui::PushTextWrapPos( ImGui::GetFontSize() * 32 );
		ImGui::TextUnformatted( line.c_str() );
		ImGui::PopTextWrapPos();
	};
	const auto possible = [&](){ return !found.fitting.empty() && std::max( found.columns, found.rows ) <= TerrainData::c_maxSquares; };
	const int result = UI_dialog( "Make Terrain from Ground", 0, 0, [&](){
		if ( tolerance != shown ) {
			shown = tolerance;
			found = ground.find( tolerance );
			triangles = possible() ? found.data.triangles().size() : 0;
		}
		text( StringStream<128>( found.columns, " x ", found.rows, " squares of ", ground.grid(), " units, ", found.data.ceiling ? "ceiling" : "floor" ).c_str() );
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( "Ground may move by:" );
		ImGui::SameLine();
		ImGui::SetNextItemWidth( ImGui::GetFontSize() * 10 );
		ImGui::SliderInt( "##tolerance", &tolerance, 0, 64, tolerance == 1 ? "%d unit" : "%d units", ImGuiSliderFlags_AlwaysClamp );
		ImGui::SetItemTooltip( "Terrain has one height at each place, in whole units.\nMore makes brushes fit that do not quite meet, but closes small steps." );
		ImGui::Separator();
		text( StringStream<128>( found.fitting.size(), " of ", ground.brushes(), " brushes become terrain of ", triangles, " brushes" ).c_str() );
		if ( !found.others.empty() ) {
			text( StringStream<64>( found.others.size(), found.others.size() == 1 ? " brush stays as it is:" : " brushes stay as they are:" ).c_str() );
			for ( int i = TerrainImport::eFits + 1; i < TerrainImport::eReasons; ++i )
				if ( found.counts[i] != 0 )
					text( StringStream<128>( "    ", found.counts[i], ": ", TerrainImport::reasonText( TerrainImport::EReason( i ) ) ).c_str() );
		}
		if ( possible() )
			for ( std::size_t i = 0; i < found.data.textures.size(); ++i )
				text( StringStream<128>( i == 0 ? "Textures: " : "    ", found.data.textures[i].shader.c_str() ).c_str() );
		ImGui::Separator();
		for ( const std::string& note : ground.notes() )
			text( note );
		if ( std::max( found.columns, found.rows ) > TerrainData::c_maxSquares )
			text( StringStream<128>( "This is too large: terrain has at most ", TerrainData::c_maxSquares, " squares to a side. Select a part of it." ).c_str() );
		if ( found.moved > .5 )
			text( StringStream<64>( "The ground moves by up to ", int( std::ceil( found.moved ) ), found.moved <= 1 ? " unit." : " units." ).c_str() );
		if ( found.fades )
			text( "The textures fade into each other over a square, instead of ending at an edge." );
		if ( found.lostTextures != 0 )
			text( StringStream<64>( found.lostTextures, " more textures are left out." ).c_str() );
		if ( ground.moreStages() )
			text( "Its shaders have more pictures on top, such as fine detail: these are left out." );
		if ( found.structural != 0 )
			text( StringStream<128>( found.structural, " of the brushes are structural. Terrain is detail: if they close the map, put caulk under it." ).c_str() );
		if ( found.sides != 0 )
			text( StringStream<128>( found.sides, " of the brushes have textures at other sides, which get caulk." ).c_str() );
		if ( !found.others.empty() && ImGui::Button( "Select those that stay" ) )
			return int( eIDNO );
		const int pressed = okCancel();
		return pressed == eIDOK && !possible() ? 0 : pressed;
	}, eIDCANCEL );
	if ( result == eIDNO )
		ground.select( found.others );
	else if ( result == eIDOK )
		ground.make( found );
}

void DoTerrainSettingsDlg(){
	TerrainData data;
	Vector3 origin;
	ETerrainState state;
	scene::Node* terrain = terrainWithData( data, origin, state );
	if ( terrain == nullptr )
		return;
	TerrainData changed = data;
	if ( !terrainDialog( "Terrain Settings", changed, data.columns * data.grid, data.rows * data.grid, false ) )
		return;
	const int grid = changed.grid;
	changed.grid = data.grid;
	changed.setGrid( grid );
	if ( state == ETerrainState::Good ? changed == data : !Terrain_askRemake( state ) )
		return;
	Terrain_write( *terrain, changed, origin );
}

namespace
{
std::string g_heightPicture; ///< the last one that was chosen

/// beside the map at first; without a name to \p open
std::string heightPicturePath( bool open ){
	if ( !g_heightPicture.empty() )
		return g_heightPicture;
	const std::string map = Map_Unnamed( g_map ) ? getMapsPath() : Map_Name( g_map );
	const std::string folder( map.c_str(), path_get_filename_start( map.c_str() ) );
	if ( open )
		return folder;
	return Map_Unnamed( g_map ) ? folder + "heights.png" : std::string( StringStream( PathExtensionless( map.c_str() ), "_heights.png" ) );
}
} // namespace

void DoTerrainImportDlg(){
	TerrainData data;
	Vector3 origin;
	ETerrainState state;
	scene::Node* terrain = terrainWithData( data, origin, state );
	if ( terrain == nullptr )
		return;
	const char* filename = ui_fileDialog( true, "Import Height Picture", heightPicturePath( true ).c_str(),
	                                      "Pictures (*.png *.tga *.bmp *.jpg *.jpeg *.pgm *.raw *.r16)" );
	if ( filename == nullptr )
		return;
	g_heightPicture = filename;
	TerrainPicture picture;
	if ( const std::string error = picture.load( filename ); !error.empty() ) {
		ui_messageBox( error.c_str(), c_terrainMessage, EMessageBoxType::Error );
		return;
	}

	const int base = std::lround( origin[2] );
	const auto [lowest, highest] = std::ranges::minmax( data.heights );
	int low = base + lowest, high = base + highest;
	if ( picture.heights ) { // of black and white
		const auto [black, white] = *picture.heights;
		const auto at = [&]( int value ){ return int( std::lround( black + double( white - black ) * value / 65535 ) ); };
		low = at( picture.darkest );
		high = at( picture.lightest );
	}
	else if ( high == low ) {
		high += std::max( data.columns, data.rows ) * data.grid / 64 * 8; // hills of an eighth of the length
	}
	const bool fits = data.fits( picture );
	int cut = true;
	std::tuple<int, int, int> shown{ 0, 0, -1 };
	TerrainData changed = data;
	std::size_t brushes = 0;
	const auto label = []( const char* text ){
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( text );
		ImGui::SameLine( ImGui::GetFontSize() * 8 );
	};
	const auto entry = [&]( const char* text, const char* id, int& value, const char* tip ){
		label( text );
		ImGui::SetNextItemWidth( ImGui::GetFontSize() * 8 );
		ImGui::InputInt( id, &value, 8, 64 );
		value = std::clamp( value, base - TerrainData::c_maxHeight, base + TerrainData::c_maxHeight );
		ImGui::SetItemTooltip( "%s", tip );
	};
	if ( !runDialog( "Import Height Picture##settings", 0, 0, [&](){
		ImGui::TextUnformatted( StringStream<128>( picture.width, " x ", picture.height, " points, ", picture.deep ? 16 : 8, " bits" ) );
		ImGui::TextUnformatted( StringStream<128>( "The terrain has ", data.columns + 1, " x ", data.rows + 1 ) );
		entry( "Darkest at:", "##low", low, "The height in the map where the picture is darkest" );
		entry( "Lightest at:", "##high", high, "The height in the map where the picture is lightest" );
		if ( !fits ) {
			label( "Proportions:" );
			ImGui::RadioButton( "Cut off the rest", &cut, 1 );
			ImGui::SameLine();
			ImGui::RadioButton( "Stretch", &cut, 0 );
		}
		if ( const std::tuple now( low, high, cut ); now != shown ) {
			shown = now;
			changed.setHeights( picture, low - base, high - base, cut );
			brushes = changed.triangles().size();
		}
		ImGui::Separator();
		ImGui::TextUnformatted( StringStream<64>( brushes, " brushes" ) );
		if ( !picture.deep && picture.lightest > picture.darkest ) // a value of 8 bits is 257 of 16
			if ( const int step = std::abs( high - low ) * 257 / ( picture.lightest - picture.darkest ); step > 2 )
				ImGui::TextUnformatted( StringStream<128>( "With 8 bits the ground can get steps of ", step, " units. 16 bits are better." ) );
	} ) )
		return;
	if ( state == ETerrainState::Good ? changed == data : !Terrain_askRemake( state ) )
		return;
	Terrain_write( *terrain, changed, origin );
}

void DoTerrainExportDlg(){
	TerrainData data;
	Vector3 origin;
	ETerrainState state;
	if ( terrainWithData( data, origin, state ) == nullptr )
		return;
	const char* filename = ui_fileDialog( false, "Export Height Picture", heightPicturePath( false ).c_str(), "PNG (*.png)" );
	if ( filename == nullptr )
		return;
	const std::string name = filename;
	const TerrainPicture picture = data.picture( std::lround( origin[2] ) );
	if ( !picture.save( name.c_str() ) ) {
		ui_messageBox( StringStream( "Cannot write ", name.c_str() ), c_terrainMessage, EMessageBoxType::Error );
		return;
	}
	g_heightPicture = name;
	ui_messageBox( StringStream( picture.width, " x ", picture.height, " points, 16 bits.\n\nBlack is at height ", picture.heights->first,
	                             ", white at ", picture.heights->second, ".\n\n",
	                             "Note these two: if another program saves the picture, they have to be entered again on ground." ), c_terrainMessage );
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
