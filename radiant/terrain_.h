#pragma once

/// Shared by terrain.cpp, terrainshaders.cpp and terrainview.cpp.

#include "terrain.h"

inline constexpr char c_terrainKey[] = "_terrain";
inline constexpr char c_originKey[] = "_terrain_origin";

/// for the compiler, of a painted terrain
inline constexpr char c_shaderKey[] = "_shader";    ///< the name that the names of its shaders start with
inline constexpr char c_pictureKey[] = "_indexmap"; ///< a pixel for each point
inline constexpr char c_layersKey[] = "_layers";    ///< the number of textures
