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

//
// Texture Window
//
// Leonardo Zide (leo@lokigames.com)
//

#include "texwindow.h"

#include "debugging/debugging.h"

#include "ifilesystem.h"
#include "igl.h"
#include "iarchive.h"
#include "moduleobserver.h"

#include <set>
#include <vector>

#include "signal/signal.h"
#include "math/vector.h"
#include "texturelib.h"
#include "string/string.h"
#include "shaderlib.h"
#include "os/file.h"
#include "os/path.h"
#include "stream/stringstream.h"
#include "textures.h"

#include "texturebrowser.h"
#include "toggleitem.h"
#include "importexport.h"

#include "error.h"
#include "qgl.h"
#include "select.h"
#include "plugin.h"
#include "uidialogs.h"
#include "mainframe.h"
#include "findtexturedialog.h"
#include "preferences.h"
#include "commands.h"

bool TextureBrowser::wads = false;

TextureBrowser g_TexBro;

bool g_TextureBrowser_shaderlistOnly = false;
bool g_TextureBrowser_fixedSize = true;
bool g_TextureBrowser_filterNotex = false;
bool g_TextureBrowser_enableAlpha = false;
bool g_TextureBrowser_filter_searchFromStart = false;

void ( *TextureBrowser_textureSelected )( const char* shader );


const char* TextureBrowser_GetSelectedShader(){
	return g_TexBro.m_shader.c_str();
}

void TextureBrowser_SetStatus( const char* name ){
	IShader* shader = QERApp_Shader_ForName( name );
	qtexture_t* q = shader->getTexture();
	const auto strTex = StringStream( ( string_equal_prefix_nocase( name, "textures/" )? name + 9 : name ),
	                                  " W: ", q->width,
	                                  " H: ", q->height );
	shader->DecRef();
	g_pParentWnd->SetStatusText( c_status_texture, strTex );
}

void TextureBrowser_Focus( TextureBrowser& textureBrowser, const char* name );

void TextureBrowser_SetSelectedShader( TextureBrowser& textureBrowser, const char* shader ){
	textureBrowser.m_shader = shader;
	TextureBrowser_SetStatus( shader );
	TextureBrowser_Focus( textureBrowser, shader );

	if ( FindTextureDialog_isOpen() ) {
		FindTextureDialog_selectTexture( shader );
	}

	if( TextureBrowser_tagsShown() )
		TextureBrowser_tagsSetCheckboxesForShader( shader );
}

void TextureBrowser_SetSelectedShader( const char* shader ){
	TextureBrowser_SetSelectedShader( g_TexBro, shader );
}


CopiedString g_TextureBrowser_currentDirectory;

/*
   ============================================================================

   TEXTURE LAYOUT

   TTimo: now based on a rundown through all the shaders
   NOTE: we expect the Active shaders count doesn't change during a Texture_StartPos .. Texture_NextPos cycle
   otherwise we may need to rely on a list instead of an array storage
   ============================================================================
 */

struct TextureLayout
{
// texture layout functions
// TTimo: now based on shaders
	int current_x = 8;
	int current_y = -4;
	int current_row = 0;

	auto nextPos( const TextureBrowser& textureBrowser, qtexture_t* current_texture ){
		const auto [nWidth, nHeight] = textureBrowser.getTextureWH( current_texture );
		if ( current_x + nWidth > textureBrowser.m_width - 8 && current_row ) { // go to the next row unless the texture is the first on the row
			current_x = 8;
			current_y -= current_row + TextureBrowser_fontHeight() + 1;//+4
			current_row = 0;
		}

		const int x = current_x;
		const int y = current_y;

		// Is our texture larger than the row? If so, grow the
		// row height to match it

		if ( current_row < nHeight ) {
			current_row = nHeight;
		}

		// never go less than 96, or the names get all crunched up
		current_x += std::max( nWidth, 96 ) + 8;

		return std::pair( x, y );
	}
};

bool Texture_filtered( const char* name, const TextureBrowser& textureBrowser ){
	const char* filter = textureBrowser.m_filter_string.c_str();
	if( string_empty( filter ) ){
		return false;
	}
	if( g_TextureBrowser_filter_searchFromStart ){
		if( string_equal_prefix_nocase( name, filter ) ){
			return false;
		}
	}
	else{
		if( string_in_string_nocase( name, filter ) != 0 ){
			return false;
		}
	}
	return true;
}

CopiedString g_notex;
CopiedString g_shadernotex;

// if texture_showinuse jump over non in-use textures
/*
bool show_shaders, bool show_textures, bool hideUnused, bool hideNonShadersInCommon
textureBrowser.m_showShaders, textureBrowser.m_showTextures, textureBrowser.m_hideUnused, textureBrowser.m_hideNonShadersInCommon
*/
bool Texture_IsShown( IShader* shader, const TextureBrowser& textureBrowser ){
	// filter notex / shadernotex images
	if ( g_TextureBrowser_filterNotex && ( string_equal( g_notex.c_str(), shader->getTexture()->name ) || string_equal( g_shadernotex.c_str(), shader->getTexture()->name ) ) ) {
		return false;
	}

	if ( !shader_equal_prefix( shader->getName(), "textures/" ) ) {
		return false;
	}

	if ( !textureBrowser.m_showShaders && !shader->IsDefault() ) {
		return false;
	}

	if ( !textureBrowser.m_showTextures && shader->IsDefault() ) {
		return false;
	}

	if ( textureBrowser.m_hideUnused && !shader->IsInUse() ) {
		return false;
	}

	if( textureBrowser.m_hideNonShadersInCommon && shader->IsDefault() && !shader->IsInUse() //&& g_TextureBrowser_currentDirectory != ""
	 && shader_equal_prefix( shader_get_textureName( shader->getName() ), TextureBrowser_getCommonShadersDir() ) ){
		return false;
	}

	if ( textureBrowser.m_searchedTags ) {
		return textureBrowser.m_found_shaders.contains( shader->getName() );
	}
	else {
		if ( !shader_equal_prefix( shader_get_textureName( shader->getName() ), g_TextureBrowser_currentDirectory.c_str() ) ) {
			return false;
		}
	}

	if( Texture_filtered( path_get_filename_start( shader->getName() ), textureBrowser ) ){
		return false;
	}

	return true;
}

