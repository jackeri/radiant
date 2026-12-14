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

#include "plugin.h"

#include "debugging/debugging.h"

#include "ifilesystem.h"
#include "iimage.h"

#include "imagelib.h"

// ====== PNG loader functionality (stb_image; replaces the libpng loader) ======

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#include "stb/stb_image.h"

#include <cstring>

// 8-bit RGBA output: grayscale and palette images are expanded, tRNS becomes alpha,
// 16-bit channels are reduced to 8 bits, images without alpha get alpha 255 (as before).
Image* LoadPNG( ArchiveFile& file ){
	ScopedArchiveBuffer buffer( file );
	int width, height, components;
	stbi_uc *pixels = stbi_load_from_memory( buffer.buffer, static_cast<int>( buffer.length ), &width, &height, &components, 4 );
	if ( pixels == nullptr ) {
		globalErrorStream() << "PNG load failed: " << stbi_failure_reason() << '\n';
		return nullptr;
	}
	auto *image = new RGBAImage( width, height );
	std::memcpy( image->getRGBAPixels(), pixels, std::size_t( width ) * height * 4 );
	stbi_image_free( pixels );
	return image;
}
#include "modulesystem/singletonmodule.h"


class ImageDependencies : public GlobalFileSystemModuleRef
{
};

class ImagePNGAPI
{
	_QERPlugImageTable m_imagepng;
public:
	typedef _QERPlugImageTable Type;
	STRING_CONSTANT( Name, "png" );

	ImagePNGAPI(){
		m_imagepng.loadImage = LoadPNG;
	}
	_QERPlugImageTable* getTable(){
		return &m_imagepng;
	}
};

typedef SingletonModule<ImagePNGAPI, ImageDependencies> ImagePNGModule;

ImagePNGModule g_ImagePNGModule;


extern "C" void RADIANT_DLLEXPORT Radiant_RegisterModules( ModuleServer& server ){
	initialiseModule( server );

	g_ImagePNGModule.selfRegister();
}
