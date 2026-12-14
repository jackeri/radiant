/*
   Copyright (C) 1999-2006 Id Software, Inc. and contributors.
   For a list of contributors, see the accompanying CONTRIBUTORS file.

   This file is part of GtkRadiant.

   GtkRadiant is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.

   GtkRadiant is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with GtkRadiant; if not, write to the Free Software
   Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 */


#pragma once

/// \file
/// The texture browser's state, shared by the core (texwindow.cpp) and the UI windows showing it.

#include <set>
#include <vector>
#include "string/string.h"
#include "os/path.h"
#include "generic/callback.h"
#include "texturelib.h"
#include "toggleitem.h"
#include "importexport.h"
#include "preferences.h"
#include "igl.h"
#include "ishaders.h"
#include "viewinput.h"
#include "xml/xmltextags.h"

inline bool string_equal_start( const char* string, StringRange start ){
	return string_equal_n( string, start.data(), start.size() );
}

// sort case insensitively, as it is user friendly
// still preserve unequal names, as it is needed for linux case sensitive FS
struct TextureGroups_compare
{
	bool operator()( const CopiedString& a, const CopiedString& b ) const {
		const int cmp_nocase = string_compare_nocase( a.c_str(), b.c_str() );
		if( cmp_nocase != 0 )
			return cmp_nocase < 0;
		else
			return string_less( a.c_str(), b.c_str() );
	}
};

typedef std::set<CopiedString, TextureGroups_compare> TextureGroups;

inline void TextureGroups_addWad( TextureGroups& groups, const char* archive ){
	if ( path_extension_is( archive, "wad" ) ) {
#if 1
		groups.insert( archive );
#else
		CopiedString archiveBaseName( PathFilename( archive ) );
		groups.insert( archiveBaseName );
#endif
	}
}
typedef ReferenceCaller<TextureGroups, void(const char*), TextureGroups_addWad> TextureGroupsAddWadCaller;

inline void TextureGroups_addShader( TextureGroups& groups, const char* shaderName ){
	const char* texture = path_make_relative( shaderName, "textures/" );
	if ( texture != shaderName ) {
		const char* last = path_remove_directory( texture );
		if ( !string_empty( last ) ) {
			groups.insert( CopiedString( StringRange( texture, --last ) ) );
		}
	}
}
typedef ReferenceCaller<TextureGroups, void(const char*), TextureGroups_addShader> TextureGroupsAddShaderCaller;

inline void TextureGroups_addDirectory( TextureGroups& groups, const char* directory ){
	groups.insert( directory );
}
typedef ReferenceCaller<TextureGroups, void(const char*), TextureGroups_addDirectory> TextureGroupsAddDirectoryCaller;

extern bool g_TextureBrowser_shaderlistOnly;
extern bool g_TextureBrowser_fixedSize;
extern bool g_TextureBrowser_filterNotex;
extern bool g_TextureBrowser_enableAlpha;
extern bool g_TextureBrowser_filter_searchFromStart;


enum StartupShaders
{
	STARTUPSHADERS_NONE = 0,
	STARTUPSHADERS_COMMON,
};


class TextureBrowser;
// implemented by the UI
/// scroll bar range 0..max, position, page size
void TextureBrowser_updateScrollbar( int max, int value, int page );

class TextureBrowser
{
	int m_originy;
	int m_nTotalHeight;
public:
	int m_width, m_height;

	CopiedString m_shader;    // current shader

	ViewWindow* m_window{}; ///< the UI window showing the textures
	CopiedString m_filter_string;

	std::vector<CopiedString> m_recent_folders;

	std::set<CopiedString> m_all_tags;
	std::vector<CopiedString> m_copied_tags;
	std::set<CopiedString> m_found_shaders;

	ToggleItem m_hideunused_item;
	ToggleItem m_showshaders_item;
	ToggleItem m_showtextures_item;
	ToggleItem m_showshaderlistonly_item;
	ToggleItem m_fixedsize_item;
	ToggleItem m_filternotex_item;
	ToggleItem m_enablealpha_item;
	ToggleItem m_tags_item;
	ToggleItem m_filter_searchFromStart_item;

