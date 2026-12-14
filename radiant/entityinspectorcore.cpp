/*
   Copyright (C) 1999-2006 Id Software, Inc. and contributors.
   For a list of contributors, see the accompanying CONTRIBUTORS file.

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

// The entity inspector without its UI (from entityinspector.cpp).

#include "entityinspectorcore.h"

#include "ientity.h"
#include "ieclass.h"
#include "ifilesystem.h"
#include "iscenegraph.h"
#include "iselection.h"
#include "iundo.h"
#include "qerplugin.h"

#include "eclasslib.h"
#include "scenelib.h"
#include "os/path.h"
#include "os/file.h"
#include "stream/stringstream.h"

#include "camwindow.h"
#include "entity.h"
#include "mainframe.h"
#include "qe3.h"
#include "uidialogs.h"

#include <set>

namespace
{
EntityKeyValues g_selectedKeyValues;
EntityKeyValues g_selectedDefaultKeyValues;

void Entity_GetKeyValues( const Entity& entity, EntityKeyValues& keyvalues, EntityKeyValues& defaultValues ){
	class GetKeyValueVisitor : public Entity::Visitor
	{
		EntityKeyValues& m_keyvalues;
	public:
		GetKeyValueVisitor( EntityKeyValues& keyvalues ) : m_keyvalues( keyvalues ){
		}
		void visit( const char* key, const char* value ) override {
			m_keyvalues.insert( EntityKeyValues::value_type( CopiedString( key ), CopiedString( value ) ) );
		}
	} visitor( keyvalues );
	entity.forEachKeyValue( visitor );

	for ( const auto& [ key, value ] : entity.getEntityClass().m_attributes )
		defaultValues.insert( EntityKeyValues::value_type( key, value.m_value ) );
}
}

void SelectedEntity_updateKeyValues(){
	g_selectedKeyValues.clear();
	g_selectedDefaultKeyValues.clear();

	class EntityGetKeyValues : public SelectionSystem::Visitor
	{
		mutable std::set<Entity*> m_visited;
	public:
		void visit( scene::Instance& instance ) const override {
			Entity* entity = Node_getEntity( instance.path().top() );
			if ( entity == 0 && instance.path().size() != 1 ) {
				entity = Node_getEntity( instance.path().parent() );
			}
			if ( entity != 0 && m_visited.insert( entity ).second ) {
				Entity_GetKeyValues( *entity, g_selectedKeyValues, g_selectedDefaultKeyValues );
			}
		}
	} visitor;
	GlobalSelectionSystem().foreachSelected( visitor );
}

const EntityKeyValues& SelectedEntity_keyValues(){
	return g_selectedKeyValues;
}

const char* SelectedEntity_getValueForKey( const char* key ){
	if ( auto i = g_selectedKeyValues.find( key ); i != g_selectedKeyValues.end() )
		return i->second.c_str();
	if ( auto i = g_selectedDefaultKeyValues.find( key ); i != g_selectedDefaultKeyValues.end() )
		return i->second.c_str();
	return "";
}

void Scene_EntitySetKeyValue_Selected_Undoable( const char* key, const char* value ){
	const auto command = StringStream( "entitySetKeyValue -key ", Quoted( key ), " -value ", Quoted( value ) );
	UndoableCommand undo( command );
	Scene_EntitySetKeyValue_Selected( key, value );
}

void EntityInspector_setKeyValue( const char* key, const char* value ){
	// TTimo: if you change the classname to worldspawn you won't merge back in the structural brushes but create a parasite entity

	// avoid empty key name; empty value is okay: deletes key
	if ( string_empty( key ) )
		return;

	if ( string_equal( key, "classname" ) )
		Scene_EntitySetClassname_Selected( value );
	else
		Scene_EntitySetKeyValue_Selected_Undoable( key, value );
}

void EntityInspector_deleteKey( const char* key ){
	if ( !string_equal( key, "classname" ) ) {
		const auto command = StringStream<64>( "entityDeleteKey -key ", key );
		UndoableCommand undo( command );
		Scene_EntitySetKeyValue_Selected( key, "" );
	}
}

void EntityInspector_clearAllKeyValues(){
	UndoableCommand undo( "entityClear" );

	// remove all keys except classname and origin
	const EntityKeyValues keyValues = g_selectedKeyValues; // setting keys updates the list
	for ( const auto& [ key, value ] : keyValues )
	{
		if ( !string_equal( key.c_str(), "classname" ) && !string_equal( key.c_str(), "origin" ) ) {
			Scene_EntitySetKeyValue_Selected( key.c_str(), "" );
		}
	}
}

void EntityInspector_setSpawnflags( int flags ){
	char value[32] = {};
	if ( flags != 0 )
		sprintf( value, "%i", flags );

	const auto command = StringStream<64>( "entitySetSpawnflags -flags ", flags );
	UndoableCommand undo( command );
	Scene_EntitySetKeyValue_Selected( "spawnflags", value );
}

Vector3 EntityInspector_cameraAngles(){
	Vector3 angles( Camera_getAngles( *g_pParentWnd->GetCamWnd() ) );
	if ( !string_equal( GlobalRadiant().getRequiredGameDescriptionKeyValue( "entities" ), "quake" ) ) /* stupid quake bug */
		angles[0] = -angles[0];
	return angles;
}

const char* EntityInspector_browseSound( const char* filepath ){
	StringOutputStream buffer( 256 );

	if ( !string_empty( filepath ) ) {
		const char* root = GlobalFileSystem().findFile( filepath );
		if ( !string_empty( root ) && file_is_directory( root ) )
			buffer << root << filepath;
	}
	if ( buffer.empty() ) {
		buffer << g_qeglobals.m_userGamePath << "sound/";

		if ( !file_readable( buffer ) ) {
			// just go to fsmain
			buffer( g_qeglobals.m_userGamePath );
		}
	}

	const char* filename = ui_fileDialog( true, "Open Sound File", buffer, "sound" );
	if ( filename != 0 ) {
		const char* relative = path_make_relative( filename, GlobalFileSystem().findRoot( filename ) );
		if ( relative == filename ) {
			globalWarningStream() << "WARNING: could not extract the relative path, using full path instead\n";
		}
		return relative;
	}
	return filename;
}

EntityAttributeKind EntityAttribute_kind( const char* type, const ListAttributeType** listType ){
	static const std::map<CopiedString, EntityAttributeKind> kinds = {
		{ "string", EntityAttributeKind::string },
		{ "array", EntityAttributeKind::string },
		{ "integer", EntityAttributeKind::string },
		{ "boolean", EntityAttributeKind::boolean },
		{ "real", EntityAttributeKind::string },
		{ "angle", EntityAttributeKind::angle },
		{ "direction", EntityAttributeKind::direction },
		{ "vector3", EntityAttributeKind::vector3 },
		{ "real3", EntityAttributeKind::vector3 },
		{ "angles", EntityAttributeKind::angles },
		{ "color", EntityAttributeKind::color },
		{ "target", EntityAttributeKind::string },
		{ "targetname", EntityAttributeKind::string },
		{ "sound", EntityAttributeKind::sound },
		{ "shader", EntityAttributeKind::shader },
		{ "texture", EntityAttributeKind::texture },
		{ "model", EntityAttributeKind::model },
		{ "skin", EntityAttributeKind::string },
	};
	if ( auto i = kinds.find( type ); i != kinds.end() )
		return i->second;
	if ( ( *listType = GlobalEntityClassManager().findListType( type ) ) != nullptr )
		return EntityAttributeKind::list;
	return EntityAttributeKind::none;
}
