/*
   The texture browser's quick bar (beyond Qt): a row above the textures with the favourite textures
   (starred from the texture menu, kept in order) and then the recently used ones (the browser's selected
   texture, newest first, the favourites left out). A click selects and applies the texture as a click in
   the browser does, a middle click only selects it; the right click menu stars, removes, opens the
   shader's folder. Both lists are preferences; the bar is hidden while both are empty.

   The bar holds a reference to each shader it shows (their textures are drawn); they are let go when the
   shader system unrealises (refresh, game change) and taken again when drawn.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "texturequickbar.h"
#include "ui.h"

#include "texwindow.h"
#include "texturebrowser.h"
#include "texturelib.h"
#include "ishaders.h"
#include "moduleobserver.h"
#include "preferencesystem.h"
#include "stringio.h"
#include "string/string.h"

#include "imgui.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

constexpr std::size_t c_recentMax = 16;

struct QuickTexture
{
	CopiedString name;
	IShader* shader = nullptr; ///< a reference, taken when drawn
};
std::vector<QuickTexture> g_favourites;
std::vector<QuickTexture> g_recent; ///< newest first, no favourites
CopiedString g_favouritesPref;      ///< the lists as the preferences store them: names separated by ';'
CopiedString g_recentPref;
bool g_shown = true;                ///< preference ImGuiTextureQuickBar
/// attach() does not say whether the shaders are loaded; they are, whenever frames are drawn (they are only
/// unloaded inside a command, refresh or game change, which tells the observer)
bool g_shadersRealised = true;

void release( std::vector<QuickTexture>& list ){
	for ( QuickTexture& texture : list )
		if ( texture.shader != nullptr ) {
			texture.shader->DecRef();
			texture.shader = nullptr;
		}
}

class ShaderObserver : public ModuleObserver
{
public:
	void realise() override {
		g_shadersRealised = true;
	}
	void unrealise() override {
		g_shadersRealised = false;
		release( g_favourites );
		release( g_recent );
	}
};
ShaderObserver g_shaderObserver;

std::vector<QuickTexture> parse( const char* text ){
	std::vector<QuickTexture> list;
	std::string names( text );
	for ( std::size_t start = 0; start < names.size(); ) {
		std::size_t end = names.find( ';', start );
		if ( end == std::string::npos )
			end = names.size();
		if ( end > start )
			list.push_back( { CopiedString( names.substr( start, end - start ).c_str() ) } );
		start = end + 1;
	}
	return list;
}

void store( const std::vector<QuickTexture>& list, CopiedString& pref ){
	std::string names;
	for ( const QuickTexture& texture : list )
		names.append( names.empty() ? "" : ";" ).append( texture.name.c_str() );
	pref = names.c_str();
}

auto find( std::vector<QuickTexture>& list, const char* name ){
	return std::find_if( list.begin(), list.end(), [name]( const QuickTexture& texture ){ return string_equal( texture.name.c_str(), name ); } );
}

void erase( std::vector<QuickTexture>& list, const char* name ){
	if ( const auto it = find( list, name ); it != list.end() ) {
		if ( it->shader != nullptr )
			it->shader->DecRef();
		list.erase( it );
	}
}

void clearRecent(){
	release( g_recent );
	g_recent.clear();
	store( g_recent, g_recentPref );
}

/// right click menu of a texture of the bar
void drawItemMenu( const CopiedString& name, bool favourite ){
	ImGui::TextDisabled( "%s", name.c_str() );
	ImGui::Separator();
	if ( ImGui::MenuItem( "Favourite", nullptr, favourite ) )
		UI_postCall( [name, favourite](){ TextureQuickBar_setFavourite( name.c_str(), !favourite ); } );
	if ( !favourite && ImGui::MenuItem( "Remove from Recent" ) )
		UI_postCall( [name](){ erase( g_recent, name.c_str() ); store( g_recent, g_recentPref ); } );
	if ( ImGui::MenuItem( "Clear Recent", nullptr, false, !g_recent.empty() ) )
		UI_postCall( clearRecent );
	ImGui::Separator();
	if ( ImGui::MenuItem( "-> Shader's Folder", nullptr, false, !TextureBrowser::wads ) )
		UI_postCall( [name](){ TextureBrowser_ShowDirectoryOfShader( g_TexBro, name.c_str() ); } );
}

/// one texture: its image fitted in a square of \p size, the input, tooltip and menu
void drawItem( QuickTexture& texture, bool favourite, float size ){
	if ( texture.shader == nullptr && g_shadersRealised )
		texture.shader = QERApp_Shader_ForName( texture.name.c_str() ); // a reference
	ImGui::PushID( texture.name.c_str() );
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	ImGui::InvisibleButton( "##texture", ImVec2( size, size ), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle );
	const bool hovered = ImGui::IsItemHovered();
	const CopiedString name = texture.name; // the lists may change below
	if ( ImGui::IsItemClicked( ImGuiMouseButton_Left ) || ImGui::IsItemClicked( ImGuiMouseButton_Middle ) ) {
		const bool apply = ImGui::IsItemClicked( ImGuiMouseButton_Left );
		UI_postCall( [name, apply](){ TextureBrowser_selectShader( name.c_str(), apply ); } );
	}

	ImDrawList* draw = ImGui::GetWindowDrawList();
	const ImVec2 max( pos.x + size, pos.y + size );
	const ImGuiStyle& style = ImGui::GetStyle();
	draw->AddRectFilled( pos, max, ImGui::GetColorU32( hovered ? ImGuiCol_ButtonHovered : ImGuiCol_FrameBg ) );
	const qtexture_t* q = texture.shader != nullptr ? texture.shader->getTexture() : nullptr;
	if ( q != nullptr && q->texture_number != 0 && q->width > 0 && q->height > 0 ) {
		const float inner = size - 4;
		const float scale = inner / float( std::max( q->width, q->height ) );
		const ImVec2 imageSize( q->width * scale, q->height * scale );
		const ImVec2 imageMin( pos.x + ( size - imageSize.x ) / 2, pos.y + ( size - imageSize.y ) / 2 );
		draw->AddImage( ImTextureRef( ImTextureID( q->texture_number ) ), imageMin, ImVec2( imageMin.x + imageSize.x, imageMin.y + imageSize.y ) );
	}
	else {
		draw->AddText( ImVec2( pos.x + 3, pos.y + 3 ), ImGui::GetColorU32( ImGuiCol_TextDisabled ), "?" );
	}
	if ( favourite ) { // a corner mark
		const float mark = size * 0.28f;
		draw->AddTriangleFilled( ImVec2( max.x - mark, pos.y ), ImVec2( max.x, pos.y ), ImVec2( max.x, pos.y + mark ), IM_COL32( 240, 190, 40, 255 ) );
	}
	if ( string_equal( name.c_str(), g_TexBro.m_shader.c_str() ) )
		draw->AddRect( pos, max, ImGui::GetColorU32( ImGuiCol_PlotHistogram ), 0.0f, ImDrawFlags_None, 2.0f );

	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) ) {
		ImGui::BeginTooltip();
		ImGui::TextUnformatted( name.c_str() );
		if ( q != nullptr )
			ImGui::TextDisabled( "%zu x %zu%s", q->width, q->height, favourite ? ", favourite" : "" );
		ImGui::TextDisabled( "Click: apply to the selection; middle click: select only; right click: menu" );
		ImGui::EndTooltip();
	}
	if ( ImGui::BeginPopupContextItem( "##menu" ) ) {
		drawItemMenu( name, favourite );
		ImGui::EndPopup();
	}
	ImGui::PopID();
	ImGui::SameLine( 0, style.ItemSpacing.x / 2 );
}

} // namespace

void TextureQuickBar_construct(){
	PreferenceSystem& preferences = GlobalPreferenceSystem();
	preferences.registerPreference( "ImGuiTextureFavourites", CopiedStringImportStringCaller( g_favouritesPref ), CopiedStringExportStringCaller( g_favouritesPref ) );
	preferences.registerPreference( "ImGuiTextureRecent", CopiedStringImportStringCaller( g_recentPref ), CopiedStringExportStringCaller( g_recentPref ) );
	preferences.registerPreference( "ImGuiTextureQuickBar", BoolImportStringCaller( g_shown ), BoolExportStringCaller( g_shown ) );
	g_favourites = parse( g_favouritesPref.c_str() );
	g_recent = parse( g_recentPref.c_str() );
	std::erase_if( g_recent, []( const QuickTexture& texture ){ return TextureQuickBar_isFavourite( texture.name.c_str() ); } );
	store( g_recent, g_recentPref );
	GlobalShaderSystem().attach( g_shaderObserver );
}

void TextureQuickBar_destroy(){
	release( g_favourites );
	release( g_recent );
	GlobalShaderSystem().detach( g_shaderObserver );
}

void TextureQuickBar_update(){
	static bool s_started = false;
	static CopiedString s_last;
	const char* shader = g_TexBro.m_shader.c_str();
	if ( string_equal( shader, s_last.c_str() ) )
		return;
	s_last = shader;
	if ( !std::exchange( s_started, true ) ) // the texture selected at startup: not used yet
		return;
	if ( string_empty( shader ) || shader[string_length( shader ) - 1] == '/' || find( g_favourites, shader ) != g_favourites.end() )
		return;
	QuickTexture texture{ shader };
	if ( const auto it = find( g_recent, shader ); it != g_recent.end() ) { // to the front, keeping its reference
		texture = *it;
		g_recent.erase( it );
	}
	g_recent.insert( g_recent.begin(), texture );
	while ( g_recent.size() > c_recentMax ) {
		if ( g_recent.back().shader != nullptr )
			g_recent.back().shader->DecRef();
		g_recent.pop_back();
	}
	store( g_recent, g_recentPref );
}

void TextureQuickBar_draw(){
	if ( !g_shown || ( g_favourites.empty() && g_recent.empty() ) )
		return;
	const ImGuiStyle& style = ImGui::GetStyle();
	const float size = std::floor( ImGui::GetFontSize() * 2.8f );
	ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( style.ItemSpacing.x / 2, 3 ) );
	ImGui::BeginChild( "##quickbar", ImVec2( 0, size + 6 + style.ScrollbarSize ), ImGuiChildFlags_AlwaysUseWindowPadding,
	                   ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse );
	ImGui::PopStyleVar();
	if ( ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel != 0 ) // the wheel scrolls along the bar
		ImGui::SetScrollX( ImGui::GetScrollX() - ImGui::GetIO().MouseWheel * size );
	for ( std::size_t i = 0; i < g_favourites.size(); ++i )
		drawItem( g_favourites[i], true, size );
	if ( !g_favourites.empty() && !g_recent.empty() ) { // between the two lists
		const ImVec2 pos = ImGui::GetCursorScreenPos();
		ImGui::GetWindowDrawList()->AddLine( ImVec2( pos.x + 2, pos.y + 4 ), ImVec2( pos.x + 2, pos.y + size - 4 ), ImGui::GetColorU32( ImGuiCol_Separator ), 2 );
		ImGui::Dummy( ImVec2( 4, size ) );
		ImGui::SameLine( 0, style.ItemSpacing.x / 2 );
	}
	for ( std::size_t i = 0; i < g_recent.size(); ++i )
		drawItem( g_recent[i], false, size );
	ImGui::NewLine();
	ImGui::EndChild();
}

void TextureQuickBar_menuItem(){
	ImGui::MenuItem( "Favourite && Recent Textures Bar", nullptr, &g_shown );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "The bar over the textures: favourites (star them from a texture's right click menu), then the recently used" );
}

bool TextureQuickBar_isFavourite( const char* shader ){
	return find( g_favourites, shader ) != g_favourites.end();
}

void TextureQuickBar_setFavourite( const char* shader, bool favourite ){
	if ( favourite == TextureQuickBar_isFavourite( shader ) )
		return;
	if ( favourite ) {
		QuickTexture texture{ shader };
		if ( const auto it = find( g_recent, shader ); it != g_recent.end() ) { // moves from the recent ones
			texture = *it;
			g_recent.erase( it );
		}
		g_favourites.push_back( texture );
	}
	else {
		erase( g_favourites, shader );
	}
	store( g_favourites, g_favouritesPref );
	store( g_recent, g_recentPref );
	g_shown = true; // starring shows the bar
	UI_requestFrame();
}
