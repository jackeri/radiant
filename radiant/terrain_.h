#pragma once

/// Shared by terrain.cpp, terrainshaders.cpp and terrainview.cpp.

#include "terrain.h"

#include <optional>
#include <string>

inline constexpr char c_terrainKey[] = "_terrain";
inline constexpr char c_originKey[] = "_terrain_origin";

class Layer;

/// \brief Adds a terrain to the map, inside an undoable command.
scene::Node& Terrain_insert( const TerrainData& data, const Vector3& origin, Layer* layer );

/// \brief The texture with the number \p index of \p count, from the shaders "name_0", "name_0to1" and so on that others made.
/// \p more tells that it has pictures besides, which are left out.
std::optional<TerrainTexture> Terrain_readLayer( const std::string& name, int index, int count, bool& more );

/// for the compiler, of a painted terrain
inline constexpr char c_shaderKey[] = "_shader";    ///< the name that the names of its shaders start with
inline constexpr char c_pictureKey[] = "_indexmap"; ///< a pixel for each point
inline constexpr char c_layersKey[] = "_layers";    ///< the number of textures
