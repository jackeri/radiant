/*
   Looks for mistakes in the spawns of the teams. What the game does (g_team.c, g_client.c):
   - A player starts at an active point of the team, the nearest to the chosen team_WOLF_objective. If there is an
     active point but no objective, the game stops.
   - If the team has no active point, all its players start at the first of them.
   - If it has none at all, they start at an info_player_deathmatch or info_player_start. Without one the game stops.

   A map with such a start and nothing for teams is fine for trying it out, so it is not reported.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "spawncheck.h"

#include "ientity.h"
#include "iscenegraph.h"
#include "scenelib.h"
#include "string/string.h"

#include <cstdlib>
#include <iterator>

namespace
{
constexpr int c_startActive = 2; ///< spawnflag

struct Team
{
	const char* name;
	const char* classname;
	scene::Instance* first = nullptr; ///< of its points
	bool active = false;              ///< at least one at the start
};

class SpawnWalker : public scene::Graph::Walker
{
public:
	const MapScript& m_script;
	mutable Team m_teams[2] = { { "Axis", "team_CTF_redspawn" }, { "Allies", "team_CTF_bluespawn" } };
	mutable scene::Instance* m_objective = nullptr;
	mutable bool m_otherStart = false;

	SpawnWalker( const MapScript& script ) : m_script( script ){
	}
	bool pre( const scene::Path& path, scene::Instance& instance ) const override {
		if ( path.size() < 2 )
			return true;
		const Entity* entity = Node_getEntity( path.top() );
		if ( entity == nullptr )
			return false;
		const char* classname = entity->getClassName();
		for ( Team& team : m_teams )
			if ( string_equal( classname, team.classname ) ) {
				if ( team.first == nullptr )
					team.first = &instance;
				team.active |= ( std::atoi( entity->getKeyValue( "spawnflags" ) ) & c_startActive ) != 0
				            || m_script.usesAtStart( entity->getKeyValue( "targetname" ) );
			}
		if ( m_objective == nullptr && string_equal( classname, "team_WOLF_objective" ) )
			m_objective = &instance;
		m_otherStart |= string_equal( classname, "info_player_deathmatch" ) || string_equal( classname, "info_player_start" );
		return false;
	}
};
}

const char* SpawnCheck::title() const {
	return "Spawns of the teams";
}

const char* SpawnCheck::help() const {
	return "Each team needs points to start at, some of them with STARTACTIVE, and the map a team_WOLF_objective. "
	       "Otherwise the game stops, or all players start at the same point.";
}

void SpawnCheck::find( const Add& add ){
	SpawnWalker map( m_script );
	GlobalSceneGraph().traverse( map );

	for ( std::size_t i = 0; i < std::size( map.m_teams ); ++i ) {
		const Team& team = map.m_teams[i];
		const Team& other = map.m_teams[1 - i];
		const std::string name = team.name;
		if ( team.first != nullptr ) {
			if ( !team.active )
				add( *team.first, "no point of the " + name + " is active at the start, so all of them start here. Set STARTACTIVE" );
		}
		else if ( scene::Instance* at = other.first != nullptr ? other.first : map.m_objective ) {
			add( *at, "there is no " + std::string( team.classname ) + " for the " + name + ( map.m_otherStart
			     ? ", so they start at an info_player_deathmatch" : ". The game stops when one of them joins" ) );
		}
	}
	scene::Instance* point = map.m_teams[0].first != nullptr ? map.m_teams[0].first : map.m_teams[1].first;
	if ( map.m_objective == nullptr && point != nullptr )
		add( *point, "there is no team_WOLF_objective. The game stops when a player joins" );
}
