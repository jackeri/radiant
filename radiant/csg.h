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

enum EHollowType
{
	eDiag = 0,
	eWrap = 1,
	eExtrude = 2,
	ePull = 3,
};

/// Settings of the CSG tool window.
struct CSGToolSettings
{
	float offset = 16;
	enum class Exclude { selectedFaces, unselectedFaces, projection, camera } exclude = Exclude::selectedFaces;
	bool caulk = true;
	bool removeInner = true;
};
void CSGTool_hollow( EHollowType type, const char* undoString, const CSGToolSettings& settings );
void CSGTool_shrink( const CSGToolSettings& settings );
void CSGTool_expand( const CSGToolSettings& settings );

void CSG_DeleteComponents();
void CSG_registerCommands();

namespace scene
{
class Graph;
}

class ClipperPoints;

void Scene_BrushSetClipPlane( scene::Graph& graph, const ClipperPoints& points, bool flip );
void Scene_BrushSplitByPlane( scene::Graph& graph, const ClipperPoints& points, bool flip, bool caulk, bool split );
