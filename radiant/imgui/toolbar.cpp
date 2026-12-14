/*
   The toolbar of the ImGui editor: the core's main toolbar and the plugins' buttons (maintoolbar.h) in a
   strip under the menu bar, wrapped onto more rows when the window is narrow. Icons are the SVG files of
   the bitmaps folders, rasterized with nanosvg for the display's pixel density. Right click: the
   buttons to show (preference "ToolbarHiddenButtons", as Qt's toolbar menu).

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

struct Item
{
	Kind kind;
	CopiedString description; // first line: the tooltip's title
	CopiedString icon;
	CopiedString command;
	bool plugin;
	mutable bool checked = false; // a plugin's toggle button: changed by its clicks (the plugin cannot set it), as Qt
};
std::vector<Item> g_items;

class Recorder : public Toolbar
{
	bool m_plugin;
public:
	explicit Recorder( bool plugin ) : m_plugin( plugin ){
	}
	void button( const char* description, const char* icon, const char* commandName ) override {
		g_items.push_back( { Kind::button, description, icon, commandName, m_plugin } );
		command_connect_accelerator( commandName );
	}
	void toggleButton( const char* description, const char* icon, const char* commandName ) override {
		g_items.push_back( { Kind::toggle, description, icon, commandName, m_plugin } );
		toggle_add_accelerator( commandName );
	}
	void pluginToggleButton( const char* description, const char* icon, const char* commandName ) override {
		g_items.push_back( { Kind::pluginToggle, description, icon, commandName, m_plugin } );
		command_connect_accelerator( commandName );
	}
	void separator() override {
		g_items.push_back( { Kind::separator, "", "", "", m_plugin } );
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

/// the items to draw: shown buttons, separators only between two shown groups
std::vector<const Item*> shownItems(){
	std::vector<const Item*> shown;
	bool pendingSeparator = false;
	for ( const Item& item : g_items ) {
		if ( item.kind == Kind::separator ) {
			pendingSeparator = !shown.empty();
			continue;
		}
		if ( Toolbar_buttonHidden( item.command.c_str() ) )
			continue;
		if ( pendingSeparator || ( !shown.empty() && shown.back()->plugin != item.plugin ) ) // the plugins' buttons: after a separator
			shown.push_back( nullptr );
		pendingSeparator = false;
		shown.push_back( &item );
	}
	return shown; // nullptr: a separator
}

void contextMenu(){
	if ( !ImGui::BeginPopupContextWindow( "##toolbarmenu", ImGuiPopupFlags_MouseButtonRight ) )
		return;
	ImGui::PushItemFlag( ImGuiItemFlags_AutoClosePopups, false ); // several in a row, as Qt's menu
	bool plugin = false;
	for ( const Item& item : g_items ) {
		if ( item.kind == Kind::separator )
			continue;
		if ( item.plugin && !plugin ) {
			plugin = true;
			ImGui::Separator();
		}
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
	Recorder main( false );
	MainToolbar_construct( main, style );
	Recorder plugins( true );
	PluginToolbar_construct( plugins );
}

bool UI_iconButton( const char* id, const char* icon, float size, bool selected, const char* fallback ){
	const ImGuiStyle& style = ImGui::GetStyle();
	if ( selected )
		ImGui::PushStyleColor( ImGuiCol_Button, style.Colors[ImGuiCol_ButtonActive] );
	bool clicked;
	if ( const GLuint texture = Icon_texture( icon, int( std::ceil( size * ImGui::GetIO().DisplayFramebufferScale.x ) ) ) )
		clicked = ImGui::ImageButton( id, ImTextureRef( ImTextureID( texture ) ), ImVec2( size, size ) );
	else
		clicked = ImGui::Button( StringStream<64>( fallback, "##", id ) );
	if ( selected )
		ImGui::PopStyleColor();
	return clicked;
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

void Toolbar_draw(){
	const ImGuiStyle& style = ImGui::GetStyle();
	const float iconSize = std::round( ImGui::GetFontSize() * 1.25f );
	const int pixels = int( std::ceil( iconSize * ImGui::GetIO().DisplayFramebufferScale.x ) );
	const float buttonWidth = iconSize + style.FramePadding.x * 2;
	const float separatorWidth = style.ItemSpacing.x + 1;
	const float rowHeight = iconSize + style.FramePadding.y * 2;
	const std::vector<const Item*> shown = shownItems();

	// rows for the viewport's width
	ImGuiViewport* viewport = ImGui::GetMainViewport();
	const float width = viewport->WorkSize.x - style.WindowPadding.x * 2;
	int rows = 1;
	{
		float x = 0;
		for ( const Item* item : shown ) {
			const float w = item == nullptr ? separatorWidth : buttonWidth;
			if ( x > 0 && x + w > width ) {
				++rows;
				x = 0;
			}
			x += w + style.ItemSpacing.x;
		}
	}
	const float height = rows * rowHeight + ( rows - 1 ) * style.ItemSpacing.y + style.WindowPadding.y * 2;

	if ( ImGui::BeginViewportSideBar( "##toolbar", viewport, ImGuiDir_Up, height,
	                                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar ) ) {
		float x = 0;
		for ( const Item* item : shown ) {
			const float w = item == nullptr ? separatorWidth : buttonWidth;
			if ( x > 0 && x + w > width )
				x = 0; // the next row
			else if ( x > 0 )
				ImGui::SameLine();
			x += w + style.ItemSpacing.x;
			if ( item == nullptr ) {
				ImGui::SeparatorEx( ImGuiSeparatorFlags_Vertical );
				continue;
			}
			const bool checked = item->kind == Kind::toggle ? MenuTree_toggleState( item->command.c_str() )
			                   : item->kind == Kind::pluginToggle && item->checked;
			if ( checked )
				ImGui::PushStyleColor( ImGuiCol_Button, style.Colors[ImGuiCol_ButtonActive] );
			bool clicked;
			if ( const GLuint texture = Icon_texture( item->icon.c_str(), pixels ) )
				clicked = ImGui::ImageButton( item->command.c_str(), ImTextureRef( ImTextureID( texture ) ), ImVec2( iconSize, iconSize ) );
			else // no icon: the command's first letters
				clicked = ImGui::Button( StringStream<64>( StringRange( item->command.c_str(), std::min<std::size_t>( 3, string_length( item->command.c_str() ) ) ),
				                                           "##", item->command.c_str() ), ImVec2( buttonWidth, rowHeight ) );
			if ( checked )
				ImGui::PopStyleColor();
			if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
				ImGui::SetTooltip( "%s", tooltip( *item ).c_str() );
			if ( clicked ) {
				if ( item->kind == Kind::pluginToggle )
					item->checked = !item->checked;
				const Callback<void()> callback = itemCommand( *item ).m_callback;
				UI_postCall( [callback](){ callback(); } );
			}
		}
		contextMenu();
	}
	ImGui::End();
}
