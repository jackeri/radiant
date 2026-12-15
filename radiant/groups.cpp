#include "groups.h"

#include "commands.h"
#include "entity.h"
#include "map.h"
#include "select.h"

#include "eclasslib.h"
#include "ientity.h"
#include "igl.h"
#include "instancelib.h"
#include "iselection.h"
#include "iundo.h"
#include "signal/isignal.h"
#include "stream/stringstream.h"
#include "uiutil/idledraw.h"

#include <algorithm>
#include <charconv>
#include <optional>
#include <set>

namespace
{
constexpr const char c_type[] = "_tb_type";
constexpr const char c_typeGroup[] = "_tb_group";
constexpr const char c_id[] = "_tb_id";
constexpr const char c_name[] = "_tb_name";
constexpr const char c_parent[] = "_tb_group"; ///< the key of what is in a group

bool g_enabled = false;
std::optional<NodeSmartReference> g_open;

/// between the start and the end of an undoable command
bool g_undoActive = false;
std::vector<NodeSmartReference> g_inserted; ///< in this command, while a group is open

const char* keyValue( scene::Node& node, const char* key ){
	const Entity* entity = Node_getEntity( node );
	return entity != nullptr ? entity->getKeyValue( key ) : "";
}

int toId( const char* text ){
	int id = 0;
	std::from_chars( text, text + std::strlen( text ), id );
	return id;
}

template<typename Functor>
void forEachChild( scene::Node& parent, const Functor& functor ){
	class Children : public scene::Traversable::Walker
	{
		const Functor& m_functor;
	public:
		Children( const Functor& functor ) : m_functor( functor ){
		}
		bool pre( scene::Node& node ) const override {
			m_functor( node );
			return false;
		}
	};
	if ( scene::Traversable* traversable = Node_getTraversable( parent ) )
		traversable->traverse( Children( functor ) );
}

template<typename Functor>
void forEachEntity( const Functor& functor ){
	if ( Map_Valid( g_map ) )
		forEachChild( GlobalSceneGraph().root(), functor );
}

std::vector<scene::Node*> children( scene::Node& node ){
	std::vector<scene::Node*> nodes;
	forEachChild( node, [&]( scene::Node& child ){ nodes.push_back( &child ); } );
	return nodes;
}

bool inScene( const scene::Node& entity ){
	bool found = false;
	forEachEntity( [&]( scene::Node& node ){ found |= &node == &entity; } );
	return found;
}

void setSelected( scene::Node& node, bool selected ){
	class Select : public scene::Instantiable::Visitor
	{
		const bool m_selected;
	public:
		Select( bool selected ) : m_selected( selected ){
		}
		void visit( scene::Instance& instance ) const override {
			Instance_setSelected( instance, m_selected );
		}
	};
	if ( scene::Instantiable* instantiable = Node_getInstantiable( node ) )
		instantiable->forEachInstance( Select( selected ) );
}

bool isSelected( scene::Node& node ){
	class Selected : public scene::Instantiable::Visitor
	{
	public:
		mutable bool m_selected = false;
		void visit( scene::Instance& instance ) const override {
			m_selected |= Instance_isSelected( instance );
		}
	} selected;
	if ( scene::Instantiable* instantiable = Node_getInstantiable( node ) )
		instantiable->forEachInstance( selected );
	return selected.m_selected;
}

/// keeps the selection
void movePrimitive( scene::Node& primitive, scene::Node& from, scene::Node& to ){
	const bool selected = isSelected( primitive );
	NodeSmartReference node( primitive );
	Node_getTraversable( from )->erase( node );
	Node_getTraversable( to )->insert( node );
	if ( selected )
		setSelected( node, true );
}

void setParent( scene::Node& entity, const scene::Node* group ){
	Node_getEntity( entity )->setKeyValue( c_parent, group != nullptr ? keyValue( const_cast<scene::Node&>( *group ), c_id ) : "" );
}

/// an entity, or a group with all that is in it, or a brush or patch
void selectWhole( GroupIndex& index, scene::Node& node ){
	if ( Node_isGroup( node ) ) {
		for ( Selectable* selectable : index.members( node ) )
			selectable->setSelected( true );
		return;
	}
	setSelected( node, true );
	for ( scene::Node* child : children( node ) )
		if ( Node_isPrimitive( *child ) )
			setSelected( *child, true );
}

/// the objects the selection is made of: primitives of the world or the open group, other entities, closed groups
struct SelectedObjects
{
	std::vector<scene::Node*> entities; ///< closed groups too
	std::vector<std::pair<scene::Node*, scene::Node*>> primitives; ///< and the entity they are in

