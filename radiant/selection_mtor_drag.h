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

#pragma once

#include "selection_.h"

class DragManipulator : public Manipulator
{
public:
	inline static Shader* m_state_wire;
	/// moves the selection on after it was replaced during a drag, as deselecting ends it
	virtual void continueDragSelected() = 0;
};

DragManipulator* New_DragManipulator( Translatable& translatable, AllTransformable& transformable );

/// with the Drag tool, dragging a selected object leaves it in place and moves a copy
inline bool modifiers_duplicate( const ModifierFlags& modifiers ){
	return modifiers == ( c_modifierShift | c_modifierAlt );
}

inline bool g_bTmpComponentMode = false;
inline bool g_3DCreateBrushes = true;
