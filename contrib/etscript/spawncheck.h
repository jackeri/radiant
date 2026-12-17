/*
   Looks for mistakes in the spawns of the teams.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "mapscript.h"

#include "qerplugin.h"

class SpawnCheck final : public MapCheck
{
	const MapScript& m_script;
public:
	SpawnCheck( const MapScript& script ) : m_script( script ){
	}
	const char* title() const override;
	const char* help() const override;
	void find( const Add& add ) override;
};
