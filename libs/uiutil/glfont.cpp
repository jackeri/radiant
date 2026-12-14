/*
   Copyright (C) 2001-2006, William Joseph.
   All Rights Reserved.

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


// OpenGL text: glyphs rasterized with stb_truetype (the copy shipped with Dear ImGui).
// drawString() uses a glyph atlas and one display list per character; renderString() renders a whole
// string into a texture (used for the text labels in the 3D view).

#include "glfont.h"
#include "igl.h"

#include "stream/stringstream.h"
#include "debugging/debugging.h"
#include "string/string.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "imgui/imstb_truetype.h"

namespace
{

void gray_to_texture( const unsigned int x_max, const unsigned int y_max, const unsigned char *in, unsigned char *out, const unsigned char fontColorR, const unsigned char fontColorG, const unsigned char fontColorB ){ /* normal with shadow */
	unsigned int x, y, bitmapIter = 0;

	const unsigned char backgroundColorR = 0;
	const unsigned char backgroundColorG = 0;
	const unsigned char backgroundColorB = 0;

	for( y = 0; y < y_max; ++y ) {
		for( x = 0; x < x_max; ++x ) {
			const unsigned int iter = ( y * x_max + x ) * 4;
			if( x == 0 || y == 0 || x == 1 || y == 1 ) {
				out[iter] = fontColorB;
				out[iter + 1] = fontColorG;
				out[iter + 2] = fontColorR;
				out[iter + 3] = 0;
				continue;
			}
			if( in[bitmapIter] == 0 ){
				out[iter] = fontColorB;
				out[iter + 1] = fontColorG;
				out[iter + 2] = fontColorR;
				out[iter + 3] = 0;
			}
			else{
				out[iter] = backgroundColorB;
				out[iter + 1] = backgroundColorG;
				out[iter + 2] = backgroundColorR;
				out[iter + 3] = in[bitmapIter];
			}
			++bitmapIter;
		}
	}

	bitmapIter = 0;
	for( y = 0; y < y_max; ++y ) {
		for( x = 0; x < x_max; ++x ) {
			const unsigned int iter = ( y * x_max + x ) * 4;
			if( x == 0 || y == 0 || x == ( x_max - 1 ) || y == ( y_max - 1 ) ) {
				continue;
			}
			if( in[bitmapIter] != 0 ) {
				if( out[iter + 3] == 0 ){
					out[iter] = fontColorB;
					out[iter + 1] = fontColorG;
					out[iter + 2] = fontColorR;
					out[iter + 3] = in[bitmapIter];
				}
				else{
					/* Calculate alpha (opacity). */
					const float opacityFont = in[bitmapIter] / 255.f;
					const float opacityBack = out[iter + 3] / 255.f;
					out[iter] = fontColorB * opacityFont + ( 1 - opacityFont ) * backgroundColorB;
					out[iter + 1] = fontColorG * opacityFont + ( 1 - opacityFont ) * backgroundColorG;
					out[iter + 2] = fontColorR * opacityFont + ( 1 - opacityFont ) * backgroundColorR;
					out[iter + 3] = ( opacityFont + ( 1 - opacityFont ) * opacityBack ) * 255.f;
				}
			}
			++bitmapIter;
		}
	}
}

bool read_file( const char* path, std::vector<unsigned char>& data ){
	FILE* file = std::fopen( path, "rb" );
	if ( file == nullptr ) {
		return false;
	}
	std::fseek( file, 0, SEEK_END );
	const long size = std::ftell( file );
	std::fseek( file, 0, SEEK_SET );
	data.resize( size > 0 ? size : 0 );
	const bool ok = size > 0 && std::fread( data.data(), 1, data.size(), file ) == data.size();
	std::fclose( file );
	return ok;
}

// Pixels per em for a font size in points, as Qt mapped it: 72 dpi on macOS, 96 dpi elsewhere.
float points_to_pixels( int points ){
#if defined( __APPLE__ )
	return float( points );
#else
	return points * 96.f / 72.f;
#endif
}

constexpr int c_firstChar = 32;
constexpr int c_charCount = 128 - c_firstChar;
constexpr int c_atlasColumns = 12;