void TextureBrowser::evaluateHeight(){
	if ( m_heightChanged ) {
		m_heightChanged = false;

		m_nTotalHeight = 0;

		TextureLayout layout;
		for ( QERApp_ActiveShaders_IteratorBegin(); !QERApp_ActiveShaders_IteratorAtEnd(); QERApp_ActiveShaders_IteratorIncrement() )
		{
			IShader* shader = QERApp_ActiveShaders_IteratorCurrent();

			if ( Texture_IsShown( shader, *this ) ) {
				layout.nextPos( *this, shader->getTexture() );
				const auto [nWidth, nHeight] = getTextureWH( shader->getTexture() );
				m_nTotalHeight = std::max( m_nTotalHeight, abs( layout.current_y ) + TextureBrowser_fontHeight() + nHeight + 4 );
			}
		}
	}
}


Signal0 g_activeShadersChangedCallbacks;

void TextureBrowser_addActiveShadersChangedCallback( const SignalHandler& handler ){
	g_activeShadersChangedCallbacks.connectLast( handler );
}

class ShadersObserver : public ModuleObserver
{
	Signal0 m_realiseCallbacks;
public:
	void realise() override {
		m_realiseCallbacks();
	}
	void unrealise() override {
	}
	void insert( const SignalHandler& handler ){
		m_realiseCallbacks.connectLast( handler );
	}
};

namespace
{
ShadersObserver g_ShadersObserver;
}

void TextureBrowser_addShadersRealiseCallback( const SignalHandler& handler ){
	g_ShadersObserver.insert( handler );
}

void TextureBrowser_activeShadersChanged( TextureBrowser& textureBrowser ){
	textureBrowser.heightChanged();
	textureBrowser.m_originInvalid = true;

	g_activeShadersChangedCallbacks();
}

void TextureBrowser_importShowScrollbar( TextureBrowser& textureBrowser, bool value ){
	textureBrowser.m_showTextureScrollbar = value;
	TextureBrowser_showScrollbar( textureBrowser.m_showTextureScrollbar );
	if ( textureBrowser.m_window != nullptr ) {
		textureBrowser.updateScroll();
	}
}
typedef ReferenceCaller<TextureBrowser, void(bool), TextureBrowser_importShowScrollbar> TextureBrowserImportShowScrollbarCaller;


/*
   ==============
   TextureBrowser_ShowDirectory
   relies on texture_directory global for the directory to use
   1) Load the shaders for the given directory
   2) Scan the remaining texture, load them and assign them a default shader (the "noshader" shader)
   NOTE: when writing a texture plugin, or some texture extensions, this function may need to be overridden, and made
   available through the IShaders interface
   NOTE: for texture window layout:
   all shaders are stored with alphabetical order after load
   previously loaded and displayed stuff is hidden, only in-use and newly loaded is shown
   ( the GL textures are not flushed though)
   ==============
 */

inline bool texture_name_ignore( const char* name ){
	const auto temp = StringStream<64>( LowerCase( name ) );

	return
	    string_equal_suffix( temp, ".specular" ) ||
	    string_equal_suffix( temp, ".glow" ) ||
	    string_equal_suffix( temp, ".bump" ) ||
	    string_equal_suffix( temp, ".diffuse" ) ||
	    string_equal_suffix( temp, ".blend" ) ||
	    string_equal_suffix( temp, ".alpha" ) ||
	    string_equal_suffix( temp, "_norm" ) ||
	    string_equal_suffix( temp, "_bump" ) ||
	    string_equal_suffix( temp, "_glow" ) ||
	    string_equal_suffix( temp, "_gloss" ) ||
	    string_equal_suffix( temp, "_pants" ) ||
	    string_equal_suffix( temp, "_shirt" ) ||
	    string_equal_suffix( temp, "_reflect" ) ||
	    string_equal_suffix( temp, "_alpha" ) ||
	    0;
}

class LoadShaderVisitor : public Archive::Visitor
{
public:
	void visit( const char* name ) override {
		IShader* shader = QERApp_Shader_ForName( CopiedString( PathExtensionless( name ) ).c_str() );
		shader->DecRef();
	}
};

void TextureBrowser_SetHideUnused( TextureBrowser& textureBrowser, bool hideUnused );

void TextureBrowser_trackRecentFolders( const char *folder ){
	auto& fs = g_TexBro.m_recent_folders;
	for( auto i = fs.begin(); i != fs.end(); ++i ){
		if( string_equal( i->c_str(), folder ) ){
			auto f = std::move( *i ); // note correct move is important here to not deallocate m_recent_folders string, it may be passed as input
			fs.erase( i );
			fs.push_back( std::move( f ) );
			return;
		}
	}
	if( fs.size() >= 25 )
		fs.erase( fs.begin() );
	fs.push_back( folder );
}


class TextureCategoryLoadShader
{
	const char* m_directory;
	std::size_t& m_count;
public:
	using func = void(const char *);

	TextureCategoryLoadShader( const char* directory, std::size_t& count )
		: m_directory( directory ), m_count( count ){
		m_count = 0;
	}
	void operator()( const char* name ) const {
		if ( shader_equal_prefix( name, "textures/" )
		  && shader_equal_prefix( name + string_length( "textures/" ), m_directory ) ) {
			++m_count;
			// request the shader, this will load the texture if needed
			// this Shader_ForName call is a kind of hack
			IShader *pFoo = QERApp_Shader_ForName( name );
			pFoo->DecRef();
		}
	}
};

void TexturePath_loadTexture( const char* name ){
	if ( texture_name_ignore( name ) ) {
		return;
	}

	if ( !shader_valid( name ) ) {
		globalWarningStream() << "Skipping invalid texture name: [" << name << "]\n";
		return;
	}

	// if a texture is already in use to represent a shader, ignore it
	IShader* shader = QERApp_Shader_ForName( name );
	shader->DecRef();
}
void TextureDirectory_loadTexture( const char* directory, const char* texture ){
	TexturePath_loadTexture( StringStream<64>( directory, PathExtensionless( texture ) ) );
}
typedef ConstPointerCaller<char, void(const char*), TextureDirectory_loadTexture> TextureDirectoryLoadTextureCaller;

