/*
   Copyright (C) 2001-2006, William Joseph.
   All Rights Reserved.

   This file is part of GtkRadiant.

   GtkRadiant is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.

   GtkRadiant is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with GtkRadiant; if not, write to the Free Software
   Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 */

#pragma once

#include "selection_.h"
#include "grid.h"
#include "brush.h"

/// Also snap dragged faces to where their corners meet the grid, not only the distance. SelectionSystem_constructFaceCornerSnap
inline bool g_snapFaceCorners = false;

/// \brief Where the corners of the dragged brush faces meet the grid.
/// The distance alone keeps a face that is off the grid off it.
class FaceCornerSnap
{
	struct Corner
	{
		DoubleVector3 point;
		DoubleVector3 rate; ///< movement of the corner per unit the face is dragged along the axis
		DoubleVector3 normal; ///< of the face
	};
	std::array<std::vector<Corner>, 3> m_corners; ///< by the main axis of the face's normal

	static bool onGrid( double value, double grid ){
		return std::fabs( value - float_snapped( value, grid ) ) < 0.005;
	}
	void gather( const Brush& brush, const Face& face ){
		const Plane3& plane = face.plane3_();
		const std::size_t axis = vector3_max_abs_component_index( plane.normal() );
		const Winding& winding = face.getWinding();
		for ( std::size_t i = 0; i < winding.numpoints; ++i ) {
			const std::size_t adjacent[2] = { winding[( i + winding.numpoints - 1 ) % winding.numpoints].adjacent, winding[i].adjacent };
			if ( adjacent[0] == c_brush_maxFaces || adjacent[1] == c_brush_maxFaces )
				continue;
			const DoubleVector3 point = winding[i].vertex;
			const Face& face0 = **std::next( brush.begin(), adjacent[0] );
			const Face& face1 = **std::next( brush.begin(), adjacent[1] );
			// where more faces meet, the corner splits when the face moves
			if ( std::any_of( brush.begin(), brush.end(), [&]( const auto& other ){
				return &*other != &face && &*other != &face0 && &*other != &face1 && other->contributes()
				    && std::fabs( vector3_dot( other->plane3_().normal(), point ) - other->plane3_().dist() ) < 0.01;
			} ) )
				continue;
			// the corner slides along the edge between the two faces next to it
			const DoubleVector3 edge = vector3_cross( face0.plane3_().normal(), face1.plane3_().normal() );
			const double slide = vector3_dot( plane.normal(), edge );
			if ( std::fabs( slide ) < 0.01 )
				continue;
			m_corners[axis].push_back( { point, edge * ( plane.normal()[axis] / slide ), plane.normal() } );
		}
	}
public:
	void clear(){
		for ( auto& corners : m_corners )
			corners.clear();
	}
	/// \brief Reads the selected faces: call before they are moved.
	void gatherSelected(){
		clear();
		if ( !g_snapFaceCorners || g_SelectedFaceInstances.empty() )
			return;
		const auto gatherBrush = [this]( BrushInstance& instance ){
			Brush_ForEachFaceInstance( instance, [this, &instance]( FaceInstance& face ){
				if ( face.isSelected() )
					gather( instance.getBrush(), face.getFace() );
			} );
		};
		Scene_forEachVisibleSelectedBrush( gatherBrush );
	}
	/// \brief Returns \p translation with each axis snapped to the nearest of: a multiple of the grid size, a corner
	/// with every coordinate that changes on the grid.
	Vector3 snapped( const Vector3& translation ) const {
		return Vector3( snapped( translation, 0 ), snapped( translation, 1 ), snapped( translation, 2 ) );
	}
private:
	float snapped( const Vector3& translation, std::size_t axis ) const {
		const double move = translation[axis];
		const double grid = GetSnapGridSize();
		if ( grid == 0 )
			return move;
		double best = float_snapped( move, grid );
		for ( const Corner& corner : m_corners[axis] ) {
			// a sloped face also moved by another axis: the corner is elsewhere
			bool alone = true;
			for ( std::size_t i = 0; i < 3; ++i )
				alone &= i == axis || std::fabs( corner.normal[i] * translation[i] ) < 1e-3;
			if ( !alone )
				continue;
			// the slowest coordinate has the fewest stops; the others must be on the grid there too
			std::size_t slow = 3;
			for ( std::size_t i = 0; i < 3; ++i )
				if ( std::fabs( corner.rate[i] ) > 1e-4 && ( slow == 3 || std::fabs( corner.rate[i] ) < std::fabs( corner.rate[slow] ) ) )
					slow = i;
			if ( slow == 3 )
				continue;
			const double reach = std::fabs( best - move ) * std::fabs( corner.rate[slow] );
			const double at = corner.point[slow] + corner.rate[slow] * move;
			for ( double line = std::ceil( ( at - reach ) / grid ) * grid; line <= at + reach; line += grid ) {
				const double stop = ( line - corner.point[slow] ) / corner.rate[slow];
				const DoubleVector3 point = corner.point + corner.rate * stop;
				bool all = true;
				for ( std::size_t i = 0; i < 3; ++i )
					all &= std::fabs( corner.rate[i] ) <= 1e-4 || onGrid( point[i], grid );
				if ( all && std::fabs( stop - move ) < std::fabs( best - move ) )
					best = stop;
			}
		}
		return best;
	}
};