	bool m_heightChanged;
	bool m_originInvalid;

	Vector3 m_color_textureback;
	// the increment step we use against the wheel mouse
	int m_mouseWheelScrollIncrement;
	std::size_t m_textureScale;

	bool m_showShaders;
	bool m_showTextures;
	bool m_showTextureScrollbar;
	StartupShaders m_startupShaders;
	// if true, the texture window will only display in-use shaders
	// if false, all the shaders in memory are displayed
	bool m_hideUnused;
	bool m_searchedTags;    // flag to show m_found_shaders
	bool m_tags;            // whether to show tags gui
	bool m_move_started;
	int m_move_amount;
	// The uniform size (in pixels) that textures are resized to when m_resizeTextures is true.
	int m_uniformTextureSize;
	int m_uniformTextureMinSize;

	bool m_hideNonShadersInCommon;

	static bool wads;

	TextureBrowser() :
		m_hideunused_item( BoolExportCaller( m_hideUnused ) ),
		m_showshaders_item( BoolExportCaller( m_showShaders ) ),
		m_showtextures_item( BoolExportCaller( m_showTextures ) ),
		m_showshaderlistonly_item( BoolExportCaller( g_TextureBrowser_shaderlistOnly ) ),
		m_fixedsize_item( BoolExportCaller( g_TextureBrowser_fixedSize ) ),
		m_filternotex_item( BoolExportCaller( g_TextureBrowser_filterNotex ) ),
		m_enablealpha_item( BoolExportCaller( g_TextureBrowser_enableAlpha ) ),
		m_tags_item( BoolExportCaller( m_tags ) ),
		m_filter_searchFromStart_item( BoolExportCaller( g_TextureBrowser_filter_searchFromStart ) ),
		m_heightChanged( true ),
		m_originInvalid( true ),
		m_color_textureback( 0.25f, 0.25f, 0.25f ),
		m_mouseWheelScrollIncrement( 64 ),
		m_textureScale( 50 ),
		m_showShaders( true ),
		m_showTextures( true ),
		m_showTextureScrollbar( true ),
		m_startupShaders( STARTUPSHADERS_NONE ),
		m_hideUnused( false ),
		m_searchedTags( false ),
		m_tags( false ),
		m_move_started( false ),
		m_uniformTextureSize( 160 ),
		m_uniformTextureMinSize( 48 ),
		m_hideNonShadersInCommon( true ){
	}
	void queueDraw() const {
		if ( m_window != nullptr )
			m_window->queueDraw();
	}
	void draw();
	void setOriginY( int originy ){
		m_originy = originy;
		clampOriginY();
		updateScroll();
		queueDraw();
	}
private:
	void clampOriginY(){
		const int minOrigin = std::min( m_height - totalHeight(), 0 );
		m_originy = std::clamp( m_originy, minOrigin, 0 );
	}
	void evaluateHeight();
	int totalHeight(){
		evaluateHeight();
		return m_nTotalHeight;
	}
public:
	int getOriginY(){
		if ( m_originInvalid ) {
			m_originInvalid = false;
			clampOriginY();
			updateScroll();
		}
		return m_originy;
	}
	void heightChanged(){
		m_heightChanged = true;
		updateScroll();
		queueDraw();
	}
	void updateScroll(){
		if ( m_showTextureScrollbar ) {
			const int total_height = std::max( totalHeight(), m_height );
			TextureBrowser_updateScrollbar( total_height - m_height, - getOriginY(), m_height );
		}
	}
	// Return the display width of a texture in the texture browser
	auto getTextureWH( const qtexture_t* tex ) const {
		// Don't use uniform size
		int W = std::max( std::size_t( 1 ), tex->width * m_textureScale / 100 );
		int H = std::max( std::size_t( 1 ), tex->height * m_textureScale / 100 );

		if ( g_TextureBrowser_fixedSize ){
			if	( W >= H ) {
				// Texture is square, or wider than it is tall
				if ( W > m_uniformTextureSize ){
					H = m_uniformTextureSize * H / W;
					W = m_uniformTextureSize;
				}
				else if ( W < m_uniformTextureMinSize ){
					H = m_uniformTextureMinSize * H / W;
					W = m_uniformTextureMinSize;
				}
			}
			else {
				// Texture taller than it is wide
				if ( H > m_uniformTextureSize ){
					W = m_uniformTextureSize * W / H;
					H = m_uniformTextureSize;
				}
				else if ( H < m_uniformTextureMinSize ){
					W = m_uniformTextureMinSize * W / H;
					H = m_uniformTextureMinSize;
				}
			}
		}
		return std::pair( W, H );
	}
};