class LoadTexturesByTypeVisitor : public ImageModules::Visitor
{
	const char* m_dirstring;
public:
	LoadTexturesByTypeVisitor( const char* dirstring )
		: m_dirstring( dirstring ){
	}
	void visit( const char* minor, const _QERPlugImageTable& table ) const override {
		GlobalFileSystem().forEachFile( m_dirstring, minor, TextureDirectoryLoadTextureCaller( m_dirstring ) );
	}
};

void TextureBrowser_ShowDirectory( const char* directory ){
	g_TexBro.m_searchedTags = false;
	if ( TextureBrowser::wads ) {
		Archive* archive = GlobalFileSystem().getArchive( directory );
		//ASSERT_NOTNULL( archive );
		if( archive ){
			globalOutputStream() << "Loading " << Quoted( directory ) << " wad file.\n";
			LoadShaderVisitor visitor;
			archive->forEachFile( Archive::VisitorFunc( visitor, Archive::eFiles, 0 ), "textures/" );
		}
		else{
			globalErrorStream() << "Attempted to load " << Quoted( directory ) << " wad file.\n";
		}
	}
	else
	{
		g_TextureBrowser_currentDirectory = directory;

		std::size_t shaders_count;
		GlobalShaderSystem().foreachShaderName( makeCallback( TextureCategoryLoadShader( directory, shaders_count ) ) );
		globalOutputStream() << "Showing " << shaders_count << " shaders.\n";

		if ( g_pGameDescription->mGameType != "doom3" ) {
			// load remaining texture files
			Radiant_getImageModules().foreachModule( LoadTexturesByTypeVisitor( StringStream<64>( "textures/", directory ) ) );
		}
	}

	TextureBrowser_trackRecentFolders( directory );

	TextureBrowser_SetHideUnused( g_TexBro, false );
	g_TexBro.setOriginY( 0 );
	TextureBrowser_updateTitle();
}
/* loads directory, containing a shader + focuses on it */
void TextureBrowser_ShowDirectoryOfShader( TextureBrowser& texBro, const char* shader ){
	const StringRange range( strchr( shader, '/' ) + 1, strrchr( shader, '/' ) + 1 );
	if( !range.empty() ){
		const CopiedString dir = range;
		ScopeDisableScreenUpdates disableScreenUpdates( dir.c_str(), "Loading Textures" );
		TextureBrowser_ShowDirectory( dir.c_str() );
		TextureBrowser_Focus( texBro, shader );
		texBro.queueDraw();
	}
}


void TextureBrowser_SetHideUnused( TextureBrowser& textureBrowser, bool hideUnused ){
	textureBrowser.m_hideUnused = hideUnused;

	textureBrowser.m_hideunused_item.update();

	textureBrowser.heightChanged();
	textureBrowser.m_originInvalid = true;
}

void TextureBrowser_ShowStartupShaders(){
	if ( g_TexBro.m_startupShaders == STARTUPSHADERS_COMMON ) {
		TextureBrowser_ShowDirectory( TextureBrowser_getCommonShadersDir() );
	}
}


//++timo NOTE: this is a mix of Shader module stuff and texture explorer
// it might need to be split in parts or moved out .. dunno
// scroll origin so the specified texture is completely on screen
// if current texture is not displayed, nothing is changed
void TextureBrowser_Focus( TextureBrowser& textureBrowser, const char* name ){
	TextureLayout layout;
	// scroll origin so the texture is completely on screen

	for ( QERApp_ActiveShaders_IteratorBegin(); !QERApp_ActiveShaders_IteratorAtEnd(); QERApp_ActiveShaders_IteratorIncrement() )
	{
		IShader* shader = QERApp_ActiveShaders_IteratorCurrent();

		if ( !Texture_IsShown( shader, textureBrowser ) ) {
			continue;
		}

		const auto [ x, y ] = layout.nextPos( textureBrowser, shader->getTexture() );
		qtexture_t* q = shader->getTexture();
		if ( !q ) {
			break;
		}

		// we have found when texdef->name and the shader name match
		// NOTE: as everywhere else for our comparisons, we are not case sensitive
		if ( shader_equal( name, shader->getName() ) ) {
			//int textureHeight = (int)( q->height * ( (float)textureBrowser.m_textureScale / 100 ) ) + 2 * TextureBrowser_fontHeight();
			auto [textureWidth, textureHeight] = textureBrowser.getTextureWH( q );
			textureHeight += 2 * TextureBrowser_fontHeight();


			int originy = textureBrowser.getOriginY();
			if ( y > originy ) {
				originy = y + 4;
			}

			if ( y - textureHeight < originy - textureBrowser.m_height ) {
				originy = ( y - textureHeight ) + textureBrowser.m_height;
			}

			textureBrowser.setOriginY( originy );
			return;
		}
	}
}

IShader* Texture_At( TextureBrowser& textureBrowser, int mx, int my ){
	my = textureBrowser.getOriginY() - my - 1;

	TextureLayout layout;
	for ( QERApp_ActiveShaders_IteratorBegin(); !QERApp_ActiveShaders_IteratorAtEnd(); QERApp_ActiveShaders_IteratorIncrement() )
	{
		IShader* shader = QERApp_ActiveShaders_IteratorCurrent();

		if ( !Texture_IsShown( shader, textureBrowser ) ) {
			continue;
		}

		const auto [ x, y ] = layout.nextPos( textureBrowser, shader->getTexture() );
		qtexture_t  *q = shader->getTexture();
		if ( !q ) {
			break;
		}

		const auto [nWidth, nHeight] = textureBrowser.getTextureWH( q );
		if ( mx > x && mx - x < nWidth
		  && my < y && y - my < nHeight + TextureBrowser_fontHeight() ) {
			return shader;
		}
	}

	return 0;
}

/*
   ==============
   SelectTexture

   By mouse click
   ==============
 */
void SelectTexture( TextureBrowser& textureBrowser, int mx, int my, bool texturizeSelection ){
	IShader* shader = Texture_At( textureBrowser, mx, my );
	if ( shader != 0 ) {
		TextureBrowser_selectShader( shader->getName(), !texturizeSelection );
	}
}

void TextureBrowser_selectShader( const char* shader, bool apply ){
	const CopiedString name( shader ); // the shader may go while it is applied
	TextureBrowser_SetSelectedShader( g_TexBro, name.c_str() );
	TextureBrowser_textureSelected( name.c_str() );

	if ( !FindTextureDialog_isOpen() && apply ) {
		Select_SetShader_Undo( name.c_str() );
	}
}

