/*
   The entity inspector without its UI: the key values of the selected entities and the undoable edits of
   them, shared by the Qt and ImGui inspectors.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "math/vector.h"
#include "string/string.h"
#include <map>

class ListAttributeType;

typedef std::map<CopiedString, CopiedString> EntityKeyValues;

/// Reads the key values of the selected entities again (the first entity's value of a key wins) and the
/// default values of their classes.
void SelectedEntity_updateKeyValues();
const EntityKeyValues& SelectedEntity_keyValues();
/// The value of the selected entities, else their class's default, else "".
const char* SelectedEntity_getValueForKey( const char* key );

void Scene_EntitySetKeyValue_Selected_Undoable( const char* key, const char* value );
/// Sets a key of the selection: "classname" changes the class; an empty key does nothing, an empty value
/// deletes the key.
void EntityInspector_setKeyValue( const char* key, const char* value );
/// Deletes a key of the selection, except "classname".
void EntityInspector_deleteKey( const char* key );
/// Deletes all keys of the selection except "classname" and "origin".
void EntityInspector_clearAllKeyValues();
void EntityInspector_setSpawnflags( int flags );

inline double angle_normalised( double angle ){
	return float_mod( angle, 360.0 );
}
/// The camera's angles as entity angles (pitch is inverted except for quake).
Vector3 EntityInspector_cameraAngles();
/// Asks for a sound file; returns it relative to the game file system, or null if cancelled.
const char* EntityInspector_browseSound( const char* filepath );

/// The editor of an entity class attribute, by its type.
enum class EntityAttributeKind
{
	none, ///< no editor
	string, boolean, angle, direction, vector3, angles, color, sound, shader, texture, model, list,
};
/// \p listType is set for EntityAttributeKind::list.
EntityAttributeKind EntityAttribute_kind( const char* type, const ListAttributeType** listType );