	SelectedObjects( GroupIndex& index ){
		const scene::Node* open = Groups_getOpen();
		std::set<scene::Node*> seen;
		std::vector<std::pair<scene::Node*, scene::Node*>> selected;
		class Gather : public SelectionSystem::Visitor
		{
			std::vector<std::pair<scene::Node*, scene::Node*>>& m_selected;
		public:
			Gather( std::vector<std::pair<scene::Node*, scene::Node*>>& selected ) : m_selected( selected ){
			}
			void visit( scene::Instance& instance ) const override {
				const scene::Path& path = instance.path();
				if ( path.size() > 1 )
					m_selected.push_back( { path.top().get_pointer(), path[1].get_pointer() } );
			}
		};
		GlobalSelectionSystem().foreachSelected( Gather( selected ) );
		for ( const auto& [node, entity] : selected ) {
			if ( index.locked( *entity ) )
				continue;
			if ( scene::Node* group = index.closed( *entity ) ) {
				if ( seen.insert( group ).second )
					entities.push_back( group );
			}
			else if ( entity == open || string_equal( keyValue( *entity, "classname" ), "worldspawn" ) ) {
				if ( node != entity && Node_isPrimitive( *node ) )
					primitives.push_back( { node, entity } );
			}
			else if ( seen.insert( entity ).second ) {
				entities.push_back( entity );
			}
		}
	}
};

void setOpen( scene::Node* group ){
	if ( group != nullptr )
		g_open.emplace( *group );
	else
		g_open.reset();
	SceneChangeNotify();
}

/// A command can select what cannot be picked with the mouse: an object outside of the open group
/// is deselected, but closes the group if nothing in it is selected, as a click in the entity list.
void checkSelection(){
	if ( !g_open || g_undoActive ) // new objects move into the group when the command ends
		return;
	if ( !Map_Valid( g_map ) || !inScene( *g_open ) ) // undone
		return setOpen( nullptr );

	class Outside : public SelectionSystem::Visitor
	{
		GroupIndex& m_index;
	public:
		mutable std::vector<scene::Instance*> m_outside;
		mutable bool m_inside = false;
		Outside( GroupIndex& index ) : m_index( index ){
		}
		void visit( scene::Instance& instance ) const override {
			if ( m_index.locked( instance.path() ) )
				m_outside.push_back( &instance );
			else
				m_inside = true;
		}
	};
	GroupIndex index;
	const Outside outside( index );
	GlobalSelectionSystem().foreachSelected( outside );
	if ( outside.m_outside.empty() )
		return;
	if ( outside.m_inside )
		for ( scene::Instance* instance : outside.m_outside )
			Instance_setSelected( *instance, false );
	else
		setOpen( nullptr );
}

IdleDraw g_idleCheck{ FreeCaller<void(), checkSelection>() };

void selectionChanged( const Selectable& ){
	if ( g_open )
		g_idleCheck.queueDraw();
}

void mapValidChanged(){
	if ( !Map_Valid( g_map ) ) {
		g_open.reset();
		g_inserted.clear();
	}
}

/// objects made by the command: into the open group
bool adoptInserted(){
	if ( g_inserted.empty() || !g_open || !inScene( *g_open ) )
		return false;
	scene::Node& open = *g_open;
	std::set<scene::Node*> nodes;
	for ( const NodeSmartReference& node : g_inserted )
		nodes.insert( node.get_pointer() );
	const auto inserted = [&nodes]( scene::Node& node ){ return nodes.contains( &node ); };

	GroupIndex index;
	std::vector<scene::Node*> entities, primitives;
	scene::Node* world = Map_FindWorldspawn( g_map );
	forEachEntity( [&]( scene::Node& entity ){
		if ( &entity != world && inserted( entity ) && index.locked( entity ) ) {
			scene::Node* group = index.closed( entity ); // of a pasted group only the outermost one
			if ( group == nullptr || group == &entity )
				entities.push_back( &entity );
		}
	} );
	if ( world != nullptr )
		forEachChild( *world, [&]( scene::Node& primitive ){
			if ( inserted( primitive ) && Node_isPrimitive( primitive ) )
				primitives.push_back( &primitive );
		} );
	for ( scene::Node* entity : entities )
		setParent( *entity, &open );
	for ( scene::Node* primitive : primitives )
		movePrimitive( *primitive, *world, open );
	return !entities.empty();
}

void deleteEmptyGroups(){
	for ( bool again = true; again; ) { // a group in a group leaves that one empty
		again = false;
		std::set<std::string> used;
		std::vector<scene::Node*> empty;
		forEachEntity( [&]( scene::Node& entity ){
			if ( const char* parent = keyValue( entity, c_parent ); !string_empty( parent ) )
				used.insert( parent );
		} );
		forEachEntity( [&]( scene::Node& entity ){
			if ( Node_isGroup( entity ) && Node_getTraversable( entity )->empty() && !used.contains( keyValue( entity, c_id ) ) )
				empty.push_back( &entity );
		} );
		for ( scene::Node* group : empty ) {
			if ( group == Groups_getOpen() )
				setOpen( nullptr );
			Node_getTraversable( GlobalSceneGraph().root() )->erase( *group );
			again = true;
		}
	}
}

void ungroupSelected(){
	const std::vector<scene::Node*> groups = Groups_selected();
	if ( groups.empty() ) {
		globalWarningStream() << "Ungroup: no group is selected\n";
		return;
	}
	UndoableCommand undo( "ungroup" );
	std::vector<scene::Node*> contents;
	for ( scene::Node* group : groups ) {
		scene::Node* parent = GroupIndex().byId( keyValue( *group, c_parent ) );
		forEachEntity( [&, id = std::string( keyValue( *group, c_id ) )]( scene::Node& entity ){
			if ( string_equal( keyValue( entity, c_parent ), id.c_str() ) )
				contents.push_back( &entity );
		} );
		for ( scene::Node* entity : contents )
			if ( string_equal( keyValue( *entity, c_parent ), keyValue( *group, c_id ) ) )
				setParent( *entity, parent );

		class OwnKeys : public Entity::Visitor
		{
		public:
			bool m_found = false;
			void visit( const char* key, const char* value ) override {
				m_found |= !string_equal( key, "classname" ) && !string_equal_prefix( key, "_tb_" );
			}
		} keys;
		Node_getEntity( *group )->forEachKeyValue( keys );
		if ( keys.m_found ) { // it compiles with these: leave an ordinary func_group
			for ( const char* key : { c_type, c_id, c_name, "_tb_linked_group_id", "_tb_transformation" } )
				Node_getEntity( *group )->setKeyValue( key, "" );
			contents.push_back( group );
		}
		else {
			scene::Node& target = parent != nullptr ? *parent : Map_FindOrInsertWorldspawn( g_map );
			for ( scene::Node* child : children( *group ) ) {
				movePrimitive( *child, *group, target );
				contents.push_back( child );
			}
			Node_getTraversable( GlobalSceneGraph().root() )->erase( *group );
		}
	}
	GlobalSelectionSystem().setSelectedAll( false );
	GroupIndex index;
	for ( scene::Node* node : contents )
		selectWhole( index, *node );
	SceneChangeNotify();
}

void openSelected(){
	const std::vector<scene::Node*> groups = Groups_selected();
	if ( groups.size() == 1 )
		Groups_open( *groups.front() );
	else
		globalWarningStream() << "Open Group: select one group\n";
}

void close(){
	Groups_close();
}
} // namespace