/*
   ============================================================================

   MOUSE ACTIONS

   ============================================================================
 */

void TextureBrowser_Tracking_MouseUp( TextureBrowser& textureBrowser ){
	if( textureBrowser.m_move_started ){
		textureBrowser.m_move_started = false;
		textureBrowser.m_window->unfreezePointer( false );
	}
}

void TextureBrowser_Tracking_MouseDown( TextureBrowser& textureBrowser ){
	TextureBrowser_Tracking_MouseUp( textureBrowser );
	textureBrowser.m_move_started = true;
	textureBrowser.m_move_amount = 0;
	textureBrowser.m_window->freezePointer(
		[&textureBrowser]( int x, int y, const ViewMouseEvent& event ){
			if ( y != 0 ) {
				textureBrowser.m_move_amount += std::abs( y );
				const int scale = event.modifier( c_modifierShift )? 4 : 1;
				const int originy = textureBrowser.getOriginY() + y * scale;
				textureBrowser.setOriginY( originy );
			}
		},
		[&textureBrowser](){
			TextureBrowser_Tracking_MouseUp( textureBrowser );
		} );
}

void TextureBrowser_ViewShader( TextureBrowser& textureBrowser, bool external, int pointx, int pointy ){
	IShader* shader = Texture_At( textureBrowser, pointx, pointy );
	if ( shader != 0 ) {
		if ( shader->IsDefault() ) {
			globalWarningStream() << shader->getName() << " is not a shader, it's a texture.\n";
		}
		else{
			DoShaderView( shader->getShaderFileName(), shader->getName(), external );
		}
	}
}

/*
   ============================================================================

   DRAWING

   ============================================================================
 */

/*
   ============
   TTimo: relying on the shaders list to display the textures
   we must query all qtexture_t* to manage and display through the IShaders interface
   this allows a plugin to completely override the texture system
   ============
 */
void TextureBrowser::draw(){
	evaluateHeight();
	const int fontHeight = TextureBrowser_fontHeight();
	const int fontDescent = GlobalOpenGL().m_font->getPixelDescent();
	const int originy = getOriginY();

	gl().glClearColor( m_color_textureback[0],
	                   m_color_textureback[1],
	                   m_color_textureback[2],
	                   0 );
	gl().glViewport( 0, 0, m_width, m_height );
	gl().glMatrixMode( GL_PROJECTION );
	gl().glLoadIdentity();

	gl().glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
	gl().glDisable( GL_DEPTH_TEST );
	gl().glDisable( GL_MULTISAMPLE );
	if ( g_TextureBrowser_enableAlpha ) {
		gl().glEnable( GL_BLEND );
		gl().glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
	}
	else {
		gl().glDisable( GL_BLEND );
	}

	gl().glOrtho( 0, m_width, originy - m_height, originy, -100, 100 );
	gl().glEnable( GL_TEXTURE_2D );

	gl().glPolygonMode( GL_FRONT_AND_BACK, GL_FILL );

	TextureLayout layout;
	for ( QERApp_ActiveShaders_IteratorBegin(); !QERApp_ActiveShaders_IteratorAtEnd(); QERApp_ActiveShaders_IteratorIncrement() )
	{
		IShader* shader = QERApp_ActiveShaders_IteratorCurrent();

		if ( !Texture_IsShown( shader, *this ) ) {
			continue;
		}

		const auto [ x, y ] = layout.nextPos( *this, shader->getTexture() );
		qtexture_t *q = shader->getTexture();
		if ( !q ) {
			break;
		}

		const auto [nWidth, nHeight] = getTextureWH( q );

		// Is this texture visible?
		if ( ( y - nHeight - fontHeight < originy )
		  && ( y > originy - m_height ) ) {
			gl().glLineWidth( 1 );
			gl().glDisable( GL_TEXTURE_2D );
			const float xf = x;
			const float yf = y - fontHeight;
			float xfMax = xf + 1.5 + nWidth;
			float xfMin = xf - 1.5;
			float yfMax = yf + 1.5;
			float yfMin = yf - nHeight - 1.5;
			#define TEXBRO_RENDER_BORDER \
				gl().glBegin( GL_LINE_LOOP ); \
				gl().glVertex2f( xfMin, yfMax ); \
				gl().glVertex2f( xfMin, yfMin ); \
				gl().glVertex2f( xfMax, yfMin ); \
				gl().glVertex2f( xfMax, yfMax ); \
				gl().glEnd();

			//selected texture
			if ( shader_equal( m_shader.c_str(), shader->getName() ) ) {
				gl().glLineWidth( 2 );
				gl().glColor3f( 1, 0, 0 );
				xfMax += .5;
				xfMin -= .5;
				yfMax += .5;
				yfMin -= .5;
				TEXBRO_RENDER_BORDER
			}
			// highlight in-use textures
			else if ( !m_hideUnused && shader->IsInUse() ) {
				gl().glColor3f( 0.5, 1, 0.5 );
				TEXBRO_RENDER_BORDER
			}
			// shader white border:
			else if ( !shader->IsDefault() ) {
				gl().glColor3f( 1, 1, 1 );
				TEXBRO_RENDER_BORDER
			}

			// shader stipple:
			if ( !shader->IsDefault() ) {
				gl().glEnable( GL_LINE_STIPPLE );
				gl().glLineStipple( 1, 0xF000 );
				gl().glColor3f( 0, 0, 0 );
				TEXBRO_RENDER_BORDER
				gl().glDisable( GL_LINE_STIPPLE );
			}

			// draw checkerboard for transparent textures
			if ( g_TextureBrowser_enableAlpha )
			{
				gl().glBegin( GL_QUADS );
				for ( int i = 0; i < nHeight; i += 8 )
					for ( int j = 0; j < nWidth; j += 8 )
					{
						const unsigned char color = ( i + j ) / 8 % 2 ? 0x66 : 0x99;
						gl().glColor3ub( color, color, color );
						const int left = j;
						const int right = std::min( j + 8, nWidth );
						const int top = i;
						const int bottom = std::min( i + 8, nHeight );
						gl().glVertex2i( x + right, y - nHeight - fontHeight + top );
						gl().glVertex2i( x + left,  y - nHeight - fontHeight + top );
						gl().glVertex2i( x + left,  y - nHeight - fontHeight + bottom );
						gl().glVertex2i( x + right, y - nHeight - fontHeight + bottom );
					}
				gl().glEnd();
			}

			// Draw the texture
			gl().glEnable( GL_TEXTURE_2D );
			gl().glBindTexture( GL_TEXTURE_2D, q->texture_number );
			GlobalOpenGL_debugAssertNoErrors();
			gl().glColor3f( 1, 1, 1 );
			gl().glBegin( GL_QUADS );
			gl().glTexCoord2i( 0, 0 );
			gl().glVertex2i( x, y - fontHeight );
			gl().glTexCoord2i( 1, 0 );
			gl().glVertex2i( x + nWidth, y - fontHeight );
			gl().glTexCoord2i( 1, 1 );
			gl().glVertex2i( x + nWidth, y - fontHeight - nHeight );
			gl().glTexCoord2i( 0, 1 );
			gl().glVertex2i( x, y - fontHeight - nHeight );
			gl().glEnd();

			// draw the texture name
//			gl().glDisable( GL_TEXTURE_2D );
//			gl().glColor3f( 1, 1, 1 ); //already set

			gl().glRasterPos2i( x, y - fontHeight - fontDescent + 3 );//+5

			// don't draw the directory name
			GlobalOpenGL().drawString( path_get_filename_start( shader->getName() ) );
		}
	}

	// reset the current texture
	gl().glBindTexture( GL_TEXTURE_2D, 0 );
	gl().glDisable( GL_BLEND );
	//qglFinish();
}


