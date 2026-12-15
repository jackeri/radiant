/*
   Sweep tool: the selected faces are turned around an axis in their own plane, piece by piece. The corners of
   a face then move along parallel lines, so that the sides of each piece are flat, and each piece is a convex
   brush. A spiral stair has the same pieces around an upright axis, each a step higher than the last one.

   The views show the outlines of the pieces while the window is shown; the brushes are made on request.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "sweep.h"
#include "ui.h"

#include "brush.h"
#include "brushmanip.h"
#include "brushnode.h"
#include "commands.h"
#include "importexport.h"
#include "irender.h"
#include "iundo.h"
#include "mainframe.h"
#include "map.h"
#include "preferencesystem.h"
#include "renderable.h"
#include "select.h"
#include "stringio.h"
#include "tools.h"

#include "imgui.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace
{
enum EShape
{
	eBend,
	eSBend,
	eSpiral,
	c_shapeCount
};

struct Settings
{
	int direction = 0; ///< in directions(); of the spiral: 0, 1 for the last two
	int angle;         ///< of the S-bend: of each half
	int pieces;        ///< of the S-bend: of each half
	int radius;        ///< from the axis to the nearest edge
};
Settings g_settings[c_shapeCount] = { { 0, 90, 8, 64 }, { 0, 45, 4, 64 }, { 0, 360, 16, 32 } };
int g_shape = eBend;
int g_stepHeight = 8;
bool g_caulk = true;
bool g_shown = false;
bool g_visible = false; ///< shown, and not behind another tab: the preview is too

constexpr int c_maxPieces = 256;

// ---- the path ------------------------------------------------------------------------------------------

/// a turn and a move
struct Frame
{
	std::array<DoubleVector3, 3> axes{ DoubleVector3( 1, 0, 0 ), DoubleVector3( 0, 1, 0 ), DoubleVector3( 0, 0, 1 ) };
	DoubleVector3 move{ 0, 0, 0 };

	DoubleVector3 direction( const DoubleVector3& v ) const {
		return axes[0] * v[0] + axes[1] * v[1] + axes[2] * v[2];
	}
	DoubleVector3 point( const DoubleVector3& v ) const {
		return direction( v ) + move;
	}
	/// \p first, then this
	Frame after( const Frame& first ) const {
		return { { direction( first.axes[0] ), direction( first.axes[1] ), direction( first.axes[2] ) }, point( first.move ) };
	}
	Matrix4 matrix() const {
		return Matrix4( axes[0][0], axes[0][1], axes[0][2], 0,
		                axes[1][0], axes[1][1], axes[1][2], 0,
		                axes[2][0], axes[2][1], axes[2][2], 0,
		                move[0], move[1], move[2], 1 );
	}
};

Frame rotation( const DoubleVector3& axis, const DoubleVector3& origin, double degrees ){
	double c = std::cos( degrees_to_radians( degrees ) ), s = std::sin( degrees_to_radians( degrees ) );
	for ( double* value : { &c, &s } ) // right angles exactly
		if ( std::fabs( *value - std::round( *value ) ) < 1e-12 )
			*value = std::round( *value );
	Frame frame;
	for ( DoubleVector3& v : frame.axes )
		v = v * c + vector3_cross( axis, v ) * s + axis * ( vector3_dot( axis, v ) * ( 1 - c ) );
	frame.move = origin - frame.direction( origin );
	return frame;
}

typedef std::vector<DoubleVector3> Points;

/// the corners of a face, without the small errors of its winding
Points corners( const Face& face ){
	Points points;
	for ( const WindingVertex& vertex : face.getWinding() ) {
		DoubleVector3 point = vertex.vertex;
		for ( int i = 0; i < 3; ++i )
			if ( const double whole = std::round( point[i] * 8 ) / 8; std::fabs( point[i] - whole ) < .002 )
				point[i] = whole;
		points.push_back( point );
	}
	return points;
}

/// the faces to sweep: the selected ones in the plane of the last one
struct Profile
{
	std::vector<const Face*> faces;
	DoubleVector3 normal;
	bool others = false; ///< some are left out
};

Profile selectedProfile(){
	Profile profile;
	if ( g_SelectedFaceInstances.empty() )
		return profile;
	const Plane3 plane = g_SelectedFaceInstances.last().getFace().plane3();
	profile.normal = plane.normal();
	g_SelectedFaceInstances.foreach( [&]( const FaceInstance& instance ){
		const Face& face = instance.getFace();
		if ( face.contributes() && vector3_dot( face.plane3().normal(), plane.normal() ) > .99999 && std::fabs( face.plane3().dist() - plane.dist() ) < .05 )
			profile.faces.push_back( &face );
		else
			profile.others = true;
	} );
	return profile;
}

bool isLevel( const DoubleVector3& normal ){ // a floor or a ceiling
	return std::fabs( normal[2] ) > .7;
}

/// the ways to turn, in the plane of the face; the last two are level
std::array<DoubleVector3, 4> directions( const DoubleVector3& normal ){
	const auto inPlane = [&]( const DoubleVector3& v ){ return vector3_normalised( v - normal * vector3_dot( v, normal ) ); };
	DoubleVector3 a, b;
	if ( isLevel( normal ) ) {
		a = inPlane( DoubleVector3( 1, 0, 0 ) );
		b = inPlane( DoubleVector3( 0, 1, 0 ) );
	}
	else {
		a = inPlane( DoubleVector3( 0, 0, 1 ) );
		b = vector3_normalised( vector3_cross( DoubleVector3( 0, 0, 1 ), normal ) );
		if ( b[vector3_max_abs_component_index( b )] < 0 )
			b = -b;
	}
	return { a, -a, b, -b };
}

const char* directionName( const DoubleVector3& direction ){
	const std::size_t axis = vector3_max_abs_component_index( direction );
	constexpr const char* names[3][2] = { { "East (+X)", "West (-X)" }, { "North (+Y)", "South (-Y)" }, { "Up", "Down" } };
	return names[axis][direction[axis] < 0];
}

int directionIndex(){
	return g_shape == eSpiral ? 2 + g_settings[g_shape].direction % 2 : g_settings[g_shape].direction;
}

/// why this face cannot be swept so, or null
const char* obstacle( const Profile& profile ){
	if ( profile.faces.empty() )
		return "";
	if ( g_shape == eSpiral && std::fabs( profile.normal[2] ) > .001 )
		return "A spiral stair starts from an upright face.";
	return nullptr;
}

/// where the profile is at the start and after each piece; of a stair the start and end of each piece, as they are not at the same height
typedef std::vector<std::array<Frame, 2>> Path;

Path buildPath( const Profile& profile ){
	const Settings& settings = g_settings[g_shape];
	const DoubleVector3 direction = directions( profile.normal )[directionIndex()];
	double low = 1e9, high = -1e9;
	for ( const Face* face : profile.faces )
		for ( const DoubleVector3& point : corners( *face ) ) {
			low = std::min( low, vector3_dot( point, direction ) );
			high = std::max( high, vector3_dot( point, direction ) );
		}
	// the axis goes through origin, along turn
	const DoubleVector3 turn = vector3_cross( profile.normal, direction );
	const DoubleVector3 base = corners( *profile.faces.front() ).front();
	const auto origin = [&]( double along ){ return base + direction * ( along - vector3_dot( base, direction ) ); };

	Path path;
	Frame last;
	const auto bend = [&]( const DoubleVector3& axis, const DoubleVector3& center ){
		const Frame start = last;
		for ( int i = 1; i <= settings.pieces; ++i ) {
			const Frame next = start.after( rotation( axis, center, double( settings.angle ) * i / settings.pieces ) );
			path.push_back( { last, next } );
			last = next;
		}
	};
	bend( turn, origin( high + settings.radius ) );
	if ( g_shape == eSBend )
		bend( -turn, origin( low - settings.radius ) );
	if ( g_shape == eSpiral )
		for ( std::size_t i = 0; i < path.size(); ++i )
			for ( Frame& frame : path[i] )
				frame.move[2] += double( g_stepHeight ) * ( i + 1 );
	return path;
}

bool insideWorld( const Profile& profile, const Path& path ){
	for ( const auto& piece : path )
		for ( const Face* face : profile.faces )
			for ( const DoubleVector3& corner : corners( *face ) ) {
				const DoubleVector3 point = piece[1].point( corner );
				for ( int i = 0; i < 3; ++i )
					if ( !( std::fabs( point[i] ) <= g_MaxWorldCoord ) )
						return false;
			}
	return true;
}

// ---- the brushes ---------------------------------------------------------------------------------------

/// turns the plane so that \p inside is behind it
void setPlane( Face& face, PlanePoints points, const DoubleVector3& inside ){
	if ( vector3_dot( plane3_for_points( points ).normal(), inside - points[0] ) > 0 )
		std::swap( points[0], points[2] );
	face.getPlane().copy( points );
	face.planeChanged();
}

/// the three of the points that span the most
PlanePoints widest( const Points& points ){
	PlanePoints best{ points[0], points[1], points[2] };
	double most = -1;
	for ( std::size_t i = 0; i < points.size(); ++i )
		for ( std::size_t j = i + 1; j < points.size(); ++j )
			for ( std::size_t k = j + 1; k < points.size(); ++k )
				if ( const double size = vector3_length_squared( vector3_cross( points[j] - points[i], points[k] - points[i] ) ); size > most ) {
					most = size;
					best[0] = points[i];
					best[1] = points[j];
					best[2] = points[k];
				}
	return best;
}

/// the texture of a face, to continue on others
struct Texture
{
	TextureProjection projection;
	Plane3 plane;
	std::size_t width, height;

	Texture( const Face& face ) : plane( face.getPlane().plane3() ), width( face.getShader().width() ), height( face.getShader().height() ){
		face.GetTexdef( projection );
	}
	void transform( const Matrix4& matrix, const Vector3& invariant ){
		projection.m_brushprimit_texdef.addScale( width, height );
		Texdef_transformLocked( projection, width, height, plane, matrix, invariant );
		projection.m_brushprimit_texdef.removeScale( width, height );
	}
	/// over the edge between the planes, kept in place at the point \p edge of it, as Paste Texture Seamlessly does
	void continueOn( const Plane3& next, const Vector3& edge ){
		if ( vector3_length_squared( vector3_cross( plane.normal(), next.normal() ) ) > 1e-10 ) {
			Matrix4 matrix = g_matrix4_identity;
			matrix4_pivoted_rotate_by_quaternion( matrix, quaternion_for_unit_vectors( plane.normal(), next.normal() ), edge );
			transform( matrix, edge );
		}
		plane = next;
	}
};

struct Source
{
	const Brush* brush;
	const Face* face;
	scene::Path parent; ///< the entity the brush belongs to
};

/// the pieces that carry on one face
void makeBrushes( const Source& source, const Path& path, std::vector<scene::Path>& made ){
	const Points profile = corners( *source.face );
	if ( profile.size() < 3 )
		return;
	std::vector<const Face*> neighbours; // of the edges from each corner to the next one
	std::vector<Texture> textures;
	for ( const WindingVertex& vertex : source.face->getWinding() ) {
		neighbours.push_back( vertex.adjacent < source.brush->size() ? *std::next( source.brush->begin(), vertex.adjacent ) : source.face );
		textures.push_back( Texture( *neighbours.back() ) );
	}
	const PlanePoints facePoints = widest( profile );

	for ( std::size_t piece = 0; piece < path.size(); ++piece ) {
		NodeSmartReference node( GlobalBrushCreator().createBrush() );
		Node_getTraversable( source.parent.top() )->insert( node );
		Brush& brush = *Node_getBrush( node );

		Points ends[2];
		DoubleVector3 middle( 0, 0, 0 );
		for ( int end = 0; end < 2; ++end )
			for ( const DoubleVector3& point : profile ) {
				ends[end].push_back( path[piece][end].point( point ) );
				middle += ends[end].back();
			}
		middle /= profile.size() * 2;

		for ( int end = 0; end < 2; ++end ) {
			const Frame& frame = path[piece][end];
			Face* face = brush.addFace( *source.face );
			setPlane( *face, { frame.point( facePoints[0] ), frame.point( facePoints[1] ), frame.point( facePoints[2] ) }, middle );
			if ( g_caulk && g_shape != eSpiral && !( end == 1 && piece + 1 == path.size() ) ) { // between two pieces
				face->SetShader( GetCaulkShader() );
			}
			else {
				Texture texture( *source.face );
				texture.transform( frame.matrix(), profile.front() );
				face->SetTexdef( texture.projection );
			}
		}
		for ( std::size_t i = 0; i < profile.size(); ++i ) {
			const std::size_t next = ( i + 1 ) % profile.size();
			const PlanePoints points = widest( { ends[0][i], ends[0][next], ends[1][next], ends[1][i] } );
			if ( vector3_length( vector3_cross( points[1] - points[0], points[2] - points[0] ) ) < 1e-3 )
				continue; // an edge on the axis
			Face* face = brush.addFace( *neighbours[i] );
			if ( face == nullptr )
				break;
			setPlane( *face, points, middle );
			textures[i].continueOn( face->getPlane().plane3(), vector3_mid( ends[0][i], ends[0][next] ) );
			face->SetTexdef( textures[i].projection );
		}
		made.push_back( source.parent );
		made.back().push( makeReference( node.get() ) );
	}
}

void sweep(){
	const Profile profile = selectedProfile();
	if ( obstacle( profile ) != nullptr )
		return;
	const Path path = buildPath( profile );
	if ( !insideWorld( profile, path ) )
		return;

	std::vector<Source> sources;
	Scene_forEachVisibleBrush( GlobalSceneGraph(), [&]( BrushInstance& instance ){
		const Brush& brush = instance.getBrush();
		for ( const Face* face : brush )
			if ( std::ranges::find( profile.faces, face ) != profile.faces.end() ) {
				scene::Path parent( instance.path() );
				parent.pop();
				sources.push_back( { &brush, face, parent } );
			}
	} );

	UndoableCommand undo( "sweepFaces" );
	std::vector<scene::Path> made;
	for ( const Source& source : sources )
		makeBrushes( source, path, made );
	GlobalSelectionSystem().setSelectedAllComponents( false );
	GlobalSelectionSystem().setSelectedAll( false );
	if ( GlobalSelectionSystem().Mode() != SelectionSystem::ePrimitive )
		SelectionSystem_DefaultMode();
	for ( const scene::Path& brush : made )
		selectPath( brush, true );
	SceneChangeNotify();
}

// ---- the preview ---------------------------------------------------------------------------------------

class Preview : public Renderable, public OpenGLRenderable
{
	mutable std::vector<Vector3> m_lines; ///< found for each picture: always as the selection is
	Shader* m_state = nullptr;

	void update() const {
		m_lines.clear();
		const Profile profile = selectedProfile();
		if ( obstacle( profile ) != nullptr )
			return;
		const Path path = buildPath( profile );
		for ( const Face* face : profile.faces ) {
			const Points points = corners( *face );
			for ( const auto& piece : path )
				for ( std::size_t i = 0; i < points.size(); ++i ) {
					const DoubleVector3& point = points[i], &next = points[( i + 1 ) % points.size()];
					const Vector3 a = piece[0].point( point ), b = piece[1].point( point );
					m_lines.insert( m_lines.end(), { a, b, b, Vector3( piece[1].point( next ) ) } );
					if ( g_shape == eSpiral )
						m_lines.insert( m_lines.end(), { a, Vector3( piece[0].point( next ) ) } );
				}
		}
	}
public:
	void create(){
		m_state = GlobalShaderCache().capture( "$PLANE_WIRE_OVERLAY" );
		GlobalShaderCache().attachRenderable( *this );
	}
	void destroy(){
		GlobalShaderCache().detachRenderable( *this );
		GlobalShaderCache().release( "$PLANE_WIRE_OVERLAY" );
	}
	void renderSolid( Renderer& renderer, const VolumeTest& volume ) const override {
		if ( !g_visible )
			return;
		update();
		if ( m_lines.empty() )
			return;
		renderer.SetState( m_state, Renderer::eWireframeOnly );
		renderer.SetState( m_state, Renderer::eFullMaterials );
		renderer.addRenderable( *this, g_matrix4_identity );
	}
	void renderWireframe( Renderer& renderer, const VolumeTest& volume ) const override {
		renderSolid( renderer, volume );
	}
	void render( RenderStateFlags state ) const override {
		gl().glVertexPointer( 3, GL_FLOAT, sizeof( Vector3 ), m_lines.data() );
		gl().glDrawArrays( GL_LINES, 0, GLsizei( m_lines.size() ) );
	}
} g_preview;

// ---- the window ----------------------------------------------------------------------------------------

void toggleShown(){
	g_shown = !g_shown;
	UpdateAllWindows();
	UI_requestFrame();
}

bool number( const char* label, int& value, int step, int min, int max ){
	const bool changed = ImGui::InputInt( label, &value, step, step * 4 );
	value = std::clamp( value, min, max );
	return changed;
}

/// at most a quarter turn for each piece
int leastPieces(){
	return std::max( 1, ( g_settings[g_shape].angle + 89 ) / 90 );
}

bool drawSettings( const Profile& profile ){
	Settings& settings = g_settings[g_shape];
	bool changed = false;
	ImGui::PushItemWidth( ImGui::GetFontSize() * 11 );
	if ( !profile.faces.empty() ) {
		const auto ways = directions( profile.normal );
		const int first = g_shape == eSpiral ? 2 : 0;
		if ( ImGui::BeginCombo( "Turn to", directionName( ways[directionIndex()] ) ) ) {
			for ( int i = first; i < 4; ++i )
				if ( ImGui::Selectable( directionName( ways[i] ), i == directionIndex() ) ) {
					settings.direction = i - first;
					changed = true;
				}
			ImGui::EndCombo();
		}
	}
	changed |= number( "Angle", settings.angle, 15, 1, g_shape == eSpiral ? 3600 : g_shape == eSBend ? 180 : 360 );
	if ( g_shape == eSBend )
		ImGui::SetItemTooltip( "Of each half: there, and back again" );
	for ( const int angle : { 45, 90, 180, 360 } )
		if ( g_shape != eSBend || angle <= 90 ) {
			if ( ImGui::SmallButton( std::to_string( angle ).c_str() ) ) {
				settings.angle = angle;
				changed = true;
			}
			ImGui::SameLine();
		}
	ImGui::NewLine();
	changed |= number( g_shape == eSpiral ? "Steps" : g_shape == eSBend ? "Pieces of each half" : "Pieces", settings.pieces, 1, 1, c_maxPieces );
	settings.pieces = std::max( settings.pieces, leastPieces() );
	changed |= number( "Inner radius", settings.radius, 8, 0, 65536 );
	ImGui::SetItemTooltip( "From the middle of the turn to the nearest edge of the face" );
	if ( g_shape == eSpiral ) {
		changed |= number( "Step height", g_stepHeight, 1, -1024, 1024 );
		ImGui::SetItemTooltip( "Below 0: the stair goes down" );
	}
	else {
		ImGui::Checkbox( "Caulk between the pieces", &g_caulk );
	}
	ImGui::PopItemWidth();
	return changed;
}

template<int min, int max>
void importClamped( int& self, int value ){
	self = std::clamp( value, min, max );
}
template<int min, int max>
void registerNumber( const char* name, int& value ){
	GlobalPreferenceSystem().registerPreference( name, makeIntStringImportCallback( ReferenceCaller<int, void(int), importClamped<min, max>>( value ) ), IntExportStringCaller( value ) );
}
} // namespace

void Sweep_construct(){
	GlobalCommands_insert( "ToggleSweep", makeCallbackF( toggleShown ) );
	GlobalPreferenceSystem().registerPreference( "ImGuiSweepShown", BoolImportStringCaller( g_shown ), BoolExportStringCaller( g_shown ) );
	registerNumber<0, c_shapeCount - 1>( "SweepShape", g_shape );
	registerNumber<-1024, 1024>( "SweepStepHeight", g_stepHeight );
	GlobalPreferenceSystem().registerPreference( "SweepCaulk", BoolImportStringCaller( g_caulk ), BoolExportStringCaller( g_caulk ) );
	constexpr const char* names[c_shapeCount][4] = {
		{ "SweepBendDirection", "SweepBendAngle", "SweepBendPieces", "SweepBendRadius" },
		{ "SweepSBendDirection", "SweepSBendAngle", "SweepSBendPieces", "SweepSBendRadius" },
		{ "SweepSpiralDirection", "SweepSpiralAngle", "SweepSpiralPieces", "SweepSpiralRadius" },
	};
	for ( int i = 0; i < c_shapeCount; ++i ) {
		registerNumber<0, 3>( names[i][0], g_settings[i].direction );
		registerNumber<1, 3600>( names[i][1], g_settings[i].angle );
		registerNumber<1, c_maxPieces>( names[i][2], g_settings[i].pieces );
		registerNumber<0, 65536>( names[i][3], g_settings[i].radius );
	}
}

void Sweep_create(){
	g_preview.create();
}

void Sweep_destroy(){
	g_preview.destroy();
}

void Sweep_draw(){
	bool visible = false;
	if ( g_shown ) {
		const float font = ImGui::GetFontSize();
		ImGui::SetNextWindowSize( ImVec2( font * 21, font * 19 ), ImGuiCond_FirstUseEver );
		visible = ImGui::Begin( "Sweep", &g_shown );
		if ( visible ) {
			const Profile profile = selectedProfile();
			bool changed = false;
			constexpr const char* shapes[c_shapeCount] = { "Bend", "S-bend", "Spiral stair" };
			constexpr const char* help[c_shapeCount] = { "90 degrees: a corner; 180: an arch. The end of a hollow cylinder makes a pipe.",
			                                             "To the side and back to the old heading",
			                                             "From an upright face: each piece is a step higher" };
			for ( int i = 0; i < c_shapeCount; ++i ) {
				if ( i != 0 )
					ImGui::SameLine();
				changed |= ImGui::RadioButton( shapes[i], &g_shape, i );
				ImGui::SetItemTooltip( "%s", help[i] );
			}
			changed |= drawSettings( profile );
			ImGui::Separator();

			const char* problem = obstacle( profile );
			Path path;
			if ( problem == nullptr ) {
				path = buildPath( profile );
				if ( !insideWorld( profile, path ) )
					problem = "It would reach beyond the largest coordinates of a map.";
			}
			ImGui::BeginDisabled( problem != nullptr );
			if ( ImGui::Button( "Create" ) )
				UI_postCall( sweep );
			ImGui::EndDisabled();
			ImGui::PushTextWrapPos();
			if ( profile.faces.empty() ) {
#if defined( __APPLE__ )
				ImGui::TextDisabled( "Select a face first: Cmd+click it in the 3D view." );
#else
				ImGui::TextDisabled( "Select a face first: Ctrl+click it in the 3D view." );
#endif
			}
			else if ( problem != nullptr ) {
				ImGui::TextUnformatted( problem );
			}
			else {
				ImGui::SameLine();
				const std::size_t brushes = path.size() * profile.faces.size();
				ImGui::Text( brushes == 1 ? "%d brush" : "%d brushes", int( brushes ) );
				const DoubleVector3 start = corners( *profile.faces.front() ).front();
				const DoubleVector3 end = path.back()[1].point( start ) - start;
				ImGui::TextDisabled( "The end is %.4g, %.4g, %.4g from the start.", std::round( end[0] * 10 ) / 10 + 0., std::round( end[1] * 10 ) / 10 + 0., std::round( end[2] * 10 ) / 10 + 0. );
			}
			if ( profile.others )
				ImGui::TextDisabled( "Only the selected faces in the plane of the last one are used." );
			ImGui::PopTextWrapPos();
			if ( changed )
				UpdateAllWindows();
		}
		ImGui::End();
	}
	if ( visible != g_visible ) {
		g_visible = visible;
		UpdateAllWindows();
	}
}
