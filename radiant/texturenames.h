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

// The texture and shader name lists that entries complete from (moved out of the Qt textureentry.h).
// Each has forEach( ShaderNameCallback ) and connect( SignalHandler ), called when the list changes.

#pragma once

#include "generic/callback.h"
#include "signal/isignal.h"
#include "shaderlib.h"

#include "texwindow.h"

/* loaded ( shaders + textures ) */
class TextureNameList
{
public:
	void forEach( const ShaderNameCallback& callback ) const {
		for ( QERApp_ActiveShaders_IteratorBegin(); !QERApp_ActiveShaders_IteratorAtEnd(); QERApp_ActiveShaders_IteratorIncrement() )
		{
			const IShader *shader = QERApp_ActiveShaders_IteratorCurrent();

			if ( shader_equal_prefix( shader->getName(), "textures/" ) ) {
				callback( shader->getName() + 9 );
			}
		}
	}
	void connect( const SignalHandler& update ) const {
		TextureBrowser_addActiveShadersChangedCallback( update );
	}
};

/* shaders + loaded textures */
class AllShadersNameList
{
public:
	void forEach( const ShaderNameCallback& callback ) const {
		GlobalShaderSystem().foreachShaderName( callback );
	}
	void connect( const SignalHandler& update ) const {
		TextureBrowser_addActiveShadersChangedCallback( update );
	}
};

/* shaders + may also include plain textures, loaded before first use */
class ShaderList
{
public:
	void forEach( const ShaderNameCallback& callback ) const {
		GlobalShaderSystem().foreachShaderName( callback );
	}
	void connect( const SignalHandler& update ) const {
		TextureBrowser_addShadersRealiseCallback( update );
	}
};