void TextureBrowser_setScale( TextureBrowser& textureBrowser, std::size_t scale ){
	textureBrowser.m_textureScale = scale;

	textureBrowser.m_heightChanged = true;
	textureBrowser.m_originInvalid = true;
	g_activeShadersChangedCallbacks();

	textureBrowser.queueDraw();
}

void TextureBrowser_setUniformSize( TextureBrowser& textureBrowser, std::size_t scale ){
	textureBrowser.m_uniformTextureSize = scale;

	textureBrowser.m_heightChanged = true;
	textureBrowser.m_originInvalid = true;
	g_activeShadersChangedCallbacks();

	textureBrowser.queueDraw();
}

void TextureBrowser_setUniformMinSize( TextureBrowser& textureBrowser, std::size_t scale ){
	textureBrowser.m_uniformTextureMinSize = scale;

	textureBrowser.m_heightChanged = true;
	textureBrowser.m_originInvalid = true;
	g_activeShadersChangedCallbacks();

	textureBrowser.queueDraw();
}

void TextureBrowser_ToggleHideUnused(){
	TextureBrowser_SetHideUnused( g_TexBro, !g_TexBro.m_hideUnused );
}

void TextureGroups_constructTreeView( TextureGroups& groups ){
	if ( TextureBrowser::wads ) {
		GlobalFileSystem().forEachArchive( TextureGroupsAddWadCaller( groups ) );
	}
	else
	{
		// scan texture dirs and pak files only if not restricting to shaderlist
		if ( g_pGameDescription->mGameType != "doom3" && !g_TextureBrowser_shaderlistOnly ) {
			GlobalFileSystem().forEachDirectory( "textures/", TextureGroupsAddDirectoryCaller( groups ) );
		}

		GlobalShaderSystem().foreachShaderName( TextureGroupsAddShaderCaller( groups ) );
	}
}

XmlTagBuilder TagBuilder;


void TextureBrowser_showUntagged(){
	EMessageBoxReturn result = ui_messageBox(
		"WARNING! This function might need <b>a lot</b> of memory and time.<br>"
		"It shows all textures & shaders indexed by ShaderPlug plugin, but having no tag.<br>"
		"Are you sure you want to use it?",
		"Show Untagged", EMessageBoxType::Warning, eIDYES | eIDNO );

	if ( result == eIDYES ) {
		g_TexBro.m_found_shaders.clear();
		TagBuilder.GetUntagged( g_TexBro.m_found_shaders );

		ScopeDisableScreenUpdates disableScreenUpdates( "Searching untagged textures...", "Loading Textures" );

		for ( const CopiedString& shader : g_TexBro.m_found_shaders )
		{
			TexturePath_loadTexture( shader.c_str() );
		}

		TextureBrowser_SetHideUnused( g_TexBro, false );
		g_TexBro.m_searchedTags = true;
		g_TextureBrowser_currentDirectory = "Untagged";
		g_TexBro.heightChanged();
		g_TexBro.m_originInvalid = true;
		TextureBrowser_updateTitle();
	}
}

void TextureBrowser_checkTagFile(){
	const auto rc_filename = StringStream( LocalRcPath_get(), SHADERTAG_FILE );
	const auto default_filename = StringStream( g_pGameDescription->mGameToolsPath, SHADERTAG_FILE );

	if ( file_exists( rc_filename ) && TagBuilder.OpenXmlDoc( rc_filename ) )
	{
		globalOutputStream() << "Loaded tag file " << rc_filename << ".\n";
	}
	else if ( file_exists( default_filename ) && TagBuilder.OpenXmlDoc( default_filename, rc_filename ) ) // load default tagfile
	{
		globalOutputStream() << "Loaded default tag file " << default_filename << ".\n";
	}
	else
	{
		// globalWarningStream() << "Unable to find default tag file " << default_filename << ". No tag support. Plugins -> ShaderPlug -> Create tag file: to start using texture tags\n";
		const bool ok = TagBuilder.CreateXmlDocument( rc_filename );
		ASSERT_MESSAGE( ok, "empty tag document was not created" );
		globalOutputStream() << "Created empty tag file " << rc_filename << ". Plugins -> ShaderPlug -> Create tag file: to index all textures and shaders, if needed.\n";
	}
}

void TextureBrowser_copyTag(){
	g_TexBro.m_copied_tags.clear();
	TagBuilder.GetShaderTags( g_TexBro.m_shader.c_str(), g_TexBro.m_copied_tags );
}

