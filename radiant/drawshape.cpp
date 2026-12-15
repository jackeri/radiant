/*
   Shapes of several brushes to drag out in the views. A shape is a set of prisms: convex polygons extruded
   along an axis. Their corners are rounded to whole units, the same way for neighbours, so that they meet.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "drawshape.h"

#include "brushmanip.h"
#include "brushnode.h"
#include "grid.h"
#include "iundo.h"
#include "map.h"
#include "select.h"
#include "texwindow.h"

extern bool g_brush_always_caulk;

#include <algorithm>
#include <array>
#include <cmath>

DrawShapeSettings g_drawShape;

namespace
{
typedef std::array<double, 2> Point;
typedef std::vector<Point> Polygon;

struct Prism
{
	int axis;
	double low, high;
	Polygon points; ///< on the axes (axis + 1) % 3 and (axis + 2) % 3, counterclockwise
};

constexpr int c_maxSteps = 200;

double cross( const Point& a, const Point& b, const Point& c ){
	return ( b[0] - a[0] ) * ( c[1] - b[1] ) - ( b[1] - a[1] ) * ( c[0] - b[0] );
}

class Prisms
{
	double m_unit; ///< the corners are rounded to; 0: not
public:
	std::vector<Prism> prisms;
	bool valid = true; ///< false: the rounding made a polygon concave

	Prisms( double unit ) : m_unit( unit ){
	}
	double rounded( double value ) const {
		return m_unit == 0 ? value : std::round( value / m_unit ) * m_unit;
	}
	/// \p points on the axes \p across and the remaining one, in order around the polygon
	void add( int axis, int across, double low, double high, Polygon points ){
		low = rounded( low );
		high = rounded( high );
		for ( Point& point : points ) {
			if ( across != ( axis + 1 ) % 3 )
				std::swap( point[0], point[1] );
			for ( double& value : point )
				value = rounded( value );
		}
		constexpr double epsilon = 1e-4;
		for ( std::size_t i = 0; i < points.size(); ) { // without equal points and those on a straight line
			const std::size_t n = points.size();
			if ( n < 3 )
				return;
			const Point& a = points[( i + n - 1 ) % n], &b = points[i], &c = points[( i + 1 ) % n];
			if ( std::fabs( cross( a, b, c ) ) < epsilon ) {
				points.erase( points.begin() + i );
				i = 0;
			}
			else{
				++i;
			}
		}
		double area = 0;
		for ( std::size_t i = 0; i < points.size(); ++i ) {
			const Point& a = points[i], &b = points[( i + 1 ) % points.size()];
			area += a[0] * b[1] - b[0] * a[1];
		}
		if ( area < 0 )
			std::reverse( points.begin(), points.end() );
		if ( std::fabs( area ) < epsilon || high - low < epsilon )
			return;
		for ( std::size_t i = 0, n = points.size(); i < n; ++i )
			if ( cross( points[i], points[( i + 1 ) % n], points[( i + 2 ) % n] ) < 0 )
				valid = false;
		prisms.push_back( { axis, low, high, std::move( points ) } );
	}
};

struct Box
{
	Vector3 mins, maxs;
	double size( int axis ) const {
		return maxs[axis] - mins[axis];
	}
};

int direction(){
	return g_drawShape.directions[int( g_drawShape.shape )];
}

/// the horizontal axis the drag goes along: the one seen in a side view, else the longer
int mainAxis( const ShapeDrag& drag ){
	return drag.viewAxis == 0 ? 1 : drag.viewAxis == 1 ? 0 : std::fabs( drag.drag[1] ) > std::fabs( drag.drag[0] ) ? 1 : 0;
}

void buildStairs( Prisms& prisms, const Box& box, const ShapeDrag& drag ){
	const int chosen = direction();
	const int axis = chosen != 0 ? ( chosen - 1 ) / 2 : mainAxis( drag );
	const bool backwards = chosen != 0 ? ( chosen - 1 ) % 2 : ( drag.drag[axis] < 0 ) != ( drag.drag[2] < 0 ); // dragged down: from the top step
	const int count = std::clamp( int( std::lround( box.size( 2 ) / std::max( g_drawShape.stepHeight, 1 ) ) ), 1, c_maxSteps );
	const int across = 1 - axis;
	for ( int i = 0; i < count; ++i ) {
		double from = box.size( axis ) * i / count, to = box.size( axis ) * ( i + 1 ) / count;
		if ( backwards ) {
			from = box.maxs[axis] - from;
			to = box.maxs[axis] - to;
		}
		else{
			from += box.mins[axis];
			to += box.mins[axis];
		}
		prisms.add( 2, axis, box.mins[2], box.mins[2] + box.size( 2 ) * ( i + 1 ) / count,
		            { { from, box.mins[across] }, { to, box.mins[across] }, { to, box.maxs[across] }, { from, box.maxs[across] } } );
	}
}

/// a round arch, on straight legs if it is higher than half its width
void buildArch( Prisms& prisms, const Box& box, const ShapeDrag& drag ){
	const int across = direction() != 0 ? direction() - 1 : mainAxis( drag );
	const int axis = 1 - across;
	const double radius = box.size( across ) / 2, height = std::min( box.size( 2 ), radius );
	const double thickness = std::min( { double( g_drawShape.archThickness ), radius * .9, height * .9 } );
	const double middle = box.mins[across] + radius, bottom = box.mins[2], top = box.maxs[2], spring = top - height;
	const double highest = g_drawShape.archSides % 2 ? std::cos( c_half_pi / g_drawShape.archSides ) : 1; // a flat top with odd sides
	const auto curve = [&]( int i, double inset ) -> Point {
		const double angle = c_pi * i / g_drawShape.archSides;
		return { middle + ( radius - inset ) * std::cos( angle ), spring + ( height - inset ) * std::sin( angle ) / highest };
	};
	const auto add = [&]( Polygon points ){
		prisms.add( axis, across, box.mins[axis], box.maxs[axis], std::move( points ) );
	};
	const double legTop = g_drawShape.archFilled ? top : spring;
	for ( const int i : { 0, g_drawShape.archSides } ) {
		const double outer = curve( i, 0 )[0], inner = curve( i, thickness )[0];
		add( { { outer, bottom }, { inner, bottom }, { inner, legTop }, { outer, legTop } } );
	}
	for ( int i = 0; i < g_drawShape.archSides; ++i ) {
		const Point a = curve( i, thickness ), b = curve( i + 1, thickness );
		if ( g_drawShape.archFilled )
			add( { a, b, { b[0], top }, { a[0], top } } );
		else
			add( { a, b, curve( i + 1, 0 ), curve( i, 0 ) } );
	}
}

void buildCylinder( Prisms& prisms, const Box& box, const ShapeDrag& drag, bool hollow ){
	const int axis = direction() != 0 ? direction() - 1 : drag.viewAxis != -1 ? drag.viewAxis : 2;
	const int x = ( axis + 1 ) % 3, y = ( axis + 2 ) % 3;
	const int sides = g_drawShape.cylinderSides;

	Polygon circle; // a flat side down, stretched to fill -1..1
	Point low{ 1, 1 }, high{ -1, -1 };
	for ( int i = 0; i < sides; ++i ) {
		const double angle = c_2pi * ( i + .5 ) / sides - c_half_pi;
		circle.push_back( { std::cos( angle ), std::sin( angle ) } );
		for ( int j = 0; j < 2; ++j ) {
			low[j] = std::min( low[j], circle.back()[j] );
			high[j] = std::max( high[j], circle.back()[j] );
		}
	}
	const auto ring = [&]( double inset ){
		Polygon points;
		for ( const Point& p : circle )
			points.push_back( { box.mins[x] + inset + ( box.size( x ) - inset * 2 ) * ( p[0] - low[0] ) / ( high[0] - low[0] ),
			                    box.mins[y] + inset + ( box.size( y ) - inset * 2 ) * ( p[1] - low[1] ) / ( high[1] - low[1] ) } );
		return points;
	};
	const Polygon outer = ring( 0 );
	if ( !hollow )
		return prisms.add( axis, x, box.mins[axis], box.maxs[axis], outer );
	const Polygon inner = ring( std::min( double( g_drawShape.wallThickness ), std::min( box.size( x ), box.size( y ) ) * .45 ) );
	for ( int i = 0; i < sides; ++i ) {
		const int next = ( i + 1 ) % sides;
		prisms.add( axis, x, box.mins[axis], box.maxs[axis], { inner[i], outer[i], outer[next], inner[next] } );
	}
}

Prisms build( const ShapeDrag& drag, double unit ){
	Prisms prisms( unit );
	Box box{ drag.bounds.origin - drag.bounds.extents, drag.bounds.origin + drag.bounds.extents };
	for ( int i = 0; i < 3; ++i ) {
		box.mins[i] = std::max( box.mins[i], float( g_MinWorldCoord ) );
		box.maxs[i] = std::min( box.maxs[i], float( g_MaxWorldCoord ) );
	}
	switch ( g_drawShape.shape )
	{
	case EDrawShape::Stairs: buildStairs( prisms, box, drag ); break;
	case EDrawShape::Arch: buildArch( prisms, box, drag ); break;
	case EDrawShape::Cylinder: buildCylinder( prisms, box, drag, false ); break;
	case EDrawShape::HollowCylinder: buildCylinder( prisms, box, drag, true ); break;
	case EDrawShape::Box: break;
	}
	return prisms;
}

void makeBrush( Brush& brush, const Prism& prism, const char* shader, const TextureProjection& projection ){
	const int x = ( prism.axis + 1 ) % 3, y = ( prism.axis + 2 ) % 3;
	const auto point = [&]( double u, double v, double along ){
		DoubleVector3 p;
		p[x] = u;
		p[y] = v;
		p[prism.axis] = along;
		return p;
	};
	Point mins = prism.points[0], maxs = prism.points[0];
	for ( const Point& p : prism.points )
		for ( int i = 0; i < 2; ++i ) {
			mins[i] = std::min( mins[i], p[i] );
			maxs[i] = std::max( maxs[i], p[i] );
		}
	brush.clear();
	brush.reserve( prism.points.size() + 2 );
	brush.addPlane( point( maxs[0], maxs[1], prism.high ), point( maxs[0], mins[1], prism.high ), point( mins[0], mins[1], prism.high ), shader, projection );
	brush.addPlane( point( mins[0], mins[1], prism.low ), point( maxs[0], mins[1], prism.low ), point( maxs[0], maxs[1], prism.low ), shader, projection );
	for ( std::size_t i = 0; i < prism.points.size(); ++i ) {
		const Point& a = prism.points[i], &b = prism.points[( i + 1 ) % prism.points.size()];
		brush.addPlane( point( a[0], a[1], prism.low ), point( a[0], a[1], prism.high ), point( b[0], b[1], prism.high ), shader, projection );
	}
}

AABB boundsOf( const ShapeNodes& nodes ){
	AABB bounds;
	for ( scene::Node* node : nodes )
		aabb_extend_by_aabb_safe( bounds, Node_getBrush( *node )->localAABB() );
	return bounds;
}

struct LastShape
{
	ShapeNodes nodes; ///< compared with the selection before use: they may be gone
	ShapeDrag drag;
	EDrawShape shape = EDrawShape::Box;
	AABB bounds;      ///< of the brushes made
} g_last;
} // namespace

void DrawShape_update( ShapeNodes& nodes, const ShapeDrag& drag ){
	if ( g_drawShape.shape == EDrawShape::Box ) {
		nodes.resize( 1, nullptr );
		Scene_BrushResize_Cuboid( nodes[0], drag.bounds );
		g_last.nodes.clear();
		return;
	}

	const double unit = std::min( 1.f, GetSnapGridSize() );
	Prisms shape = build( drag, unit < .1 ? 0 : unit );
	if ( !shape.valid || shape.prisms.empty() ) // too small for the rounding
		shape = build( drag, 0 );
	if ( shape.prisms.empty() )
		return;

	scene::Traversable& world = *Node_getTraversable( Map_FindOrInsertWorldspawn( g_map ) );
	while ( nodes.size() > shape.prisms.size() ) {
		world.erase( *nodes.back() );
		nodes.pop_back();
	}
	const char* shader = g_brush_always_caulk ? GetCaulkShader() : TextureBrowser_GetSelectedShader();
	for ( std::size_t i = 0; i < shape.prisms.size(); ++i ) {
		if ( i == nodes.size() ) {
			NodeSmartReference node( GlobalBrushCreator().createBrush() );
			world.insert( node );
			scene::Path path( makeReference( GlobalSceneGraph().root() ) );
			path.push( makeReference( *Map_GetWorldspawn( g_map ) ) );
			path.push( makeReference( node.get() ) );
			selectPath( path, true );
			nodes.push_back( node.get_pointer() );
		}
		makeBrush( *Node_getBrush( *nodes[i] ), shape.prisms[i], shader, TextureTransform_getDefault() );
	}
	SceneChangeNotify();
	g_last = { nodes, drag, g_drawShape.shape, boundsOf( nodes ) };
}

float DrawShape_height( const Vector3& drag ){
	const ShapeDrag shapeDrag{ AABB(), drag };
	const auto length = [&]( int axis ){ return std::fabs( drag[axis] ); };
	const int chosen = direction();
	float height = 0;
	switch ( g_drawShape.shape )
	{
	case EDrawShape::Stairs: height = length( chosen != 0 ? ( chosen - 1 ) / 2 : mainAxis( shapeDrag ) ) * 2 / 3; break;
	case EDrawShape::Arch: height = length( chosen != 0 ? chosen - 1 : mainAxis( shapeDrag ) ) / 2; break;
	case EDrawShape::Cylinder:
	case EDrawShape::HollowCylinder: height = chosen == 1 ? length( 1 ) : chosen == 2 ? length( 0 ) : std::max( length( 0 ), length( 1 ) ); break;
	case EDrawShape::Box: return 0;
	}
	return std::max( float_snapped( height, GetGridSize() ), GetGridSize() );
}

bool DrawShape_lastSelected(){
	if ( g_last.nodes.empty() || g_last.shape != g_drawShape.shape || GlobalSelectionSystem().countSelected() != g_last.nodes.size() )
		return false;
	class Nodes : public SelectionSystem::Visitor
	{
	public:
		mutable ShapeNodes nodes;
		void visit( scene::Instance& instance ) const override {
			if ( instance.path().size() == 3 && Node_getBrush( instance.path().top() ) != nullptr )
				nodes.push_back( instance.path().top().get_pointer() );
		}
	} selected;
	GlobalSelectionSystem().foreachSelected( selected );
	ShapeNodes last = g_last.nodes;
	std::ranges::sort( last );
	std::ranges::sort( selected.nodes );
	if ( last != selected.nodes )
		return false;
	const AABB bounds = boundsOf( g_last.nodes );
	return vector3_length( bounds.origin - g_last.bounds.origin ) < .01 && vector3_length( bounds.extents - g_last.bounds.extents ) < .01;
}

void DrawShape_redrawLast(){
	if ( DrawShape_lastSelected() ) {
		UndoableCommand undo( "drawShape" );
		ShapeNodes nodes = g_last.nodes;
		const ShapeDrag drag = g_last.drag;
		DrawShape_update( nodes, drag );
	}
}