// ---- index ---------------------------------------------------------------------------------------------

class GroupIndex::Whole final : public Selectable
{
	GroupIndex& m_index;
	scene::Node& m_group;
public:
	Whole( GroupIndex& index, scene::Node& group ) : m_index( index ), m_group( group ){
	}
	void setSelected( bool select ) override {
		for ( Selectable* selectable : m_index.members( m_group ) )
			if ( selectable->isSelected() != select )
				selectable->setSelected( select );
	}
	bool isSelected() const override {
		const auto& members = m_index.members( m_group );
		return !members.empty() && std::ranges::all_of( members, []( const Selectable* selectable ){ return selectable->isSelected(); } );
	}
};

GroupIndex::GroupIndex(){
	if ( !g_enabled )
		return;
	forEachEntity( [this]( scene::Node& entity ){
		if ( Node_isGroup( entity ) )
			m_groups.emplace( keyValue( entity, c_id ), &entity );
	} );
	m_open = Groups_getOpen();
}

GroupIndex::~GroupIndex() = default;

scene::Node* GroupIndex::byId( const char* id ) const {
	const auto i = m_groups.empty() || string_empty( id ) ? m_groups.end() : m_groups.find( id );
	return i != m_groups.end() ? i->second : nullptr;
}

int GroupIndex::unusedId() const {
	int id = 0;
	for ( const auto& [text, node] : m_groups )
		id = std::max( id, toId( text.c_str() ) );
	return id + 1;
}