void TextureBrowser_pasteTag(){
	const CopiedString shader = g_TexBro.m_shader;

	if ( !TagBuilder.CheckShaderTag( shader.c_str() ) ) {
		IShader* ishader = QERApp_Shader_ForName( shader.c_str() );
		if ( ishader->IsDefault() ) {
			// it's a texture
			TagBuilder.AddShaderNode( shader.c_str(), TextureType::CUSTOM, NodeShaderType::TEXTURE );
		}
		else
		{
			// it's a shader
			TagBuilder.AddShaderNode( shader.c_str(), TextureType::CUSTOM, NodeShaderType::SHADER );
		}
		ishader->DecRef();

		for ( const CopiedString& tag : g_TexBro.m_copied_tags )
		{
			TagBuilder.AddShaderTag( shader.c_str(), tag.c_str(), NodeTagType::TAG );
		}
	}
	else
	{
		for ( const CopiedString& tag : g_TexBro.m_copied_tags )
		{
			if ( !TagBuilder.CheckShaderTag( shader.c_str(), tag.c_str() ) ) {
				// the tag doesn't exist - let's add it
				TagBuilder.AddShaderTag( shader.c_str(), tag.c_str(), NodeTagType::TAG );
			}
		}
	}

	TextureBrowser_tagsSetCheckboxesForShader( shader.c_str() );
}


void TextureBrowser_SetNotex(){
	g_notex = StringStream( GlobalRadiant().getAppPath(), "bitmaps/notex.png" );
	g_shadernotex = StringStream( GlobalRadiant().getAppPath(), "bitmaps/shadernotex.png" );
}


void TextureBrowser_attachWindow( ViewWindow* window ){
	TextureBrowser_checkTagFile();
	TextureBrowser_SetNotex();

	GlobalShaderSystem().setActiveShadersChangedNotify( ReferenceCaller<TextureBrowser, void(), TextureBrowser_activeShadersChanged>( g_TexBro ) );

	g_TexBro.m_window = window;
}

void TextureBrowser_detachWindow(){
	GlobalShaderSystem().setActiveShadersChangedNotify( Callback<void()>() );
	g_TexBro.m_window = nullptr;
}

const Vector3& TextureBrowser_getBackgroundColour(){
	return g_TexBro.m_color_textureback;
}

void TextureBrowser_setBackgroundColour( const Vector3& colour ){
	g_TexBro.m_color_textureback = colour;
	g_TexBro.queueDraw();
}

void RefreshShaders(){
	g_TextureBrowser_currentDirectory = "";
	g_TexBro.m_searchedTags = false;
	TextureBrowser_updateTitle();

	ScopeDisableScreenUpdates disableScreenUpdates( "Processing...", "Loading Shaders" );
	GlobalShaderSystem().refresh();
	TextureBrowser_constructTreeStore(); /* texturebrowser tree update on vfs restart */
	UpdateAllWindows();
}

void TextureBrowser_ToggleShowShaders(){
	g_TexBro.m_showShaders ^= 1;
	g_TexBro.m_showshaders_item.update();

	g_TexBro.m_heightChanged = true;
	g_TexBro.m_originInvalid = true;
	g_activeShadersChangedCallbacks();

	g_TexBro.queueDraw();
}

void TextureBrowser_ToggleShowTextures(){
	g_TexBro.m_showTextures ^= 1;
	g_TexBro.m_showtextures_item.update();

	g_TexBro.m_heightChanged = true;
	g_TexBro.m_originInvalid = true;
	g_activeShadersChangedCallbacks();

	g_TexBro.queueDraw();
}

void TextureBrowser_ToggleShowShaderListOnly(){
	g_TextureBrowser_shaderlistOnly ^= 1;
	g_TexBro.m_showshaderlistonly_item.update();

	TextureBrowser_constructTreeStore();
}

void TextureBrowser_showAll(){
	g_TextureBrowser_currentDirectory = "";
	g_TexBro.m_searchedTags = false;
//	TextureBrowser_SetHideUnused( g_TexBro, false );
	TextureBrowser_ToggleHideUnused(); //toggle to show all used on the first hit and all on the second
	TextureBrowser_updateTitle();
}

void TextureBrowser_FixedSize(){
	g_TextureBrowser_fixedSize ^= 1;
	g_TexBro.m_fixedsize_item.update();
	TextureBrowser_activeShadersChanged( g_TexBro );
}

void TextureBrowser_FilterNotex(){
	g_TextureBrowser_filterNotex ^= 1;
	g_TexBro.m_filternotex_item.update();
	TextureBrowser_activeShadersChanged( g_TexBro );
}

void TextureBrowser_EnableAlpha(){
	g_TextureBrowser_enableAlpha ^= 1;
	g_TexBro.m_enablealpha_item.update();
	TextureBrowser_activeShadersChanged( g_TexBro );
}

void TextureBrowser_tagsToggleGui(){
	g_TexBro.m_tags ^= 1;
	g_TexBro.m_tags_item.update();
	TextureBrowser_tagsEnableGui( g_TexBro.m_tags );
}

void TextureBrowser_filter_searchFromStart(){
	g_TextureBrowser_filter_searchFromStart ^= 1;
	g_TexBro.m_filter_searchFromStart_item.update();
	TextureBrowser_activeShadersChanged( g_TexBro );
	TextureBrowser_filterModeChanged();
}


void TextureBrowser_exportTitle( const StringImportCallback& importer ){
	const auto buffer = StringStream<64>( "Textures: ", !g_TextureBrowser_currentDirectory.empty()
	                                                    ? g_TextureBrowser_currentDirectory.c_str()
	                                                    : "all" );
	importer( buffer );
}


void TextureScaleImport( TextureBrowser& textureBrowser, int value ){
	switch ( value )
	{
	case 0:
		TextureBrowser_setScale( textureBrowser, 10 );
		break;
	case 1:
		TextureBrowser_setScale( textureBrowser, 25 );
		break;
	case 2:
		TextureBrowser_setScale( textureBrowser, 50 );
		break;
	case 3:
		TextureBrowser_setScale( textureBrowser, 100 );
		break;
	case 4:
		TextureBrowser_setScale( textureBrowser, 200 );
		break;
	}
}
typedef ReferenceCaller<TextureBrowser, void(int), TextureScaleImport> TextureScaleImportCaller;

void TextureScaleExport( TextureBrowser& textureBrowser, const IntImportCallback& importer ){
	switch ( textureBrowser.m_textureScale )
	{
	case 10:
		importer( 0 );
		break;
	case 25:
		importer( 1 );
		break;
	case 50:
		importer( 2 );
		break;
	case 100:
		importer( 3 );
		break;
	case 200:
		importer( 4 );
		break;
	}
}
typedef ReferenceCaller<TextureBrowser, void(const IntImportCallback&), TextureScaleExport> TextureScaleExportCaller;

