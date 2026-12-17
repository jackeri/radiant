/*
   Roads on terrain: a curve through points brings the ground to its height and paints it. The road is level from side to
   side; beside it the ground goes back to what it was.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "terrain.h"

#include "math/vector.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
double distanceFlat( const DoubleVector3& a, const DoubleVector3& b ){
	return std::hypot( b[0] - a[0], b[1] - a[1] );
}

/// Catmull-Rom of the centripetal kind: without loops where points are near each other
DoubleVector3 curveAt( const DoubleVector3& a, const DoubleVector3& b, const DoubleVector3& c, const DoubleVector3& d, double part ){
	const double t1 = std::sqrt( distanceFlat( a, b ) ), t2 = t1 + std::sqrt( distanceFlat( b, c ) ), t3 = t2 + std::sqrt( distanceFlat( c, d ) );
	const double t = t1 + ( t2 - t1 ) * part;
	const auto mix = [t]( const DoubleVector3& p, const DoubleVector3& q, double from, double to ){ return p + ( q - p ) * ( ( t - from ) / ( to - from ) ); };
	const DoubleVector3 ab = mix( a, b, 0, t1 ), bc = mix( b, c, t1, t2 ), cd = mix( c, d, t2, t3 );
	return mix( mix( ab, bc, 0, t2 ), mix( bc, cd, t1, t3 ), t1, t2 );
}
} // namespace

std::vector<DoubleVector3> TerrainRoad::curve( const TerrainData& ground, std::vector<std::size_t>* starts ) const {
	std::vector<DoubleVector3> corners; // without those in one place
	std::vector<std::size_t> places;
	for ( std::size_t i = 0; i < points.size(); ++i ) {
		const Point& point = points[i];
		const DoubleVector3 corner( point.x, point.y, ground.surfaceAt( point.x, point.y ) + point.raise );
		if ( corners.empty() || distanceFlat( corners.back(), corner ) > 1 ) {
			corners.push_back( corner );
			places.push_back( i );
		}
	}
	const std::size_t count = corners.size();
	if ( starts != nullptr )
		starts->clear();
	if ( count < 2 )
		return corners;

	const double step = std::max( ground.grid / 4., 8. );
	std::vector<DoubleVector3> curve;
	std::vector<std::size_t> first; // of each part, in the curve
	for ( std::size_t i = 0; i + 1 < count; ++i ) {
		const DoubleVector3& b = corners[i];
		const DoubleVector3& c = corners[i + 1];
		const DoubleVector3 a = i != 0 ? corners[i - 1] : b * 2. - c, d = i + 2 < count ? corners[i + 2] : c * 2. - b;
		const int steps = std::clamp( int( std::ceil( distanceFlat( b, c ) / step ) ), 1, 4096 );
		first.push_back( curve.size() );
		for ( int s = 0; s < steps; ++s )
			curve.push_back( curveAt( a, b, c, d, double( s ) / steps ) );
	}
	first.push_back( curve.size() );
	curve.push_back( corners.back() );

	// the heights apart from that, so that the road never goes above or below both points that it is between
	std::vector<double> along( curve.size(), 0 );
	for ( std::size_t i = 1; i < curve.size(); ++i )
		along[i] = along[i - 1] + distanceFlat( curve[i - 1], curve[i] );
	const auto length = [&]( std::size_t part ){ return std::max( along[first[part + 1]] - along[first[part]], 1e-6 ); };
	const auto rise = [&]( std::size_t part ){ return ( corners[part + 1][2] - corners[part][2] ) / length( part ); };
	std::vector<double> slopes( count );
	slopes.front() = rise( 0 );
	slopes.back() = rise( count - 2 );
	for ( std::size_t i = 1; i + 1 < count; ++i ) {
		const double before = rise( i - 1 ), after = rise( i );
		slopes[i] = before * after <= 0 ? 0 : 2 * before * after / ( before + after );
	}
	for ( std::size_t part = 0; part + 1 < count; ++part )
		for ( std::size_t i = first[part]; i <= first[part + 1]; ++i ) {
			const double l = length( part ), t = ( along[i] - along[first[part]] ) / l, t2 = t * t, t3 = t2 * t;
			curve[i][2] = ( 2 * t3 - 3 * t2 + 1 ) * corners[part][2] + ( t3 - 2 * t2 + t ) * l * slopes[part]
			            + ( 3 * t2 - 2 * t3 ) * corners[part + 1][2] + ( t3 - t2 ) * l * slopes[part + 1];
		}
	if ( starts != nullptr ) { // of the point as it is in points
		starts->assign( points.size(), curve.size() - 1 );
		for ( std::size_t i = count; i-- != 0; )
			for ( std::size_t j = places[i]; j < ( i + 1 < count ? places[i + 1] : points.size() ); ++j )
				( *starts )[j] = first[i];
	}
	return curve;
}

double TerrainRoad::halfWidth( int grid ) const {
	return std::max( width / 2., grid * .75 ); // else it can miss all points of the ground
}

void TerrainRoad::make( TerrainData& data ) const {
	const std::vector<DoubleVector3> line = curve( data );
	if ( line.size() < 2 )
		return;
	const double half = halfWidth( data.grid ), reach = half + shoulder;
	std::vector<double> nearest( data.heights.size(), std::numeric_limits<double>::max() ), heights( data.heights.size() );
	const auto range = [&]( double a, double b, int count ){
		return std::pair( std::max( int( std::ceil( ( std::min( a, b ) - reach ) / data.grid ) ), 0 ),
		                  std::min( int( std::floor( ( std::max( a, b ) + reach ) / data.grid ) ), count ) );
	};
	for ( std::size_t i = 0; i + 1 < line.size(); ++i ) {
		const DoubleVector3& a = line[i];
		const DoubleVector3 along = line[i + 1] - a;
		const double square = along[0] * along[0] + along[1] * along[1];
		const auto [left, right] = range( a[0], line[i + 1][0], data.columns );
		const auto [low, high] = range( a[1], line[i + 1][1], data.rows );
		for ( int y = low; y <= high; ++y )
			for ( int x = left; x <= right; ++x ) {
				const double dx = x * data.grid - a[0], dy = y * data.grid - a[1];
				const double t = square > 0 ? std::clamp( ( dx * along[0] + dy * along[1] ) / square, 0., 1. ) : 0;
				const double distance = std::hypot( dx - along[0] * t, dy - along[1] * t );
				const int point = y * ( data.columns + 1 ) + x;
				if ( distance < nearest[point] ) {
					nearest[point] = distance;
					heights[point] = a[2] + along[2] * t;
				}
			}
	}
	for ( std::size_t point = 0; point < nearest.size(); ++point ) {
		const double distance = nearest[point];
		if ( distance <= half ) {
			data.heights[point] = std::lround( heights[point] );
			if ( texture >= 0 )
				data.paint[point] = texture;
		}
		else if ( distance < reach ) {
			const double t = ( distance - half ) / shoulder, old = t * t * ( 3 - 2 * t );
			data.heights[point] = std::lround( heights[point] + ( data.heights[point] - heights[point] ) * old );
		}
		data.heights[point] = std::clamp( data.heights[point], -TerrainData::c_maxHeight, TerrainData::c_maxHeight );
	}
}