scene::Node* GroupIndex::group( scene::Node& entity ) const {
	return m_groups.empty() ? nullptr : Node_isGroup( entity ) ? &entity : byId( keyValue( entity, c_parent ) );
}

void GroupIndex::find( scene::Node& entity ){
	if ( m_lastEntity == &entity )
		return;
	m_lastEntity = &entity;
	m_lastClosed = nullptr;
	m_lastLocked = false;
	scene::Node* group = this->group( entity );
	for ( std::size_t depth = 0; group != m_open; ++depth ) {
		if ( group == nullptr || depth > m_groups.size() ) { // more: groups in a circle
			m_lastLocked = m_open != nullptr;
			return;
		}
		m_lastClosed = group;
		group = byId( keyValue( *group, c_parent ) );
	}
}

void GroupIndex::gatherMembers(){
	class Gather : public scene::Graph::Walker
	{
		GroupIndex& m_index;
	public:
		Gather( GroupIndex& index ) : m_index( index ){
		}
		bool pre( const scene::Path& path, scene::Instance& instance ) const override {
			if ( path.size() == 1 )
				return true;
			if ( path.top().get().isRoot() ) // a model
				return false;
			scene::Node* group = m_index.closed( path[1].get() );
			if ( group == nullptr )
				return false;
			if ( Selectable* selectable = Instance_getSelectable( instance ) )
				m_index.m_members[group].push_back( selectable );
			return path.size() == 2;
		}
	};
	m_membersGathered = true;
	GlobalSceneGraph().traverse( Gather( *this ) );
}

const std::vector<Selectable*>& GroupIndex::members( scene::Node& group ){
	if ( !m_membersGathered )
		gatherMembers();
	return m_members[&group];
}

Selectable& GroupIndex::selectable( const scene::Path& path, Selectable& selectable ){
	if ( m_groups.empty() || path.size() < 2 )
		return selectable;
	scene::Node* group = closed( path[1].get() );
	if ( group == nullptr )
		return selectable;
	auto& whole = m_wholes[group];
	if ( whole == nullptr )
		whole = std::make_unique<Whole>( *this, *group );
	return *whole;
}

scene::Node* GroupIndex::groupOf( const Selectable* selectable ) const {
	for ( const auto& [group, whole] : m_wholes )
		if ( whole.get() == selectable )
			return group;
	return nullptr;
}

// ---- groups --------------------------------------------------------------------------------------------

bool Node_isGroup( scene::Node& node ){
	const Entity* entity = Node_getEntity( node );
	return entity != nullptr && entity->isContainer()
	    && string_equal( entity->getKeyValue( c_type ), c_typeGroup )
	    && string_equal( entity->getClassName(), "func_group" );
}

