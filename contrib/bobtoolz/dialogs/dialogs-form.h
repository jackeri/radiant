/*
   bobToolz dialogs as plugin forms (include/iuiform.h), for an editor with plugin forms (ImGui). Same
   contents, defaults and results as the Qt dialogs in dialogs-gtk.cpp, which call these when the editor
   has forms.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "dialogs-gtk.h"

bool FormIntersectBox( IntersectRS* rs );
bool FormPolygonBox( PolygonRS* rs );
EMessageBoxReturn FormResetTextureBox( ResetTextureRS* rs );
bool FormBuildStairsBox( BuildStairsRS* rs );
bool FormDoorsBox( DoorRS* rs );
bool FormApertureDoorsBox( ApertureDoorRS* rs );
EMessageBoxReturn FormPathPlotterBox( PathPlotterRS* rs );
EMessageBoxReturn FormCTFColourChangeBox();
bool FormMakeChainBox( MakeChainRS* rs );
