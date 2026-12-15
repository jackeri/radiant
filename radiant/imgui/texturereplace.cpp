/*
   Find / Replace Texture(s) (Qt: findtexturedialog.cpp), with pictures (beyond Qt): the two textures are
   shown, and below them all textures of the map, or of the selection, with the number of their surfaces.
   A click there, in the texture browser or on a surface with the middle button picks the marked one of the
   two; after the first the second is marked. Names can be typed too.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "texturereplace.h"
#include "completion.h"
#include "texturepictures.h"
#include "ui.h"

#include "brush.h"
#include "commands.h"
#include "findtexturedialog.h"
#include "iselection.h"
#include "map.h"
#include "os/path.h"
#include "patch.h"
#include "select.h"
#include "shaderlib.h"
#include "signal/isignal.h"
#include "stream/stringstream.h"
#include "texturelib.h"

#include "imgui.h"
#include "imgui_internal.h" // RenderTextEllipsis, ImStristr, GetCurrentWindow

#include <algorithm>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <unordered_map>

namespace
{
bool g_shown = false;
bool g_visible = false; ///< not behind another tab or folded: picking goes here only then
bool g_focusRequested = false;
char g_find[256];       ///< names without "textures/"
char g_replace[256];
bool g_replaceMarked = false; ///< the one of the two that is picked next
bool g_selectedOnly = false;
char g_filter[128];
std::string g_done; ///< what the last button did

// ---- the textures of the map ---------------------------------------------------------------------------

struct Less
{
	bool operator()( const std::string& a, const std::string& b ) const {
		return string_less_nocase( a.c_str(), b.c_str() );
	}
};
/// surfaces by texture name without "textures/": what FindReplaceTextures would change
std::map<std::string, int, Less> g_used;
bool g_dirty = true;
double g_counted = 0; ///< time

void count(){
	g_dirty = false;
	g_counted = ImGui::GetTime();
	g_used.clear();
	if ( !Map_Valid( g_map ) )
		return;
	struct Use
	{
		const char* name;
		int count;
	};
	std::unordered_map<const Shader*, Use> uses; // quicker than by name: a map has 100 000 faces
	const auto add = [&uses]( const Shader* shader, const char* name ){
		++uses.try_emplace( shader, Use{ name, 0 } ).first->second.count;
	};
	const auto addFace = [&]( Face& face ){ add( face.getShader().state(), face.GetShader() ); };
	const auto addPatch = [&]( Patch& patch ){ add( patch.getShader(), patch.GetShader() ); };
	if ( g_selectedOnly ) {
		std::set<const Face*> faces; // a brush and its faces can be selected
		const auto once = [&]( Face& face ){
			if ( faces.insert( &face ).second )
				addFace( face );
		};
		if ( GlobalSelectionSystem().Mode() != SelectionSystem::eComponent ) {
			Scene_ForEachSelectedBrush_ForEachFace( GlobalSceneGraph(), once );
			Scene_forEachVisibleSelectedPatch( addPatch );
		}
		Scene_ForEachSelectedBrushFace( GlobalSceneGraph(), once );
	}
	else {
		Scene_ForEachBrush_ForEachFace( GlobalSceneGraph(), addFace );
		Scene_forEachVisiblePatch( addPatch );
	}
	for ( const auto& [shader, use] : uses )
		if ( shader_is_texture( use.name ) )
			g_used[shader_get_textureName( use.name )] += use.count;
}

int surfaces( const char* name ){
	const auto i = g_used.find( name );
	return i == g_used.end() ? 0 : i->second;
}

std::string surfacesText( int count ){
	return std::to_string( count ) + ( count == 1 ? " surface" : " surfaces" );
}

void changed(){
	g_dirty = true;
	g_done.clear(); // also when it is undone
	if ( g_visible )
		UI_requestFrame();
}
void selectionChanged( const Selectable& ){
	if ( g_selectedOnly )
		changed();
}
/// for the signals, whose handlers need an object
void markChanged( bool& ){
	changed();
}

// ---- actions -------------------------------------------------------------------------------------------

void setName( char ( &target )[256], const char* name ){
	snprintf( target, sizeof( target ), "%s", name );
}

void pick( const char* name, bool replace ){
	setName( replace ? g_replace : g_find, name );
	g_replaceMarked = true; // after the first the second; that one can be changed until it looks right
	g_done.clear();
	UI_requestFrame();
}

void replace(){
	count();
	const int before = surfaces( g_find );
	FindReplaceTextures( StringStream<64>( "textures/", g_find ), StringStream<64>( "textures/", PathCleaned( g_replace ) ), g_selectedOnly );
	count();
	g_done = "Replaced on " + surfacesText( before - surfaces( g_find ) );
	g_replaceMarked = false; // the next pair
}

void select(){
	if ( !g_selectedOnly ) {
		GlobalSelectionSystem().setSelectedAllComponents( false );
		GlobalSelectionSystem().setSelectedAll( false );
	}
	FindReplaceTextures( StringStream<64>( "textures/", g_find ), "textures/", g_selectedOnly ); // no replacement: selects
}

// ---- the window ----------------------------------------------------------------------------------------

/// the picture of a name that is being typed only if there is such a texture
const qtexture_t* picture( const char* name ){
	if ( string_empty( name ) || ( !g_used.contains( name ) && !NameList_contains( NameList::textures, name ) ) )
		return nullptr;
	return TexturePictures_get( StringStream<64>( "textures/", name ) );
}

void nameTooltip( const char* name, const qtexture_t* texture ){
	ImGui::TextUnformatted( name );
	if ( texture != nullptr )
		ImGui::TextDisabled( "%d x %d", int( texture->width ), int( texture->height ) );
	ImGui::TextDisabled( g_selectedOnly ? "%s in the selection" : "%s in the map", surfacesText( surfaces( name ) ).c_str() );
}

/// one of the two textures: title, picture, name
void drawSlot( bool isReplace, float size ){
	char ( &name )[256] = isReplace ? g_replace : g_find;
	ImGui::PushID( isReplace );
	ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset = 0; // the table lines the text up with the entry of the column before
	ImGui::TextUnformatted( isReplace ? "Replace with" : "Find" );
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	if ( ImGui::InvisibleButton( "##picture", ImVec2( size, size ) ) )
		g_replaceMarked = isReplace;
	const bool hovered = ImGui::IsItemHovered();
	const qtexture_t* texture = picture( name );
	ImDrawList& draw = *ImGui::GetWindowDrawList();
	const ImVec2 max( pos.x + size, pos.y + size );
	const bool marked = g_replaceMarked == isReplace;
	draw.AddRectFilled( pos, max, ImGui::GetColorU32( hovered ? ImGuiCol_ButtonHovered : ImGuiCol_FrameBg ) );
	if ( texture != nullptr )
		TexturePictures_draw( draw, texture, ImVec2( pos.x + 4, pos.y + 4 ), size - 8 );
	else {
		const char* text = !string_empty( name ) ? "Not loaded" : marked ? "Pick one" : "";
		const ImVec2 text_size = ImGui::CalcTextSize( text );
		draw.AddText( ImVec2( pos.x + ( size - text_size.x ) / 2, pos.y + ( size - text_size.y ) / 2 ), ImGui::GetColorU32( ImGuiCol_TextDisabled ), text );
	}
	draw.AddRect( pos, max, ImGui::GetColorU32( marked ? ImGuiCol_PlotHistogram : ImGuiCol_Border ), 0.f, ImDrawFlags_None, marked ? 3.f : 1.f );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) && ImGui::BeginTooltip() ) {
		if ( !string_empty( name ) )
			nameTooltip( name, texture );
		ImGui::TextDisabled( marked ? "The next texture picked goes here" : "Click to pick this one next" );
		ImGui::EndTooltip();
	}

	ImGui::SetNextItemWidth( -FLT_MIN );
	InputTextCompleted( "##name", name, sizeof( name ), NameList::textures, ImGuiInputTextFlags_AutoSelectAll, nullptr, "name" );
	if ( ImGui::IsItemActivated() )
		g_replaceMarked = isReplace;
	if ( ImGui::IsItemEdited() )
		g_done.clear();
	ImGui::PopID();
}

void drawPair(){
	const float swap = ImGui::CalcTextSize( "Swap" ).x + ImGui::GetStyle().FramePadding.x * 2;
	const float available = ( ImGui::GetContentRegionAvail().x - swap - ImGui::GetStyle().CellPadding.x * 4 ) / 2;
	const float size = std::clamp( available, 48.f, ImGui::GetFontSize() * 9 );
	if ( !ImGui::BeginTable( "##pair", 3 ) )
		return;
	ImGui::TableSetupColumn( "find", ImGuiTableColumnFlags_WidthStretch );
	ImGui::TableSetupColumn( "swap", ImGuiTableColumnFlags_WidthFixed, swap );
	ImGui::TableSetupColumn( "replace", ImGuiTableColumnFlags_WidthStretch );
	ImGui::TableNextColumn();
	drawSlot( false, size );
	ImGui::TableNextColumn();
	ImGui::Dummy( ImVec2( swap, ImGui::GetTextLineHeight() + ( size - ImGui::GetTextLineHeight() ) / 2 - ImGui::GetStyle().ItemSpacing.y ) );
	if ( ImGui::SmallButton( "Swap" ) ) {
		std::swap( g_find, g_replace );
		g_done.clear();
	}
	ImGui::TableNextColumn();
	drawSlot( true, size );
	ImGui::EndTable();
}

void drawButtons(){
	if ( ImGui::Checkbox( "Within the selection only", &g_selectedOnly ) ) {
		g_done.clear();
		g_dirty = true;
	}
	const int found = surfaces( g_find );
	const bool same = shader_equal( g_find, g_replace );
	ImGui::BeginDisabled( found == 0 || string_empty( g_replace ) || same );
	const std::string label = ( found == 0 ? "Replace" : "Replace on " + surfacesText( found ) ) + "###replace";
	if ( ImGui::Button( label.c_str() ) )
		UI_postCall( replace );
	ImGui::EndDisabled();
	if ( !g_selectedOnly )
		ImGui::SetItemTooltip( "Hidden brushes are changed too" );
	ImGui::SameLine();
	ImGui::BeginDisabled( found == 0 );
	if ( ImGui::Button( "Select" ) )
		UI_postCall( select );
	ImGui::EndDisabled();
	ImGui::SetItemTooltip( "Select the surfaces with the first texture" );
	if ( !g_done.empty() ) {
		ImGui::SameLine();
		ImGui::TextDisabled( "%s", g_done.c_str() );
	}
}

void drawUsed(){
	ImGui::SeparatorText( g_selectedOnly ? "Textures in the selection" : "Textures in the map" );
	ImGui::SetNextItemWidth( -FLT_MIN );
	ImGui::InputTextWithHint( "##filter", "Filter", g_filter, sizeof( g_filter ), ImGuiInputTextFlags_EscapeClearsAll );
	if ( ImGui::BeginChild( "##used" ) ) {
		const float size = std::floor( ImGui::GetFontSize() * 6 );
		const float line = ImGui::GetTextLineHeight();
		const float spacing = ImGui::GetStyle().ItemSpacing.x;
		const int columns = std::max( 1, int( ( ImGui::GetContentRegionAvail().x + spacing ) / ( size + spacing ) ) );
		ImDrawList& draw = *ImGui::GetWindowDrawList();
		int shown = 0;
		for ( const auto& [name, count] : g_used ) {
			if ( name.empty() || ( g_filter[0] != '\0' && ImStristr( name.c_str(), nullptr, g_filter, nullptr ) == nullptr ) )
				continue;
			if ( shown++ % columns != 0 )
				ImGui::SameLine();
			ImGui::PushID( name.c_str() );
			const ImVec2 pos = ImGui::GetCursorScreenPos();
			const ImVec2 itemSize( size, size + line * 2 );
			if ( ImGui::InvisibleButton( "##texture", itemSize ) )
				pick( name.c_str(), g_replaceMarked );
			if ( ImGui::IsItemVisible() ) {
				const qtexture_t* texture = TexturePictures_get( StringStream<64>( "textures/", name.c_str() ) );
				const ImVec2 max( pos.x + itemSize.x, pos.y + itemSize.y );
				if ( ImGui::IsItemHovered() )
					draw.AddRectFilled( pos, max, ImGui::GetColorU32( ImGuiCol_ButtonHovered ) );
				TexturePictures_draw( draw, texture, ImVec2( pos.x + 2, pos.y + 2 ), size - 4 );
				if ( const bool find = shader_equal( name.c_str(), g_find ); find || shader_equal( name.c_str(), g_replace ) )
					draw.AddRect( pos, ImVec2( max.x, pos.y + size ), ImGui::GetColorU32( find ? ImGuiCol_PlotHistogram : ImGuiCol_CheckMark ), 0.f, ImDrawFlags_None, 2.f );
				const char* shortName = path_get_filename_start( name.c_str() );
				ImGui::RenderTextEllipsis( &draw, ImVec2( pos.x + 2, pos.y + size ), ImVec2( max.x - 2, max.y ), max.x - 2, shortName, nullptr, nullptr );
				draw.AddText( ImVec2( pos.x + 2, pos.y + size + line ), ImGui::GetColorU32( ImGuiCol_TextDisabled ), std::to_string( count ).c_str() );
				if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) && ImGui::BeginTooltip() ) {
					nameTooltip( name.c_str(), texture );
					ImGui::TextDisabled( g_replaceMarked ? "Click: replace with this one" : "Click: find this one" );
					ImGui::EndTooltip();
				}
			}
			if ( ImGui::BeginPopupContextItem( "##menu" ) ) {
				if ( ImGui::MenuItem( "Find This" ) )
					pick( name.c_str(), false );
				if ( ImGui::MenuItem( "Replace with This" ) )
					pick( name.c_str(), true );
				ImGui::EndPopup();
			}
			ImGui::PopID();
		}
		if ( shown == 0 )
			ImGui::TextDisabled( g_used.empty() ? ( g_selectedOnly ? "Nothing with a texture is selected." : "The map has no textures." ) : "No name contains the filter." );
	}
	ImGui::EndChild();
}

void show(){
	g_shown = true;
	g_focusRequested = true;
	g_replaceMarked = false;
	g_done.clear();
	UI_requestFrame();
}
} // namespace

// ---- the core's hooks ----------------------------------------------------------------------------------

void FindTextureDialog_Construct(){
	GlobalCommands_insert( "FindReplaceTextures", makeCallbackF( show ) );
}
void FindTextureDialog_Destroy(){
}
bool FindTextureDialog_isOpen(){
	return g_visible;
}
void FindTextureDialog_selectTexture( const char* name ){
	if ( g_visible && shader_is_texture( name ) )
		pick( shader_get_textureName( name ), g_replaceMarked );
}

// ---- the window ----------------------------------------------------------------------------------------

void TextureReplace_create(){
	typedef ReferenceCaller<bool, void(), markChanged> ChangedCaller;
	AddSceneChangeCallback( ChangedCaller( g_dirty ) );
	Map_addValidCallback( g_map, ChangedCaller( g_dirty ) );
	GlobalSelectionSystem().addSelectionChangeCallback( FreeCaller<void(const Selectable&), selectionChanged>() );
}

void TextureReplace_draw(){
	g_visible = false;
	if ( !g_shown )
		return;
	if ( std::exchange( g_focusRequested, false ) )
		ImGui::SetNextWindowFocus();
	const float font = ImGui::GetFontSize();
	ImGui::SetNextWindowSize( ImVec2( font * 27, font * 40 ), ImGuiCond_FirstUseEver );
	if ( ImGui::Begin( "Find / Replace Texture(s)", &g_shown ) ) {
		g_visible = g_shown;
		if ( g_dirty ) {
			if ( !ImGui::IsAnyMouseDown() && ImGui::GetTime() > g_counted + .2 ) // not for every step of a drag
				count();
			else
				UI_requestFrame();
		}
		drawPair();
		drawButtons();
		drawUsed();
	}
	ImGui::End();
}