const char* Group_getName( scene::Node& group ){
	return keyValue( group, c_name );
}

scene::Node* Groups_getOpen(){
	return g_open ? g_open->get_pointer() : nullptr;
}

void Groups_open( scene::Node& group ){
	if ( !inScene( group ) )
		return;
	GlobalSelectionSystem().setSelectedAll( false );
	setOpen( &group );
}

bool Groups_close(){
	if ( !g_open )
		return false;
	GlobalSelectionSystem().setSelectedAllComponents( false );
	GlobalSelectionSystem().setSelectedAll( false );
	setOpen( GroupIndex().byId( keyValue( *g_open, c_parent ) ) );
	return true;
}

std::vector<scene::Node*> Groups_selected(){
	GroupIndex index;
	std::vector<scene::Node*> groups = SelectedObjects( index ).entities;
	std::erase_if( groups, []( scene::Node* node ){ return !Node_isGroup( *node ); } );
	return groups;
}

bool Groups_canCreate(){
	GroupIndex index;
	const SelectedObjects objects( index );
	return !objects.entities.empty() || !objects.primitives.empty();
}

void Groups_create( const char* name ){
	GroupIndex index;
	const SelectedObjects objects( index );
	if ( objects.entities.empty() && objects.primitives.empty() )
		return;
	UndoableCommand undo( "group" );
	NodeSmartReference group( GlobalEntityCreator().createEntity( GlobalEntityClassManager().findOrInsert( "func_group", true ) ) );
	Node_getTraversable( GlobalSceneGraph().root() )->insert( group );
	Entity& entity = *Node_getEntity( group );
	entity.setKeyValue( c_type, c_typeGroup );
	entity.setKeyValue( c_name, name );
	entity.setKeyValue( c_id, StringStream<16>( index.unusedId() ) );
	if ( const scene::Node* open = Groups_getOpen() )
		setParent( group, open );
	for ( scene::Node* node : objects.entities )
		setParent( *node, group.get_pointer() );
	for ( const auto& [primitive, parent] : objects.primitives )
		movePrimitive( *primitive, *parent, group );

	GlobalSelectionSystem().setSelectedAll( false );
	GroupIndex after;
	selectWhole( after, group );
	SceneChangeNotify();
}

void Groups_rename( const char* name ){
	std::vector<scene::Node*> groups = Groups_selected();
	if ( groups.empty() && Groups_getOpen() != nullptr )
		groups.push_back( Groups_getOpen() );
	if ( groups.empty() )
		return;
	UndoableCommand undo( "renameGroup" );
	for ( scene::Node* group : groups )
		Node_getEntity( *group )->setKeyValue( c_name, name );
	SceneChangeNotify();
}

void Groups_construct(){
	g_enabled = true;
	GlobalCommands_insert( "GroupUngroup", makeCallbackF( ungroupSelected ), Shortcut( "Ctrl+Alt+G" ) );
	GlobalCommands_insert( "GroupOpen", makeCallbackF( openSelected ) );
	GlobalCommands_insert( "GroupClose", makeCallbackF( close ) );
	GlobalSelectionSystem().addSelectionChangeCallback( FreeCaller<void( const Selectable& ), selectionChanged>() );
	Map_addValidCallback( g_map, SignalHandler( FreeCaller<void(), mapValidChanged>() ) );
}

// ---- hooks ---------------------------------------------------------------------------------------------

bool Node_isEmptied( scene::Node& node ){
	if ( !Node_getTraversable( node )->empty() )
		return false;
	if ( !g_enabled || !Node_isGroup( node ) )
		return true;
	bool used = false;
	forEachEntity( [&, id = keyValue( node, c_id )]( scene::Node& entity ){ used |= string_equal( keyValue( entity, c_parent ), id ); } );
	return !used;
}

