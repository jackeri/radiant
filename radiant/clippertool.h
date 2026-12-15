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

#include "generic/vector.h"

class ClipperPoints
{
public:
	DoubleVector3 _points[3];
	std::size_t _count;
	ClipperPoints( const DoubleVector3& p0, const DoubleVector3& p1, const DoubleVector3& p2, std::size_t count ){
		_points[0] = p0;
		_points[1] = p1;
		_points[2] = p2;
		_count = count;
	}
	ClipperPoints() : _count( 0 ){
		_points[0] = _points[1] = _points[2] = DoubleVector3( 0, 0, 0 );
	}
	const DoubleVector3& operator[]( std::size_t i ) const {
		return _points[i];
	}
	DoubleVector3& operator[]( std::size_t i ){
		return _points[i];
	}
};


void Clipper_setPlanePoints( const ClipperPoints& points );
const ClipperPoints& Clipper_getPlanePoints();
void Clipper_Construct();
void Clipper_Destroy();
void Clipper_modeChanged( bool isClipper );
bool Clipper_get2pointsIn2d();
void ClipperModeQuick();
/// \param samePlace the pointer is where the press before was, in the same view
void Clipper_tryDoubleclick( bool samePlace );
void Clipper_tryDoubleclickedCut();
/// \brief True after a double click whose first click placed the first point: it is not on a point set before, so it does not cut.
/// The second click can have placed another one: snapped to the grid, the first can be away from the pointer.
bool Clipper_doubleclickedNewPoint();
/// \brief A double click on a brush face in 3D sets the plane to the face, on by default, and its preference;
/// without it such a click does what one on a point does.
void Clipper_constructMatchFace();
bool Clipper_matchesFaces();
