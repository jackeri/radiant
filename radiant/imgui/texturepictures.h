#pragma once

/// Pictures of textures by name, for lists and buttons (the texture browser draws its own with the core).
/// The shaders are referenced when their picture is first asked for and let go when the shader system
/// unrealises (refresh, game change).

#include "imgui.h"

struct qtexture_t;

void TexturePictures_construct();
void TexturePictures_destroy();
/// The texture of shader \p name ("textures/..."), or null. Loads it if it is not; an unknown name becomes a
/// shader of its own, so only for names that are known.
const qtexture_t* TexturePictures_get( const char* name );
/// draws \p texture (null: "?") fitted in a square
void TexturePictures_draw( ImDrawList& draw, const qtexture_t* texture, const ImVec2& pos, float size );