void Groups_cloned( const std::vector<scene::Node*>& entities ){
	if ( !g_enabled )
		return;
	int id = GroupIndex().unusedId(); // the copies can be in the map already
	for ( scene::Node* entity : entities )
		if ( Node_isGroup( *entity ) )
			id = std::max( id, toId( keyValue( *entity, c_id ) ) + 1 );
	std::map<std::string, std::string> ids;
	for ( scene::Node* entity : entities )
		if ( Node_isGroup( *entity ) ) {
			const std::string old = keyValue( *entity, c_id );
			const std::string unused = std::to_string( id++ );
			ids.emplace( old, unused );
			Node_getEntity( *entity )->setKeyValue( c_id, unused.c_str() );
		}
	for ( scene::Node* entity : entities )
		if ( const auto i = ids.find( keyValue( *entity, c_parent ) ); i != ids.end() )
			Node_getEntity( *entity )->setKeyValue( c_parent, i->second.c_str() );
}

void Groups_importing( scene::Node& root ){
	if ( !g_enabled )
		return;
	const std::vector<scene::Node*> entities = children( root );
	std::set<std::string> ids;
	for ( scene::Node* entity : entities )
		if ( Node_isGroup( *entity ) )
			ids.insert( keyValue( *entity, c_id ) );
	for ( scene::Node* entity : entities ) {
		if ( const char* parent = keyValue( *entity, c_parent ); !string_empty( parent ) && !ids.contains( parent ) )
			Node_getEntity( *entity )->setKeyValue( c_parent, "" ); // its group stayed behind
	}
	Groups_cloned( children( root ) );
}

void Groups_undoStart(){
	g_undoActive = g_enabled;
	g_inserted.clear();
}

void Groups_undoFinish(){
	if ( !g_undoActive )
		return;
	if ( Map_Valid( g_map ) ) {
		const bool adopted = adoptInserted();
		deleteEmptyGroups();
		if ( adopted ) // pasted groups
			Groups_completeSelection();
	}
	g_undoActive = false;
	g_inserted.clear();
	if ( g_open )
		g_idleCheck.queueDraw();
}

void Groups_undone(){
	if ( !g_enabled || !Map_Valid( g_map ) )
		return;
	if ( g_open && !inScene( *g_open ) )
		setOpen( nullptr );
	Groups_completeSelection();
}

void Groups_completeSelection(){
	if ( g_enabled && GlobalSelectionSystem().countSelected() != 0 ) {
		GroupIndex index;
		for ( scene::Node* node : SelectedObjects( index ).entities )
			if ( Node_isGroup( *node ) )
				selectWhole( index, *node );
	}
}

void Groups_inserted( scene::Instance& instance ){
	if ( g_undoActive && g_open && ( instance.path().size() == 2 || instance.path().size() == 3 ) )
		g_inserted.push_back( NodeSmartReference( instance.path().top().get() ) );
}

void Groups_drawDim( const Vector3& colour ){
	gl().glMatrixMode( GL_PROJECTION );
	gl().glLoadIdentity();
	gl().glMatrixMode( GL_MODELVIEW );
	gl().glLoadIdentity();
	gl().glDisable( GL_DEPTH_TEST );
	gl().glDepthMask( GL_FALSE );
	gl().glDisable( GL_CULL_FACE );
	gl().glDisable( GL_LIGHTING );
	gl().glDisable( GL_TEXTURE_2D );
	gl().glDisable( GL_FOG );
	gl().glDisable( GL_ALPHA_TEST );
	gl().glDisable( GL_POLYGON_STIPPLE );
	gl().glDisableClientState( GL_TEXTURE_COORD_ARRAY );
	gl().glDisableClientState( GL_NORMAL_ARRAY );
	gl().glDisableClientState( GL_COLOR_ARRAY );
	gl().glEnableClientState( GL_VERTEX_ARRAY );
	gl().glPolygonMode( GL_FRONT_AND_BACK, GL_FILL );
	gl().glEnable( GL_BLEND );
	gl().glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
	gl().glColor4f( colour[0], colour[1], colour[2], .7f );
	const float corners[] = { -1, -1, 1, -1, 1, 1, -1, 1 };
	gl().glVertexPointer( 2, GL_FLOAT, 0, corners );
	gl().glDrawArrays( GL_QUADS, 0, 4 );
	gl().glDisable( GL_BLEND );
	gl().glColor4f( 1, 1, 1, 1 );
}
