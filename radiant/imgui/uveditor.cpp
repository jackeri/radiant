/*
   UV editor: the last selected face shown flat, as seen from its front, with its texture. The texture is
   dragged, stretched at its lines and turned around a pivot; the views follow. It has the snapping and the
   Shift and Cmd (Ctrl) keys of the UV tool in the 3D view (selection_mtor_uv.cpp) and changes the face
   through the same calls: Face::transform_texdef while dragging, freezeTransform as one undo step.

   Face coordinates here are map units along the face's right and up.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "uveditor.h"
#include "ui.h"

#include "brush.h"
#include "brush_primit.h"
#include "commands.h"
#include "importexport.h"
#include "iundo.h"
#include "math/quaternion.h"
#include "preferencesystem.h"
#include "selection_.h"
#include "stringio.h"

#include "imgui.h"
#include "imgui_internal.h" // ClearActiveID

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <vector>

namespace
{
constexpr int c_maxGrid = 16;
constexpr float c_snapPixels = 6;
constexpr float c_grabPixels = 6;

bool g_shown = false;
bool g_focusRequested = false;
int g_gridS = 1, g_gridT = 1; ///< parts that the lines divide the texture's width and height in

enum EPart
{
	eNone,
	eTexture,
	eLineS,  ///< a line across the texture's width: stretches the width
	eLineT,
	eLineST, ///< where two lines cross
	ePivot,
	eRing,
};

/// the selected face, flat
struct Flat
{
	const Face* face = nullptr; ///< to notice another one; not used after it
	DoubleVector3 normal, right, up;
	double dist;
	std::vector<Vector2> corners;

	Vector2 flat( const DoubleVector3& point ) const {
		return Vector2( vector3_dot( point, right ), vector3_dot( point, up ) );
	}
	Vector3 point( const Vector2& flat ) const {
		return Vector3( right * flat.x() + up * flat.y() + normal * dist );
	}
};
Flat g_flat;
Vector2 g_pivot;

Vector2 g_center; ///< face coordinates in the middle of the picture
float g_zoom = 1; ///< pixels per unit
bool g_fitView = true;

/// texture coordinates of face coordinates: s = ds * flat + origin[0], in repeats of the texture
struct Mapping
{
	Vector2 ds, dt, origin;

	Vector2 tex( const Vector2& flat ) const {
		return Vector2( vector2_dot( ds, flat ), vector2_dot( dt, flat ) ) + origin;
	}
	float determinant() const {
		return ds.x() * dt.y() - ds.y() * dt.x();
	}
	bool valid() const {
		const float d = determinant();
		return std::isfinite( d ) && std::isfinite( origin.x() ) && std::isfinite( origin.y() )
		    && std::fabs( d ) > 1e-12f && std::fabs( d ) > 1e-4f * vector2_length( ds ) * vector2_length( dt );
	}
	Vector2 flat( const Vector2& tex ) const {
		const Vector2 r = tex - origin;
		const float d = determinant();
		return Vector2( r.x() * dt.y() - r.y() * ds.y(), r.y() * ds.x() - r.x() * dt.x() ) / d;
	}
};

struct Drag
{
	EPart part = eNone;
	bool moved = false;
	Vector2 start;     ///< face coordinates
	Vector2 line;      ///< texture coordinates of the grabbed lines; of the pivot: where it was, face coordinates
	TextureProjection projection; ///< before the drag
	Mapping mapping;              ///< before the drag
	Matrix4 local2tex, tex2local;
	Vector2 shown;     ///< face coordinates of a point on the dragged lines
	char info[96] = "";
};
Drag g_drag;

Face* selectedFace(){
	return g_SelectedFaceInstances.empty() ? nullptr : &g_SelectedFaceInstances.last().getFace();
}

/// follows the selection; false: no face to show
bool updateFlat( Face& face ){
	const Winding& w = face.getWinding();
	if ( w.numpoints < 3 )
		return false;
	Flat flat;
	flat.face = &face;
	flat.normal = face.plane3().normal();
	flat.dist = face.plane3().dist();
	// walls and slopes stand upright; floors are as in the top view, ceilings as seen from below
	const DoubleVector3 up = std::fabs( flat.normal.z() ) > .999 ? DoubleVector3( 0, 1, 0 ) : DoubleVector3( 0, 0, 1 );
	flat.up = vector3_normalised( up - flat.normal * vector3_dot( up, flat.normal ) );
	flat.right = vector3_cross( flat.up, flat.normal );
	for ( const WindingVertex& v : w )
		flat.corners.push_back( flat.flat( v.vertex ) );

	const bool other = flat.face != g_flat.face;
	const bool changed = other || flat.corners != g_flat.corners || flat.normal != g_flat.normal || flat.dist != g_flat.dist;
	g_flat = std::move( flat );
	if ( other )
		g_fitView = true;
	if ( changed )
		g_pivot = Vector2( FLT_MAX, FLT_MAX ); // placed when the texture is known
	return true;
}

/// Of the winding, so that it shows what the views show, also during a drag.
Mapping currentMapping( const Winding& w ){
	Mapping m;
	const Vector2 p0 = g_flat.corners[0];
	const Vector2 t0 = w[0].texcoord;
	float best = 0;
	for ( std::size_t i = 1; i + 1 < w.numpoints; ++i ) {
		for ( std::size_t j = i + 1; j < w.numpoints; ++j ) {
			const Vector2 a = g_flat.corners[i] - p0, b = g_flat.corners[j] - p0;
			const float cross = vector2_cross( a, b );
			if ( std::fabs( cross ) <= best )
				continue;
			best = std::fabs( cross );
			const Vector2 ta = w[i].texcoord - t0, tb = w[j].texcoord - t0;
			m.ds = Vector2( ta.x() * b.y() - tb.x() * a.y(), tb.x() * a.x() - ta.x() * b.x() ) / cross;
			m.dt = Vector2( ta.y() * b.y() - tb.y() * a.y(), tb.y() * a.x() - ta.y() * b.x() ) / cross;
		}
	}
	m.origin = t0 - Vector2( vector2_dot( m.ds, p0 ), vector2_dot( m.dt, p0 ) );
	return m;
}

/// the corner of the face nearest to the texture coordinates' lowest corner, as the UV tool's pivot
void placePivot( const Mapping& mapping ){
	Vector2 min( FLT_MAX, FLT_MAX );
	for ( const Vector2& corner : g_flat.corners ) {
		const Vector2 t = mapping.tex( corner );
		min = Vector2( std::min( min.x(), t.x() ), std::min( min.y(), t.y() ) );
	}
	const Vector2 target = mapping.flat( min );
	g_pivot = *std::ranges::min_element( g_flat.corners, {}, [&]( const Vector2& c ){ return vector2_length( c - target ); } );
}

void grabTexture( Drag& drag, const Face& face ){
	drag.projection = face.getTexdef().m_projection;
	Texdef_Construct_local2tex( drag.projection, face.getShader().width(), face.getShader().height(), face.plane3().normal(), drag.local2tex );
	drag.tex2local = matrix4_affine_inverse( drag.local2tex );
}

bool unchanged( const Drag& drag, const Face& face ){
	const TextureProjection& a = drag.projection;
	const TextureProjection& b = face.getTexdef().m_projection;
	return std::ranges::equal( a.m_texdef.shift, b.m_texdef.shift ) && std::ranges::equal( a.m_texdef.scale, b.m_texdef.scale )
	    && a.m_texdef.rotate == b.m_texdef.rotate
	    && std::ranges::equal( a.m_brushprimit_texdef.coords[0], b.m_brushprimit_texdef.coords[0] )
	    && std::ranges::equal( a.m_brushprimit_texdef.coords[1], b.m_brushprimit_texdef.coords[1] )
	    && a.m_basis_s == b.m_basis_s && a.m_basis_t == b.m_basis_t;
}

// ---- changes -------------------------------------------------------------------------------------------

/// shows the face's texture moved by \p transform from where it was; freeze() keeps it
void show( const Matrix4& transform ){
	UI_postCall( [transform, pivot = g_flat.point( g_pivot ), shown = g_flat.face](){
		if ( Face* face = selectedFace(); face != nullptr && face == shown ) {
			face->transform_texdef( transform, pivot );
			SceneChangeNotify();
		}
	} );
}

void freeze( const char* command ){
	UI_postCall( [command, shown = g_flat.face](){
		if ( Face* face = selectedFace(); face != nullptr && face == shown ) {
			UndoableCommand undo( command );
			face->freezeTransform();
			Brush_textureChanged();
			SceneChangeNotify();
		}
	} );
}

void revert(){
	UI_postCall( [shown = g_flat.face](){
		if ( Face* face = selectedFace(); face != nullptr && face == shown ) {
			face->revertTransform();
			face->EmitTextureCoordinates();
			Brush_textureChanged();
			SceneChangeNotify();
		}
	} );
}

/// Around the axis that the texture is projected along: the classic texture format holds no other turn.
/// Counterclockwise as seen.
Matrix4 turned( const Drag& drag, double angle ){
	const Vector3 axis = vector3_normalised( drag.tex2local.z().vec3() );
	if ( vector3_dot( DoubleVector3( axis ), g_flat.normal ) < 0 )
		angle = -angle;
	Matrix4 m = g_matrix4_identity;
	matrix4_pivoted_rotate_by_axisangle( m, axis, angle, g_flat.point( g_pivot ) );
	return m;
}

Matrix4 stretched( const Drag& drag, const Vector2& factor ){
	Matrix4 m = g_matrix4_identity;
	matrix4_pivoted_scale_by_vec3( m, Vector3( factor, 1 ), matrix4_transformed_point( drag.local2tex, g_flat.point( g_pivot ) ) );
	return transform_local2object( m, drag.tex2local, drag.local2tex );
}

/// a button's change
void change( const char* command, const Matrix4& transform ){
	show( transform );
	freeze( command );
}

/// the nearest of the lines that divide the texture in \p grid parts
float nearestLine( float coordinate, int grid ){
	return std::round( coordinate * grid ) / grid;
}

struct Snap
{
	bool off, hard;
	float pixels; ///< per repeat of the texture
	float best = FLT_MAX, to = 0;

	Snap( const Vector2& gradient ) :
		off( ImGui::GetIO().KeyAlt ), hard( ImGui::GetIO().KeyCtrl ), pixels( g_zoom / vector2_length( gradient ) ){
	}
	void add( float from, float target ){
		if ( std::fabs( target - from ) < best ) {
			best = std::fabs( target - from );
			to = target;
		}
	}
	float apply( float value ) const {
		return best != FLT_MAX && ( hard || ( !off && best * pixels < c_snapPixels ) ) ? to : value;
	}
};

Vector2 snappedPivot( const Mapping& mapping, const Vector2& flat ){
	const Vector2 tex = mapping.tex( flat );
	Snap s( mapping.ds ), t( mapping.dt );
	s.add( tex.x(), nearestLine( tex.x(), g_gridS ) );
	t.add( tex.y(), nearestLine( tex.y(), g_gridT ) );
	// a corner as a whole first: texture coordinates would not bring it back exactly
	const bool off = ImGui::GetIO().KeyAlt && !ImGui::GetIO().KeyCtrl;
	for ( const Vector2& corner : g_flat.corners ) {
		if ( !off && vector2_length( corner - flat ) * g_zoom < c_snapPixels * 1.5f )
			return corner;
		const Vector2 c = mapping.tex( corner );
		s.add( tex.x(), c.x() );
		t.add( tex.y(), c.y() );
	}
	return mapping.flat( Vector2( s.apply( tex.x() ), t.apply( tex.y() ) ) );
}

/// for display: no tiny remainders, no minus zero
double rounded( double value ){
	return std::round( value * 1000 ) / 1000 + 0.;
}

void dragTexture( Drag& drag, const Vector2& flat ){
	const Vector2 move = drag.mapping.tex( flat ) - drag.mapping.tex( drag.start );
	Snap s( drag.mapping.ds ), t( drag.mapping.dt );
	const auto snapTo = [&]( const Vector2& point ){ // a line of the moved texture comes to the point
		const Vector2 c = drag.mapping.tex( point ) - move;
		s.add( move.x(), move.x() + c.x() - nearestLine( c.x(), g_gridS ) );
		t.add( move.y(), move.y() + c.y() - nearestLine( c.y(), g_gridT ) );
	};
	for ( const Vector2& corner : g_flat.corners )
		snapTo( corner );
	snapTo( g_pivot );
	Vector2 result( s.apply( move.x() ), t.apply( move.y() ) );
	if ( ImGui::GetIO().KeyShift ) // the longer way only
		( std::fabs( move.x() ) / vector2_length( drag.mapping.ds ) < std::fabs( move.y() ) / vector2_length( drag.mapping.dt ) ? result.x() : result.y() ) = 0;
	const Vector2 base = drag.mapping.flat( Vector2( 0, 0 ) );
	const Vector2 units = drag.mapping.flat( result ) - base;
	show( matrix4_translation_for_vec3( Vector3( g_flat.right * units.x() + g_flat.up * units.y() ) ) );
	snprintf( drag.info, sizeof( drag.info ), "Moved %.4g right, %.4g up", rounded( units.x() ), rounded( units.y() ) );
}

void dragLine( Drag& drag, const Vector2& flat ){
	const Vector2 line = drag.line + drag.mapping.tex( flat ) - drag.mapping.tex( drag.start );
	const Vector2 pivot = drag.mapping.tex( g_pivot );
	Snap s( drag.mapping.ds ), t( drag.mapping.dt );
	for ( const Vector2& corner : g_flat.corners ) {
		const Vector2 c = drag.mapping.tex( corner );
		if ( std::fabs( c.x() - pivot.x() ) > 1e-3f )
			s.add( line.x(), c.x() );
		if ( std::fabs( c.y() - pivot.y() ) > 1e-3f )
			t.add( line.y(), c.y() );
	}
	const bool width = drag.part != eLineT, height = drag.part != eLineS;
	Vector2 factor( 1, 1 );
	if ( width )
		factor.x() = ( s.apply( line.x() ) - pivot.x() ) / ( drag.line.x() - pivot.x() );
	if ( height )
		factor.y() = ( t.apply( line.y() ) - pivot.y() ) / ( drag.line.y() - pivot.y() );
	if ( ImGui::GetIO().KeyShift ) { // both alike
		if ( !height )
			factor.y() = std::fabs( factor.x() );
		else if ( !width )
			factor.x() = std::fabs( factor.y() );
		else if ( std::fabs( factor.x() ) > std::fabs( factor.y() ) )
			factor.y() = std::copysign( factor.x(), factor.y() );
		else
			factor.x() = std::copysign( factor.y(), factor.x() );
	}
	// not to nothing, 10 textures per unit at most, as the UV tool; and not beyond sense
	const float x = std::fabs( factor.x() ) * vector3_length( drag.tex2local.x().vec3() );
	const float y = std::fabs( factor.y() ) * vector3_length( drag.tex2local.y().vec3() );
	if ( !( x > .1f && y > .1f && x < 30000 && y < 30000 ) )
		return;
	drag.shown = drag.mapping.flat( pivot + Vector2( ( drag.line.x() - pivot.x() ) * factor.x(), ( drag.line.y() - pivot.y() ) * factor.y() ) );
	show( stretched( drag, factor ) );
	snprintf( drag.info, sizeof( drag.info ), "Stretched %.4g x %.4g", factor.x(), factor.y() );
}

void dragRing( Drag& drag, const Vector2& flat ){
	const Vector3 axis = vector3_normalised( drag.tex2local.z().vec3() );
	const double side = vector3_dot( DoubleVector3( axis ), g_flat.normal ) < 0 ? -1 : 1;
	const auto across = [&]( const Vector3& v ){ return DoubleVector3( v - axis * vector3_dot( v, axis ) ); };
	/// counterclockwise as seen
	const auto angleBetween = [&]( const DoubleVector3& from, const DoubleVector3& to ){
		return side * std::atan2( vector3_dot( DoubleVector3( axis ), vector3_cross( from, to ) ), vector3_dot( from, to ) );
	};
	const Vector3 pivot = g_flat.point( g_pivot );
	double angle = angleBetween( across( g_flat.point( drag.start ) - pivot ), across( g_flat.point( flat ) - pivot ) );
	const ImGuiIO& io = ImGui::GetIO();
	if ( io.KeyShift ) {
		angle = float_snapped( angle, c_pi / 12 );
	}
	else if ( !io.KeyAlt || io.KeyCtrl ) { // an axis of the texture along an edge
		double best = io.KeyCtrl ? DBL_MAX : degrees_to_radians( 2. );
		double snapped = angle;
		for ( std::size_t i = 0; i < g_flat.corners.size(); ++i ) {
			const DoubleVector3 edge = across( g_flat.point( g_flat.corners[( i + 1 ) % g_flat.corners.size()] ) - g_flat.point( g_flat.corners[i] ) );
			if ( vector3_length( edge ) < .1 )
				continue;
			for ( const Vector3& from : { drag.tex2local.x().vec3(), drag.tex2local.y().vec3() } ) {
				const double along = angleBetween( across( from ), edge );
				const double to = along + std::round( ( angle - along ) / c_pi ) * c_pi; // either way along the edge
				if ( std::fabs( to - angle ) < best ) {
					best = std::fabs( to - angle );
					snapped = to;
				}
			}
		}
		angle = snapped;
	}
	show( turned( drag, angle ) );
	snprintf( drag.info, sizeof( drag.info ), "Turned %.4g degrees", rounded( std::remainder( angle * 180 / c_pi, 360 ) ) );
}

// ---- the picture ---------------------------------------------------------------------------------------

struct Canvas
{
	ImVec2 min, size;

	ImVec2 screen( const Vector2& flat ) const {
		return ImVec2( min.x + size.x / 2 + ( flat.x() - g_center.x() ) * g_zoom, min.y + size.y / 2 - ( flat.y() - g_center.y() ) * g_zoom );
	}
	Vector2 flat( const ImVec2& screen ) const {
		return Vector2( g_center.x() + ( screen.x - min.x - size.x / 2 ) / g_zoom, g_center.y() - ( screen.y - min.y - size.y / 2 ) / g_zoom );
	}
};

float ringRadius(){
	return ImGui::GetFontSize() * 3.5f;
}

void fitView( const Canvas& canvas ){
	Vector2 min = g_flat.corners[0], max = min;
	for ( const Vector2& c : g_flat.corners ) {
		min = Vector2( std::min( min.x(), c.x() ), std::min( min.y(), c.y() ) );
		max = Vector2( std::max( max.x(), c.x() ), std::max( max.y(), c.y() ) );
	}
	const float margin = std::min( { ringRadius() * 1.3f, canvas.size.x / 4, canvas.size.y / 4 } );
	g_center = ( min + max ) * .5f;
	g_zoom = std::min( ( canvas.size.x - margin * 2 ) / std::max( max.x() - min.x(), .125f ),
	                   ( canvas.size.y - margin * 2 ) / std::max( max.y() - min.y(), .125f ) );
}

/// Can the lines be told apart? Pixels between them.
float lineDistance( const Vector2& gradient, int grid ){
	return g_zoom / vector2_length( gradient ) / grid;
}
/// the parts that are drawn and grabbed: none between the repeats if they are too close; 0: no lines
int shownGrid( const Vector2& gradient, int grid ){
	if ( lineDistance( gradient, grid ) >= 8 )
		return grid;
	return lineDistance( gradient, 1 ) >= 8 ? 1 : 0;
}

EPart partAt( const Canvas& canvas, const Mapping& mapping, const ImVec2& mouse, Vector2& line ){
	const ImVec2 pivot = canvas.screen( g_pivot );
	const float distance = std::hypot( mouse.x - pivot.x, mouse.y - pivot.y );
	if ( distance < c_grabPixels * 1.5f )
		return ePivot;
	if ( std::fabs( distance - ringRadius() ) < c_grabPixels )
		return eRing;
	const Vector2 tex = mapping.tex( canvas.flat( mouse ) );
	const Vector2 pivotTex = mapping.tex( g_pivot );
	const auto onLine = [&]( const Vector2& gradient, int grid, int axis ){
		const int shown = shownGrid( gradient, grid );
		if ( shown == 0 )
			return false;
		line[axis] = nearestLine( tex[axis], shown );
		const float pixels = g_zoom / vector2_length( gradient );
		return std::fabs( line[axis] - tex[axis] ) * pixels < std::min( c_grabPixels, pixels / shown / 4 )
		    && std::fabs( line[axis] - pivotTex[axis] ) * pixels > c_grabPixels; // the pivot's line cannot move
	};
	const bool s = onLine( mapping.ds, g_gridS, 0 );
	const bool t = onLine( mapping.dt, g_gridT, 1 );
	return s && t ? eLineST : s ? eLineS : t ? eLineT : eTexture;
}

void drawLines( ImDrawList& draw, const Canvas& canvas, const Mapping& mapping, int axis, EPart part, const Vector2& grabbed ){
	const Vector2& gradient = axis == 0 ? mapping.ds : mapping.dt;
	const int grid = shownGrid( gradient, axis == 0 ? g_gridS : g_gridT );
	if ( grid == 0 )
		return;
	// the texture coordinates in the picture
	Vector2 min( FLT_MAX, FLT_MAX ), max( -FLT_MAX, -FLT_MAX );
	for ( int i = 0; i < 4; ++i ) {
		const Vector2 t = mapping.tex( canvas.flat( ImVec2( canvas.min.x + ( i & 1 ? canvas.size.x : 0 ), canvas.min.y + ( i & 2 ? canvas.size.y : 0 ) ) ) );
		min = Vector2( std::min( min.x(), t.x() ), std::min( min.y(), t.y() ) );
		max = Vector2( std::max( max.x(), t.x() ), std::max( max.y(), t.y() ) );
	}
	const bool hot = part == eLineST || part == ( axis == 0 ? eLineS : eLineT );
	const int first = int( std::ceil( min[axis] * grid ) );
	const int count = std::min( int( std::floor( max[axis] * grid ) ) - first + 1, 4000 );
	for ( int i = 0; i < count; ++i ) {
		const int n = first + i;
		Vector2 a( min ), b( max );
		a[axis] = b[axis] = float( n ) / grid;
		const bool whole = n % grid == 0;
		const bool isHot = hot && std::fabs( a[axis] - grabbed[axis] ) < .25f / grid;
		const ImVec2 from = canvas.screen( mapping.flat( a ) ), to = canvas.screen( mapping.flat( b ) );
		draw.AddLine( from, to, IM_COL32( 0, 0, 0, whole || isHot ? 150 : 70 ), whole || isHot ? 3.f : 2.f );
		draw.AddLine( from, to, isHot ? IM_COL32( 255, 190, 70, 255 ) : whole ? IM_COL32( 255, 255, 255, 200 ) : IM_COL32( 255, 255, 255, 90 ), isHot ? 2.f : 1.f );
	}
}

void drawPicture( ImDrawList& draw, const Canvas& canvas, const Mapping& mapping, const Face& face, EPart part, const Vector2& line ){
	const ImVec2 end( canvas.min.x + canvas.size.x, canvas.min.y + canvas.size.y );
	draw.AddRectFilled( canvas.min, end, IM_COL32( 30, 32, 36, 255 ) );

	const Shader* shader = face.getShader().state();
	const qtexture_t* texture = shader != nullptr ? &shader->getTexture() : nullptr;
	const Vector2 middle = mapping.tex( g_center );
	const Vector2 whole( std::floor( middle.x() ), std::floor( middle.y() ) ); // small numbers are exact
	const auto uv = [&]( const Vector2& flat ){
		const Vector2 t = mapping.tex( flat ) - whole;
		return ImVec2( t.x(), t.y() );
	};
	std::vector<ImVec2> corners;
	for ( const Vector2& c : g_flat.corners )
		corners.push_back( canvas.screen( c ) );
	if ( texture != nullptr && texture->texture_number != 0 ) {
		const ImTextureRef ref( ImTextureID( texture->texture_number ) );
		const ImVec2 p[4] = { canvas.min, ImVec2( end.x, canvas.min.y ), end, ImVec2( canvas.min.x, end.y ) };
		// the texture around the face, dark
		draw.AddImageQuad( ref, p[0], p[1], p[2], p[3], uv( canvas.flat( p[0] ) ), uv( canvas.flat( p[1] ) ), uv( canvas.flat( p[2] ) ), uv( canvas.flat( p[3] ) ), IM_COL32( 95, 95, 95, 255 ) );
		draw.PushTexture( ref );
		const int count = int( corners.size() );
		draw.PrimReserve( ( count - 2 ) * 3, count );
		const unsigned int first = draw._VtxCurrentIdx;
		for ( int i = 0; i < count; ++i )
			draw.PrimWriteVtx( corners[i], uv( g_flat.corners[i] ), IM_COL32_WHITE );
		for ( int i = 2; i < count; ++i ) {
			draw.PrimWriteIdx( ImDrawIdx( first ) );
			draw.PrimWriteIdx( ImDrawIdx( first + i - 1 ) );
			draw.PrimWriteIdx( ImDrawIdx( first + i ) );
		}
		draw.PopTexture();
	}
	drawLines( draw, canvas, mapping, 0, part, line );
	drawLines( draw, canvas, mapping, 1, part, line );
	draw.AddPolyline( corners.data(), int( corners.size() ), IM_COL32( 0, 0, 0, 160 ), 4.f, ImDrawFlags_Closed );
	draw.AddPolyline( corners.data(), int( corners.size() ), IM_COL32( 235, 70, 60, 255 ), 2.f, ImDrawFlags_Closed );

	const ImVec2 pivot = canvas.screen( g_pivot );
	const ImU32 hot = IM_COL32( 255, 190, 70, 255 ), cold = IM_COL32( 110, 190, 255, 255 );
	draw.AddCircle( pivot, ringRadius(), IM_COL32( 0, 0, 0, 160 ), 0, 4 );
	draw.AddCircle( pivot, ringRadius(), part == eRing ? hot : cold, 0, 2 );
	draw.AddCircleFilled( pivot, 6, IM_COL32( 0, 0, 0, 200 ) );
	draw.AddCircleFilled( pivot, 4.5f, part == ePivot ? hot : cold );
}

const char* help( EPart part ){
#if defined( __APPLE__ )
#define UV_SNAP "Cmd: always snap. Option: never."
#else
#define UV_SNAP "Ctrl: always snap. Alt: never."
#endif
	switch ( part )
	{
	case eTexture: return "Drag: move the texture. Shift: one direction. " UV_SNAP;
	case eLineS:
	case eLineT:   return "Drag: stretch. Shift: both ways. " UV_SNAP;
	case eLineST:  return "Drag: stretch both ways. Shift: evenly. " UV_SNAP;
	case eRing:    return "Drag: turn. Shift: 15 degree steps. " UV_SNAP;
	case ePivot:   return "Drag: move the pivot. " UV_SNAP;
	default:       return "Right drag: move the view. Scroll: zoom.";
	}
#undef UV_SNAP
}

void setCursor( EPart part, const Mapping& mapping ){
	const auto across = []( const Vector2& gradient ){ return std::fabs( gradient.x() ) > std::fabs( gradient.y() ) ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeNS; };
	switch ( part )
	{
	case eLineS:  ImGui::SetMouseCursor( across( mapping.ds ) ); break;
	case eLineT:  ImGui::SetMouseCursor( across( mapping.dt ) ); break;
	case eLineST: ImGui::SetMouseCursor( ImGuiMouseCursor_ResizeAll ); break;
	case eRing:
	case ePivot:  ImGui::SetMouseCursor( ImGuiMouseCursor_Hand ); break;
	default: break;
	}
}

/// \return the part under the mouse or dragged
EPart drawCanvas( Face& face, const Mapping& mapping, float height ){
	ImGuiIO& io = ImGui::GetIO();
	Canvas canvas{ ImGui::GetCursorScreenPos(), ImGui::GetContentRegionAvail() };
	canvas.size.x = std::max( canvas.size.x, 32.f );
	canvas.size.y = std::max( height, 32.f );
	if ( g_fitView ) // until the user moves the view
		fitView( canvas );

	ImGui::InvisibleButton( "##picture", canvas.size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle );
	const bool hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
	ImGui::SetItemKeyOwner( ImGuiKey_MouseWheelY );

	if ( hovered && io.MouseWheel != 0 && g_drag.part == eNone ) {
		const Vector2 under = canvas.flat( io.MousePos );
		g_zoom = std::clamp( g_zoom * std::pow( 1.15f, io.MouseWheel ), .001f, 1000.f );
		g_center += under - canvas.flat( io.MousePos );
		g_fitView = false;
	}
	if ( active && g_drag.part == eNone && !ImGui::IsMouseDown( ImGuiMouseButton_Left ) && ( io.MouseDelta.x != 0 || io.MouseDelta.y != 0 ) ) {
		g_center += Vector2( -io.MouseDelta.x, io.MouseDelta.y ) / g_zoom;
		g_fitView = false;
	}

	const bool valid = mapping.valid();
	Vector2 line( 0, 0 );
	EPart part = eNone;
	if ( g_drag.part != eNone )
		part = g_drag.part;
	else if ( hovered && valid && !active )
		part = partAt( canvas, mapping, io.MousePos, line );

	if ( valid && ImGui::IsItemClicked( ImGuiMouseButton_Left ) && g_drag.part == eNone ) {
		g_drag = Drag();
		g_drag.part = part = partAt( canvas, mapping, io.MousePos, line );
		g_drag.start = canvas.flat( io.MousePos );
		g_drag.line = g_drag.part == ePivot ? g_pivot : line;
		g_drag.mapping = mapping;
		grabTexture( g_drag, face );
	}

	if ( g_drag.part != eNone ) {
		const Vector2 flat = canvas.flat( io.MousePos );
		const bool changes = g_drag.part != ePivot;
		for ( int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_NamedKey_END; ++key )
			Shortcuts_reserveKey( key ); // no undo, delete or selection meanwhile
		if ( !unchanged( g_drag, face ) ) { // changed by something else
			if ( changes && g_drag.moved )
				revert();
			g_drag = Drag();
			ImGui::ClearActiveID();
		}
		else if ( ImGui::IsKeyPressed( ImGuiKey_Escape, false ) ) {
			if ( !changes )
				g_pivot = g_drag.line;
			else if ( g_drag.moved )
				revert();
			g_drag = Drag();
			ImGui::ClearActiveID();
		}
		else if ( !ImGui::IsMouseDown( ImGuiMouseButton_Left ) ) {
			if ( changes && g_drag.moved )
				freeze( g_drag.part == eTexture ? "uvEditorMove" : g_drag.part == eRing ? "uvEditorRotate" : "uvEditorStretch" );
			g_drag = Drag();
		}
		else if ( g_drag.moved || ImGui::IsMouseDragPastThreshold( ImGuiMouseButton_Left, 3 ) ) {
			g_drag.moved = true;
			switch ( g_drag.part )
			{
			case eTexture: dragTexture( g_drag, flat ); break;
			case ePivot:   g_pivot = snappedPivot( mapping, flat ); break;
			case eRing:    dragRing( g_drag, flat ); break;
			default:       dragLine( g_drag, flat ); break;
			}
		}
	}
	if ( hovered || active )
		setCursor( part, mapping );

	ImDrawList& draw = *ImGui::GetWindowDrawList();
	draw.PushClipRect( canvas.min, ImVec2( canvas.min.x + canvas.size.x, canvas.min.y + canvas.size.y ), true );
	if ( valid ) {
		if ( g_drag.part != eNone ) // not by the line's number: the texture formats leave out whole repeats
			line = g_drag.moved ? mapping.tex( g_drag.shown ) : g_drag.line;
		drawPicture( draw, canvas, mapping, face, part, line );
	}
	else {
		draw.AddRectFilled( canvas.min, ImVec2( canvas.min.x + canvas.size.x, canvas.min.y + canvas.size.y ), IM_COL32( 30, 32, 36, 255 ) );
		draw.AddText( ImVec2( canvas.min.x + 8, canvas.min.y + 8 ), IM_COL32_WHITE, "The texture runs along the face: use Reset." );
	}
	draw.PopClipRect();
	return part;
}

// ---- the window ----------------------------------------------------------------------------------------

/// on the same line if there is room
bool flowButton( const char* label, const char* tooltip, bool first = false ){
	if ( !first ) {
		ImGui::SameLine();
		if ( ImGui::GetContentRegionAvail().x < ImGui::CalcTextSize( label ).x + ImGui::GetStyle().FramePadding.x * 2 )
			ImGui::NewLine();
	}
	const bool pressed = ImGui::Button( label );
	ImGui::SetItemTooltip( "%s", tooltip );
	return pressed;
}

void changeFace( const char* command, void ( *action )( Face& ) ){
	UI_postCall( [command, action, shown = g_flat.face](){
		if ( Face* face = selectedFace(); face != nullptr && face == shown ) {
			UndoableCommand undo( command );
			action( *face );
			SceneChangeNotify();
		}
	} );
}

void drawButtons( const Face& face, bool valid ){
	Drag now; // where the texture is
	if ( valid )
		grabTexture( now, face );
	if ( flowButton( "Reset", "The default size, not turned or moved", true ) )
		changeFace( "uvEditorReset", []( Face& f ){
			TextureProjection projection;
			TexDef_Construct_Default( projection );
			f.SetTexdef( projection, false, true );
		} );
	if ( flowButton( "Fit", "The whole texture once on the face" ) )
		changeFace( "uvEditorFit", []( Face& f ){ f.FitTexture( 1, 1, false ); } );
	ImGui::BeginDisabled( !valid );
	if ( flowButton( "Turn left", "90 degrees around the pivot" ) )
		change( "uvEditorRotate", turned( now, c_pi / 2 ) );
	if ( flowButton( "Turn right", "90 degrees around the pivot" ) )
		change( "uvEditorRotate", turned( now, -c_pi / 2 ) );
	if ( flowButton( "Flip width", "Mirror the texture's width at the pivot" ) )
		change( "uvEditorFlip", stretched( now, Vector2( -1, 1 ) ) );
	if ( flowButton( "Flip height", "Mirror the texture's height at the pivot" ) )
		change( "uvEditorFlip", stretched( now, Vector2( 1, -1 ) ) );
	ImGui::EndDisabled();
	if ( flowButton( "Whole face", "Show the whole face again after moving or zooming the view" ) )
		g_fitView = true;

	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted( "Lines" );
	ImGui::SetItemTooltip( "Lines divide the texture in this many parts across and down, to grab and to snap to" );
	for ( int* grid : { &g_gridS, &g_gridT } ) {
		ImGui::SameLine();
		ImGui::SetNextItemWidth( ImGui::GetFontSize() * 6 );
		ImGui::PushID( grid );
		ImGui::SliderInt( "##lines", grid, 1, c_maxGrid, "%d", ImGuiSliderFlags_AlwaysClamp );
		ImGui::PopID();
		ImGui::SetItemTooltip( grid == &g_gridS ? "Parts of the texture's width" : "Parts of the texture's height" );
	}
}

void drawContents(){
	Face* face = selectedFace();
	if ( face == nullptr || !updateFlat( *face ) ) {
		g_drag = Drag();
		g_flat = Flat();
		ImGui::PushTextWrapPos();
#if defined( __APPLE__ )
		ImGui::TextDisabled( "Select a face first: Cmd+click it in the 3D view." );
#else
		ImGui::TextDisabled( "Select a face first: Ctrl+click it in the 3D view." );
#endif
		ImGui::PopTextWrapPos();
		return;
	}
	const Mapping mapping = currentMapping( face->getWinding() );
	const bool valid = mapping.valid();
	if ( g_pivot.x() == FLT_MAX ) {
		g_drag = Drag(); // another face, or the face has moved
		if ( valid )
			placePivot( mapping );
	}

	drawButtons( *face, valid );
	const float lines = ImGui::GetTextLineHeightWithSpacing() * 2 + ImGui::GetStyle().ItemSpacing.y;
	const EPart part = drawCanvas( *face, mapping, ImGui::GetContentRegionAvail().y - lines );
	if ( g_drag.info[0] != '\0' )
		ImGui::TextUnformatted( g_drag.info );
	else
		ImGui::TextDisabled( "%s", help( part ) );
	int count = 0;
	g_SelectedFaceInstances.foreach( [&]( FaceInstance& ){ ++count; } );
	ImGui::TextDisabled( count > 1 ? "%s, %d x %d (the last of %d selected faces)" : "%s, %d x %d", face->GetShader(),
	                     int( face->getShader().width() ), int( face->getShader().height() ), count );
}

void toggleShown(){
	g_shown = !g_shown;
	g_focusRequested = g_shown;
	UI_requestFrame();
}

template<int min, int max>
void importClamped( int& value, int imported ){
	value = std::clamp( imported, min, max );
}
void registerGrid( const char* name, int& value ){
	GlobalPreferenceSystem().registerPreference( name, makeIntStringImportCallback( ReferenceCaller<int, void(int), importClamped<1, c_maxGrid>>( value ) ), IntExportStringCaller( value ) );
}
} // namespace

void UVEditor_construct(){
	GlobalCommands_insert( "ToggleUVEditor", makeCallbackF( toggleShown ) );
	GlobalPreferenceSystem().registerPreference( "ImGuiUVEditorShown", BoolImportStringCaller( g_shown ), BoolExportStringCaller( g_shown ) );
	registerGrid( "UVEditorLinesAcross", g_gridS );
	registerGrid( "UVEditorLinesDown", g_gridT );
}

void UVEditor_draw(){
	if ( !g_shown )
		return;
	if ( std::exchange( g_focusRequested, false ) )
		ImGui::SetNextWindowFocus();
	const float font = ImGui::GetFontSize();
	ImGui::SetNextWindowSize( ImVec2( font * 32, font * 32 ), ImGuiCond_FirstUseEver );
	if ( ImGui::Begin( "UV Editor", &g_shown, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse ) )
		drawContents();
	ImGui::End();
}
