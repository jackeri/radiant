/*
   The map script of Wolfenstein: Enemy Territory.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

std::string lowercase( std::string_view text );

/// name { event parameters { action parameters ... } ... }
class MapScript
{
public:
	struct Action
	{
		std::string name; ///< lower case
		std::vector<std::string> parameters;
		int line;
	};
	struct Event
	{
		std::string name;       ///< lower case
		std::string parameters; ///< lower case: the name of a "trigger"
		std::vector<Action> actions;
	};
	typedef std::vector<Event> Block;

	/// Reads the whole \p text; stops at the first mistake, as the game does, and describes it in error().
	void parse( std::string_view text );
	const std::string& error() const {
		return m_error;
	}
	bool empty() const {
		return m_blocks.empty();
	}
	/// \returns what happens to the entities with the "scriptname" \p name, or null
	const Block* find( const std::string& name ) const;
	/// \returns true if a "spawn" event uses the entities with the "targetname" \p name by alertentity
	bool usesAtStart( const std::string& name ) const;
	static const Event* findEvent( const Block& block, std::string_view name, std::string_view parameters );
private:
	std::map<std::string, Block> m_blocks; ///< by name in lower case
	std::string m_error;
};
