/*
   Sculpt tool: shapes terrain in the 3D view with a round brush. It works on the terrain under the pointer, selected or
   not; where something else is in front of it, the mouse does what it always does. A stroke, from press to release, is
   one undo step.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "sculpt.h"
#include "ui.h"
#include "viewwindow.h"

#include "camwindow.h"
#include "commands.h"
#include "iselection.h"
#include "map.h"
#include "mainframe.h"
#include "preferencesystem.h"
#include "selection.h"
#include "signal/isignal.h"
#include "stringio.h"
#include "uidialogs.h"
#include "view.h"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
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
	eFill, ///< not in the window: Holes with Control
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

struct Stroke
{
	TerrainEdit& edit;
	int tool;
	TerrainData data;
	std::vector<double> heights; ///< of data, before rounding
	TerrainData first;           ///< as it was
	DoubleVector3 from, at;      ///< where it started and is, on the terrain
	std::uint32_t seed;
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
	if ( data.brushCount() == 0 ) // it would be gone
		data.squares = stroke.edit.data().squares;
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
	g_stroke->edit.finish( "sculptTerrain" );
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
	{ "Fill", "fill holes", "" },
};

int toolFor( ModifierFlags modifiers ){
	if ( modifiers == c_modifierShift && g_tool != eHoles )
		return eSmooth;
	if ( modifiers == c_modifierControl )
		return g_tool == eRaise ? eLower : g_tool == eLower ? eRaise : g_tool == eHoles ? eFill : g_tool;
	return g_tool;
}
} // namespace

bool Terrain_askRemake( ETerrainState state ){
	constexpr char title[] = "Terrain"; // not that of a dialog: windows of one title share their size
	if ( state == ETerrainState::Missing )
		ui_messageBox( "The heights of this terrain were not found: the file \".terrain\" that belongs beside the map is missing, "
		               "or the terrain was copied from another Radiant.\n\nIts brushes are all there, but they cannot be made again.",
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
	return { c_tools[g_tool].hint, shift != g_tool ? c_tools[shift].hint : nullptr, control != g_tool ? c_tools[control].hint : nullptr };
}

bool Sculpt_mousePress( CamWnd& cam, const ViewMouseEvent& event ){
	if ( g_stroke )
		return true;
	if ( !g_visible || !g_hovering || event.button != c_buttonLeft || event.modifier( c_modifierAlt ) )
		return false;
	const Hover hover = hoverAt( CamWnd_getView( cam ), devicePoint( cam, event ) );
	if ( hover.terrain == nullptr )
		return false;
	TerrainEdit& terrain = *hover.terrain;
	if ( terrain.state() != ETerrainState::Good ) {
		refuse( terrain );
		return true;
	}
	static std::uint32_t s_strokes = 0;
	const TerrainData& data = terrain.data();
	g_stroke.emplace( Stroke{ terrain, toolFor( event.modifiers ), data, std::vector<double>( data.heights.begin(), data.heights.end() ), data,
	                          hover.at, hover.at, ++s_strokes * 2654435769u } );
	terrain.start();
	tick( .05 ); // a click does something too
	UI_requestFrame();
	return true;
}

bool Sculpt_mouseMotion( CamWnd& cam, const ViewMouseEvent& event ){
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
	if ( !g_stroke )
		return false;
	if ( event.button == c_buttonLeft )
		endStroke();
	return true;
}

bool Sculpt_wheel( const ViewWheelEvent& event ){
	if ( !Sculpt_active() )
		return false;
	const int delta = event.angleDeltaY != 0 ? event.angleDeltaY : event.angleDeltaX; // the system can turn it with Shift
	if ( event.modifiers == c_modifierControl )
		g_radius = std::clamp( int( std::lround( g_radius * std::pow( 1.15, delta / 120. ) ) ) + ( delta > 0 ? 1 : 0 ), c_minRadius, c_maxRadius );
	else if ( event.modifiers == c_modifierShift )
		g_strength = std::clamp( g_strength + ( delta > 0 ? 5 : -5 ), 1, 100 );
	else
		return false;
	UI_requestFrame();
	return true;
}

void Sculpt_drawCursor( ImDrawList& drawList, const ImGuiViewWindow& window, bool hovered ){
	g_hovering = false;
	if ( !g_visible || ( !hovered && !g_stroke ) )
		return;
	const View& view = window.m_view.view();
	const float width = window.m_width / window.m_scale, height = window.m_height / window.m_scale;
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
	const Matrix4& world2device = view.GetViewMatrix();
	const float size = ImGui::GetFontSize();
	const auto circle = [&]( const DoubleVector3& center, float radius, ImU32 colour ){
		constexpr int count = 64;
		ImVec2 last{};
		bool lastSeen = false;
		for ( int i = 0; i <= count; ++i ) {
			const double angle = c_2pi * i / count;
			const double x = center[0] + std::cos( angle ) * radius, y = center[1] + std::sin( angle ) * radius;
			const Vector3 point = Vector3( x, y, data.surfaceAt( x, y ) ) + terrain->origin();
			const Vector4 device = matrix4_transformed_vector4( world2device, Vector4( point, 1 ) );
			const bool seen = device[3] > .001f;
			const ImVec2 pixel = seen ? ImVec2( window.m_screenX + ( device[0] / device[3] + 1 ) / 2 * width, window.m_screenY + ( 1 - device[1] / device[3] ) / 2 * height ) : ImVec2();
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
	circle( at, g_radius, colour );
	circle( at, g_radius * .04f, colour );
	if ( g_stroke && g_stroke->tool == eRamp )
		circle( g_stroke->from, g_radius, colour );
	drawList.PopClipRect();
}

void Sculpt_construct(){
	GlobalCommands_insert( "ToggleSculpt", makeCallbackF( toggleShown ) );
	registerNumber<0, c_toolCount - 1>( "SculptTool", g_tool );
	registerNumber<c_minRadius, c_maxRadius>( "SculptRadius", g_radius );
	registerNumber<1, 100>( "SculptStrength", g_strength );
	AddSceneChangeCallback( FreeCaller<void(), sceneChanged>() );
}

void Sculpt_draw(){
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
		ImGui::SetNextWindowSize( ImVec2( font * 23, font * 14 ), ImGuiCond_FirstUseEver );
		g_visible = ImGui::Begin( "Sculpt", &g_shown );
		if ( g_visible ) {
			for ( int i = 0; i < c_toolCount; ++i ) {
				if ( i % 4 != 0 )
					ImGui::SameLine( font * 5.3f * ( i % 4 ) + ImGui::GetStyle().WindowPadding.x );
				ImGui::RadioButton( c_tools[i].name, &g_tool, i );
				ImGui::SetItemTooltip( "%s", c_tools[i].help );
			}
			ImGui::PushItemWidth( font * 12 );
			ImGui::SliderInt( "Radius", &g_radius, c_minRadius, c_maxRadius, "%d units", ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp );
			ImGui::BeginDisabled( g_tool == eRamp || g_tool == eHoles );
			ImGui::SliderInt( "Strength", &g_strength, 1, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp );
			ImGui::EndDisabled();
			ImGui::PopItemWidth();
			ImGui::Separator();
			ImGui::PushTextWrapPos();
			findTerrains();
			if ( g_terrains.empty() )
				ImGui::TextDisabled( "There is no terrain yet: select a brush and use Brush > Terrain > Make Terrain." );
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
