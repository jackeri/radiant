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
#include "iarchive.h"
#include "ifilesystem.h"
#include "ifiletypes.h"
#include "iscenegraph.h"
#include "iselection.h"
#include "iundo.h"
#include "namespace.h"
#include "qerplugin.h"

#include "eclasslib.h"
#include "scenelib.h"
#include "os/path.h"
#include "os/file.h"
#include "stream/stringstream.h"

#include "camwindow.h"
#include "entity.h"
#include "mainframe.h"
#include "preferences.h"
#include "qe3.h"
#include "uidialogs.h"

#include <algorithm>
#include <set>

namespace
{
EntityKeyValues g_selectedKeyValues;
EntityKeyValues g_selectedDefaultKeyValues;
std::set<CopiedString> g_selectedMixedKeys;
SelectedSpawnflags g_selectedSpawnflags;

/// the selected entities and those of selected primitives, each once, in selection order
std::vector<Entity*> SelectedEntities(){
	class Collect : public SelectionSystem::Visitor
	{
		mutable std::set<Entity*> m_visited;
		std::vector<Entity*>& m_entities;
	public:
		Collect( std::vector<Entity*>& entities ) : m_entities( entities ){
		}
		void visit( scene::Instance& instance ) const override {
			Entity* entity = Node_getEntity( instance.path().top() );
			if ( entity == 0 && instance.path().size() != 1 ) {
				entity = Node_getEntity( instance.path().parent() );
			}
			if ( entity != 0 && m_visited.insert( entity ).second ) {
				m_entities.push_back( entity );
			}
		}
	};
	std::vector<Entity*> entities;
	GlobalSelectionSystem().foreachSelected( Collect( entities ) );
	return entities;
}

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

	g_selectedMixedKeys.clear();
	g_selectedSpawnflags = {};

	const std::vector<Entity*> entities = SelectedEntities();
	for ( Entity* entity : entities )
		Entity_GetKeyValues( *entity, g_selectedKeyValues, g_selectedDefaultKeyValues );

	for ( const auto& [ key, value ] : g_selectedKeyValues )
		if ( std::ranges::any_of( entities, [&]( const Entity* entity ){ return !string_equal( entity->getKeyValue( key.c_str() ), value.c_str() ); } ) )
			g_selectedMixedKeys.insert( key );

	if ( !entities.empty() ) {
		g_selectedSpawnflags.all = ~0;
		for ( const Entity* entity : entities ) {
			const int flags = atoi( entity->getKeyValue( "spawnflags" ) );
			g_selectedSpawnflags.all &= flags;
			g_selectedSpawnflags.any |= flags;
		}
	}
}

bool SelectedEntity_isMixed( const char* key ){
	return g_selectedMixedKeys.contains( key );
}