void UniformTextureSizeImport( TextureBrowser& textureBrowser, int value ){
	if ( value >= 16 )
		TextureBrowser_setUniformSize( textureBrowser, value );
}
typedef ReferenceCaller<TextureBrowser, void(int), UniformTextureSizeImport> UniformTextureSizeImportCaller;

void UniformTextureMinSizeImport( TextureBrowser& textureBrowser, int value ){
	if ( value >= 16 )
		TextureBrowser_setUniformMinSize( textureBrowser, value );
}
typedef ReferenceCaller<TextureBrowser, void(int), UniformTextureMinSizeImport> UniformTextureMinSizeImportCaller;

void TextureBrowser_constructPreferences( PreferencesPage& page ){
	page.appendCheckBox(
	    "", "Texture scrollbar",
	    TextureBrowserImportShowScrollbarCaller( g_TexBro ),
	    BoolExportCaller( g_TexBro.m_showTextureScrollbar )
	);
	{
		const char* texture_scale[] = { "10%", "25%", "50%", "100%", "200%" };
		page.appendCombo(
		    "Texture Thumbnail Scale",
		    StringArrayRange( texture_scale ),
		    IntImportCallback( TextureScaleImportCaller( g_TexBro ) ),
		    IntExportCallback( TextureScaleExportCaller( g_TexBro ) )
		);
	}
	page.appendSpinner( "Thumbnails Max Size", g_TexBro.m_uniformTextureSize, 16, 8192 );
	page.appendSpinner( "Thumbnails Min Size", g_TexBro.m_uniformTextureMinSize, 16, 8192 );
	page.appendSpinner( "Mousewheel Increment", g_TexBro.m_mouseWheelScrollIncrement, 0, 8192 );
	{
		const char* startup_shaders[] = { "None", TextureBrowser_getCommonShadersName() };
		page.appendCombo( "Load Shaders at Startup", reinterpret_cast<int&>( g_TexBro.m_startupShaders ), StringArrayRange( startup_shaders ) );
	}
	{
		const auto str = StringStream<64>( "Hide nonShaders in ", TextureBrowser_getCommonShadersDir(), " folder" );
		page.appendCheckBox(
		    "", str,
		    g_TexBro.m_hideNonShadersInCommon
		);
	}
}
void TextureBrowser_constructPage( PreferenceGroup& group ){
	PreferencesPage page( group.createPage( "Texture Browser", "Texture Browser Preferences" ) );
	TextureBrowser_constructPreferences( page );
}
void TextureBrowser_registerPreferencesPage(){
	PreferencesDialog_addSettingsPage( makeCallbackF( TextureBrowser_constructPage ) );
}


#include "preferencesystem.h"
#include "stringio.h"

typedef ReferenceCaller<TextureBrowser, void(std::size_t), TextureBrowser_setScale> TextureBrowserSetScaleCaller;



void TextureClipboard_textureSelected( const char* shader );

#include "uimenu.h"

void TextureBrowser_constructViewMenu( Menu* menu ){
	create_check_menu_item_with_mnemonic( menu, "Hide Unused", "ShowInUse" );
	create_menu_item_with_mnemonic( menu, "Show All", "ShowAllTextures" );
	menu->addSeparator();

	// we always want to show shaders but don't want a "Show Shaders" menu for doom3 and .wad file games
	if ( g_pGameDescription->mGameType == "doom3" || TextureBrowser::wads ) {
		g_TexBro.m_showShaders = true;
	}
	else
	{
		create_check_menu_item_with_mnemonic( menu, "Show Shaders", "ToggleShowShaders" );
		create_check_menu_item_with_mnemonic( menu, "Show Textures", "ToggleShowTextures" );
		menu->addSeparator();
	}

	if ( g_pGameDescription->mGameType != "doom3" && !TextureBrowser::wads ) {
		create_check_menu_item_with_mnemonic( menu, "ShaderList Only", "ToggleShowShaderlistOnly" );
	}
	if ( !TextureBrowser::wads ) {
		create_check_menu_item_with_mnemonic( menu, "Hide Image Missing", "FilterNotex" );
		menu->addSeparator();
	}

	create_check_menu_item_with_mnemonic( menu, "Fixed Size", "FixedSize" );
	create_check_menu_item_with_mnemonic( menu, "Transparency", "EnableAlpha" );

	menu->addSeparator();
	create_check_menu_item_with_mnemonic( menu, "Tags GUI", "TagsToggleGui" );
}

void TextureBrowser_constructTagsMenu( Menu* menu ){
	create_menu_item_with_mnemonic( menu, "Add tag", "TagAdd" );
	create_menu_item_with_mnemonic( menu, "Rename tag", "TagRename" );
	create_menu_item_with_mnemonic( menu, "Delete tag", "TagDelete" );
	menu->addSeparator();
	create_menu_item_with_mnemonic( menu, "Copy tags from selected", "TagCopy" );
	create_menu_item_with_mnemonic( menu, "Paste tags to selected", "TagPaste" );
	menu->addSeparator();
	create_menu_item_with_mnemonic( menu, "Search tag", "TagSearch" );
	create_menu_item_with_mnemonic( menu, "Search Untagged", "TagSearchUntagged" );
}

