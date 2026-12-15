#pragma once

#include <cstdint>
#include <vector>

/// Pictures of simple models of the entity classes, made of a few coloured shapes: the game's own models are
/// rarely named by the class definitions.

/// whether there is a model for \p classname, or for classes with the same beginning
bool EntityFigure_exists( const char* classname );
/// draws it into \p size x \p size pixels: RGBA, top row first, transparent background
std::vector<std::uint8_t> EntityFigure_draw( const char* classname, int size );
