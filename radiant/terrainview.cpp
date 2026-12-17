/*
   The paint of terrain in the camera. Its brushes have one shader, so the textures are drawn over them: by the rule of the
   compiler (GetIndexedShader in q3map2), to see here what the game will show.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "terrain_.h"

#include "groups_.h"
#include "brush.h"
#include "brushnode.h"

#include "igl.h"
#include "irender.h"
#include "iscenegraph.h"
#include "render.h"
#include "renderable.h"
#include "signal/isignal.h"
#include "texturelib.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace groups;

namespace
{
/// the shaders of the textures, kept while they are drawn
std::map<std::string, Shader*> g_shaders;
Shader* g_state = nullptr;

Shader* captureShader( const std::string& name ){
	Shader*& shader = g_shaders[name];
	if ( shader == nullptr ) {
		shader = GlobalShaderCache().capture( name.c_str() );
		shader->incrementUsed();
	}
	return shader;
}

struct Vertex
{
	Vector3 position, normal;
	Vector2 texcoord;
	Colour4b colour;
};

class Paint : public OpenGLRenderable
{
public:
	struct Layer
	{
		Shader* shader;
		std::vector<Vertex> base;   ///< of the triangles with this texture as the lowest
		std::vector<Vertex> blended; ///< as the highest
	};
	std::vector<Layer> m_layers;

	void render( RenderStateFlags state ) const override {
		if ( !( state & RENDER_TEXTURE ) )
			return;
		// in front of the brushes, but behind the lines on them (RENDER_LINEFRONT): scaled about the eye
		constexpr float scale = 0.9997f;
		gl().glMatrixMode( GL_PROJECTION );
		gl().glPushMatrix();
		gl().glScalef( scale, scale, scale );
		gl().glDisable( GL_BLEND ); // a picture with an alpha channel would let the brushes show through
		for ( const Layer& layer : m_layers )
			draw( layer.shader, layer.base );
		gl().glEnable( GL_BLEND );
		for ( const Layer& layer : m_layers )
			draw( layer.shader, layer.blended );
		gl().glBindTexture( GL_TEXTURE_2D, 0 ); // as the state has it
		gl().glPopMatrix();
		gl().glMatrixMode( GL_MODELVIEW );
	}
private:
	static void draw( const Shader* shader, const std::vector<Vertex>& vertices ){
		if ( vertices.empty() )
			return;
		gl().glBindTexture( GL_TEXTURE_2D, shader->getTexture().texture_number );
		const char* data = reinterpret_cast<const char*>( vertices.data() );
		gl().glVertexPointer( 3, GL_FLOAT, sizeof( Vertex ), data + offsetof( Vertex, position ) );
		gl().glNormalPointer( GL_FLOAT, sizeof( Vertex ), data + offsetof( Vertex, normal ) );
		gl().glTexCoordPointer( 2, GL_FLOAT, sizeof( Vertex ), data + offsetof( Vertex, texcoord ) );
		gl().glColorPointer( 4, GL_UNSIGNED_BYTE, sizeof( Vertex ), data + offsetof( Vertex, colour ) );
		gl().glDrawArrays( GL_TRIANGLES, 0, GLsizei( vertices.size() ) );
	}
};

struct Painted
{
	scene::Node* node;
	std::string key;
	std::vector<scene::Node*> children;
	TerrainEdit edit; ///< which brush is which triangle
	Paint paint;
};
std::vector<std::unique_ptr<Painted>> g_painted;
bool g_changed = true; ///< the scene, since g_painted was made

void sceneChanged(){
	g_changed = true;
}

/// where the terrain would be, going by the brush of \p triangle; none if that has another size
std::optional<DoubleVector3> originBy( const TerrainData& data, const TerrainTriangle& triangle, scene::Node& node ){
	const auto a = data.position( triangle.points[0] ), b = data.position( triangle.points[1] ), c = data.position( triangle.points[2] );
	const auto [left, right] = std::minmax( { a[0], b[0], c[0] } );
	const auto [front, behind] = std::minmax( { a[1], b[1], c[1] } );
	const auto [low, high] = std::minmax( { a[2], b[2], c[2] } );
	const DoubleVector3 mins( left, front, data.ceiling ? low : low - data.thickness );
	const DoubleVector3 size( right - left, behind - front, high - low + data.thickness );
	const AABB& bounds = Node_getBrush( node )->localAABB();
	if ( vector3_length( DoubleVector3( bounds.extents ) * 2. - size ) > .5 )
		return {};
	return DoubleVector3( bounds.origin ) - DoubleVector3( bounds.extents ) - mins;
}

/// The normal at each point as the compiler has it when it blends by slope (SmoothMetaTriangles in q3map2): the average of
/// those of the triangles there, equal ones only once.
std::vector<Vector3> pointNormals( const TerrainData& data, const std::vector<TerrainTriangle>& triangles ){
	std::vector<std::vector<Vector3>> found( data.heights.size() );
	for ( const TerrainTriangle& triangle : triangles ) {
		std::array<DoubleVector3, 3> corners;
		for ( int i = 0; i < 3; ++i ) {
			const auto [x, y, z] = data.position( triangle.points[i] );
			corners[i] = DoubleVector3( x, y, z );
		}
		const Vector3 normal( vector3_normalised( vector3_cross( corners[1] - corners[0], corners[2] - corners[0] ) ) );
		for ( const int point : triangle.points )
			if ( std::ranges::none_of( found[point], [&]( const Vector3& other ){ return vector3_equal_epsilon( normal, other, .01f ); } ) )
				found[point].push_back( normal );
	}
	std::vector<Vector3> normals;
	for ( const std::vector<Vector3>& those : found ) {
		Vector3 sum( 0, 0, 0 );
		for ( const Vector3& normal : those )
			sum += normal;
		normals.push_back( those.empty() ? Vector3( 0, 0, 1 ) : vector3_normalised( sum ) );
	}
	return normals;
}

void build( Paint& paint, const TerrainEdit& edit ){
	const TerrainData& data = edit.data();
	const std::vector<scene::Node*>& brushes = edit.brushes();
	paint.m_layers.clear();
	for ( const TerrainTexture& texture : data.textures )
		paint.m_layers.push_back( { captureShader( texture.shader ), {}, {} } );

	// the brushes tell where it is: they can be just being moved. One of them can be changed, so not only the first is asked
	std::vector<TerrainTriangle> triangles;
	for ( const TerrainTriangle& triangle : edit.triangles() )
		if ( brushes[triangle.slot] != nullptr && brushes[triangle.slot]->visible() )
			triangles.push_back( triangle );
	if ( triangles.empty() )
		return;
	std::vector<std::optional<DoubleVector3>> origins;
	for ( const TerrainTriangle& triangle : triangles )
		origins.push_back( originBy( data, triangle, *brushes[triangle.slot] ) );
	const auto there = []( const std::optional<DoubleVector3>& a, const DoubleVector3& b ){ return a && vector3_length( *a - b ) < .25; };
	DoubleVector3 origin( 0, 0, 0 );
	std::ptrdiff_t best = 0;
	for ( const std::size_t i : { std::size_t( 0 ), origins.size() / 2, origins.size() - 1 } )
		if ( origins[i] )
			if ( const auto count = std::ranges::count_if( origins, [&]( const auto& other ){ return there( other, *origins[i] ); } ); count > best ) {
				best = count;
				origin = *origins[i];
			}

	std::vector<Vector2> sizes; // units of a repetition
	for ( std::size_t i = 0; i < data.textures.size(); ++i ) {
		const qtexture_t& texture = paint.m_layers[i].shader->getTexture();
		const float scale = data.textures[i].scale / 100.f;
		sizes.push_back( Vector2( std::max<std::size_t>( texture.width, 1 ) * scale, std::max<std::size_t>( texture.height, 1 ) * scale ) );
	}
	std::vector<std::uint8_t> steep; // alpha of each point
	if ( data.slope.on )
		for ( const Vector3& normal : pointNormals( data, edit.triangles() ) )
			steep.push_back( std::lround( data.slope.share( normal[2] ) * 255 ) );
	for ( std::size_t i = 0; i < triangles.size(); ++i ) {
		if ( best == 0 || !there( origins[i], origin ) )
			continue;
		const std::array<int, 3>& points = triangles[i].points;
		std::array<Vector3, 3> corners;
		for ( int j = 0; j < 3; ++j ) {
			const auto [x, y, z] = data.position( points[j] );
			corners[j] = Vector3( DoubleVector3( x, y, z ) + origin );
		}
		const Vector3 up = vector3_normalised( vector3_cross( corners[1] - corners[0], corners[2] - corners[0] ) );
		const Vector3 normal = data.ceiling ? vector3_negated( up ) : up;
		auto [low, high] = std::minmax( { int( data.paint[points[0]] ), int( data.paint[points[1]] ), int( data.paint[points[2]] ) } );
		if ( data.slope.on ) {
			low = data.slope.flat;
			high = data.slope.steep;
		}
		const auto add = [&]( std::vector<Vertex>& vertices, int texture, bool blended ){
			for ( int j = 0; j < 3; ++j ) {
				const int k = data.ceiling ? j : 2 - j; // clockwise from where it is seen
				const Vector3& corner = corners[k];
				vertices.push_back( { corner, normal, Vector2( corner[0] / sizes[texture][0], -corner[1] / sizes[texture][1] ),
				                      Colour4b( 255, 255, 255, !blended ? 255 : data.slope.on ? steep[points[k]] : data.paint[points[k]] == texture ? 255 : 0 ) } );
			}
		};
		add( paint.m_layers[low].base, low, false );
		if ( high != low )
			add( paint.m_layers[high].blended, high, true );
	}
}

void update(){
	static const bool s_connected = ( AddSceneChangeCallback( FreeCaller<void(), sceneChanged>() ), true );
	(void)s_connected;
	if ( !std::exchange( g_changed, false ) )
		return;
	std::vector<std::unique_ptr<Painted>> old = std::exchange( g_painted, {} );
	forEachEntity( [&]( scene::Node& node ){
		const TerrainEdit* current = TerrainEdit::current();
		const bool inStroke = current != nullptr && &current->terrain() == &node;
		const TerrainData* data = inStroke ? &current->data() : Terrain_data( node );
		const auto known = std::ranges::find_if( old, [&]( const auto& painted ){ return painted != nullptr && painted->node == &node; } );
		if ( data == nullptr || !data->painted() )
			return;
		if ( inStroke ) {
			if ( known == old.end() )
				g_painted.push_back( std::make_unique<Painted>( Painted{ &node, "", {}, *current, {} } ) );
			else
				g_painted.push_back( std::move( *known ) );
			g_painted.back()->key.clear(); // not to be used after the stroke
			build( g_painted.back()->paint, *current );
			return;
		}
		const char* key = keyValue( node, c_terrainKey );
		std::vector<scene::Node*> brushes = children( node );
		if ( known != old.end() && ( *known )->key == key && ( *known )->children == brushes )
			g_painted.push_back( std::move( *known ) );
		else
			g_painted.push_back( std::make_unique<Painted>( Painted{ &node, key, std::move( brushes ), TerrainEdit( node ), {} } ) );
		Painted& painted = *g_painted.back();
		build( painted.paint, painted.edit );
	} );
}
} // namespace

void Terrain_render( Renderer& renderer, GroupIndex* groups, bool locked ){
	update();
	if ( g_painted.empty() )
		return;
	if ( g_state == nullptr )
		g_state = GlobalShaderCache().capture( "$TERRAIN" );
	renderer.PushState();
	renderer.SetState( g_state, Renderer::eFullMaterials );
	for ( const auto& painted : g_painted )
		if ( groups == nullptr || groups->locked( *painted->node ) == locked )
			renderer.addRenderable( painted->paint, g_matrix4_identity );
	renderer.PopState();
}

void Terrain_releaseStates(){
	g_painted.clear();
	g_changed = true;
	for ( const auto& [name, shader] : g_shaders ) {
		shader->decrementUsed();
		GlobalShaderCache().release( name.c_str() );
	}
	g_shaders.clear();
	if ( g_state != nullptr ) {
		GlobalShaderCache().release( "$TERRAIN" );
		g_state = nullptr;
	}
}