void TextureBrowser_Construct(){
	TextureBrowser_constructUI();
	GlobalCommands_insert( "ToggleTextures", makeCallbackF( TextureBrowser_toggleShow ), Shortcut( "T" ) );
	GlobalCommands_insert( "TagSearchUntagged", makeCallbackF( TextureBrowser_showUntagged ) );
	GlobalCommands_insert( "TagCopy", makeCallbackF( TextureBrowser_copyTag ) );
	GlobalCommands_insert( "TagPaste", makeCallbackF( TextureBrowser_pasteTag ) );
	GlobalCommands_insert( "RefreshShaders", makeCallbackF( RefreshShaders ) );
	GlobalToggles_insert( "ShowInUse", makeCallbackF( TextureBrowser_ToggleHideUnused ), ToggleItem::AddCallbackCaller( g_TexBro.m_hideunused_item ), Shortcut( "U" ) );
	GlobalCommands_insert( "ShowAllTextures", makeCallbackF( TextureBrowser_showAll ), Shortcut( "Ctrl+A" ) );
	GlobalToggles_insert( "ToggleShowShaders", makeCallbackF( TextureBrowser_ToggleShowShaders ), ToggleItem::AddCallbackCaller( g_TexBro.m_showshaders_item ) );
	GlobalToggles_insert( "ToggleShowTextures", makeCallbackF( TextureBrowser_ToggleShowTextures ), ToggleItem::AddCallbackCaller( g_TexBro.m_showtextures_item ) );
	GlobalToggles_insert( "ToggleShowShaderlistOnly", makeCallbackF( TextureBrowser_ToggleShowShaderListOnly ), ToggleItem::AddCallbackCaller( g_TexBro.m_showshaderlistonly_item ) );
	GlobalToggles_insert( "FixedSize", makeCallbackF( TextureBrowser_FixedSize ), ToggleItem::AddCallbackCaller( g_TexBro.m_fixedsize_item ) );
	GlobalToggles_insert( "FilterNotex", makeCallbackF( TextureBrowser_FilterNotex ), ToggleItem::AddCallbackCaller( g_TexBro.m_filternotex_item ) );
	GlobalToggles_insert( "EnableAlpha", makeCallbackF( TextureBrowser_EnableAlpha ), ToggleItem::AddCallbackCaller( g_TexBro.m_enablealpha_item ) );
	GlobalToggles_insert( "TagsToggleGui", makeCallbackF( TextureBrowser_tagsToggleGui ), ToggleItem::AddCallbackCaller( g_TexBro.m_tags_item ) );
	GlobalToggles_insert( "SearchFromStart", makeCallbackF( TextureBrowser_filter_searchFromStart ), ToggleItem::AddCallbackCaller( g_TexBro.m_filter_searchFromStart_item ) );

	GlobalPreferenceSystem().registerPreference( "TextureScale",
	                                             makeSizeStringImportCallback( TextureBrowserSetScaleCaller( g_TexBro ) ),
	                                             SizeExportStringCaller( g_TexBro.m_textureScale )
	                                           );
	GlobalPreferenceSystem().registerPreference( "UniformTextureSize",
	                                             makeIntStringImportCallback( UniformTextureSizeImportCaller( g_TexBro ) ),
	                                             IntExportStringCaller( g_TexBro.m_uniformTextureSize ) );
	GlobalPreferenceSystem().registerPreference( "UniformTextureMinSize",
	                                             makeIntStringImportCallback( UniformTextureMinSizeImportCaller( g_TexBro ) ),
	                                             IntExportStringCaller( g_TexBro.m_uniformTextureMinSize ) );
	GlobalPreferenceSystem().registerPreference( "TextureScrollbar",
	                                             makeBoolStringImportCallback( TextureBrowserImportShowScrollbarCaller( g_TexBro ) ),
	                                             BoolExportStringCaller( g_TexBro.m_showTextureScrollbar )
	                                           );
	GlobalPreferenceSystem().registerPreference( "ShowShaders", BoolImportStringCaller( g_TexBro.m_showShaders ), BoolExportStringCaller( g_TexBro.m_showShaders ) );
	GlobalPreferenceSystem().registerPreference( "ShowTextures", BoolImportStringCaller( g_TexBro.m_showTextures ), BoolExportStringCaller( g_TexBro.m_showTextures ) );
	GlobalPreferenceSystem().registerPreference( "ShowShaderlistOnly", BoolImportStringCaller( g_TextureBrowser_shaderlistOnly ), BoolExportStringCaller( g_TextureBrowser_shaderlistOnly ) );
	GlobalPreferenceSystem().registerPreference( "FixedSize", BoolImportStringCaller( g_TextureBrowser_fixedSize ), BoolExportStringCaller( g_TextureBrowser_fixedSize ) );
	GlobalPreferenceSystem().registerPreference( "FilterNotex", BoolImportStringCaller( g_TextureBrowser_filterNotex ), BoolExportStringCaller( g_TextureBrowser_filterNotex ) );
	GlobalPreferenceSystem().registerPreference( "EnableAlpha", BoolImportStringCaller( g_TextureBrowser_enableAlpha ), BoolExportStringCaller( g_TextureBrowser_enableAlpha ) );
	GlobalPreferenceSystem().registerPreference( "TagsShowGui", BoolImportStringCaller( g_TexBro.m_tags ), BoolExportStringCaller( g_TexBro.m_tags ) );
	GlobalPreferenceSystem().registerPreference( "SearchFromStart", BoolImportStringCaller( g_TextureBrowser_filter_searchFromStart ), BoolExportStringCaller( g_TextureBrowser_filter_searchFromStart ) );
	GlobalPreferenceSystem().registerPreference( "LoadShaders", IntImportStringCaller( reinterpret_cast<int&>( g_TexBro.m_startupShaders ) ), IntExportStringCaller( reinterpret_cast<int&>( g_TexBro.m_startupShaders ) ) );
	GlobalPreferenceSystem().registerPreference( "WheelMouseInc", IntImportStringCaller( g_TexBro.m_mouseWheelScrollIncrement ), IntExportStringCaller( g_TexBro.m_mouseWheelScrollIncrement ) );
	GlobalPreferenceSystem().registerPreference( "ColorTexBroBackground", Vector3ImportStringCaller( g_TexBro.m_color_textureback ), Vector3ExportStringCaller( g_TexBro.m_color_textureback ) );
	GlobalPreferenceSystem().registerPreference( "HideNonShadersInCommon", BoolImportStringCaller( g_TexBro.m_hideNonShadersInCommon ), BoolExportStringCaller( g_TexBro.m_hideNonShadersInCommon ) );

	g_TexBro.m_shader = texdef_name_default();

	TextureBrowser::wads = !string_empty( g_pGameDescription->getKeyValue( "show_wads" ) );

	Textures_setModeChangedNotify( ConstMemberCaller<TextureBrowser, void(), &TextureBrowser::queueDraw>( g_TexBro ) );

	TextureBrowser_registerPreferencesPage();

	GlobalShaderSystem().attach( g_ShadersObserver );

	TextureBrowser_textureSelected = TextureClipboard_textureSelected;
}
void TextureBrowser_Destroy(){
	TagBuilder.SaveXmlDoc();

	GlobalShaderSystem().detach( g_ShadersObserver );

	Textures_setModeChangedNotify( Callback<void()>() );
}
