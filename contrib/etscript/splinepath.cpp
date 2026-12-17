/*
   The ways that "followspline" drives: info_train_spline_main and info_train_spline_control.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "splinepath.h"

#include "math/pi.h"

#include <cmath>

namespace
{
struct PointOnCurve
{
	Vector3 origin;
	Vector3 tangent;
};

PointOnCurve pointOnCurve( std::vector<Vector3> points, float part ){
	for ( std::size_t count = points.size(); count > 2; --count )
		for ( std::size_t i = 0; i + 1 < count; ++i )
			points[i] += ( points[i + 1] - points[i] ) * part;
	const Vector3 tangent = points[1] - points[0];
	return { points[0] + tangent * part, tangent };
}

Vector3 anglesForDirection( const Vector3& direction ){
	if ( direction[0] == 0 && direction[1] == 0 )
		return Vector3( direction[2] > 0 ? -90 : direction[2] < 0 ? 90 : 0, 0, 0 );
	return Vector3( -radians_to_degrees( std::atan2( direction[2], std::hypot( direction[0], direction[1] ) ) ),
	                radians_to_degrees( std::atan2( direction[1], direction[0] ) ), 0 );
}
}

void SplinePaths::add( const std::string& name, const std::string& target, const Vector3& origin, const std::vector<Vector3>& controls ){
	Piece piece;
	piece.target = target;
	piece.points.push_back( origin );
	piece.points.insert( piece.points.end(), controls.begin(), controls.end() );
	m_pieces.try_emplace( name, std::move( piece ) );
}

void SplinePaths::connect(){
	std::map<std::string, Vector3> origins; // before the pieces get their ends
	for ( const auto& [name, piece] : m_pieces )
		origins.emplace( name, piece.points.front() );
	for ( auto& [name, piece] : m_pieces ) {
		const auto next = m_pieces.find( piece.target );
		if ( next == m_pieces.end() )
			continue;
		piece.next = &next->second;
		next->second.previous = &piece;
		piece.points.push_back( origins.at( piece.target ) );

		constexpr int steps = 100;
		Vector3 last = piece.points.front();
		for ( int i = 1; i <= steps; ++i ) {
			const Vector3 point = pointOnCurve( piece.points, static_cast<float>( i ) / steps ).origin;
			piece.length += vector3_length( point - last );
			last = point;
		}
	}
}

const SplinePaths::Piece* SplinePaths::find( const std::string& name ) const {
	const auto found = m_pieces.find( name );
	return found != m_pieces.end() && found->second.next != nullptr ? &found->second : nullptr;
}

SplinePaths::Place SplinePaths::place( const Piece& piece, float part, float ahead ){
	const PointOnCurve here = pointOnCurve( piece.points, part );
	Vector3 direction = here.tangent;
	if ( ahead != 0 && piece.length > 0 ) {
		// the place that is so far along the way may be on another piece
		const Piece* other = &piece;
		float distance = part * piece.length + ahead;
		for ( int i = 0; other != nullptr && i < 1000; ++i ) { // a way can be a circle
			if ( other->length <= 0 ) {
				other = nullptr;
			}
			else if ( distance > other->length ) {
				distance -= other->length;
				other = other->next != nullptr && other->next->next != nullptr ? other->next : nullptr;
			}
			else if ( distance < 0 ) {
				other = other->previous;
				if ( other != nullptr )
					distance += other->length;
			}
			else {
				const Vector3 there = pointOnCurve( other->points, distance / other->length ).origin;
				direction = ahead > 0 ? there - here.origin : here.origin - there;
				break;
			}
		}
	}
	return { here.origin, anglesForDirection( direction ) };
}
