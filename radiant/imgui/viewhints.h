/*
   Mouse hints in the views.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "viewinput.h"

struct ImDrawList;
struct ImVec2;

struct ViewHintsState
{
	bool camera = false;
	bool flying = false;      ///< the camera's free look
	bool dragging = false;    ///< the left button is held, pressed without modifiers or to duplicate
	bool newBrush = false;    ///< ... and that drag makes a brush
	bool otherButton = false; ///< any other button held
	ModifierFlags modifiers = c_modifierNone;
};

/// whether a drag with the left button would make a new brush now
bool ViewHints_startsBrush( bool camera );
/// whether a drag with the left button and these keys would move a copy of the selection now
bool ViewHints_duplicates( ModifierFlags modifiers );
/// draws the hints in the view's rectangle, at its bottom
void ViewHints_draw( ImDrawList& drawList, const ImVec2& min, const ImVec2& max, const ViewHintsState& state );
/// toggle (View > Show) and preference
void ViewHints_construct();
