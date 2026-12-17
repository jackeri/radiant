/*
   Sculpt tool: shapes and paints terrain in the 3D view with a round brush. It works on the terrain under the pointer, selected or
   not; where something else is in front of it, the mouse does what it always does. A stroke, from press to release, is
   one undo step.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "sculpt.h"
#include "texturepictures.h"
#include "ui.h"
#include "viewwindow.h"

#include "camwindow.h"
#include "commands.h"
#include "iselection.h"
#include "map.h"
#include "mainframe.h"
#include "preferencesystem.h"
#include "os/path.h"
#include "selection.h"
#include "signal/isignal.h"
#include "stream/stringstream.h"
#include "stringio.h"
#include "texwindow.h"
#include "uidialogs.h"
#include "view.h"

#include "imgui.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace
{
enum ETool
{
	eRaise,
	eLower,
	eSmooth,
	eFlatten,
	eRamp,
	eNoise,
	eHoles,
	ePaint,
	eRoad,
	eFill, ///< not in the window: Holes with Control
	ePick, ///< Paint with Shift
	eRemovePoint, ///< Road with Control
	c_toolCount = eFill
};

constexpr int c_minRadius = 8, c_maxRadius = 4096;

int g_tool = eRaise;
int g_radius = 192;
int g_strength = 50; ///< percent
bool g_shown = false;
bool g_visible = false; ///< shown, and not behind another tab

// ---- the terrains of the map ---------------------------------------------------------------------------

std::vector<TerrainEdit> g_terrains;
bool g_dirty = true; ///< they have to be found again

const scene::Node* g_painted = nullptr; ///< the terrain whose textures are shown; may be gone, only to compare
int g_texture = 0;                      ///< the one to paint with

struct Stroke
{
	TerrainEdit& edit;
	int tool;
	TerrainData data;
	std::vector<double> heights; ///< of data, before rounding
	TerrainData first;           ///< as it was
	DoubleVector3 from, at;      ///< where it started and is, on the terrain
	std::uint32_t seed;
	int texture; ///< to paint with
};
std::optional<Stroke> g_stroke;

struct Hover
{
	TerrainEdit* terrain = nullptr;
	DoubleVector3 at; ///< on the terrain
};

/// the last answer is kept: the view is drawn more often than anything moves
struct
{
	bool valid = false;
	Vector2 device{ 0, 0 };
	Matrix4 view = g_matrix4_identity;
	int tool = 0;
	Hover hover;
} g_found;

void sceneChanged(){
	if ( !g_stroke )
		g_dirty = true;
}

void findTerrains(){
	if ( !std::exchange( g_dirty, false ) )
		return;
	g_found.valid = false; // it points to one of them
	g_terrains.clear();
	if ( Map_Valid( g_map ) )
		for ( scene::Node* terrain : Terrains_reachable() )
			g_terrains.emplace_back( *terrain );
}

/// the terrain whose textures are shown, or null
TerrainEdit* paintedTerrain(){
	findTerrains();
	const auto find = []( const scene::Node* node ) -> TerrainEdit* {
		for ( TerrainEdit& terrain : g_terrains )
			if ( &terrain.terrain() == node && terrain.state() != ETerrainState::Missing )
				return &terrain;
		return nullptr;
	};
	if ( TerrainEdit* terrain = find( Terrain_selected() ) )
		return terrain;
	if ( TerrainEdit* terrain = find( g_painted ) )
		return terrain;
	for ( TerrainEdit& terrain : g_terrains )
		if ( terrain.state() != ETerrainState::Missing )
			return &terrain;
	return nullptr;
}

// ---- pointing ------------------------------------------------------------------------------------------

struct Ray
{
	DoubleVector3 start, direction;
};

/// \p device: -1 to 1, up
Ray viewRay( const View& view, const Vector2& device ){
	const Matrix4 world = matrix4_full_inverse( view.GetViewMatrix() );
	const Vector3 nearer = vector4_projected( matrix4_transformed_vector4( world, Vector4( device[0], device[1], -1, 1 ) ) );
	const Vector3 farther = vector4_projected( matrix4_transformed_vector4( world, Vector4( device[0], device[1], 1, 1 ) ) );
	return { nearer, vector3_normalised( DoubleVector3( farther ) - DoubleVector3( nearer ) ) };
}

Vector2 devicePoint( CamWnd& cam, const ViewMouseEvent& event ){
	return Vector2( event.x / CamWnd_getWidth( cam ) * 2 - 1, 1 - event.y / CamWnd_getHeight( cam ) * 2 );
}

std::optional<DoubleVector3> pointOn( const TerrainData& data, const Vector3& origin, const Ray& ray, bool holesToo ){
	const DoubleVector3 start = ray.start - DoubleVector3( origin );
	double distance;
	if ( !data.intersect( start, ray.direction, holesToo, distance ) )
		return {};
	return start + ray.direction * distance;
}

/// the terrain seen at that place of the view
Hover find( const View& view, const Vector2& device ){
	Hover hover;
	const Ray ray = viewRay( view, device );
	double nearest = 0;
	for ( TerrainEdit& terrain : g_terrains )
		if ( terrain.state() != ETerrainState::Missing )
			if ( const auto at = pointOn( terrain.data(), terrain.origin(), ray, g_tool == eHoles ) ) {
				const double distance = vector3_dot( *at + DoubleVector3( terrain.origin() ) - ray.start, ray.direction );
				if ( hover.terrain == nullptr || distance < nearest ) {
					nearest = distance;
					hover = { &terrain, *at };
				}
			}
	if ( hover.terrain != nullptr ) {
		const Vector2 epsilon( 1.f / view.GetViewport()[0], 1.f / view.GetViewport()[5] );
		Vector3 point, normal;
		if ( Scene_surfaceAt( view, device, epsilon, point, normal )
		     && vector3_dot( DoubleVector3( point ) - ray.start, ray.direction ) < nearest - 8 - nearest * .02 )
			hover.terrain = nullptr; // something is in front of it
	}
	return hover;
}

bool g_hovering = false;

const Hover& hoverAt( const View& view, const Vector2& device ){
	const Matrix4& matrix = view.GetViewMatrix();
	findTerrains();
	if ( !g_found.valid || g_found.tool != g_tool || !( g_found.device == device )
	     || !matrix4_equal_epsilon( matrix, g_found.view, 1e-9f ) ) {
		g_found.hover = find( view, device );
		g_found.valid = true;
		g_found.device = device;
		g_found.view = matrix;
		g_found.tool = g_tool;
	}
	return g_found.hover;
}

// ---- strokes -------------------------------------------------------------------------------------------

double falloff( double distance ){
	const double t = std::max( 0., 1 - distance * distance / ( double( g_radius ) * g_radius ) );
	return t * t;
}

/// -1 to 1
double random( std::uint32_t seed, int x, int y ){
	std::uint32_t n = seed ^ ( std::uint32_t( x ) * 374761393u + std::uint32_t( y ) * 668265263u );
	n = ( n ^ ( n >> 13 ) ) * 1274126177u;
	n ^= n >> 16;
	return n / 2147483647.5 - 1;
}

/// hills of about four squares with smaller ones on them
double noise( std::uint32_t seed, int x, int y ){
	constexpr int size = 4;
	const int i = x / size, j = y / size;
	const double s = double( x % size ) / size, t = double( y % size ) / size;
	const double large = ( random( seed, i, j ) * ( 1 - s ) + random( seed, i + 1, j ) * s ) * ( 1 - t )
	                   + ( random( seed, i, j + 1 ) * ( 1 - s ) + random( seed, i + 1, j + 1 ) * s ) * t;
	return large * .7 + random( seed + 1, x, y ) * .3;
}

void cutHoles( Stroke& stroke ){
	TerrainData& data = stroke.data;
	for ( int y = 0; y < data.rows; ++y )
		for ( int x = 0; x < data.columns; ++x ) {
			const double dx = ( x + .5 ) * data.grid - stroke.at[0], dy = ( y + .5 ) * data.grid - stroke.at[1];
			const bool under = std::max( std::fabs( dx ), std::fabs( dy ) ) <= data.grid * .5;
			if ( !under && std::hypot( dx, dy ) > g_radius )
				continue;
			std::uint8_t& square = data.squares[y * data.columns + x];
			square = stroke.tool == eHoles ? square | TerrainData::eOff : square & ~TerrainData::eOff;
		}
	if ( data.isEmpty() ) // it would be gone
		data.squares = stroke.edit.data().squares;
}

int nearestPoint( const TerrainData& data, const DoubleVector3& at ){
	const int x = std::clamp( int( std::lround( at[0] / data.grid ) ), 0, data.columns );
	const int y = std::clamp( int( std::lround( at[1] / data.grid ) ), 0, data.rows );
	return y * ( data.columns + 1 ) + x;
}

void paintPoints( Stroke& stroke ){
	TerrainData& data = stroke.data;
	data.paint[nearestPoint( data, stroke.at )] = stroke.texture; // with a small brush too
	for ( int y = 0; y <= data.rows; ++y )
		for ( int x = 0; x <= data.columns; ++x )
			if ( std::hypot( x * data.grid - stroke.at[0], y * data.grid - stroke.at[1] ) <= g_radius )
				data.paint[y * ( data.columns + 1 ) + x] = stroke.texture;
}

void shape( Stroke& stroke, double time ){
	TerrainData& data = stroke.data;
	const auto height = [&]( int x, int y ) -> double& { return stroke.heights[y * ( data.columns + 1 ) + x]; };
	const double strength = g_strength / 100.;
	const std::vector<double> before = stroke.tool == eSmooth ? stroke.heights : std::vector<double>();

	DoubleVector3 along = stroke.at - stroke.from; // of the ramp
	along[2] = 0;
	const double length = vector3_length( along );
	if ( stroke.tool == eRamp ) { // always from the ground as it was
		stroke.heights.assign( stroke.first.heights.begin(), stroke.first.heights.end() );
		if ( length < 1 )
			return;
	}

	for ( int y = 0; y <= data.rows; ++y )
		for ( int x = 0; x <= data.columns; ++x ) {
			DoubleVector3 point( x * data.grid, y * data.grid, 0 );
			double part = 0; // of the way along the ramp
			DoubleVector3 center = stroke.at;
			if ( stroke.tool == eRamp ) {
				part = std::clamp( vector3_dot( point - stroke.from, along ) / ( length * length ), 0., 1. );
				center = stroke.from + along * part;
			}
			const double distance = std::hypot( point[0] - center[0], point[1] - center[1] );
			if ( distance >= g_radius )
				continue;
			const double weight = falloff( distance );
			double& z = height( x, y );
			const auto towards = [&]( double target, double speed ){ z += ( target - z ) * std::min( 1., weight * strength * time * speed ); };
			switch ( stroke.tool )
			{
			case eRaise: z += weight * strength * time * g_radius; break;
			case eLower: z -= weight * strength * time * g_radius; break;
			case eNoise: z += weight * strength * time * g_radius * 2 * noise( stroke.seed, x, y ); break;
			case eFlatten: towards( stroke.from[2], 10 ); break;
			case eSmooth: {
				double sum = 0;
				int count = 0;
				for ( const auto& [i, j] : { std::pair( x - 1, y ), std::pair( x + 1, y ), std::pair( x, y - 1 ), std::pair( x, y + 1 ) } )
					if ( i >= 0 && j >= 0 && i <= data.columns && j <= data.rows ) {
						sum += before[j * ( data.columns + 1 ) + i];
						++count;
					}
				towards( sum / count, 15 );
				break;
			}
			case eRamp: { // flat across the inner half
				const double side = std::clamp( 2 - 2 * distance / g_radius, 0., 1. );
				z += ( stroke.from[2] + ( stroke.at[2] - stroke.from[2] ) * part - z ) * side * side * ( 3 - 2 * side );
				break;
			}
			}
		}
}

void apply( double time ){
	Stroke& stroke = *g_stroke;
	if ( stroke.tool == eHoles || stroke.tool == eFill ) {
		cutHoles( stroke );
	}
	else if ( stroke.tool == ePaint ) {
		paintPoints( stroke );
	}
	else {
		shape( stroke, time );
		for ( std::size_t i = 0; i < stroke.heights.size(); ++i ) {
			stroke.heights[i] = std::clamp( stroke.heights[i], -double( TerrainData::c_maxHeight ), double( TerrainData::c_maxHeight ) );
			stroke.data.heights[i] = std::lround( stroke.heights[i] );
		}
	}
	if ( !( stroke.data == stroke.edit.data() ) )
		stroke.edit.update( stroke.data );
}

void endStroke(){
	if ( !g_stroke )
		return;
	if ( g_stroke->tool == ePaint ) {
		g_stroke->data.removeTriples( g_stroke->texture, false );
		if ( !( g_stroke->data == g_stroke->edit.data() ) )
			g_stroke->edit.update( g_stroke->data );
	}
	g_stroke->edit.finish( g_stroke->tool == ePaint ? "paintTerrain" : "sculptTerrain" );
	g_stroke.reset();
	g_dirty = true;
}

void tick( double time ){
	if ( g_stroke && g_stroke->tool != eRamp )
		apply( time );
}

void refuse( TerrainEdit& terrain ){
	scene::Node* node = &terrain.terrain();
	const TerrainData data = terrain.data();
	const Vector3 origin = terrain.origin();
	if ( Terrain_askRemake( terrain.state() ) )
		Terrain_write( *node, data, origin );
}

// ---- textures -------------------------------------------------------------------------------------------

/// one undo step, after the frame
void changePaint( const TerrainEdit& terrain, std::function<void( TerrainData& )> change, bool fewerTriples = true, const char* command = "paintTerrain" ){
	UI_postCall( [node = &terrain.terrain(), change = std::move( change ), fewerTriples, command](){
		if ( g_stroke )
			return;
		findTerrains();
		for ( TerrainEdit& edit : g_terrains ) {
			if ( &edit.terrain() != node )
				continue;
			if ( edit.state() != ETerrainState::Good ) {
				refuse( edit );
				return;
			}
			TerrainData data = edit.data();
			change( data );
			if ( fewerTriples && data.paint != edit.data().paint )
				data.removeTriples( g_texture, false );
			if ( !( data == edit.data() ) ) {
				edit.start();
				edit.update( data );
				edit.finish( command );
				g_dirty = true;
			}
			return;
		}
	} );
	UI_requestFrame();
}

/// The texture to paint \p data with: the one chosen in the window, which another terrain may not have yet.
int chosenTexture( TerrainEdit& terrain, TerrainData& data ){
	const TerrainEdit* shown = paintedTerrain();
	if ( shown != nullptr && shown != &terrain && g_texture < int( shown->data().textures.size() ) ) {
		const TerrainTexture& wanted = shown->data().textures[g_texture];
		const auto found = std::ranges::find( data.textures, wanted.shader, &TerrainTexture::shader );
		g_texture = found - data.textures.begin();
		if ( found == data.textures.end() ) {
			if ( g_texture == TerrainData::c_maxTextures )
				g_texture = 0;
			else
				data.textures.push_back( wanted );
		}
	}
	g_painted = &terrain.terrain();
	return g_texture = std::clamp( g_texture, 0, int( data.textures.size() ) - 1 );
}

struct Rule
{
	int slope[2]{ 35, 90 }; ///< degrees
	bool byHeight = false;
	int heights[2]{ 0, 256 }; ///< of the map
};
Rule g_rule;

void paintByRule( TerrainData& data, const Rule& rule, int bottom, int texture ){
	for ( int y = 0; y <= data.rows; ++y )
		for ( int x = 0; x <= data.columns; ++x ) {
			const int left = std::max( x - 1, 0 ), right = std::min( x + 1, data.columns ), low = std::max( y - 1, 0 ), high = std::min( y + 1, data.rows );
			const double dx = double( data.height( right, y ) - data.height( left, y ) ) / ( ( right - left ) * data.grid );
			const double dy = double( data.height( x, high ) - data.height( x, low ) ) / ( ( high - low ) * data.grid );
			const double slope = radians_to_degrees( std::atan( std::hypot( dx, dy ) ) );
			const int height = data.height( x, y ) + bottom;
			if ( slope >= rule.slope[0] && slope <= rule.slope[1] && ( !rule.byHeight || ( height >= rule.heights[0] && height <= rule.heights[1] ) ) )
				data.paint[y * ( data.columns + 1 ) + x] = texture;
		}
}

/// \p visit gets the points of the triangles with three textures: the compiler leaves the middle one out
template<typename Functor>
void forEachTriple( const TerrainData& data, const Functor& visit ){
	if ( data.textures.size() < 3 || data.slope.on )
		return;
	for ( std::size_t slot = 0; slot < data.squares.size() * 2; ++slot ) {
		if ( data.isTriple( slot ) )
			visit( data.triangle( slot ) );
	}
}

const char* shownName( const std::string& shader ){
	constexpr std::string_view prefix = "textures/";
	return shader.c_str() + ( shader.starts_with( prefix ) ? prefix.size() : 0 );
}

/// "gravelsteps" as "Gravel"
std::string groundName( std::string word ){
	if ( word.empty() )
		return "Usual";
	if ( word.ends_with( "steps" ) )
		word.resize( word.size() - 5 );
	if ( !word.empty() )
		word[0] = std::toupper( static_cast<unsigned char>( word[0] ) );
	return word;
}

/// What the game does with the chosen texture: the .game file tells what there is to choose.
void drawGround( const TerrainEdit& terrain, const TerrainTexture& texture ){
	static std::string s_shader;
	static TerrainGround s_own;
	if ( s_shader != texture.shader ) {
		s_shader = texture.shader;
		s_own = Terrain_shaderGround( s_shader.c_str() );
	}
	const auto change = [&]( auto set ){
		changePaint( terrain, [set, i = g_texture]( TerrainData& data ){ set( data.textures[i] ); } );
	};
	constexpr char byShader[] = "As the texture: ";

	if ( const std::vector<std::string> steps = Terrain_gameWords( "terrain_steps" ); !steps.empty() ) {
		const std::string own = byShader + groundName( s_own.steps );
		if ( ImGui::BeginCombo( "Steps", texture.steps ? groundName( *texture.steps ).c_str() : own.c_str() ) ) {
			if ( ImGui::Selectable( own.c_str(), !texture.steps ) )
				change( []( TerrainTexture& texture ){ texture.steps.reset(); } );
			const auto item = [&]( const std::string& word ){
				if ( ImGui::Selectable( groundName( word ).c_str(), texture.steps == word ) )
					change( [word]( TerrainTexture& texture ){ texture.steps = word; } );
			};
			item( "" );
			for ( const std::string& word : steps )
				item( word );
			ImGui::EndCombo();
		}
		ImGui::SetItemTooltip( "The sound of steps. The game can use it for the effects of bullets too.\nWhere two textures meet, it is that of the lower one in the list." );
	}
	for ( const std::string& word : Terrain_gameWords( "terrain_flags" ) ) {
		const std::string own = std::string( byShader ) + ( s_own.flags.contains( word ) ? "Yes" : "No" );
		const auto found = texture.flags.find( word );
		const bool chosen = found != texture.flags.end();
		if ( ImGui::BeginCombo( groundName( word ).c_str(), chosen ? found->second ? "Yes" : "No" : own.c_str() ) ) {
			if ( ImGui::Selectable( own.c_str(), !chosen ) )
				change( [word]( TerrainTexture& texture ){ texture.flags.erase( word ); } );
			for ( const bool on : { true, false } )
				if ( ImGui::Selectable( on ? "Yes" : "No", chosen && found->second == on ) )
					change( [word, on]( TerrainTexture& texture ){ texture.flags[word] = on; } );
			ImGui::EndCombo();
		}
		ImGui::SetItemTooltip( "\"surfaceparm %s\" in the shader.\nWhere two textures meet, both must have it.", word.c_str() );
	}
}

/// the list of them, with its buttons
void drawTextureList( const TerrainEdit& edit, const TerrainData& data ){
	const TerrainEdit* terrain = &edit;
	const int count = data.textures.size();
	g_texture = std::clamp( g_texture, 0, count - 1 );
	const float font = ImGui::GetFontSize(), size = font * 2.4f;

	ImGui::SeparatorText( "Textures" );
	constexpr int c_shown = 6; // more of them scroll
	const ImGuiStyle& style = ImGui::GetStyle();
	ImGui::BeginChild( "##textures", ImVec2( font * 21 + ( count > c_shown ? style.ScrollbarSize : 0 ), std::min( count, c_shown ) * ( size + style.ItemSpacing.y ) ) );
	static int s_count = 0;
	for ( int i = 0; i < count; ++i ) {
		const std::string& shader = data.textures[i].shader;
		const ImVec2 pos = ImGui::GetCursorScreenPos();
		ImGui::PushID( i );
		if ( ImGui::Selectable( "##texture", i == g_texture, ImGuiSelectableFlags_None, ImVec2( font * 21, size ) ) )
			g_texture = i;
		ImGui::PopID();
		TexturePictures_draw( *ImGui::GetWindowDrawList(), TexturePictures_get( shader.c_str() ), pos, size );
		ImGui::GetWindowDrawList()->AddText( ImVec2( pos.x + size + font * .5f, pos.y + ( size - font ) / 2 ), ImGui::GetColorU32( ImGuiCol_Text ), shownName( shader ) );
		if ( i == g_texture && count > s_count ) // just added
			ImGui::SetScrollHereY();
	}
	s_count = count;
	ImGui::EndChild();

	const std::string browser = TextureBrowser_GetSelectedShader();
	const bool known = std::ranges::find( data.textures, browser, &TerrainTexture::shader ) != data.textures.end();
	const bool usable = !known && browser.size() > std::string_view( "textures/" ).size();
	const auto tooltip = [&]( const char* text ){
		ImGui::SetItemTooltip( "%s%s", text, usable ? ( std::string( ":\n" ) + shownName( browser ) ).c_str() : known ? ".\nIt is in the list already." : ".\nSelect one there." );
	};
	ImGui::BeginDisabled( g_stroke.has_value() );
	ImGui::BeginDisabled( !usable || count == TerrainData::c_maxTextures );
	if ( ImGui::Button( "Add" ) )
		changePaint( *terrain, [browser]( TerrainData& data ){
			g_texture = data.textures.size(); // not before: the rest of this frame still draws the old list
			data.textures.push_back( { .shader = browser } );
		} );
	ImGui::EndDisabled();
	tooltip( "Adds the texture selected in the texture browser" );
	ImGui::SameLine();
	ImGui::BeginDisabled( !usable );
	if ( ImGui::Button( "Replace" ) )
		changePaint( *terrain, [browser, i = g_texture]( TerrainData& data ){ data.textures[i] = { browser, data.textures[i].scale, {}, {} }; } );
	ImGui::EndDisabled();
	tooltip( "Takes the texture selected in the texture browser instead of this one" );
	ImGui::SameLine();
	ImGui::BeginDisabled( count == 1 );
	if ( ImGui::Button( "Remove" ) )
		changePaint( *terrain, [i = g_texture]( TerrainData& data ){ data.removeTexture( i ); } );
	ImGui::SetItemTooltip( "The first texture takes its place" );
	ImGui::SameLine();
	ImGui::BeginDisabled( data.slope.on );
	if ( ImGui::Button( "Fill" ) )
		changePaint( *terrain, [i = g_texture]( TerrainData& data ){ std::ranges::fill( data.paint, std::uint8_t( i ) ); } );
	ImGui::EndDisabled();
	ImGui::SetItemTooltip( "Paints the whole terrain with this texture" );
	ImGui::EndDisabled();
	ImGui::EndDisabled();
	if ( count == 1 )
		ImGui::TextDisabled( "Select a texture in the texture browser and add it here to paint with it." );
}

/// the two textures and the angles
void drawSlope( const TerrainEdit& terrain, const TerrainData& data ){
	const auto choose = [&]( const char* label, int TerrainSlope::* chosen, int TerrainSlope::* other, const char* tooltip ){
		if ( ImGui::BeginCombo( label, path_get_filename_start( data.textures[data.slope.*chosen].shader.c_str() ) ) ) { // the whole name is too long
			for ( int i = 0; i < int( data.textures.size() ); ++i ) {
				ImGui::PushID( i );
				if ( ImGui::Selectable( shownName( data.textures[i].shader ), i == data.slope.*chosen ) )
					changePaint( terrain, [=]( TerrainData& data ){
						if ( data.slope.*other == i ) // they change places
							data.slope.*other = data.slope.*chosen;
						data.slope.*chosen = i;
					} );
				ImGui::PopID();
			}
			ImGui::EndCombo();
		}
		ImGui::SetItemTooltip( "%s", tooltip );
	};
	choose( "Flat", &TerrainSlope::flat, &TerrainSlope::steep, "Where the ground is flat" );
	choose( "Steep", &TerrainSlope::steep, &TerrainSlope::flat, "Where the ground is steep" );
	static int s_from, s_to;
	static bool s_dragging = false;
	if ( !s_dragging ) {
		s_from = data.slope.from;
		s_to = data.slope.to;
	}
	ImGui::DragIntRange2( "Between", &s_from, &s_to, .5f, 0, 90, "from %d\xc2\xb0", "to %d\xc2\xb0", ImGuiSliderFlags_AlwaysClamp );
	s_dragging = ImGui::IsItemActive();
	if ( ImGui::IsItemDeactivatedAfterEdit() )
		changePaint( terrain, [from = std::min( s_from, 89 ), to = s_to]( TerrainData& data ){
			data.slope.from = from;
			data.slope.to = std::max( to, from + 1 );
		} );
	ImGui::SetItemTooltip( "Flatter ground has only the first texture, steeper ground only the second.\nIn between they fade. 0 is flat, 90 is a wall." );
}

void drawTextures(){
	const TerrainEdit* terrain = paintedTerrain();
	if ( terrain == nullptr )
		return;
	const TerrainData& data = g_stroke && &g_stroke->edit == terrain ? g_stroke->data : terrain->data();
	drawTextureList( *terrain, data );
	if ( data.textures.size() == 1 )
		return;

	ImGui::BeginDisabled( g_stroke.has_value() );
	const auto mode = [&]( const char* label, bool slope, const char* tooltip ){
		if ( ImGui::RadioButton( label, data.slope.on == slope ) && data.slope.on != slope )
			changePaint( *terrain, [slope]( TerrainData& data ){ data.slope.on = slope; } );
		ImGui::SetItemTooltip( "%s", tooltip );
	};
	mode( "Paint by hand", false, "Each point has the texture that you paint there" );
	ImGui::SameLine();
	mode( "By slope", true, "Two textures, for flat and for steep ground. They follow when you change the ground.\nWhat was painted is kept for when you go back." );
	if ( data.slope.on ) {
		drawSlope( *terrain, data );
		ImGui::TextDisabled( "The brush does not paint this terrain: its slopes tell the textures." );
	}
	ImGui::SeparatorText( shownName( data.textures[g_texture].shader ) );
	static int s_scale;
	static bool s_dragging = false;
	if ( !s_dragging )
		s_scale = data.textures[g_texture].scale;
	ImGui::SliderInt( "Scale", &s_scale, TerrainData::c_minScale, TerrainData::c_maxScale, "%d%%", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp );
	s_dragging = ImGui::IsItemActive();
	if ( ImGui::IsItemDeactivatedAfterEdit() )
		changePaint( *terrain, [i = g_texture, scale = s_scale]( TerrainData& data ){ data.textures[i].scale = scale; } );
	ImGui::SetItemTooltip( "Of this texture on the ground; 50%% is usual for brushes" );

	if ( !data.slope.on || g_texture == data.slope.flat )
		drawGround( *terrain, data.textures[g_texture] );
	else if ( g_texture == data.slope.steep )
		ImGui::TextDisabled( "The flat texture tells the steps and the like for the whole terrain." );

	if ( !data.slope.on && ImGui::TreeNode( "By slope and height" ) ) {
		ImGui::DragIntRange2( "Slope", &g_rule.slope[0], &g_rule.slope[1], .5f, 0, 90, "from %d\xc2\xb0", "to %d\xc2\xb0", ImGuiSliderFlags_AlwaysClamp );
		ImGui::SetItemTooltip( "0 is flat, 90 is a wall" );
		ImGui::Checkbox( "Only between these heights", &g_rule.byHeight );
		ImGui::BeginDisabled( !g_rule.byHeight );
		ImGui::DragIntRange2( "Height", &g_rule.heights[0], &g_rule.heights[1], 4, 0, 0, "from %d", "to %d" );
		ImGui::EndDisabled();
		if ( ImGui::Button( "Paint what fits" ) )
			changePaint( *terrain, [rule = g_rule, bottom = int( std::lround( terrain->origin()[2] ) ), i = g_texture]( TerrainData& data ){ paintByRule( data, rule, bottom, i ); } );
		ImGui::SetItemTooltip( "With the texture chosen above, on the whole terrain" );
		ImGui::TreePop();
	}
	ImGui::EndDisabled();

	int triples = 0;
	forEachTriple( data, [&]( const std::array<int, 3>& ){ ++triples; } );
	if ( triples != 0 && !g_stroke ) { // it ends with fewer
		ImGui::TextDisabled( "Red: %d triangle%s where three textures meet. The game shows only two of them there.", triples, triples == 1 ? "" : "s" );
		if ( ImGui::Button( "Separate them" ) )
			changePaint( *terrain, [i = g_texture]( TerrainData& data ){ data.removeTriples( i, true ); }, false );
		ImGui::SetItemTooltip( "Paints a narrow band of one texture between the two others.\nIt can run along the whole border between them." );
	}
}

// ---- roads ---------------------------------------------------------------------------------------------

struct Road
{
	const scene::Node* terrain = nullptr; ///< may be gone, only to compare
	TerrainRoad road;
	int selected = -1;
	bool dragging = false;
	TerrainData before, after; ///< of the last time it was made, so that it can be made otherwise
	// where the pointer is, since the camera was drawn
	int pointed = -1; ///< point
	int insert = -1;  ///< the point before which a new one belongs; -1: at the end
};
Road g_road;
int g_roadWidth = 256, g_roadShoulder = 256;
bool g_roadPaint = true;
constexpr int c_minRoad = 16, c_maxRoad = 2048;

TerrainEdit* roadTerrain(){
	findTerrains();
	for ( TerrainEdit& terrain : g_terrains )
		if ( &terrain.terrain() == g_road.terrain && terrain.state() != ETerrainState::Missing )
			return &terrain;
	return nullptr;
}

/// the ground is as the road left it
bool isRoadMade( const TerrainData& data ){
	return !g_road.after.heights.empty() && data.columns == g_road.after.columns && data.grid == g_road.after.grid && data.heights == g_road.after.heights;
}

/// the ground without the road
const TerrainData& roadGround( const TerrainData& data ){
	return isRoadMade( data ) ? g_road.before : data;
}

TerrainRoad currentRoad( bool paint ){
	TerrainRoad road = g_road.road;
	road.width = g_roadWidth;
	road.shoulder = g_roadShoulder;
	road.texture = paint ? g_texture : -1;
	return road;
}

void makeRoad( const TerrainEdit& terrain ){
	changePaint( terrain, []( TerrainData& data ){
		if ( isRoadMade( data ) ) {
			data.heights = g_road.before.heights;
			// and its paint, if only new textures came since
			const auto& old = g_road.before.textures;
			if ( data.paint == g_road.after.paint && data.textures.size() >= old.size()
			     && std::ranges::equal( old, std::span( data.textures ).first( old.size() ), {}, &TerrainTexture::shader, &TerrainTexture::shader ) )
				data.paint = g_road.before.paint;
		}
		g_road.before = data;
		g_texture = std::clamp( g_texture, 0, int( data.textures.size() ) - 1 );
		currentRoad( g_roadPaint && data.painted() && !data.slope.on ).make( data );
		data.removeTriples( g_texture, false );
		g_road.after = data;
	}, false, "makeRoad" );
}

void removeRoadPoint( int point ){
	std::vector<TerrainRoad::Point>& points = g_road.road.points;
	points.erase( points.begin() + point );
	g_road.pointed = -1;
	g_road.selected = std::min( point, int( points.size() ) - 1 );
	UI_requestFrame();
}

/// the left button, where the camera was last drawn with the pointer; \p at on \p terrain, or null
void pressRoad( const TerrainEdit* terrain, const DoubleVector3& at, bool remove ){
	std::vector<TerrainRoad::Point>& points = g_road.road.points;
	if ( g_road.pointed >= 0 && g_road.pointed < int( points.size() ) ) {
		g_road.selected = g_road.pointed;
		if ( remove )
			removeRoadPoint( g_road.pointed );
		else
			g_road.dragging = true;
	}
	else if ( terrain != nullptr && !remove ) {
		if ( &terrain->terrain() != g_road.terrain || roadTerrain() == nullptr ) // a road is on one terrain
			g_road = { .terrain = &terrain->terrain() };
		g_painted = g_road.terrain;
		const int place = g_road.insert >= 0 ? std::min( g_road.insert, int( points.size() ) ) : points.size();
		points.insert( points.begin() + place, { at[0], at[1] } );
		g_road.selected = place;
		g_road.dragging = true;
	}
	UI_requestFrame();
}

void drawRoadSettings(){
	ImGui::SliderInt( "Width", &g_roadWidth, c_minRoad, c_maxRoad, "%d units", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp );
	ImGui::SliderInt( "Sides", &g_roadShoulder, 0, c_maxRoad, "%d units", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp );
	ImGui::SetItemTooltip( "On each side of the road, where the ground goes back to what it was.\nWider makes gentler banks." );

	TerrainEdit* terrain = roadTerrain();
	std::vector<TerrainRoad::Point>& points = g_road.road.points;
	const int count = terrain != nullptr ? points.size() : 0;
	g_road.selected = std::min( g_road.selected, count - 1 );
	ImGui::BeginDisabled( g_road.selected < 0 );
	int none = 0;
	ImGui::DragInt( "Raise point", g_road.selected >= 0 ? &points[g_road.selected].raise : &none, 1, -4096, 4096, "%d units", ImGuiSliderFlags_AlwaysClamp );
	ImGui::SetItemTooltip( "The height of the chosen point above the ground that was there.\nBelow 0 cuts into it." );
	ImGui::EndDisabled();

	if ( count >= 2 ) {
		const std::vector<DoubleVector3> line = currentRoad( false ).curve( roadGround( terrain->data() ) );
		double steepest = 0;
		for ( std::size_t i = 1; i < line.size(); ++i ) {
			const double length = std::hypot( line[i][0] - line[i - 1][0], line[i][1] - line[i - 1][1] );
			if ( length > 0 )
				steepest = std::max( steepest, std::fabs( line[i][2] - line[i - 1][2] ) / length );
		}
		ImGui::Text( "Steepest: %d\xc2\xb0", int( std::lround( radians_to_degrees( std::atan( steepest ) ) ) ) );
		const int grid = terrain->data().grid, least = std::lround( currentRoad( false ).halfWidth( grid ) * 2 );
		if ( least > g_roadWidth )
			ImGui::TextDisabled( "With squares of %d units it gets %d wide.", grid, least );
	}

	ImGui::BeginDisabled( count < 2 || g_road.dragging );
	if ( ImGui::Button( "Make Road" ) )
		makeRoad( *terrain );
	ImGui::EndDisabled();
	ImGui::SetItemTooltip( "Changes the ground. Move points or change the width and press it again\nto have this road otherwise." );
	ImGui::SameLine();
	ImGui::BeginDisabled( g_road.selected < 0 || g_road.dragging );
	if ( ImGui::Button( "Remove Point" ) )
		removeRoadPoint( g_road.selected );
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled( count == 0 || g_road.dragging );
	if ( ImGui::Button( "New Road" ) )
		g_road = {};
	ImGui::EndDisabled();
	ImGui::SetItemTooltip( "Takes the points away. A road that was made stays." );

	ImGui::Checkbox( "Paint it with", &g_roadPaint );
	if ( const TerrainEdit* painted = terrain != nullptr ? terrain : paintedTerrain(); painted != nullptr && g_roadPaint ) {
		g_painted = &painted->terrain();
		if ( painted->data().slope.on )
			ImGui::TextDisabled( "This terrain takes its textures by slope, so the road is not painted. The Paint tool can change that." );
		else
			drawTextureList( *painted, painted->data() );
	}
}

// ---- the window ----------------------------------------------------------------------------------------

void toggleShown(){
	g_shown = !g_shown;
	if ( g_shown && Terrain_selected() != nullptr ) // the lines of the selection hide the ground
		GlobalSelectionSystem().setSelectedAll( false );
	UI_requestFrame();
}

template<int min, int max>
void importClamped( int& self, int value ){
	self = std::clamp( value, min, max );
}
template<int min, int max>
void registerNumber( const char* name, int& value ){
	GlobalPreferenceSystem().registerPreference( name, makeIntStringImportCallback( ReferenceCaller<int, void(int), importClamped<min, max>>( value ) ), IntExportStringCaller( value ) );
}

struct ToolText
{
	const char* name;
	const char* hint;
	const char* help;
};
constexpr ToolText c_tools[] = {
	{ "Raise", "raise", "Raises the ground as long as the button is held" },
	{ "Lower", "lower", "Lowers the ground as long as the button is held" },
	{ "Smooth", "smooth", "Evens out bumps and edges" },
	{ "Flatten", "flatten", "Brings the ground to the height where the drag starts" },
	{ "Ramp", "make a ramp", "Drag from one place to another: an even slope between their heights" },
	{ "Noise", "roughen", "Random bumps, others with each stroke" },
	{ "Holes", "cut holes", "Takes squares out, for cellars, stairs and rooms that are not rectangles" },
	{ "Paint", "paint", "Paints with one of the textures below" },
	{ "Road", "place or move points", "A road along a curve: click points on the ground, then make it" },
	{ "Fill", "fill holes", "" },
	{ "Pick", "choose the texture there", "" },
	{ "Remove", "remove a point", "" },
};

int toolFor( ModifierFlags modifiers ){
	if ( g_tool == eRoad )
		return modifiers == c_modifierControl ? eRemovePoint : eRoad;
	if ( modifiers == c_modifierShift && g_tool != eHoles )
		return g_tool == ePaint ? ePick : eSmooth;
	if ( modifiers == c_modifierControl )
		return g_tool == eRaise ? eLower : g_tool == eLower ? eRaise : g_tool == eHoles ? eFill : g_tool;
	return g_tool;
}

/// its curve and sides, and what of it the pointer is over
template<typename ToPixel>
void drawRoad( ImDrawList& drawList, const ToPixel& toPixel, bool pointing ){
	if ( !g_road.dragging )
		g_road.pointed = g_road.insert = -1;
	const TerrainEdit* terrain = roadTerrain();
	if ( terrain == nullptr || g_road.road.points.empty() )
		return;
	const TerrainRoad road = currentRoad( false );
	std::vector<std::size_t> starts;
	const std::vector<DoubleVector3> line = road.curve( roadGround( terrain->data() ), &starts );
	const float size = ImGui::GetFontSize();
	const ImVec2 mouse = ImGui::GetMousePos();
	const auto pixelOf = [&]( const DoubleVector3& point, ImVec2& pixel ){ return toPixel( Vector3( point ) + terrain->origin(), pixel ); };

	const double half = road.halfWidth( terrain->data().grid );
	float nearest = size * .6f;
	for ( const double side : { -half - road.shoulder, half + road.shoulder, -half, half, 0. } ) {
		const bool outer = std::fabs( side ) > half;
		ImVec2 last{};
		bool lastSeen = false;
		for ( std::size_t i = 0; i < line.size() && line.size() > 1; ++i ) {
			const DoubleVector3 along = line[std::min( i + 1, line.size() - 1 )] - line[i != 0 ? i - 1 : 0];
			const double length = std::max( std::hypot( along[0], along[1] ), 1e-6 );
			DoubleVector3 point = line[i] + DoubleVector3( along[1], -along[0], 0 ) * ( side / length );
			if ( outer )
				point[2] = terrain->data().surfaceAt( point[0], point[1] );
			ImVec2 pixel;
			const bool seen = pixelOf( point, pixel );
			if ( i != 0 && seen && lastSeen ) {
				if ( !outer )
					drawList.AddLine( last, pixel, IM_COL32( 0, 0, 0, 160 ), size * .22f );
				drawList.AddLine( last, pixel, outer ? IM_COL32( 255, 200, 80, 110 ) : side == 0 ? IM_COL32( 255, 255, 255, 255 ) : IM_COL32( 255, 200, 80, 255 ), size * .11f );
				if ( side == 0 && pointing && !g_road.dragging ) {
					const ImVec2 d( pixel.x - last.x, pixel.y - last.y );
					const float square = d.x * d.x + d.y * d.y;
					const float t = square > 0 ? std::clamp( ( ( mouse.x - last.x ) * d.x + ( mouse.y - last.y ) * d.y ) / square, 0.f, 1.f ) : 0;
					const float distance = std::hypot( mouse.x - last.x - d.x * t, mouse.y - last.y - d.y * t );
					if ( distance < nearest ) {
						nearest = distance;
						g_road.insert = std::ranges::upper_bound( starts, i - 1 ) - starts.begin();
					}
				}
			}
			last = pixel;
			lastSeen = seen;
		}
	}

	nearest = size * .8f;
	std::vector<ImVec2> pixels( road.points.size() );
	std::vector<bool> seen( road.points.size() );
	for ( std::size_t i = 0; i < road.points.size(); ++i ) {
		const TerrainRoad::Point& point = road.points[i];
		seen[i] = pixelOf( DoubleVector3( point.x, point.y, roadGround( terrain->data() ).surfaceAt( point.x, point.y ) + point.raise ), pixels[i] );
		const float distance = std::hypot( mouse.x - pixels[i].x, mouse.y - pixels[i].y );
		if ( seen[i] && pointing && !g_road.dragging && distance < nearest ) {
			nearest = distance;
			g_road.pointed = i;
		}
	}
	for ( std::size_t i = 0; i < pixels.size(); ++i )
		if ( seen[i] ) {
			const float radius = size * ( int( i ) == g_road.pointed ? .5f : .38f );
			drawList.AddCircleFilled( pixels[i], radius, int( i ) == g_road.selected ? IM_COL32( 255, 170, 40, 255 ) : IM_COL32( 255, 255, 255, 255 ) );
			drawList.AddCircle( pixels[i], radius, IM_COL32( 0, 0, 0, 200 ), 0, size * .1f );
		}
}
} // namespace

bool Terrain_askRemake( ETerrainState state ){
	constexpr char title[] = "Terrain"; // not that of a dialog: windows of one title share their size
	if ( state == ETerrainState::Missing )
		ui_messageBox( "The heights of this terrain were not found: the file \".terrain\" that belongs beside the map is missing, "
		               "or the terrain was copied from another " RADIANT_APP_NAME ".\n\nIts brushes are all there, but they cannot be made again.",
		               title, EMessageBoxType::Warning );
	else
		return state == ETerrainState::Good
		    || ui_messageBox( "The brushes of this terrain were changed by hand, or it was turned or scaled.\n\n"
		                      "Making them again loses these changes. Make them again?",
		                      title, EMessageBoxType::Question, eIDYES | eIDNO ) == eIDYES;
	return false;
}

bool Sculpt_active(){
	return g_stroke || ( g_visible && g_hovering );
}

bool Sculpt_busy(){
	return g_stroke.has_value();
}

SculptHints Sculpt_hints(){
	const int control = toolFor( c_modifierControl ), shift = toolFor( c_modifierShift );
	return { c_tools[g_tool].hint, shift != g_tool ? c_tools[shift].hint : nullptr, control != g_tool ? c_tools[control].hint : nullptr,
	         g_tool == eRoad ? "width" : "radius" };
}

namespace
{
bool g_taken = false; ///< the left button was pressed for the tool

bool pressed( CamWnd& cam, const ViewMouseEvent& event ){
	if ( g_stroke )
		return true;
	if ( !g_visible || !g_hovering || event.button != c_buttonLeft || event.modifier( c_modifierAlt ) )
		return false;
	const Hover hover = hoverAt( CamWnd_getView( cam ), devicePoint( cam, event ) );
	if ( g_tool == eRoad ) {
		pressRoad( hover.terrain, hover.at, toolFor( event.modifiers ) == eRemovePoint );
		return true;
	}
	if ( hover.terrain == nullptr )
		return false;
	TerrainEdit& terrain = *hover.terrain;
	if ( terrain.state() != ETerrainState::Good ) {
		refuse( terrain );
		return true;
	}
	static std::uint32_t s_strokes = 0;
	TerrainData data = terrain.data();
	const int tool = toolFor( event.modifiers );
	if ( data.slope.on && ( tool == ePaint || tool == ePick ) ) { // it would not be seen
		g_painted = &terrain.terrain(); // the window tells why
		UI_requestFrame();
		return true;
	}
	if ( tool == ePick ) {
		g_painted = &terrain.terrain();
		g_texture = data.paint[nearestPoint( data, hover.at )];
		UI_requestFrame();
		return true;
	}
	const int texture = tool == ePaint ? chosenTexture( terrain, data ) : 0;
	g_painted = &terrain.terrain(); // so Paint shows the textures of the one that was sculpted last
	g_stroke.emplace( Stroke{ terrain, tool, data, std::vector<double>( data.heights.begin(), data.heights.end() ), data,
	                          hover.at, hover.at, ++s_strokes * 2654435769u, texture } );
	terrain.start();
	tick( .05 ); // a click does something too
	UI_requestFrame();
	return true;
}
} // namespace

bool Sculpt_mousePress( CamWnd& cam, const ViewMouseEvent& event ){
	const bool taken = pressed( cam, event );
	if ( event.button == c_buttonLeft )
		g_taken = taken;
	return taken;
}

bool Sculpt_mouseMotion( CamWnd& cam, const ViewMouseEvent& event ){
	if ( g_road.dragging ) {
		std::vector<TerrainRoad::Point>& points = g_road.road.points;
		if ( const TerrainEdit* terrain = roadTerrain(); terrain != nullptr && g_road.selected >= 0 && g_road.selected < int( points.size() ) )
			if ( const auto at = pointOn( terrain->data(), terrain->origin(), viewRay( CamWnd_getView( cam ), devicePoint( cam, event ) ), true ) ) {
				points[g_road.selected].x = ( *at )[0];
				points[g_road.selected].y = ( *at )[1];
			}
		UI_requestFrame();
		return true;
	}
	if ( !g_stroke )
		return false;
	Stroke& stroke = *g_stroke;
	const bool ramp = stroke.tool == eRamp;
	const bool holes = stroke.tool == eHoles || stroke.tool == eFill;
	if ( const auto at = pointOn( ramp ? stroke.first : stroke.data, stroke.edit.origin(), viewRay( CamWnd_getView( cam ), devicePoint( cam, event ) ), holes ) ) {
		stroke.at = *at;
		if ( ramp )
			apply( 0 );
	}
	return true;
}

bool Sculpt_mouseRelease( const ViewMouseEvent& event ){
	const bool taken = event.button == c_buttonLeft && std::exchange( g_taken, false ); // else the view would select there
	if ( g_road.dragging ) {
		if ( event.button == c_buttonLeft )
			g_road.dragging = false;
		return true;
	}
	if ( !g_stroke )
		return taken;
	if ( event.button == c_buttonLeft )
		endStroke();
	return true;
}

bool Sculpt_wheel( const ViewWheelEvent& event ){
	if ( !Sculpt_active() )
		return false;
	const int delta = event.angleDeltaY != 0 ? event.angleDeltaY : event.angleDeltaX; // the system can turn it with Shift
	const auto scaled = [&]( int value, int min, int max ){ return std::clamp( int( std::lround( value * std::pow( 1.15, delta / 120. ) ) ) + ( delta > 0 ? 1 : 0 ), min, max ); };
	if ( g_tool == eRoad && event.modifiers == c_modifierControl )
		g_roadWidth = scaled( g_roadWidth, c_minRoad, c_maxRoad );
	else if ( g_tool == eRoad && event.modifiers == c_modifierShift )
		g_roadShoulder = scaled( g_roadShoulder, 0, c_maxRoad );
	else if ( event.modifiers == c_modifierControl )
		g_radius = scaled( g_radius, c_minRadius, c_maxRadius );
	else if ( event.modifiers == c_modifierShift )
		g_strength = std::clamp( g_strength + ( delta > 0 ? 5 : -5 ), 1, 100 );
	else
		return false;
	UI_requestFrame();
	return true;
}

void Sculpt_drawCursor( ImDrawList& drawList, const ImGuiViewWindow& window, bool hovered ){
	g_hovering = false;
	if ( !g_visible )
		return;
	const View& view = window.m_view.view();
	const float width = window.m_width / window.m_scale, height = window.m_height / window.m_scale;
	const auto toPixel = [&]( const Vector3& point, ImVec2& pixel ){
		const Vector4 device = matrix4_transformed_vector4( view.GetViewMatrix(), Vector4( point, 1 ) );
		pixel = ImVec2( window.m_screenX + ( device[0] / device[3] + 1 ) / 2 * width, window.m_screenY + ( 1 - device[1] / device[3] ) / 2 * height );
		return device[3] > .001f;
	};
	if ( g_tool == ePaint && !g_stroke ) {
		drawList.PushClipRect( ImVec2( window.m_screenX, window.m_screenY ), ImVec2( window.m_screenX + width, window.m_screenY + height ), true );
		findTerrains();
		for ( const TerrainEdit& edit : g_terrains )
			forEachTriple( edit.data(), [&]( const std::array<int, 3>& points ){
				ImVec2 corners[3];
				bool seen = true;
				for ( int i = 0; i < 3; ++i ) {
					const auto [x, y, z] = edit.data().position( points[i] );
					seen &= toPixel( Vector3( x, y, z ) + edit.origin(), corners[i] );
				}
				if ( seen )
					drawList.AddTriangle( corners[0], corners[1], corners[2], IM_COL32( 255, 60, 50, 200 ), ImGui::GetFontSize() * .08f );
			} );
		drawList.PopClipRect();
	}
	if ( g_tool == eRoad && !g_stroke ) {
		drawList.PushClipRect( ImVec2( window.m_screenX, window.m_screenY ), ImVec2( window.m_screenX + width, window.m_screenY + height ), true );
		drawRoad( drawList, toPixel, hovered || g_road.dragging );
		drawList.PopClipRect();
		if ( g_road.pointed >= 0 || g_road.dragging ) {
			g_hovering = true;
			return;
		}
	}
	if ( !hovered && !g_stroke )
		return;
	const TerrainEdit* terrain;
	DoubleVector3 at;
	if ( g_stroke ) {
		terrain = &g_stroke->edit;
		at = g_stroke->at;
	}
	else {
		const ImVec2 mouse = ImGui::GetMousePos();
		const Hover& hover = hoverAt( view, Vector2( ( mouse.x - window.m_screenX ) / width * 2 - 1, 1 - ( mouse.y - window.m_screenY ) / height * 2 ) );
		terrain = hover.terrain;
		at = hover.at;
	}
	if ( terrain == nullptr )
		return;
	g_hovering = true;

	const TerrainData& data = terrain->data();
	const float size = ImGui::GetFontSize();
	const auto circle = [&]( const DoubleVector3& center, float radius, ImU32 colour ){
		constexpr int count = 64;
		ImVec2 last{};
		bool lastSeen = false;
		for ( int i = 0; i <= count; ++i ) {
			const double angle = c_2pi * i / count;
			const double x = center[0] + std::cos( angle ) * radius, y = center[1] + std::sin( angle ) * radius;
			const Vector3 point = Vector3( x, y, data.surfaceAt( x, y ) ) + terrain->origin();
			ImVec2 pixel;
			const bool seen = toPixel( point, pixel );
			if ( i != 0 && seen && lastSeen ) {
				drawList.AddLine( last, pixel, IM_COL32( 0, 0, 0, 160 ), size * .22f );
				drawList.AddLine( last, pixel, colour, size * .11f );
			}
			last = pixel;
			lastSeen = seen;
		}
	};
	drawList.PushClipRect( ImVec2( window.m_screenX, window.m_screenY ), ImVec2( window.m_screenX + width, window.m_screenY + height ), true );
	const ImU32 colour = terrain->state() == ETerrainState::Good ? IM_COL32( 255, 255, 255, 255 ) : IM_COL32( 255, 90, 70, 255 );
	const float radius = g_tool == eRoad && !g_stroke ? g_roadWidth / 2.f : g_radius;
	circle( at, radius, colour );
	circle( at, radius * .04f, colour );
	if ( g_stroke && g_stroke->tool == eRamp )
		circle( g_stroke->from, g_radius, colour );
	drawList.PopClipRect();
}

void Sculpt_construct(){
	GlobalCommands_insert( "ToggleSculpt", makeCallbackF( toggleShown ) );
	registerNumber<0, c_toolCount - 1>( "SculptTool", g_tool );
	registerNumber<c_minRadius, c_maxRadius>( "SculptRadius", g_radius );
	registerNumber<1, 100>( "SculptStrength", g_strength );
	registerNumber<c_minRoad, c_maxRoad>( "RoadWidth", g_roadWidth );
	registerNumber<0, c_maxRoad>( "RoadSides", g_roadShoulder );
	AddSceneChangeCallback( FreeCaller<void(), sceneChanged>() );
}

void Sculpt_draw(){
	if ( g_road.dragging && !ImGui::IsMouseDown( ImGuiMouseButton_Left ) ) // the release can go elsewhere; if not, it comes first
		UI_postCall( [](){ g_road.dragging = false; } );
	if ( g_stroke ) {
		if ( ImGui::IsMouseDown( ImGuiMouseButton_Left ) )
			UI_postCall( [time = std::min( ImGui::GetIO().DeltaTime, .1f )](){ tick( time ); } );
		else // the release went elsewhere
			UI_postCall( endStroke );
		UI_requestFrame();
	}

	g_visible = false;
	if ( g_shown ) {
		const float font = ImGui::GetFontSize();
		g_visible = ImGui::Begin( "Sculpt", &g_shown, ImGuiWindowFlags_AlwaysAutoResize ); // its tools need different heights
		if ( g_visible ) {
			for ( int i = 0; i < c_toolCount; ++i ) {
				if ( i % 4 != 0 )
					ImGui::SameLine( font * 5.3f * ( i % 4 ) + ImGui::GetStyle().WindowPadding.x );
				ImGui::RadioButton( c_tools[i].name, &g_tool, i );
				ImGui::SetItemTooltip( "%s", c_tools[i].help );
			}
			ImGui::PushItemWidth( font * 12 );
			ImGui::PushTextWrapPos( font * 22 );
			if ( g_tool == eRoad ) {
				drawRoadSettings();
			}
			else {
				ImGui::SliderInt( "Radius", &g_radius, c_minRadius, c_maxRadius, "%d units", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp );
				ImGui::BeginDisabled( g_tool == eRamp || g_tool == eHoles || g_tool == ePaint );
				ImGui::SliderInt( "Strength", &g_strength, 1, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp );
				ImGui::EndDisabled();
			}
			if ( g_tool == ePaint )
				drawTextures();
			ImGui::PopItemWidth();
			ImGui::Separator();
			findTerrains();
			if ( g_terrains.empty() )
				ImGui::TextDisabled( "There is no terrain yet: select a brush and use Brush > Terrain > Make Terrain." );
			else if ( g_tool == eRoad )
				ImGui::TextDisabled( "Click points on the ground in the 3D view, or on the line to put one between. Drag points to move them." );
			else
#if defined( __APPLE__ )
				ImGui::TextDisabled( "Drag over terrain in the 3D view. Cmd+scroll changes the radius, Shift+scroll the strength." );
#else
				ImGui::TextDisabled( "Drag over terrain in the 3D view. Ctrl+scroll changes the radius, Shift+scroll the strength." );
#endif
			ImGui::PopTextWrapPos();
		}
		ImGui::End();
	}
}