SelectedSpawnflags SelectedEntity_spawnflags(){
	return g_selectedSpawnflags;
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

void EntityInspector_setSpawnflag( int bit, bool set ){
	const auto command = StringStream<64>( "entitySetSpawnflag -bit ", bit, " -set ", set ? 1 : 0 );
	UndoableCommand undo( command );
	for ( Entity* entity : SelectedEntities() ) {
		const int flags = atoi( entity->getKeyValue( "spawnflags" ) );
		const int newFlags = set ? flags | ( 1 << bit ) : flags & ~( 1 << bit );
		if ( newFlags != flags )
			entity->setKeyValue( "spawnflags", newFlags != 0 ? StringStream<32>( newFlags ).c_str() : "" );
	}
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

namespace
{
/// "target", "target2"..., "killtarget"
bool key_isTarget( const char* key ){
	if ( string_equal( key, "killtarget" ) )
		return true;
	return string_equal_n( key, "target", 6 )
	    && std::all_of( key + 6, key + strlen( key ), []( unsigned char c ){ return isdigit( c ); } );
}
}

const char* EntityLinks_nameKey(){
	return g_pGameDescription->mGameType == "doom3" ? "name" : "targetname";
}

EntityLinks EntityLinks_collect(){
	class KeyVisitor : public Entity::Visitor
	{
		EntityLinks& m_links;
		const Entity& m_entity;
		const char* const m_nameKey = EntityLinks_nameKey();
	public:
		KeyVisitor( EntityLinks& links, const Entity& entity ) : m_links( links ), m_entity( entity ){
		}
		void visit( const char* key, const char* value ) override {
			if ( string_empty( value ) )
				return;
			if ( string_equal( key, m_nameKey ) || string_equal( key, "_targetname" ) ) { // q3map2: _targetname
				EntityLink& link = m_links[value];
				if ( link.named++ == 0 )
					link.classname = m_entity.getClassName();
			}
			else if ( key_isTarget( key ) ) {
				EntityLink& link = m_links[value];
				++link.targeting;
				if ( link.classname.empty() )
					link.classname = m_entity.getClassName();
			}
		}
	};
	class Walker : public scene::Graph::Walker
	{
		EntityLinks& m_links;
	public:
		Walker( EntityLinks& links ) : m_links( links ){
		}
		bool pre( const scene::Path& path, scene::Instance& instance ) const override {
			if ( const Entity* entity = Node_getEntity( path.top() ) ) {
				KeyVisitor visitor( m_links, *entity );
				entity->forEachKeyValue( visitor );
				return false;
			}
			return true;
		}
	};
	EntityLinks links;
	GlobalSceneGraph().traverse( Walker( links ) );
	return links;
}

void EntityInspector_setUniqueName( const char* key ){
	const std::vector<Entity*> entities = SelectedEntities();
	if ( entities.empty() )
		return;
	CopiedString name;
	const auto setName = [&name]( const char* unique ){ name = unique; };
	GlobalNamespace().makeUnique( StringStream<64>( entities.front()->getClassName(), "_1" ), makeCallback( setName ) );
	Scene_EntitySetKeyValue_Selected_Undoable( key, name.c_str() );
}

std::vector<CopiedString> GameFiles_list( const char* moduleType, const char* folder ){
	typedef std::set<CopiedString, StringLessNoCase> Names;
	class : public IFileTypeList
	{
	public:
		Names m_extensions;
		void addType( const char* moduleName, filetype_t type ) override {
			m_extensions.emplace( moduleName );
		}
	} types;
	GlobalFiletypes().getTypeList( moduleType, &types, true, false, false );

	class Visitor : public Archive::Visitor
	{
		const Names& m_extensions;
		const char* const m_folder;
	public:
		Names m_files;
		Visitor( const Names& extensions, const char* folder ) : m_extensions( extensions ), m_folder( folder ){
		}
		void visit( const char* name ) override {
			if ( m_extensions.contains( path_get_extension( name ) ) )
				m_files.emplace( name );
		}
		void addArchive( const char* archiveName ){
			if ( Archive* archive = GlobalFileSystem().getArchive( archiveName, false ) )
				archive->forEachFile( Archive::VisitorFunc( *this, Archive::eFiles, 99 ), m_folder );
		}
	} visitor( types.m_extensions, folder );
	GlobalFileSystem().forEachArchive( MemberCaller<Visitor, void(const char*), &Visitor::addArchive>( visitor ), false, false );
	return { visitor.m_files.begin(), visitor.m_files.end() };
}

EntityAttributeKind EntityAttribute_kind( const char* type, const ListAttributeType** listType ){
	static const std::map<CopiedString, EntityAttributeKind> kinds = {
		{ "string", EntityAttributeKind::string },
		{ "array", EntityAttributeKind::string },
		{ "integer", EntityAttributeKind::integer },
		{ "integer2", EntityAttributeKind::string },
		{ "integer3", EntityAttributeKind::string },
		{ "boolean", EntityAttributeKind::boolean },
		{ "real", EntityAttributeKind::real },
		{ "angle", EntityAttributeKind::angle },
		{ "direction", EntityAttributeKind::direction },
		{ "vector3", EntityAttributeKind::vector3 },
		{ "real3", EntityAttributeKind::vector3 },
		{ "angles", EntityAttributeKind::angles },
		{ "color", EntityAttributeKind::color },
		{ "target", EntityAttributeKind::target },
		{ "targetname", EntityAttributeKind::targetname },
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

EntityAttributeKind EntityKey_kind( const char* key ){
	if ( key_isTarget( key ) )
		return EntityAttributeKind::target;
	if ( string_equal( key, EntityLinks_nameKey() ) || string_equal( key, "_targetname" ) )
		return EntityAttributeKind::targetname;
	static const std::map<CopiedString, EntityAttributeKind> kinds = {
		{ "_color", EntityAttributeKind::color },
		{ "color", EntityAttributeKind::color },
		{ "model", EntityAttributeKind::model },
		{ "model2", EntityAttributeKind::model },
		{ "noise", EntityAttributeKind::sound },
		{ "angle", EntityAttributeKind::angle },
		{ "angles", EntityAttributeKind::angles },
	};
	if ( auto i = kinds.find( key ); i != kinds.end() )
		return i->second;
	return EntityAttributeKind::string;
}