class GLFontTrueType final : public GLFont
{
	std::vector<unsigned char> m_fontData; // stbtt_fontinfo points into this
	stbtt_fontinfo m_info;
	float m_scale; // font units to pixels
	int m_pixelAscent;
	int m_pixelDescent;
	int m_pixelHeight;
	GLuint m_displayList = 0;
	GLuint m_atlas = 0;

	int advance( int codepoint ) const {
		int advanceWidth, leftSideBearing;
		stbtt_GetCodepointHMetrics( &m_info, codepoint, &advanceWidth, &leftSideBearing );
		return int( std::lround( advanceWidth * m_scale ) );
	}

	void createAtlas(){
		// cell size: widest glyph box and the full line height
		int cellWidth = 1;
		for ( int c = c_firstChar; c < 128; ++c ) {
			int x0, y0, x1, y1;
			stbtt_GetCodepointBitmapBox( &m_info, c, m_scale, m_scale, &x0, &y0, &x1, &y1 );
			cellWidth = std::max( cellWidth, x1 - x0 );
		}
		const int cellHeight = m_pixelHeight + 2; // glyph boxes may reach a pixel past ascent/descent
		const int atlasWidth = cellWidth * c_atlasColumns;
		const int atlasHeight = cellHeight * ( ( c_charCount + c_atlasColumns - 1 ) / c_atlasColumns );

		std::vector<unsigned char> alpha( atlasWidth * atlasHeight, 0 );
		m_displayList = gl().glGenLists( 128 );

		for ( int c = c_firstChar; c < 128; ++c ) {
			const int index = c - c_firstChar;
			const int cellX = ( index % c_atlasColumns ) * cellWidth;
			const int cellY = ( index / c_atlasColumns ) * cellHeight;

			int x0, y0, x1, y1; // relative to the pen position on the baseline, y down
			stbtt_GetCodepointBitmapBox( &m_info, c, m_scale, m_scale, &x0, &y0, &x1, &y1 );
			const int w = std::min( x1 - x0, cellWidth );
			const int h = std::min( y1 - y0, cellHeight );
			if ( w > 0 && h > 0 ) {
				stbtt_MakeCodepointBitmap( &m_info, &alpha[cellY * atlasWidth + cellX], w, h, atlasWidth, m_scale, m_scale, c );
			}

			// The raster position is the bottom of the line (baseline minus descent), as with the Qt version.
			gl().glNewList( m_displayList + c, GL_COMPILE );
			if ( w > 0 && h > 0 ) {
				const float qx0 = x0;
				const float qx1 = x0 + w;
				const float qy0 = m_pixelDescent - ( y0 + h ); // GL y up
				const float qy1 = m_pixelDescent - y0;
				const float tx0 = float( cellX ) / atlasWidth;
				const float tx1 = float( cellX + w ) / atlasWidth;
				const float ty0 = float( cellY ) / atlasHeight;     // top row of the glyph
				const float ty1 = float( cellY + h ) / atlasHeight; // bottom row
				gl().glBegin( GL_QUADS );
				gl().glTexCoord2f( tx0, ty1 );
				gl().glVertex2f( qx0, qy0 );
				gl().glTexCoord2f( tx0, ty0 );
				gl().glVertex2f( qx0, qy1 );
				gl().glTexCoord2f( tx1, ty0 );
				gl().glVertex2f( qx1, qy1 );
				gl().glTexCoord2f( tx1, ty1 );
				gl().glVertex2f( qx1, qy0 );
				gl().glEnd();
			}
			gl().glTranslatef( advance( c ), 0, 0 );
			gl().glEndList();
		}

		// white luminance, glyph coverage in alpha, raised: stb's coverage is linear and unhinted, which makes
		// small text thin and pale (system text renderers correct for it); the curve thickens the edges
		unsigned char raised[256];
		for ( int i = 0; i < 256; ++i )
			raised[i] = static_cast<unsigned char>( std::lround( 255 * std::pow( i / 255.f, 1 / 1.45f ) ) );
		std::vector<unsigned char> data( atlasWidth * atlasHeight * 2 );
		for ( std::size_t i = 0; i < alpha.size(); ++i ) {
			data[i * 2] = 255;
			data[i * 2 + 1] = raised[alpha[i]];
		}

		GLint alignment;
		gl().glGetIntegerv( GL_UNPACK_ALIGNMENT, &alignment );
		gl().glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );

