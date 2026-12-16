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

#include "generic/vector.h"
#include "signal/signalfwd.h"

class QWidget;
class ViewWindow;
struct ViewMouseEvent;
struct ViewWheelEvent;

class CamWnd;
CamWnd* CamWnd_new();
void CamWnd_delete( CamWnd* camwnd );

// the camera view in a UI window: the window gives its input and paints
void CamWnd_setWindow( CamWnd& camwnd, ViewWindow* window );
ViewWindow* CamWnd_getWindow( CamWnd& camwnd );
/// size in device pixels
void CamWnd_onSizeChanged( CamWnd& camwnd, int width, int height );
int CamWnd_getWidth( CamWnd& camwnd );
int CamWnd_getHeight( CamWnd& camwnd );
/// multisampling preference for the view's framebuffer
int CamWnd_getMSAA();
/// draws the scene into the bound framebuffer, if it changed since the last draw
void CamWnd_drawScene( CamWnd& camwnd );
/// draws the selection rectangle over the view
void CamWnd_drawOverlay( CamWnd& camwnd );
void CamWnd_onMousePress( CamWnd& camwnd, const ViewMouseEvent& event );
void CamWnd_onMouseMotion( CamWnd& camwnd, const ViewMouseEvent& event );
void CamWnd_onMouseRelease( CamWnd& camwnd, const ViewMouseEvent& event );
void CamWnd_onWheel( CamWnd& camwnd, const ViewWheelEvent& event );
/// the view as it was drawn last
const class View& CamWnd_getView( CamWnd& camwnd );
/// false while the wheel has another use (flying, orbiting) or a click selects no objects
bool CamWnd_canSelectBehind( CamWnd& camwnd );
/// selects the next object under the event's position behind the selected one, or in front of it
void CamWnd_selectBehind( CamWnd& camwnd, const ViewWheelEvent& event, bool behind );

// implemented by the UI
CamWnd* NewCamWnd();
void DeleteCamWnd( CamWnd* camwnd );
/// registers the UI commands of the camera window (showing it...)
void CamWnd_constructUI();

void AddCameraMovedCallback( const SignalHandler& handler );

void CamWnd_Update( CamWnd& camwnd );

QWidget* CamWnd_getWidget( CamWnd& camwnd );
void CamWnd_setParent( CamWnd& camwnd, QWidget* parent );
void CamWnd_Shown_Construct( QWidget* parent );

void GlobalCamera_setCamWnd( CamWnd& camwnd );

void CamWnd_registerShortcuts();

void GlobalCamera_Benchmark();

const Vector3& Camera_getOrigin( CamWnd& camwnd );
void Camera_setOrigin( CamWnd& camwnd, const Vector3& origin );

void GlobalCamera_FocusOnSelected();

enum
{
	CAMERA_PITCH = 0, // up / down
	CAMERA_YAW = 1, // left / right
	CAMERA_ROLL = 2, // fall over
};

const Vector3& Camera_getAngles( CamWnd& camwnd );
void Camera_setAngles( CamWnd& camwnd, const Vector3& angles );
const Vector3& Camera_getViewVector( CamWnd& camwnd );


struct camwindow_globals_t
{
	float m_faceGridStrength = 1;
	float m_outlineFarStrength = 1;
	int m_selectionTint = 30; ///< percent of color_selbrushes3d over selected faces
	Vector3 color_cameraback = { 0.25f, 0.25f, 0.25f };
	Vector3 color_selbrushes3d = { 1.0f, 0.627451f, 0.0f };

	int m_nCubicScale = 14;

	bool m_showStats = false;
};

extern camwindow_globals_t g_camwindow_globals;

void CamWnd_reconstructStatic();

void CamWnd_Construct();
void CamWnd_Destroy();
/// flat shading, and back to the mode before it
bool CamWnd_isFlat();
void CamWnd_toggleFlat();
/// the grid on brush faces: its toggle and preference, on by default; not called (the Qt editor): no grid
void CamWnd_constructFaceGrid();
/// outlines of all primitives in the filled modes, and solid ones of the selected, seen through walls:
/// their toggles and preferences, on by default; not called (the Qt editor): none, and the dashed ones
void CamWnd_constructOutlines();
/// the strength of the tint on selected faces: its preference, lighter by default; not called (the Qt editor): 30%
void CamWnd_constructSelectionTint();
