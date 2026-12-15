/*
   The toolbars of the ImGui editor: the core's main toolbar and the plugins' buttons (maintoolbar.h) in a
   strip under the menu bar, wrapped onto more rows when the window is narrow; the filter toolbar in a
   strip on the right, wrapped onto more columns when the window is short (as Qt's). Icons are the SVG
   files of the bitmaps folders, rasterized with nanosvg for the display's pixel density. Right click: a
   button's own action if it has one (filter toolbar), else the buttons to show (preference
   "ToolbarHiddenButtons", as Qt's toolbar menu).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "menutree.h"

#include "commands.h"
#include "mainframe.h"
#include "igl.h"
#include "maintoolbar.h"
#include "os/file.h"
#include "os/path.h"
#include "preferencesystem.h"
#include "stream/stringstream.h"
#include "string/string.h"
#include "generic/callback.h"
#include "stringio.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#pragma GCC diagnostic push // vendored code, kept unchanged
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wcast-align"
#include "nanosvg/nanosvg.h"
#include "nanosvg/nanosvgrast.h"
#pragma GCC diagnostic pop

namespace
{

// ---- icons ---------------------------------------------------------------------------------------------

struct Icon
{
	GLuint texture = 0;
	int pixels = 0; // rasterized size (square)
	bool missing = false;
};
std::map<CopiedString, Icon> g_icons;

bool file_read( const char* path, std::string& text ){
	std::ifstream file( path, std::ios::binary );
	if ( !file )
		return false;
	text.assign( std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() );
	return true;
}

/// the icon \p name (any extension; the .svg of the bitmaps folders) as a texture of \p pixels square; 0 if
/// there is none
GLuint Icon_texture( const char* name, int pixels ){
	Icon& icon = g_icons[CopiedString( StringStream<64>( PathExtensionless( name ), '@', pixels ) )]; // one texture per size
	if ( icon.missing || ( icon.texture != 0 && icon.pixels == pixels ) )
		return icon.texture;

	NSVGimage* image = nullptr;
	for ( const char* folder : { "bitmaps/", "plugins/bitmaps/" } ) {
		std::string svg;
		if ( !file_read( StringStream( AppPath_get(), folder, PathExtensionless( name ), ".svg" ), svg ) )
			continue;
		if ( Theme_lightIcons() ) // the colours Qt's light icons change (Bitmaps_generateLight)
			for ( const auto [from, to] : { std::pair{ "#c0c0c0", "#808080" }, { "#8E8E8F", "#656565" }, { "#f2d230", "#ccb128" } } )
				for ( std::size_t i = 0; ( i = svg.find( from, i ) ) != std::string::npos; i += strlen( to ) )
					svg.replace( i, strlen( from ), to );
		if ( ( image = nsvgParse( svg.data(), "px", 96 ) ) != nullptr ) // nsvgParse changes the text
			break;
	}
	if ( image == nullptr || image->width <= 0 || image->height <= 0 ) {
		if ( image != nullptr )
			nsvgDelete( image );
		icon.missing = true;
		return 0;
	}
	// fit the larger side, centred
	const float scale = pixels / std::max( image->width, image->height );
	std::vector<unsigned char> rgba( std::size_t( pixels ) * pixels * 4, 0 );
	NSVGrasterizer* rasterizer = nsvgCreateRasterizer();
	nsvgRasterize( rasterizer, image, ( pixels - image->width * scale ) / 2, ( pixels - image->height * scale ) / 2, scale,
	               rgba.data(), pixels, pixels, pixels * 4 );
	nsvgDeleteRasterizer( rasterizer );
	nsvgDelete( image );

	if ( icon.texture == 0 )
		gl().glGenTextures( 1, &icon.texture );
	gl().glBindTexture( GL_TEXTURE_2D, icon.texture );
	gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
	gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	gl().glPixelStorei( GL_UNPACK_ALIGNMENT, 4 );
	gl().glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA, pixels, pixels, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data() );
	gl().glBindTexture( GL_TEXTURE_2D, 0 );
	icon.pixels = pixels;
	return icon.texture;
}

// ---- items ---------------------------------------------------------------------------------------------

enum class Kind { button, toggle, pluginToggle, separator };
enum class Bar { main, filter, plugin }; // in the order of Qt's toolbar menu

struct Item
{
	Kind kind;
	CopiedString description; // first line: the tooltip's title
	CopiedString icon;
	CopiedString command;
	Bar bar;
	std::function<void()> rightClick; // empty: the toolbar's menu
	mutable bool checked = false; // a plugin's toggle button: changed by its clicks (the plugin cannot set it), as Qt
};
std::vector<Item> g_items;

class Recorder : public Toolbar
{
	Bar m_bar;
public:
	explicit Recorder( Bar bar ) : m_bar( bar ){
	}
	void button( const char* description, const char* icon, const char* commandName ) override {
		g_items.push_back( { Kind::button, description, icon, commandName, m_bar, {} } );
		command_connect_accelerator( commandName );
	}
	void toggleButton( const char* description, const char* icon, const char* commandName ) override {
		g_items.push_back( { Kind::toggle, description, icon, commandName, m_bar, {} } );
		toggle_add_accelerator( commandName );
	}
	void pluginToggleButton( const char* description, const char* icon, const char* commandName ) override {
		g_items.push_back( { Kind::pluginToggle, description, icon, commandName, m_bar, {} } );
		command_connect_accelerator( commandName );
	}
	void separator() override {
		g_items.push_back( { Kind::separator, "", "", "", m_bar, {} } );
	}
	void rightClick( std::function<void()> action ) override {
		ASSERT_MESSAGE( !g_items.empty() && g_items.back().bar == m_bar && g_items.back().kind != Kind::separator, "right click without a button" );
		g_items.back().rightClick = std::move( action );
	}
};

const Command& itemCommand( const Item& item ){
	return item.kind == Kind::toggle ? GlobalToggles_find( item.command.c_str() ).m_command : GlobalCommands_find( item.command.c_str() );
}

/// the tooltip: the description's first line with the shortcut, then the rest (as Qt)
std::string tooltip( const Item& item ){
	const std::string description = item.description.c_str();
	const std::string shortcut = Shortcut_displayText( itemCommand( item ).m_accelerator );
	if ( shortcut.empty() )
		return description;
	const std::size_t end = description.find( '\n' );
	return description.substr( 0, end ) + " (" + shortcut + ")" + ( end == std::string::npos ? "" : description.substr( end ) );
}

/// the items to draw of the top strip (\p filter false: the main and plugin toolbars) or of the filter
/// strip: shown buttons, separators only between two shown groups
std::vector<const Item*> shownItems( bool filter ){
	std::vector<const Item*> shown;
	bool pendingSeparator = false;
	for ( const Item& item : g_items ) {
		if ( ( item.bar == Bar::filter ) != filter )
			continue;
		if ( item.kind == Kind::separator ) {
			pendingSeparator = !shown.empty();
			continue;
		}
		if ( Toolbar_buttonHidden( item.command.c_str() ) )
			continue;
		if ( pendingSeparator || ( !shown.empty() && shown.back()->bar != item.bar ) ) // the plugins' buttons: after a separator
			shown.push_back( nullptr );
		pendingSeparator = false;
		shown.push_back( &item );
	}
	return shown; // nullptr: a separator
}

/// the buttons to show, of all the toolbars
void contextMenu(){
	if ( !ImGui::BeginPopupContextWindow( "##toolbarmenu", ImGuiPopupFlags_MouseButtonRight ) )
		return;
	ImGui::PushItemFlag( ImGuiItemFlags_AutoClosePopups, false ); // several in a row, as Qt's menu
	std::vector<const Item*> items;
	for ( const Bar bar : { Bar::main, Bar::filter, Bar::plugin } )
		for ( const Item& item : g_items )
			if ( item.bar == bar && item.kind != Kind::separator )
				items.push_back( &item );
	for ( std::size_t i = 0; i < items.size(); ++i ) {
		const Item& item = *items[i];
		if ( i != 0 && items[i - 1]->bar != item.bar )
			ImGui::Separator();
		bool shown = !Toolbar_buttonHidden( item.command.c_str() );
		if ( ImGui::MenuItem( item.command.c_str(), nullptr, &shown ) )
			Toolbar_setButtonHidden( item.command.c_str(), !shown );
	}
	ImGui::PopItemFlag();
	ImGui::EndPopup();
}

} // namespace

void Toolbar_create(){
	GlobalPreferenceSystem().registerPreference( "ToolbarHiddenButtons", CopiedStringImportStringCaller( g_toolbarHiddenButtons ),
	                                             CopiedStringExportStringCaller( g_toolbarHiddenButtons ) );
	MainToolbarStyle style; // the ImGui editor has the console and texture browser windows and one 2D view
	Recorder main( Bar::main );
	MainToolbar_construct( main, style );
	Recorder filter( Bar::filter );
	FilterToolbar_construct( filter );
	Recorder plugins( Bar::plugin );
	PluginToolbar_construct( plugins );
}

bool UI_iconButton( const char* id, const char* icon, float size, bool selected, const char* fallback ){
	const ImGuiStyle& style = ImGui::GetStyle();
	if ( selected )
		ImGui::PushStyleColor( ImGuiCol_Button, style.Colors[ImGuiCol_ButtonActive] );
	bool clicked;
	if ( const GLuint texture = Icon_texture( icon, int( std::ceil( size * ImGui::GetWindowViewport()->FramebufferScale.x ) ) ) )
		clicked = ImGui::ImageButton( id, ImTextureRef( ImTextureID( texture ) ), ImVec2( size, size ) );
	else
		clicked = ImGui::Button( StringStream<64>( fallback, "##", id ) );
	if ( selected )
		ImGui::PopStyleColor();
	return clicked;
}

bool UI_icon( const char* icon, float size ){
	const GLuint texture = Icon_texture( icon, int( std::ceil( size * ImGui::GetWindowViewport()->FramebufferScale.x ) ) );
	if ( texture != 0 )
		ImGui::Image( ImTextureRef( ImTextureID( texture ) ), ImVec2( size, size ) );
	return texture != 0;
}

void Toolbar_iconsChanged(){
	for ( auto& [name, icon] : g_icons )
		if ( icon.texture != 0 )
			gl().glDeleteTextures( 1, &icon.texture );
	g_icons.clear();
}

void Toolbar_destroy(){
	Toolbar_iconsChanged();
}

namespace
{
/// draws a button; returns true if the pointer is over it and a right click is its own action
bool drawItem( const Item* item, float iconSize, int pixels, const ImVec2& buttonSize ){
	const ImGuiStyle& style = ImGui::GetStyle();
	const bool checked = item->kind == Kind::toggle ? MenuTree_toggleState( item->command.c_str() )
	                   : item->kind == Kind::pluginToggle && item->checked;
	const bool coloured = checked || Theme_flatToolbars();
	if ( coloured )
		ImGui::PushStyleColor( ImGuiCol_Button, checked ? style.Colors[ImGuiCol_ButtonActive] : ImVec4( 0, 0, 0, 0 ) );
	bool clicked;
	if ( const GLuint texture = Icon_texture( item->icon.c_str(), pixels ) )
		clicked = ImGui::ImageButton( item->command.c_str(), ImTextureRef( ImTextureID( texture ) ), ImVec2( iconSize, iconSize ) );
	else // no icon: the command's first letters
		clicked = ImGui::Button( StringStream<64>( StringRange( item->command.c_str(), std::min<std::size_t>( 3, string_length( item->command.c_str() ) ) ),
		                                           "##", item->command.c_str() ), buttonSize );
	if ( coloured )
		ImGui::PopStyleColor();
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "%s", tooltip( *item ).c_str() );
	if ( clicked ) {
		if ( item->kind == Kind::pluginToggle )
			item->checked = !item->checked;
		const Callback<void()> callback = itemCommand( *item ).m_callback;
		UI_postCall( [callback](){ callback(); } );
	}
	if ( !item->rightClick || !ImGui::IsItemHovered() )
		return false;
	if ( ImGui::IsMouseClicked( ImGuiMouseButton_Right ) )
		UI_postCall( item->rightClick );
	return true;
}

/// A strip of \p items along the viewport's top (horizontal) or right side, wrapped onto more rows or
/// columns where they do not fit. Returns true if the pointer is over it.
bool drawStrip( const char* id, const std::vector<const Item*>& items, bool vertical ){
	const ImGuiStyle& style = ImGui::GetStyle();
	const float iconSize = std::round( ImGui::GetFontSize() * 1.25f );
	const int pixels = int( std::ceil( iconSize * ImGui::GetIO().DisplayFramebufferScale.x ) );
	const ImVec2 buttonSize( iconSize + style.FramePadding.x * 2, iconSize + style.FramePadding.y * 2 );
	const float buttonLength = vertical ? buttonSize.y : buttonSize.x;
	const float spacing = vertical ? style.ItemSpacing.y : style.ItemSpacing.x;
	const float separatorLength = spacing + 1;

	// lines (rows or columns) for the space along the strip
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	const float length = ( vertical ? viewport->WorkSize.y - style.WindowPadding.y * 2 : viewport->WorkSize.x - style.WindowPadding.x * 2 );
	std::vector<std::size_t> lineStarts{ 0 };
	{
		float x = 0;
		for ( std::size_t i = 0; i < items.size(); ++i ) {
			const float w = items[i] == nullptr ? separatorLength : buttonLength;
			if ( x > 0 && x + w > length ) {
				lineStarts.push_back( i );
				x = 0;
			}
			x += w + spacing;
		}
	}
	const int lines = int( lineStarts.size() );
	const float thickness = vertical
	                      ? lines * buttonSize.x + ( lines - 1 ) * style.ItemSpacing.x + style.WindowPadding.x * 2
	                      : lines * buttonSize.y + ( lines - 1 ) * style.ItemSpacing.y + style.WindowPadding.y * 2;

	bool hovered = false;
	if ( ImGui::BeginViewportSideBar( id, viewport, vertical ? ImGuiDir_Right : ImGuiDir_Up, thickness,
	                                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar ) ) {
		hovered = ImGui::IsWindowHovered();
		bool overAction = false;
		const ImVec2 origin = ImGui::GetCursorScreenPos();
		const ImU32 separatorColour = ImGui::GetColorU32( ImGuiCol_Separator );
		for ( int line = 0; line < lines; ++line ) {
			const std::size_t end = line + 1 < lines ? lineStarts[line + 1] : items.size();
			ImVec2 pos = vertical ? ImVec2( origin.x + line * ( buttonSize.x + style.ItemSpacing.x ), origin.y )
			                      : ImVec2( origin.x, origin.y + line * ( buttonSize.y + style.ItemSpacing.y ) );
			for ( std::size_t i = lineStarts[line]; i < end; ++i ) {
				if ( items[i] == nullptr ) { // a line across the strip, in the middle of its space
					const float at = std::floor( ( vertical ? pos.y : pos.x ) + separatorLength / 2 );
					ImGui::GetWindowDrawList()->AddLine( vertical ? ImVec2( pos.x, at ) : ImVec2( at, pos.y ),
					                                     vertical ? ImVec2( pos.x + buttonSize.x, at ) : ImVec2( at, pos.y + buttonSize.y ), separatorColour );
				}
				else {
					ImGui::SetCursorScreenPos( pos );
					overAction |= drawItem( items[i], iconSize, pixels, buttonSize );
				}
				const float w = items[i] == nullptr ? separatorLength : buttonLength;
				( vertical ? pos.y : pos.x ) += w + spacing;
			}
		}
		if ( !overAction || ImGui::IsPopupOpen( "##toolbarmenu" ) )
			contextMenu();
	}
	ImGui::End();
	return hovered;
}

bool g_filterHovered = false;
} // namespace

void Toolbar_draw(){
	drawStrip( "##toolbar", shownItems( false ), false );
}

void FilterToolbar_draw(){
	const bool hovered = drawStrip( "##filtertoolbar", shownItems( true ), true );
	// the pointer came over the strip: right clicks start again at a button's first texture
	if ( hovered && !g_filterHovered )
		FilterToolbar_pointerEntered();
	g_filterHovered = hovered;
}
