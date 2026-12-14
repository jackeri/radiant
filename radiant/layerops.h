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

/// \file
/// Operations of the layers windows, without UI (from layerswindow.cpp).

#pragma once

#include <vector>

class Layer;

/// Puts the selected nodes in \p layer (not the group entities, their primitives).
void Layers_assignSelection( Layer* layer );
/// Selects (\p select) or deselects the visible nodes of \p layers.
void Layers_select( const std::vector<Layer*>& layers, bool select );
/// Shows or hides the nodes of \p layers (the worldspawn stays shown) and redraws.
void Layers_setVisible( const std::vector<Layer*>& layers, bool visible );
/// Puts the nodes of \p layers in \p destination (before deleting the layers).
void Layers_reassignNodes( const std::vector<Layer*>& layers, Layer* destination );
/// \p layer and its sub layers
std::vector<Layer*> Layer_withChildren( Layer& layer );
/// Selects all nodes of the layers of the selection, and of their sub layers.
void Scene_ExpandSelectionToLayers();