extern TextureBrowser g_TexBro;
extern XmlTagBuilder TagBuilder;
extern CopiedString g_TextureBrowser_currentDirectory;

inline const char* TextureBrowser_getCommonShadersName(){
	static const char* const value = string_empty( g_pGameDescription->getKeyValue( "common_shaders_name" ) )
	                                             ? "Common"
								                 : g_pGameDescription->getKeyValue( "common_shaders_name" );
	return value;
}

inline const char* TextureBrowser_getCommonShadersDir(){
	static const char* const value = string_empty( g_pGameDescription->getKeyValue( "common_shaders_dir" ) )
	                                             ? "common/"
								                 : g_pGameDescription->getKeyValue( "common_shaders_dir" );
	return value;
}

inline int TextureBrowser_fontHeight(){
	return GlobalOpenGL().m_font->getPixelHeight();
}


void TextureGroups_constructTreeView( TextureGroups& groups );
IShader* Texture_At( TextureBrowser& textureBrowser, int mx, int my );
void SelectTexture( TextureBrowser& textureBrowser, int mx, int my, bool texturizeSelection );
/// as a click on the shader in the browser: selects it, and \p apply: applies it to the selection
/// (not while Find / Replace is open, which takes the click)
void TextureBrowser_selectShader( const char* shader, bool apply );
void TextureBrowser_Tracking_MouseDown( TextureBrowser& textureBrowser );
void TextureBrowser_Tracking_MouseUp( TextureBrowser& textureBrowser );
/// opens the shader of the texture at the point in a text editor, \p external: in the external one
void TextureBrowser_ViewShader( TextureBrowser& textureBrowser, bool external, int pointx, int pointy );
void TextureBrowser_ShowDirectory( const char* directory );
void TextureBrowser_ShowDirectoryOfShader( TextureBrowser& texBro, const char* shader );
void TextureBrowser_ShowStartupShaders();
void TextureBrowser_SetHideUnused( TextureBrowser& textureBrowser, bool hideUnused );
void TextureBrowser_activeShadersChanged( TextureBrowser& textureBrowser );
void TexturePath_loadTexture( const char* name );
void TextureBrowser_checkTagFile();
void TextureBrowser_SetNotex();

/// the browser's View menu (also sets m_showShaders for games without that choice)
void TextureBrowser_constructViewMenu( class Menu* menu );
/// the menu of the tags list
void TextureBrowser_constructTagsMenu( class Menu* menu );

// implemented by the UI
void TextureBrowser_showScrollbar( bool show );
/// the tags list is the current tab
bool TextureBrowser_tagsShown();
void TextureBrowser_tagsSetCheckboxesForShader( const char *shader );
void TextureBrowser_tagsEnableGui( bool enable );
/// rebuilds the texture directory tree
void TextureBrowser_constructTreeStore();
void TextureBrowser_updateTitle();
void TextureBrowser_toggleShow();
/// the filter's match mode (SearchFromStart) changed
void TextureBrowser_filterModeChanged();
/// registers the commands of the UI (tags list editing, showing the browser)
void TextureBrowser_constructUI();
