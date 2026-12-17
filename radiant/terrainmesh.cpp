/*
   The triangles of terrain, joined to larger ones where the ground is flat.

   Squares are divided in turn along one diagonal and the other. Such a pattern can be read as one large right triangle that
   is cut in two again and again, from the right angle to the middle of the long side. So two triangles that were cut from
   one can be joined again. The one on the other side of the long side must do the same, else there would be a crack: that is
   why a middle that is needed needs the middles that had to be cut before it, and why a point belongs to both triangles.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "terrain.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace
{
struct Point
{
	int x, y;
};

/// with a right angle at the first corner
struct RightTriangle
{
	Point corner, a, b;

	Point middle() const { // of the long side
		return { ( a.x + b.x ) / 2, ( a.y + b.y ) / 2 };
	}
	bool isSmallest() const { // half of a square
		return std::abs( a.x - b.x ) == 1 && std::abs( a.y - b.y ) == 1;
	}
	int area() const { // twice it, with a sign
		return ( a.x - corner.x ) * ( b.y - corner.y ) - ( a.y - corner.y ) * ( b.x - corner.x );
	}
	/// the parts of the place \p x \p y, in units of 1 / \p scale, times area(): all have its sign inside
	std::array<int, 3> parts( int x, int y, int scale ) const {
		const auto cross = [&]( const Point& p, const Point& q ){ return ( p.x * scale - x ) * ( q.y * scale - y ) - ( p.y * scale - y ) * ( q.x * scale - x ); };
		return { cross( a, b ), cross( b, corner ), cross( corner, a ) };
	}
	bool contains( int x, int y, int scale ) const {
		const int sign = area() > 0 ? 1 : -1;
		return std::ranges::all_of( parts( x, y, scale ), [&]( int part ){ return part * sign >= 0; } );
	}
	/// \p visit gets column, row and half of each half square inside, the half as in TerrainData::triangle(); until it returns false
	template<typename Functor>
	bool forEachHalf( const Functor& visit ) const {
		const auto [left, right] = std::minmax( { corner.x, a.x, b.x } );
		const auto [low, high] = std::minmax( { corner.y, a.y, b.y } );
		for ( int y = low; y < high; ++y )
			for ( int x = left; x < right; ++x ) {
				const bool other = ( x + y ) % 2 != 0;
				for ( const int half : { 0, 1 } ) // the middle of it, in thirds
					if ( contains( x * 3 + ( other ? 1 + half : 2 - half ), y * 3 + 1 + half, 3 ) && !visit( x, y, half ) )
						return false;
			}
		return true;
	}
};

class Mesh
{
	const TerrainData& m_data;
	int m_size;          ///< of the largest, in squares
	int m_width, m_height; ///< of the ground, rounded up to that
	std::vector<std::uint8_t> m_cut; ///< by the middle of the long side
	std::vector<TerrainTriangle> m_triangles;

	bool isGround( int x, int y ) const {
		return x < m_data.columns && y < m_data.rows && !( m_data.squares[y * m_data.columns + x] & TerrainData::eOff );
	}
	bool inside( const Point& point ) const {
		return point.x >= 0 && point.y >= 0 && point.x <= m_width && point.y <= m_height;
	}
	std::uint8_t& cut( const Point& point ){
		return m_cut[point.y * ( m_width + 1 ) + point.x];
	}

	/// whether it can be one: level, of one texture and without holes; or all a hole
	bool canJoin( const RightTriangle& t ) const {
		bool ground = false, hole = false;
		if ( !t.forEachHalf( [&]( int x, int y, int ){
			const bool is = isGround( x, y );
			ground |= is;
			hole |= !is;
			return !( ground && hole ) && ( !is || bool( m_data.squares[y * m_data.columns + x] & TerrainData::eOther ) == ( ( x + y ) % 2 != 0 ) );
		} ) )
			return false;
		if ( !ground )
			return true;
		const int stride = m_data.columns + 1;
		const auto place = [&]( const Point& p ){ return p.y * stride + p.x; };
		const double zCorner = m_data.heights[place( t.corner )], zA = m_data.heights[place( t.a )], zB = m_data.heights[place( t.b )];
		const int texture = m_data.paint[place( t.corner )];
		const double area = t.area();
		const auto [left, right] = std::minmax( { t.corner.x, t.a.x, t.b.x } );
		const auto [low, high] = std::minmax( { t.corner.y, t.a.y, t.b.y } );
		for ( int y = low; y <= high; ++y )
			for ( int x = left; x <= right; ++x ) {
				if ( !t.contains( x, y, 1 ) )
					continue;
				const auto [corner, a, b] = t.parts( x, y, 1 );
				const double z = ( corner * zCorner + a * zA + b * zB ) / area;
				if ( ( !m_data.slope.on && m_data.paint[place( { x, y } )] != texture ) || std::fabs( m_data.heights[place( { x, y } )] - z ) > m_data.join + 1e-6 )
					return false;
			}
		return true;
	}

	/// the two triangles with the long side \p a \p b, and the points that must be there for them to be
	void check( const Point& middle, const Point& a, const Point& b, const Point& corner1, const Point& corner2 ){
		if ( !cut( middle )
		  && ( !inside( corner1 ) || canJoin( { corner1, a, b } ) )
		  && ( !inside( corner2 ) || canJoin( { corner2, a, b } ) ) )
			return;
		cut( middle ) = true;
		for ( const Point& corner : { corner1, corner2 } )
			if ( inside( corner ) )
				cut( corner ) = true;
	}

	void add( const RightTriangle& t ){
		if ( !t.isSmallest() && cut( t.middle() ) ) {
			add( { t.middle(), t.corner, t.a } );
			add( { t.middle(), t.corner, t.b } );
			return;
		}
		t.forEachHalf( [&]( int x, int y, int half ){ // only the first: it gives the number
			if ( isGround( x, y ) ) {
				const std::size_t slot = ( std::size_t( y ) * m_data.columns + x ) * 2 + half;
				const auto place = [&]( const Point& p ){ return p.y * ( m_data.columns + 1 ) + p.x; };
				if ( t.isSmallest() ) // its square can be divided the other way
					m_triangles.push_back( { m_data.triangle( slot ), slot } );
				else if ( t.area() > 0 )
					m_triangles.push_back( { { place( t.corner ), place( t.a ), place( t.b ) }, slot } );
				else
					m_triangles.push_back( { { place( t.corner ), place( t.b ), place( t.a ) }, slot } );
			}
			return false;
		} );
	}

	/// of the square of \p size at column \p i and row \p j of such squares: the ends of its diagonal, then the other corners
	static std::array<Point, 4> square( int i, int j, int size ){
		const int x = i * size, y = j * size, s = size;
		if ( ( i + j ) % 2 )
			return { { { x + s, y }, { x, y + s }, { x, y }, { x + s, y + s } } };
		return { { { x, y }, { x + s, y + s }, { x + s, y }, { x, y + s } } };
	}

public:
	Mesh( const TerrainData& data ) : m_data( data ), m_size( 1 ){
		constexpr int c_maxUnits = 1024; // larger ones would get a coarser lightmap
		while ( m_size * 2 * data.grid <= c_maxUnits && m_size < std::max( data.columns, data.rows ) )
			m_size *= 2;
		m_width = ( data.columns + m_size - 1 ) / m_size * m_size;
		m_height = ( data.rows + m_size - 1 ) / m_size * m_size;
		m_cut.assign( ( m_width + 1 ) * ( m_height + 1 ), false );
	}

	std::vector<TerrainTriangle> make(){
		for ( int h = 1; h < m_size; h *= 2 ) { // from small to large
			for ( int y = 0; y <= m_height; y += h )
				for ( int x = 0; x <= m_width; x += h ) {
					const bool oddX = x / h % 2, oddY = y / h % 2;
					if ( oddX && !oddY )
						check( { x, y }, { x - h, y }, { x + h, y }, { x, y - h }, { x, y + h } );
					else if ( oddY && !oddX )
						check( { x, y }, { x, y - h }, { x, y + h }, { x - h, y }, { x + h, y } );
				}
			for ( int j = 0; j * h * 2 < m_height; ++j )
				for ( int i = 0; i * h * 2 < m_width; ++i ) {
					const auto [a, b, corner1, corner2] = square( i, j, h * 2 );
					check( { i * h * 2 + h, j * h * 2 + h }, a, b, corner1, corner2 );
				}
		}
		for ( int j = 0; j * m_size < m_height; ++j )
			for ( int i = 0; i * m_size < m_width; ++i ) {
				const auto [a, b, corner1, corner2] = square( i, j, m_size );
				add( { corner1, a, b } );
				add( { corner2, a, b } );
			}
		return std::move( m_triangles );
	}
};
} // namespace

std::vector<TerrainTriangle> TerrainData::triangles() const {
	if ( join != c_joinNone )
		return Mesh( *this ).make();
	std::vector<TerrainTriangle> all;
	all.reserve( squares.size() * 2 );
	for ( std::size_t slot = 0; slot < squares.size() * 2; ++slot )
		if ( !( squares[slot / 2] & eOff ) )
			all.push_back( { triangle( slot ), slot } );
	return all;
}
