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


void SurfaceInspector_Construct();
void SurfaceInspector_Destroy();

void SurfaceInspector_constructWindow( class QWidget* widget );
void SurfaceInspector_destroyWindow();

#include "itexdef.h"
#include <cstddef>

enum EProjectTexture
{
	eProjectAxial = 0,
	eProjectOrtho = 1,
	eProjectCam = 2,
};
void SurfaceInspector_ProjectTexture( EProjectTexture type, const texdef_t& texdef );

class TextureProjection;
class ContentsFlagsValue;
const char* SurfaceInspector_GetSelectedShader();
const TextureProjection& SurfaceInspector_GetSelectedTexdef();
const ContentsFlagsValue& SurfaceInspector_GetSelectedFlags();
/// Shift increments matching the grid, for the given texture scales.
void DoSnapTToGrid( float hscale, float vscale );
/// the selection is a patch (its texture values are shown as patch values)
bool SurfaceInspector_patchMode();
void SurfaceInspector_ResetTexture();
void SurfaceInspector_InvertTextureHorizontally();
void SurfaceInspector_InvertTextureVertically();
void SurfaceInspector_FitTexture();
void SurfaceInspector_FaceFitWidth();
void SurfaceInspector_FaceFitHeight();
void SurfaceInspector_FaceFitWidthOnly();
void SurfaceInspector_FaceFitHeightOnly();
void SurfaceInspector_GridChange();

const char* getSurfaceFlagName( std::size_t bit );
const char* getContentFlagName( std::size_t bit );

class SelectionTest;
void Scene_copyClosestTexture( SelectionTest& test );
void Scene_applyClosestTexture( SelectionTest& test, bool shift, bool ctrl, bool alt, bool texturize_selected = false );
const char* Scene_applyClosestTexture_getUndoName( bool shift, bool ctrl, bool alt );

// implemented by the UI
void SurfaceInspector_queueDraw();
void SurfaceInspector_toggleShown();
/// shift, scale and rotation as shown in the inspector
texdef_t SurfaceInspector_getDialogTexdef();
/// the fit counts of the inspector
void SurfaceInspector_getFit( float& horizontal, float& vertical );

bool SelectedFaces_empty();
void SelectedFaces_copyTexture();
void SelectedFaces_pasteTexture();
void FaceTextureClipboard_setDefault();


// the increment we are using for the surface inspector (this is saved in the prefs)
struct si_globals_t
{
	float shift[2] = { 8.0f, 8.0f };
	float scale[2] = { 0.5f, 0.5f };
	float rotate = 45.0f;

	bool m_bSnapTToGrid = false;
};
extern si_globals_t g_si_globals;
