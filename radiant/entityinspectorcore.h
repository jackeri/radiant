/*
   The entity inspector without its UI: the key values of the selected entities and the undoable edits of
   them, shared by the Qt and ImGui inspectors.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "math/vector.h"
#include "string/string.h"
#include <map>
#include <vector>

class ListAttributeType;

typedef std::map<CopiedString, CopiedString> EntityKeyValues;

/// Reads the key values of the selected entities again (the first entity's value of a key wins) and the
/// default values of their classes.
void SelectedEntity_updateKeyValues();
const EntityKeyValues& SelectedEntity_keyValues();
/// The value of the selected entities, else their class's default, else "".
const char* SelectedEntity_getValueForKey( const char* key );
/// The selected entities have different values of the key (or only some of them have it).
bool SelectedEntity_isMixed( const char* key );
/// Spawnflags set in all and in any of the selected entities.
struct SelectedSpawnflags
{
	int all = 0;
	int any = 0;
};
SelectedSpawnflags SelectedEntity_spawnflags();

void Scene_EntitySetKeyValue_Selected_Undoable( const char* key, const char* value );
/// Sets a key of the selection: "classname" changes the class; an empty key does nothing, an empty value
/// deletes the key.
void EntityInspector_setKeyValue( const char* key, const char* value );
/// Deletes a key of the selection, except "classname".
void EntityInspector_deleteKey( const char* key );
/// Deletes all keys of the selection except "classname" and "origin".
void EntityInspector_clearAllKeyValues();
void EntityInspector_setSpawnflags( int flags );
/// Sets or clears one spawnflag in each selected entity; their other flags are kept.
void EntityInspector_setSpawnflag( int bit, bool set );

inline double angle_normalised( double angle ){
	return float_mod( angle, 360.0 );
}
/// The camera's angles as entity angles (pitch is inverted except for quake).
Vector3 EntityInspector_cameraAngles();
/// Asks for a sound file; returns it relative to the game file system, or null if cancelled.
const char* EntityInspector_browseSound( const char* filepath );

/// A name entities of the map have (targetname) or target.
struct EntityLink
{
	CopiedString classname; ///< class of the first entity named so, else of the first targeting it
	int named = 0;          ///< entities with this name
	int targeting = 0;      ///< target keys with this name
};
typedef std::map<CopiedString, EntityLink> EntityLinks;
/// The names of all entities of the map.
EntityLinks EntityLinks_collect();
/// The key holding an entity's name: "targetname", "name" in Doom 3.
const char* EntityLinks_nameKey();
/// "target", "target2"..., "killtarget"
bool EntityLinks_isTargetKey( const char* key );
/// Gives the selection a targetname no entity has, made from its class.
void EntityInspector_setUniqueName( const char* key );

/// The files of the game (its folders and paks) under \p folder ("models/") of the types registered for
/// \p moduleType ("model", "sound"), sorted, without duplicates.
std::vector<CopiedString> GameFiles_list( const char* moduleType, const char* folder );

/// The editor of an entity class attribute, by its type.
enum class EntityAttributeKind
{
	none, ///< no editor
	string, integer, real, boolean, angle, direction, vector3, angles, color, target, targetname, sound, shader, texture, model, list,
};
/// \p listType is set for EntityAttributeKind::list.
EntityAttributeKind EntityAttribute_kind( const char* type, const ListAttributeType** listType );
/// The editor of a key the entity class does not describe, by its name.
EntityAttributeKind EntityKey_kind( const char* key );
