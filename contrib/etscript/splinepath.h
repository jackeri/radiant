/*
   The ways that "followspline" drives: info_train_spline_main and info_train_spline_control.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "math/vector.h"

#include <map>
#include <string>
#include <vector>

/// A way from point to point. Each piece is a Bezier curve with its control points, or a straight line.
class SplinePaths
{
public:
	struct Piece
	{
		std::vector<Vector3> points; ///< the point, its control points, the next point
		std::string target;
		const Piece* next = nullptr;
		const Piece* previous = nullptr;
		float length = 0;
	};
	struct Place
	{
		Vector3 origin;
		Vector3 angles; ///< pitch, yaw, roll 0
	};

	void clear(){
		m_pieces.clear();
	}
	/// names in lower case; the first of two with the same name counts
	void add( const std::string& name, const std::string& target, const Vector3& origin, const std::vector<Vector3>& controls );
	void connect();
	/// \returns null if there is no such point, or it has no next one
	const Piece* find( const std::string& name ) const;
	/// \param part 0 is the start of the piece, 1 its end
	/// \param ahead looks in the direction of the place on the way that is this far ahead; 0: along the way
	static Place place( const Piece& piece, float part, float ahead );
private:
	std::map<std::string, Piece> m_pieces;
};
