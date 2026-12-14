/*
   The windows' icon: the largest PNG picture of bitmaps/radiant.ico, the icon Qt's editor sets
   (QApplication::setWindowIcon), decoded with stb_image (glfwSetWindowIcon). On macOS the application
   bundle's icon (radiant-imgui.app, Info.plist) is the Dock's and windows have none: nothing to do.
   On Windows the executable carries the icon too (radiant-imgui.rc, also the default of GLFW's windows).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "mainframe.h"
#include "stream/stringstream.h"

#include <GLFW/glfw3.h>

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

#ifndef __APPLE__
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#pragma GCC diagnostic push // vendored code, kept unchanged
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wcast-align"
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb/stb_image.h"
#pragma GCC diagnostic pop
#endif

#ifdef __APPLE__

void AppIcon_set( GLFWwindow* ){
}

#else

namespace
{
/// the largest PNG picture of an .ico file (Windows icon: a directory of pictures, PNG or BMP); empty if none
std::string largestPng( const std::string& ico ){
	const auto u16 = [&]( std::size_t at ){ return unsigned( std::uint8_t( ico[at] ) ) | unsigned( std::uint8_t( ico[at + 1] ) ) << 8; };
	const auto u32 = [&]( std::size_t at ){ return u16( at ) | u16( at + 2 ) << 16; };
	if ( ico.size() < 6 || u16( 0 ) != 0 || u16( 2 ) != 1 )
		return {};
	const unsigned count = u16( 4 );
	std::string best;
	unsigned bestSize = 0;
	for ( unsigned i = 0; i < count && 6 + ( i + 1 ) * 16 <= ico.size(); ++i ) {
		const std::size_t entry = 6 + i * 16;
		const unsigned width = std::uint8_t( ico[entry] ) == 0 ? 256 : std::uint8_t( ico[entry] ); // 0: 256
		const std::size_t length = u32( entry + 8 ), offset = u32( entry + 12 );
		if ( offset + length > ico.size() || length < 8 || ico.compare( offset, 4, "\x89PNG" ) != 0 )
			continue; // BMP pictures are left out
		if ( width > bestSize ) {
			bestSize = width;
			best = ico.substr( offset, length );
		}
	}
	return best;
}
} // namespace

void AppIcon_set( GLFWwindow* window ){
	std::ifstream file( StringStream( AppPath_get(), "bitmaps/radiant.ico" ).c_str(), std::ios::binary );
	const std::string png = largestPng( std::string( std::istreambuf_iterator<char>( file ), std::istreambuf_iterator<char>() ) );
	if ( png.empty() ) {
		fprintf( stderr, "no application icon (bitmaps/radiant.ico)\n" );
		return;
	}
	int width, height, channels;
	unsigned char* pixels = stbi_load_from_memory( reinterpret_cast<const stbi_uc*>( png.data() ), int( png.size() ), &width, &height, &channels, 4 );
	if ( pixels == nullptr ) {
		fprintf( stderr, "the application icon could not be read\n" );
		return;
	}
	const GLFWimage image{ width, height, pixels };
	glfwSetWindowIcon( window, 1, &image );
	stbi_image_free( pixels );
}

#endif