		gl().glGenTextures( 1, &m_atlas );
		gl().glBindTexture( GL_TEXTURE_2D, m_atlas );
		gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
		gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
		gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
		gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
		gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0 );
		gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0 );
		gl().glTexImage2D( GL_TEXTURE_2D, 0, GL_LUMINANCE_ALPHA, atlasWidth, atlasHeight, 0, GL_LUMINANCE_ALPHA, GL_UNSIGNED_BYTE, data.data() );

		gl().glPixelStorei( GL_UNPACK_ALIGNMENT, alignment );

		GlobalOpenGL_debugAssertNoErrors();
	}

public:
	GLFontTrueType( std::vector<unsigned char>&& fontData, float pixelsPerEm ) : m_fontData( std::move( fontData ) ){
		stbtt_InitFont( &m_info, m_fontData.data(), stbtt_GetFontOffsetForIndex( m_fontData.data(), 0 ) );
		m_scale = stbtt_ScaleForMappingEmToPixels( &m_info, pixelsPerEm );
		int ascent, descent, lineGap;
		stbtt_GetFontVMetrics( &m_info, &ascent, &descent, &lineGap );
		m_pixelAscent = int( std::ceil( ascent * m_scale ) );
		m_pixelDescent = int( std::ceil( -descent * m_scale ) );
		m_pixelHeight = m_pixelAscent + m_pixelDescent;
		createAtlas();
	}
	~GLFontTrueType(){
		gl().glDeleteLists( m_displayList, 128 );
		gl().glDeleteTextures( 1, &m_atlas );
	}

	void printString( const char *s ) override {
		GLboolean rasterPosValid;
		gl().glGetBooleanv( GL_CURRENT_RASTER_POSITION_VALID, &rasterPosValid );
		if( !rasterPosValid )
			return;
		GLfloat rasterPos[4];
		gl().glGetFloatv( GL_CURRENT_RASTER_POSITION, rasterPos );

		GLint viewport[4];
		gl().glGetIntegerv( GL_VIEWPORT, viewport );
		gl().glMatrixMode( GL_PROJECTION );
		gl().glPushMatrix();
		gl().glLoadIdentity();
		gl().glOrtho( viewport[0], viewport[2], viewport[1], viewport[3], -1, 1 );

		gl().glMatrixMode( GL_MODELVIEW );
		gl().glPushMatrix();
		gl().glLoadIdentity();
		gl().glTranslatef( std::floor( rasterPos[0] ), std::floor( rasterPos[1] ), 0 );

		gl().glPushAttrib( GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_POLYGON_BIT );
		gl().glDisable( GL_LIGHTING );
		gl().glEnable( GL_TEXTURE_2D );
		gl().glDisable( GL_DEPTH_TEST );
		gl().glEnable( GL_BLEND );
		gl().glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
		gl().glPolygonMode( GL_FRONT_AND_BACK, GL_FILL );

		gl().glBindTexture( GL_TEXTURE_2D, m_atlas );
		gl().glListBase( m_displayList );
		gl().glCallLists( GLsizei( strlen( s ) ), GL_UNSIGNED_BYTE, reinterpret_cast<const GLubyte*>( s ) );

		gl().glPopAttrib();

		gl().glMatrixMode( GL_PROJECTION );
		gl().glPopMatrix();
		gl().glMatrixMode( GL_MODELVIEW ); //! must leave GL_MODELVIEW mode, as renderer relies on this during Renderer.render()
		gl().glPopMatrix();
	}

	void renderString( const char *s, const GLuint& tex, const unsigned char colour[3], unsigned int& out_wid, unsigned int& out_hei ) override {
		// rasterize the whole string into an 8-bit coverage image, rows top-down
		int width = 0;
		for ( const char* p = s; *p != '\0'; ++p ) {
			width += advance( static_cast<unsigned char>( *p ) );
		}
		const int height = m_pixelHeight;
		if ( width <= 0 || height <= 0 ) {
			return;
		}
		std::vector<unsigned char> coverage( width * height, 0 );
		int penX = 0;
		for ( const char* p = s; *p != '\0'; ++p ) {
			const int c = static_cast<unsigned char>( *p );
			int x0, y0, x1, y1;
			stbtt_GetCodepointBitmapBox( &m_info, c, m_scale, m_scale, &x0, &y0, &x1, &y1 );
			// clip the glyph box to the image
			const int left = std::max( penX + x0, 0 );
			const int top = std::max( m_pixelAscent + y0, 0 );
			const int right = std::min( penX + x1, width );
			const int bottom = std::min( m_pixelAscent + y1, height );
			if ( right > left && bottom > top ) {
				std::vector<unsigned char> glyph( ( x1 - x0 ) * ( y1 - y0 ) );
				stbtt_MakeCodepointBitmap( &m_info, glyph.data(), x1 - x0, y1 - y0, x1 - x0, m_scale, m_scale, c );
				for ( int y = top; y < bottom; ++y )
					for ( int x = left; x < right; ++x ) {
						unsigned char& dst = coverage[y * width + x];
						dst = std::max( dst, glyph[( y - ( m_pixelAscent + y0 ) ) * ( x1 - x0 ) + ( x - ( penX + x0 ) )] );
					}
			}
			penX += advance( c );
		}

		// 2 pixel border for the shadow; three variants side by side: normal, selected, child selected
		const unsigned int wid = width + 2;
		const unsigned int hei = height + 2;
		std::vector<unsigned char> buf( 4 * hei * wid );

		gl().glBindTexture( GL_TEXTURE_2D, tex );
		gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
		gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
		gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
		gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
		gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0 );
		gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0 );
		gl().glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, wid * 3, hei, 0, GL_BGRA, GL_UNSIGNED_BYTE, 0 );

		const unsigned char variants[3][3] = { { colour[0], colour[1], colour[2] }, { 255, 255, 0 }, { 255, 128, 0 } };
		for ( int v = 0; v < 3; ++v ) {
			std::fill( buf.begin(), buf.end(), 0 );
			gray_to_texture( wid, hei, coverage.data(), buf.data(), variants[v][0], variants[v][1], variants[v][2] );
			gl().glTexSubImage2D( GL_TEXTURE_2D, 0, wid * v, 0, wid, hei, GL_BGRA, GL_UNSIGNED_BYTE, buf.data() );
		}

		gl().glBindTexture( GL_TEXTURE_2D, 0 );

		out_wid = wid;
		out_hei = hei;
	}
	int getPixelAscent() const override {
		return m_pixelAscent;
	}
	int getPixelDescent() const override {
		return m_pixelDescent;
	}
	int getPixelHeight() const override {
		return m_pixelHeight;
	}
};

} // namespace

GLFont *glfont_create( const char* fontFile, int fontSize, const char* appPath, float scale ){
	const auto bundled = StringStream( appPath, "bitmaps/MyriadPro-Regular.ttf" );
	const char* path = string_empty( fontFile ) || string_equal( fontFile, "Myriad Pro" ) ? bundled.c_str() : fontFile;

	std::vector<unsigned char> data;
	if ( !read_file( path, data ) || stbtt_GetFontOffsetForIndex( data.data(), 0 ) < 0 ) {
		globalWarningStream() << "Could not load OpenGL font " << Quoted( path ) << ", using " << Quoted( bundled.c_str() ) << '\n';
		path = bundled.c_str();
		const bool loaded = read_file( path, data );
		ASSERT_MESSAGE( loaded, "missing bundled font " << path );
	}
	globalOutputStream() << "Using OpenGL font " << Quoted( path ) << ", " << fontSize << " pt";
	if ( scale != 1 )
		globalOutputStream() << " at " << scale << " pixels per point";
	globalOutputStream() << '\n';
	return new GLFontTrueType( std::move( data ), points_to_pixels( fontSize ) * scale );
}
