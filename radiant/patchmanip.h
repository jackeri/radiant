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

#include "string/stringfwd.h"
#include "math/vectorfwd.h"
#include <cstddef>

void Patch_registerCommands();
void Patch_constructMenu( class Menu* menu );

namespace scene
{
class Graph;
}

void Scene_PatchSetShader_Selected( scene::Graph& graph, const char* name );

// used by the patch dialogs
enum class EPatchCap;
class AABB;
enum class EPatchPrefab;
AABB PatchCreator_getBounds();
void Scene_PatchConstructPrefab( scene::Graph& graph, const AABB aabb, const char* shader, EPatchPrefab eType, int axis, std::size_t width = 3, std::size_t height = 3, bool redisperse = false );
void Scene_PatchDoCap_Selected( scene::Graph& graph, const char* shader, EPatchCap type );
void Scene_PatchDeform( scene::Graph& graph, const int deform, const int axis );
void Scene_PatchThicken( scene::Graph& graph, const int thickness, bool seams, const int axis );
void Scene_PatchGetShader_Selected( scene::Graph& graph, CopiedString& name );
void Scene_PatchSelectByShader( scene::Graph& graph, const char* name );
void Scene_PatchFindReplaceShader( scene::Graph& graph, const char* find, const char* replace );
void Scene_PatchFindReplaceShader_Selected( scene::Graph& graph, const char* find, const char* replace );

void Scene_PatchGetTexdef_Selected( scene::Graph& graph, class TextureProjection &projection );
bool Scene_PatchGetShaderTexdef_Selected( scene::Graph& graph, CopiedString& name, TextureProjection &projection );
void Patch_SetTexdef( const float* hShift, const float* vShift, const float* hScale, const float* vScale, const float* rotation );

void Scene_PatchCapTexture_Selected( scene::Graph& graph );

void Scene_PatchProjectTexture_Selected( scene::Graph& graph, const class texdef_t& texdef, const Vector3* direction );
void Scene_PatchProjectTexture_Selected( scene::Graph& graph, const TextureProjection& projection, const Vector3& normal );
void Scene_PatchNaturalTexture_Selected( scene::Graph& graph );
void Scene_PatchTileTexture_Selected( scene::Graph& graph, float s, float t );

void PatchFilters_construct();

void PatchPreferences_construct();

void Patch_registerPreferencesPage();

void Patch_NaturalTexture();
void Patch_CapTexture();
void Scene_PatchFlipTexture_Selected( scene::Graph& graph, int axis );
void Scene_PatchTranslateTexture_Selected( scene::Graph& graph, float s, float t );
void Scene_PatchRotateTexture_Selected( scene::Graph& graph, float angle );
void Scene_PatchScaleTexture_Selected( scene::Graph& graph, float s, float t );

const std::size_t MAX_PATCH_SUBDIVISIONS = 32;

class PatchFixedSubdivisions
{
public:
	PatchFixedSubdivisions() : m_enabled( false ), m_x( 0 ), m_y( 0 ){
	}
	PatchFixedSubdivisions( bool enabled, std::size_t x, std::size_t y ) : m_enabled( enabled ), m_x( x ), m_y( y ){
	}
	bool m_enabled;
	std::size_t m_x;
	std::size_t m_y;
};

/// Fixed tesselation of the last selected patch (unchanged if it is no patch).
void Scene_PatchGetFixedSubdivisions( PatchFixedSubdivisions& subdivisions );
void Scene_PatchSetFixedSubdivisions( const PatchFixedSubdivisions& subdivisions );
void Patch_FlipTextureX();
void Patch_FlipTextureY();

extern class PatchCreator* g_patchCreator;
