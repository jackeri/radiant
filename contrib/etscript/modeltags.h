/*
   The tags of MD3 and MDC models: named places on a model where other things are attached.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "math/matrix.h"

#include <map>
#include <string>

/// the rotation for the angles pitch, yaw and roll, as the game calculates it
Matrix4 rotationForAngles( const Vector3& angles );

class ModelTags
{
	typedef std::map<std::string, Matrix4> Tags; ///< by name in lower case: the place in the model in its first frame
	std::map<std::string, Tags> m_models;
	const Tags& load( const std::string& model );
public:
	/// \returns the place of \p tag in the model file \p model, or null
	const Matrix4* find( const std::string& model, const std::string& tag );
	void clear(){
		m_models.clear();
	}
};
