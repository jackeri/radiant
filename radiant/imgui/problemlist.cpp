/*
   Problem list: mistakes in the map, found again shortly after each change while the window is shown. A click
   selects the object and moves the views to it; some kinds have a fix, each one undo step.

   The results are only data of the last check: nothing in them is dereferenced before the map was checked
   again (current()), as the objects may be gone.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "problemlist.h"
#include "ui.h"

#include "brush.h"
#include "brushnode.h"
#include "patch.h"
#include "commands.h"
#include "eclasslib.h"
#include "entityinspectorcore.h"
#include "ientity.h"
#include "importexport.h"
#include "iscenegraph.h"
#include "iundo.h"
#include "mainframe.h"
#include "mainloop.h"
#include "map.h"
#include "preferencesystem.h"
#include "scenelib.h"
#include "select.h"
#include "signal/isignal.h"
#include "stringio.h"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace
{

enum EProblem
{
	eBrokenBrush,
	eFlatPatch,
	eOutside,
	eNoBrushes,
	eUnknownClass,
	eMissingTarget,
	eDuplicate,
	eExtraFaces,
	eMissingTexture,
	c_problemKinds
};

struct ProblemKind
{
	const char* title;
	const char* help;
	const char* fix;     ///< text of the button, null: no fix
	const char* command; ///< name of the fix's undo step
};

const ProblemKind c_kinds[c_problemKinds] = {
	{ "Brushes without volume", "The planes of the brush enclose nothing, so the compiler drops it or fails.", "Delete", "deleteBrokenBrushes" },
	{ "Patches without area", "All control points are on one line or in one point.", "Delete", "deleteFlatPatches" },
	{ "Outside the world", "Beyond the largest coordinates a map can have.", nullptr, nullptr },
	{ "Brush entities without brushes", "This class needs brushes; saving the map drops it, or the game may fail to load it.", "Delete", "deleteEmptyEntities" },
	{ "Unknown entity classes", "The game's entity definitions do not have this class. The name may be misspelled.", nullptr, nullptr },
	{ "Targets nobody has", "The entity targets a name that no entity has.", nullptr, nullptr },
	{ "Duplicates", "The same object twice in the same place. The fix deletes the extra copy.", "Delete", "deleteDuplicates" },
	{ "Brushes with unused faces", "These faces do not touch the brush. The fix removes them; the shape stays the same.", "Clean up", "removeUnusedFaces" },
	{ "Missing textures", "Neither a shader nor an image with this name was found.", nullptr, nullptr },
};

struct Problem
{
	EProblem kind;
	const scene::Node* node; ///< compared only; null: select by shader
	std::string shader;
	std::string text;
	bool hidden; ///< the object is not visible in the views

	bool same( const Problem& other ) const {
		return kind == other.kind && node == other.node && shader == other.shader;
	}
};

typedef std::vector<Problem> Problems;

bool g_shown = false;
int g_ignored = 0; ///< bits of the kinds not checked
Problems g_problems;
std::size_t g_counts[c_problemKinds];
Problem g_clicked{ c_problemKinds, nullptr, {}, {}, false };
bool g_dirty = true;
bool g_checking = false;

bool ignored( EProblem kind ){
	return ( g_ignored & ( 1 << kind ) ) != 0;
}

// ---- finding -------------------------------------------------------------------------------------------

bool isOutside( const AABB& bounds ){
	for ( int i = 0; i < 3; ++i )
		if ( std::fabs( bounds.origin[i] ) + bounds.extents[i] > g_MaxWorldCoord )
			return true;
	return false;
}

/// neither a shader nor an image: the shader module shows this picture then
bool isMissing( const Shader& shader ){
	return string_equal_suffix( shader.getTexture().name, "/notex.png" );
}

/// parent and place: only objects equal in these are compared further
typedef std::tuple<const scene::Node*, long, long, long, long, long, long> Place;

Place placeOf( const scene::Path& path, const AABB& bounds ){
	return { path.parent().get_pointer(),
	         std::lround( bounds.origin[0] ), std::lround( bounds.origin[1] ), std::lround( bounds.origin[2] ),
	         std::lround( bounds.extents[0] ), std::lround( bounds.extents[1] ), std::lround( bounds.extents[2] ) };
}

/// equal for brushes with the same faces, in any order
std::string brushKey( const Brush& brush ){
	std::vector<std::string> faces;
	for ( const auto& face : brush ) {
		if ( !face->contributes() )
			continue;
		const Plane3 plane = face->plane3();
		char text[160];
		// + 0.0: no "-0"
		snprintf( text, sizeof( text ), "%.3f %.3f %.3f %.2f %d ", std::round( plane.a * 1e3 ) / 1e3 + 0.0, std::round( plane.b * 1e3 ) / 1e3 + 0.0,
		          std::round( plane.c * 1e3 ) / 1e3 + 0.0, std::round( plane.dist() * 1e2 ) / 1e2 + 0.0, int( face->isDetail() ) );
		faces.push_back( std::string( text ) + face->GetShader() );
	}
	std::sort( faces.begin(), faces.end() );
	std::string key = "brush";
	for ( const std::string& face : faces )
		key += '\n' + face;
	return key;
}

std::string patchKey( const Patch& patch ){
	std::string key = std::string( "patch " ) + std::to_string( patch.getWidth() ) + ' ' + patch.GetShader();
	for ( const PatchControl& control : patch.getControlPoints() ) {
		char text[96];
		snprintf( text, sizeof( text ), "\n%.2f %.2f %.2f", control.m_vertex.x() + 0.0, control.m_vertex.y() + 0.0, control.m_vertex.z() + 0.0 );
		key += text;
	}
	return key;
}

std::string entityKey( const Entity& entity ){
	class Keys : public Entity::Visitor
	{
	public:
		std::map<std::string, std::string> m_keys;
		void visit( const char* key, const char* value ) override {
			m_keys[key] = value;
		}
	} keys;
	entity.forEachKeyValue( keys );
	std::string text = "entity";
	for ( const auto& [key, value] : keys.m_keys )
		text += '\n' + key + '\t' + value;
	return text;
}

/// the instances of the entities and primitives, in the order of the map file
std::vector<scene::Instance*> instancesInOrder(){
	class Order : public scene::Traversable::Walker
	{
	public:
		mutable std::unordered_map<const scene::Node*, std::size_t> m_order;
		bool pre( scene::Node& node ) const override {
			m_order.emplace( &node, m_order.size() );
			return Node_getEntity( node ) != nullptr;
		}
	} order;
	class Collect : public scene::Graph::Walker
	{
	public:
		const Order& m_order;
		mutable std::vector<std::pair<std::size_t, scene::Instance*>> m_instances;
		Collect( const Order& order ) : m_order( order ){
		}
		bool pre( const scene::Path& path, scene::Instance& instance ) const override {
			if ( path.size() > 1 )
				if ( const auto i = m_order.m_order.find( path.top().get_pointer() ); i != m_order.m_order.end() )
					m_instances.emplace_back( i->second, &instance );
			return path.size() < 3;
		}
	} collect( order );
	Node_getTraversable( GlobalSceneGraph().root() )->traverse( order );
	GlobalSceneGraph().traverse( collect );
	std::sort( collect.m_instances.begin(), collect.m_instances.end() );
	std::vector<scene::Instance*> instances;
	for ( const auto& [index, instance] : collect.m_instances )
		instances.push_back( instance );
	return instances;
}

/// equal for objects that are copies of each other
std::string objectKey( scene::Node& node ){
	if ( const Entity* entity = Node_getEntity( node ) )
		return entityKey( *entity );
	if ( const Brush* brush = Node_getBrush( node ) )
		return brushKey( *brush );
	return patchKey( *Node_getPatch( node ) );
}

class FindProblems
{
	Problems& m_problems;
	const EntityLinks m_links = EntityLinks_collect();
	const scene::Node* const m_world = Map_FindWorldspawn( g_map );
	int m_entity = -1; ///< numbers as the compiler's messages and Find Brush count
	int m_primitive = -1;
	std::string m_entityText;
	std::map<Place, std::vector<scene::Node*>> m_places;
	struct MissingTexture { int count = 0; bool hidden = true; };
	std::map<std::string, MissingTexture> m_missing;

	void add( EProblem kind, const scene::Path& path, const std::string& text, const std::string& detail = {} ){
		if ( !ignored( kind ) )
			m_problems.push_back( { kind, path.top().get_pointer(), {}, detail.empty() ? text : text + ": " + detail, !path.top().get().visible() || !path.parent().get().visible() } );
	}
	std::string primitiveText( const char* type ) const {
		return m_entityText + ", " + type + ' ' + std::to_string( m_primitive );
	}
	void checkDuplicate( const scene::Path& path, const AABB& bounds, const char* type = nullptr ){
		if ( ignored( eDuplicate ) )
			return;
		scene::Node& node = path.top().get();
		std::vector<scene::Node*>& others = m_places[placeOf( path, bounds )];
		if ( !others.empty() ) {
			const std::string key = objectKey( node );
			if ( std::any_of( others.begin(), others.end(), [&key]( scene::Node* other ){ return objectKey( *other ) == key; } ) )
				add( eDuplicate, path, type == nullptr ? m_entityText : primitiveText( type ) );
		}
		others.push_back( &node );
	}
	void addTexture( const scene::Path& path, const char* shader ){
		MissingTexture& missing = m_missing[shader];
		++missing.count;
		missing.hidden &= !path.top().get().visible() || !path.parent().get().visible();
	}

	void checkTargets( const scene::Path& path, const Entity& entity ){
		if ( string_equal( entity.getClassName(), "target_script_trigger" ) )
			return; // the target is the name of a trigger in the map's script
		class Targets : public Entity::Visitor
		{
		public:
			const EntityLinks& m_links;
			std::string m_missing;
			Targets( const EntityLinks& links ) : m_links( links ){
			}
			void visit( const char* key, const char* value ) override {
				if ( !EntityLinks_isTargetKey( key ) || string_empty( value ) )
					return;
				const auto link = m_links.find( value );
				if ( link == m_links.end() || link->second.named == 0 )
					m_missing += ( m_missing.empty() ? "" : ", " ) + std::string( key ) + " \"" + value + '"';
			}
		} targets( m_links );
		entity.forEachKeyValue( targets );
		if ( !targets.m_missing.empty() )
			add( eMissingTarget, path, m_entityText, targets.m_missing );
	}

	void checkEntity( const scene::Path& path, scene::Instance& instance, const Entity& entity ){
		++m_entity;
		m_primitive = -1;
		m_entityText = std::string( "Entity " ) + std::to_string( m_entity ) + " (" + entity.getClassName() + ')';

		const EntityClass& eclass = entity.getEntityClass();
		if ( path.top().get_pointer() != m_world ) {
			if ( eclass.unknown )
				add( eUnknownClass, path, m_entityText );
			const scene::Traversable* traversable = Node_getTraversable( path.top() );
			if ( !eclass.unknown && !eclass.fixedsize && traversable != nullptr && traversable->empty() && string_empty( entity.getKeyValue( "model" ) ) )
				add( eNoBrushes, path, m_entityText );
			if ( !entity.isContainer() ) {
				if ( isOutside( instance.worldAABB() ) )
					add( eOutside, path, m_entityText );
				checkDuplicate( path, instance.worldAABB() );
			}
		}
		checkTargets( path, entity );
	}

	void checkBrush( const scene::Path& path, scene::Instance& instance, Brush& brush ){
		brush.evaluateBRep();
		const auto used = std::count_if( brush.begin(), brush.end(), []( const auto& face ){ return face->contributes(); } );
		if ( used < 4 || !std::all_of( brush.begin(), brush.end(), []( const auto& face ){ return face->is_bounded(); } ) ) {
			add( eBrokenBrush, path, primitiveText( "brush" ) );
			return;
		}
		if ( isOutside( instance.worldAABB() ) )
			add( eOutside, path, primitiveText( "brush" ) );
		if ( std::size_t( used ) != brush.size() )
			add( eExtraFaces, path, primitiveText( "brush" ), std::to_string( brush.size() - used ) + " of " + std::to_string( brush.size() ) );
		checkDuplicate( path, instance.worldAABB(), "brush" );
		if ( !ignored( eMissingTexture ) )
			for ( const auto& face : brush )
				if ( face->contributes() && isMissing( *face->getShader().state() ) )
					addTexture( path, face->GetShader() );
	}

	void checkPatch( const scene::Path& path, scene::Instance& instance, Patch& patch ){
		const AABB& bounds = instance.worldAABB();
		int flat = 0;
		for ( int i = 0; i < 3; ++i )
			flat += !( bounds.extents[i] > 0.01 ); // also if not a number
		if ( flat > 1 ) {
			add( eFlatPatch, path, primitiveText( "patch" ) );
			return;
		}
		if ( isOutside( bounds ) )
			add( eOutside, path, primitiveText( "patch" ) );
		checkDuplicate( path, bounds, "patch" );
		if ( !ignored( eMissingTexture ) && isMissing( *patch.getShader() ) )
			addTexture( path, patch.GetShader() );
	}
public:
	FindProblems( Problems& problems ) : m_problems( problems ){
	}
	void check( scene::Instance& instance ){
		const scene::Path& path = instance.path();
		if ( const Entity* entity = Node_getEntity( path.top() ) )
			checkEntity( path, instance, *entity );
		else if ( Brush* brush = Node_getBrush( path.top() ) ) {
			++m_primitive;
			checkBrush( path, instance, *brush );
		}
		else if ( Patch* patch = Node_getPatch( path.top() ) ) {
			++m_primitive;
			checkPatch( path, instance, *patch );
		}
	}
	void addMissingTextures() const {
		for ( const auto& [shader, missing] : m_missing )
			m_problems.push_back( { eMissingTexture, nullptr, shader, shader + ": " + std::to_string( missing.count ) + ( missing.count == 1 ? " surface" : " surfaces" ), missing.hidden } );
	}
};

void check(){
	g_dirty = false;
	g_checking = true; // evaluating the brushes can report a change
	g_problems.clear();
	if ( Map_Valid( g_map ) ) {
		FindProblems find( g_problems );
		for ( scene::Instance* instance : instancesInOrder() )
			find.check( *instance );
		find.addMissingTextures();
	}
	std::stable_sort( g_problems.begin(), g_problems.end(), []( const Problem& a, const Problem& b ){ return a.kind < b.kind; } );
	std::fill( std::begin( g_counts ), std::end( g_counts ), 0 );
	for ( const Problem& problem : g_problems )
		++g_counts[problem.kind];
	g_checking = false;
	UI_requestFrame();
}

void checkAfterChange();
MainLoopTimer g_timer( makeCallbackF( checkAfterChange ), 400 );

void checkAfterChange(){
	if ( !g_shown || !g_dirty )
		return;
	if ( ImGui::IsAnyMouseDown() ) // not during a drag
		g_timer.start();
	else
		check();
}

void mapChanged(){
	if ( g_checking )
		return;
	g_dirty = true;
	if ( g_shown )
		g_timer.start();
}

/// for the signals, whose handlers need an object
void markChanged( bool& ){
	mapChanged();
}

/// the problem in the map as it is now, or null if it is gone
const Problem* current( const Problem& problem ){
	if ( g_dirty )
		check();
	const auto i = std::find_if( g_problems.begin(), g_problems.end(), [&problem]( const Problem& other ){ return other.same( problem ); } );
	return i == g_problems.end() ? nullptr : &*i;
}

// ---- selecting and fixing ------------------------------------------------------------------------------

bool Node_hasPrimitives( scene::Node& node ){
	const scene::Traversable* traversable = Node_getTraversable( node );
	return traversable != nullptr && !traversable->empty();
}

template<typename Functor>
void forEachInstance( const std::set<const scene::Node*>& nodes, const Functor& functor ){
	class Walker : public scene::Graph::Walker
	{
		const std::set<const scene::Node*>& m_nodes;
		const Functor& m_functor;
	public:
		Walker( const std::set<const scene::Node*>& nodes, const Functor& functor ) : m_nodes( nodes ), m_functor( functor ){
		}
		bool pre( const scene::Path& path, scene::Instance& instance ) const override {
			if ( m_nodes.count( path.top().get_pointer() ) != 0 )
				m_functor( path, instance );
			return path.size() < 3;
		}
	};
	GlobalSceneGraph().traverse( Walker( nodes, functor ) );
}

void selectNodes( const std::set<const scene::Node*>& nodes ){
	GlobalSelectionSystem().setSelectedAll( false );
	forEachInstance( nodes, []( const scene::Path& path, scene::Instance& instance ){
		if ( Node_getEntity( path.top() ) != nullptr && Node_hasPrimitives( path.top() ) )
			Entity_setSelected( instance, true ); // the brushes of a brush entity
		else
			Instance_setSelected( instance, true );
	} );
}

void select( const Problem& clicked ){
	const Problem* problem = current( clicked );
	if ( problem == nullptr )
		return;
	g_clicked = *problem;
	if ( problem->node != nullptr ) {
		selectNodes( { problem->node } );
	}
	else {
		GlobalSelectionSystem().setSelectedAll( false );
		Scene_BrushPatchSelectByShader( problem->shader.c_str() );
	}
	FocusAllViews();
}

/// \p clicked: null: all of the kind
void fix( EProblem kind, const Problem* clicked ){
	if ( g_dirty )
		check();
	std::set<const scene::Node*> nodes;
	for ( const Problem& problem : g_problems )
		if ( problem.kind == kind && ( clicked == nullptr || problem.same( *clicked ) ) )
			nodes.insert( problem.node );
	if ( nodes.empty() )
		return;
	UndoableCommand undo( c_kinds[kind].command );
	if ( kind == eExtraFaces ) {
		forEachInstance( nodes, []( const scene::Path& path, scene::Instance& ){
			if ( Brush* brush = Node_getBrush( path.top() ) ) {
				brush->undoSave();
				brush->removeEmptyFaces();
			}
		} );
		SceneChangeNotify();
	}
	else {
		selectNodes( nodes );
		Select_Delete();
	}
}

// ---- the window ----------------------------------------------------------------------------------------

void toggleShown(){
	g_shown = !g_shown;
	if ( g_shown )
		mapChanged();
	UI_requestFrame();
}

/// which kinds to look for
void drawChecks(){
	if ( ImGui::Button( "Checks" ) )
		ImGui::OpenPopup( "##checks" );
	if ( !ImGui::BeginPopup( "##checks" ) )
		return;
	for ( int kind = 0; kind < c_problemKinds; ++kind ) {
		bool checked = !ignored( EProblem( kind ) );
		if ( ImGui::Checkbox( c_kinds[kind].title, &checked ) ) {
			g_ignored ^= 1 << kind;
			mapChanged();
		}
		ImGui::SetItemTooltip( "%s", c_kinds[kind].help );
	}
	ImGui::EndPopup();
}

void drawProblem( const Problem& problem ){
	const ProblemKind& kind = c_kinds[problem.kind];
	const float fixWidth = kind.fix == nullptr ? 0 : ImGui::CalcTextSize( kind.fix ).x + ImGui::GetStyle().FramePadding.x * 2 + ImGui::GetStyle().ItemSpacing.x;
	const std::string text = problem.hidden ? problem.text + " (hidden)" : problem.text;
	if ( problem.hidden )
		ImGui::PushStyleColor( ImGuiCol_Text, ImGui::GetStyleColorVec4( ImGuiCol_TextDisabled ) );
	if ( ImGui::Selectable( text.c_str(), problem.same( g_clicked ), ImGuiSelectableFlags_None, ImVec2( std::max( 20.f, ImGui::GetContentRegionAvail().x - fixWidth ), 0 ) ) )
		UI_postCall( [problem](){ select( problem ); } );
	if ( problem.hidden )
		ImGui::PopStyleColor();
	if ( kind.fix != nullptr ) {
		ImGui::SameLine();
		if ( ImGui::SmallButton( kind.fix ) )
			UI_postCall( [problem](){ fix( problem.kind, &problem ); } );
	}
}

void drawKind( EProblem kind, std::size_t first ){
	const std::size_t count = g_counts[kind];
	const std::string title = std::string( c_kinds[kind].title ) + " (" + std::to_string( count ) + ")###" + std::to_string( kind );
	ImGui::SetNextItemOpen( count <= 20, ImGuiCond_Once );
	const bool open = ImGui::CollapsingHeader( title.c_str() );
	ImGui::SetItemTooltip( "%s", c_kinds[kind].help );
	if ( !open )
		return;
	ImGui::PushID( kind );
	if ( c_kinds[kind].fix != nullptr && count > 1 && ImGui::SmallButton( ( std::string( c_kinds[kind].fix ) + " all " + std::to_string( count ) ).c_str() ) )
		UI_postCall( [kind](){ fix( kind, nullptr ); } );
	ImGuiListClipper clipper;
	clipper.Begin( int( count ) );
	while ( clipper.Step() )
		for ( int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row ) {
			ImGui::PushID( row );
			drawProblem( g_problems[first + row] );
			ImGui::PopID();
		}
	ImGui::PopID();
}

} // namespace

void ProblemList_construct(){
	GlobalCommands_insert( "ToggleProblemList", makeCallbackF( toggleShown ) );
	GlobalPreferenceSystem().registerPreference( "ImGuiProblemListShown", BoolImportStringCaller( g_shown ), BoolExportStringCaller( g_shown ) );
	GlobalPreferenceSystem().registerPreference( "ImGuiProblemsIgnored", IntImportStringCaller( g_ignored ), IntExportStringCaller( g_ignored ) );
}

void ProblemList_create(){
	typedef ReferenceCaller<bool, void(), markChanged> ChangedCaller;
	AddSceneChangeCallback( ChangedCaller( g_dirty ) );
	Map_addValidCallback( g_map, ChangedCaller( g_dirty ) );
}

void ProblemList_keyValueChanged(){
	mapChanged();
}

void ProblemList_draw(){
	if ( !g_shown )
		return;
	ImGui::SetNextWindowSize( ImVec2( 420, 450 ), ImGuiCond_FirstUseEver );
	if ( ImGui::Begin( "Problems", &g_shown ) ) {
		drawChecks();
		ImGui::SameLine();
		ImGui::AlignTextToFramePadding();
		if ( g_problems.empty() )
			ImGui::TextUnformatted( "No problems found" );
		else
			ImGui::Text( g_problems.size() == 1 ? "%d problem" : "%d problems", int( g_problems.size() ) );
		ImGui::BeginChild( "##problems", ImVec2( 0, 0 ), ImGuiChildFlags_Borders );
		std::size_t first = 0;
		for ( int kind = 0; kind < c_problemKinds; ++kind ) {
			if ( g_counts[kind] != 0 )
				drawKind( EProblem( kind ), first );
			first += g_counts[kind];
		}
		ImGui::EndChild();
	}
	ImGui::End();
}
