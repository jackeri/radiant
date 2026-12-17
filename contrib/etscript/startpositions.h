/*
   Where the map script puts things when the map starts.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "mapscript.h"
#include "modeltags.h"

#include "iscenegraph.h"
#include "math/matrix.h"

#include <set>
#include <string>
#include <vector>

/// An entity that starts elsewhere than it is in the map.
struct StartPosition
{
	scene::Instance* entity;
	Vector3 origin; ///< at the start
	Matrix4 change; ///< from the place in the map to the place at the start, in the coordinates of the map
};

/// Carries out the "spawn" events of \p script with the entities of the open map. Time is not counted: the result is
/// how things are when the moves at the start are done.
/// \param messages what could not be shown, for the console
std::vector<StartPosition> StartPositions_find( const MapScript& script, ModelTags& tags, std::set<std::string>& messages );
