/*
   Pictures of textures by name (see texturepictures.h).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "texturepictures.h"

#include "ishaders.h"
#include "moduleobserver.h"
#include "texturelib.h"

#include <algorithm>
#include <string>
#include <unordered_map>

namespace
{
std::unordered_map<std::string, IShader*> g_shaders; ///< references
/// attach() does not say whether the shaders are loaded; they are, whenever frames are drawn (they are only
/// unloaded inside a command, refresh or game change, which tells the observer)
bool g_shadersRealised = true;

void release(){
	for ( auto& [name, shader] : g_shaders )
		shader->DecRef();
	g_shaders.clear();
}

class ShaderObserver : public ModuleObserver
{
public:
	void realise() override {
		g_shadersRealised = true;
	}
	void unrealise() override {
		g_shadersRealised = false;
		release();
	}
};
ShaderObserver g_shaderObserver;
} // namespace

void TexturePictures_construct(){
	GlobalShaderSystem().attach( g_shaderObserver );
}

void TexturePictures_destroy(){
	release();
	GlobalShaderSystem().detach( g_shaderObserver );
}

const qtexture_t* TexturePictures_get( const char* name ){
	if ( !g_shadersRealised )
		return nullptr;
	IShader*& shader = g_shaders[name];
	if ( shader == nullptr )
		shader = QERApp_Shader_ForName( name ); // a reference
	return shader->getTexture();
}

void TexturePictures_draw( ImDrawList& draw, const qtexture_t* texture, const ImVec2& pos, float size ){
	if ( texture != nullptr && texture->texture_number != 0 && texture->width > 0 && texture->height > 0 ) {
		const float scale = size / float( std::max( texture->width, texture->height ) );
		const ImVec2 image( texture->width * scale, texture->height * scale );
		const ImVec2 min( pos.x + ( size - image.x ) / 2, pos.y + ( size - image.y ) / 2 );
		draw.AddImage( ImTextureRef( ImTextureID( texture->texture_number ) ), min, ImVec2( min.x + image.x, min.y + image.y ) );
	}
	else {
		draw.AddText( ImVec2( pos.x + 1, pos.y + 1 ), ImGui::GetColorU32( ImGuiCol_TextDisabled ), "?" );
	}
}
