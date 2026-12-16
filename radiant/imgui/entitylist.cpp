/*
   Entity list window of the ImGui editor (Qt: entitylist.cpp, treemodel.cpp): the scene graph as a tree
   (map, entities, primitives) sorted by name, kept by the core's graph_tree_model_* hooks. A click selects
   the node alone, Cmd+click adds or removes it, Shift+click selects the rows from the last clicked one
   (Cmd+Shift: adds them); selected nodes are highlighted, entities with selected
   primitives in the accent colour. The filter keeps the nodes whose name matches, and their parents.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "entitylist.h"
#include "treemodel.h"
#include "graphtree.h"
#include "mainframe.h"
#include "preferencesystem.h"
#include "stringio.h"

#include "imgui.h"

#include <algorithm>
#include <unordered_map>
#include <vector>

class GraphTreeModel
{
public:
	GraphTreeNode m_root{ g_null_instance, "", nullptr };

	/// the node of the parent of the path's last node
	GraphTreeNode* findParent( const scene::Path& path ){
		GraphTreeNode* parent = &m_root;
		for ( scene::Path::const_iterator i = path.begin(); i != path.end() - 1; ++i ) {
			GraphTreeNode::iterator child = parent->find( node_get_name_safe( ( *i ).get() ), ( *i ).get_pointer() );
			ASSERT_MESSAGE( child != parent->end(), "GraphTreeModel: parent not found" );
			parent = *child;
		}
		return parent;
	}
};

namespace
{

GraphTreeModel* g_model = nullptr; ///< the scene graph's (one at a time)
bool g_shown = false;
bool g_autoFocus = false;
bool g_searchFromStart = false;     ///< preference EntListSearchFromStart
char g_filter[128];

/// filter matches, cached until the tree or the filter changes
std::unordered_map<const GraphTreeNode*, bool> g_visible;
bool g_treeChanged = true;

void graph_tree_model_set_name( const scene::Instance& instance, const char* name );
typedef ConstReferenceCaller<scene::Instance, void(const char*), graph_tree_model_set_name> SetNameCaller;

void graph_tree_model_set_name( const scene::Instance& instance, const char* name ){
	GraphTreeNode* parent = g_model->findParent( instance.path() );
	GraphTreeNode::iterator i = parent->find( node_get_name_safe( instance.path().top().get() ), instance.path().top().get_pointer() );
	ASSERT_MESSAGE( i != parent->end(), "GraphTreeModel: renamed node not found" );
	GraphTreeNode* node = *i;
	parent->erase( i );
	node->m_name = name;
	parent->insert( node );
	g_treeChanged = true;
	UI_requestFrame();
}

bool nameMatches( const GraphTreeNode& node ){
	return g_searchFromStart ? string_equal_prefix_nocase( node.m_name.c_str(), g_filter )
	                         : string_in_string_nocase( node.m_name.c_str(), g_filter ) != nullptr;
}

/// the node or one of its children matches the filter
bool isVisible( GraphTreeNode& node ){
	if ( auto it = g_visible.find( &node ); it != g_visible.end() )
		return it->second;
	bool visible = nameMatches( node );
	for ( GraphTreeNode* child : node )
		visible |= isVisible( *child );
	g_visible[&node] = visible;
	return visible;
}

/// the rows of the tree in this frame, top to bottom (with the rows of clipped lists): for Shift ranges
std::vector<GraphTreeNode*> g_rows;
const GraphTreeNode* g_anchor = nullptr; ///< the row clicked last without Shift; only compared, it may be gone

void select( GraphTreeNode& node ){
	const bool add = ImGui::GetIO().KeyCtrl;
	const bool range = ImGui::GetIO().KeyShift;
	if ( !range )
		g_anchor = &node;
	// after the frame: g_rows is complete then
	UI_postCall( [node = &node, add, range](){
		const auto clicked = std::find( g_rows.begin(), g_rows.end(), node );
		const auto anchor = std::find( g_rows.begin(), g_rows.end(), g_anchor );
		if ( clicked == g_rows.end() )
			return;
		if ( range && anchor != g_rows.end() ) {
			if ( !add )
				GlobalSelectionSystem().setSelectedAll( false );
			for ( auto it = std::min( clicked, anchor ), end = std::max( clicked, anchor ) + 1; it != end; ++it )
				if ( Selectable* selectable = Instance_getSelectable( ( *it )->m_instance.get() ) )
					selectable->setSelected( true );
			if ( g_autoFocus )
				FocusAllViews();
			return;
		}
		Selectable* selectable = Instance_getSelectable( node->m_instance.get() );
		if ( selectable == nullptr )
			return;
		if ( add ) {
			selectable->setSelected( !selectable->isSelected() );
		}
		else {
			GlobalSelectionSystem().setSelectedAll( false );
			selectable->setSelected( true );
		}
		if ( g_autoFocus && selectable->isSelected() )
			FocusAllViews();
	} );
}

void drawNode( GraphTreeNode& node, int depth );

void drawChildren( GraphTreeNode& node, int depth ){
	const bool filtering = g_filter[0] != '\0';
	if ( !filtering && depth >= 2 && node.size() > 64 ) {
		// the primitives of an entity: many, and without children
		for ( GraphTreeNode* child : node ) // drawNode() adds only the drawn ones
			g_rows.push_back( child );
		const std::size_t rows = g_rows.size();
		ImGuiListClipper clipper;
		clipper.Begin( int( node.size() ) );
		while ( clipper.Step() )
			for ( int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row )
				drawNode( *node.child( row ), depth + 1 );
		g_rows.resize( rows );
		return;
	}
	for ( GraphTreeNode* child : node )
		if ( !filtering || isVisible( *child ) )
			drawNode( *child, depth + 1 );
}

void drawNode( GraphTreeNode& node, int depth ){
	scene::Instance& instance = node.m_instance.get();
	g_rows.push_back( &node );
	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanAvailWidth;
	if ( node.empty() )
		flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
	if ( instance.isSelected() )
		flags |= ImGuiTreeNodeFlags_Selected;
	if ( depth == 1 )
		ImGui::SetNextItemOpen( true, ImGuiCond_Once ); // the map, for convenience
	if ( g_filter[0] != '\0' && !node.empty() )
		ImGui::SetNextItemOpen( true ); // the matches are inside

	const bool childSelected = !instance.isSelected() && instance.childSelected();
	if ( childSelected )
		ImGui::PushStyleColor( ImGuiCol_Text, ImGui::GetStyleColorVec4( ImGuiCol_PlotHistogram ) );
	const bool open = ImGui::TreeNodeEx( static_cast<const void*>( &node ), flags, "%s", node.m_name.empty() ? "(unnamed)" : node.m_name.c_str() ); // a new map has no name yet
	if ( childSelected )
		ImGui::PopStyleColor();
	if ( ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen() )
		select( node );
	if ( open && !node.empty() ) {
		drawChildren( node, depth );
		ImGui::TreePop();
	}
}

} // namespace

// ---- the scene graph's hooks ---------------------------------------------------------------------------

GraphTreeModel* graph_tree_model_new(){
	ASSERT_MESSAGE( g_model == nullptr, "one scene graph tree model at a time" );
	return g_model = new GraphTreeModel;
}

void graph_tree_model_delete( GraphTreeModel* model ){
	if ( model == g_model )
		g_model = nullptr;
	delete model;
	g_visible.clear();
}

void graph_tree_model_insert( GraphTreeModel* model, const scene::Instance& instance ){
	GraphTreeNode* parent = model->findParent( instance.path() );
	parent->insert( new GraphTreeNode( const_cast<scene::Instance&>( instance ), node_get_name_safe( instance.path().top().get() ), instance.path().top().get_pointer() ) );
	node_attach_name_changed_callback( instance.path().top(), SetNameCaller( instance ) );
	g_treeChanged = true;
}

void graph_tree_model_erase( GraphTreeModel* model, const scene::Instance& instance ){
	node_detach_name_changed_callback( instance.path().top(), SetNameCaller( instance ) );
	GraphTreeNode* parent = model->findParent( instance.path() );
	GraphTreeNode::iterator i = parent->find( node_get_name_safe( instance.path().top().get() ), instance.path().top().get_pointer() );
	ASSERT_MESSAGE( i != parent->end(), "GraphTreeModel: erased node not found" );
	GraphTreeNode* node = *i;
	parent->erase( i );
	delete node;
	g_treeChanged = true;
}

// ---- the window ----------------------------------------------------------------------------------------

void EntityList_Construct(){
	GlobalPreferenceSystem().registerPreference( "EntListSearchFromStart", BoolImportStringCaller( g_searchFromStart ), BoolExportStringCaller( g_searchFromStart ) );
}

void EntityList_Destroy(){
}

void EntityList_toggleShown(){
	g_shown = !g_shown;
	UI_requestFrame();
}

void EntityList_draw(){
	if ( !g_shown )
		return;
	ImGui::SetNextWindowSize( ImVec2( 350, 500 ), ImGuiCond_FirstUseEver );
	if ( ImGui::Begin( "Entity List", &g_shown ) ) {
		if ( ImGui::Checkbox( "AutoFocus on Selection", &g_autoFocus ) && g_autoFocus )
			UI_postCall( FocusAllViews );
		ImGui::SameLine();
		if ( ImGui::Button( g_searchFromStart ? "^" : "*" ) ) {
			g_searchFromStart = !g_searchFromStart;
			g_visible.clear();
		}
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( g_searchFromStart ? "Matching names that start with the filter (click: anywhere)"
			                                     : "Matching names containing the filter (click: at the start)" );
		ImGui::SameLine();
		ImGui::SetNextItemWidth( -FLT_MIN );
		if ( ImGui::InputTextWithHint( "##filter", "Filter", g_filter, sizeof( g_filter ), ImGuiInputTextFlags_EscapeClearsAll ) )
			g_visible.clear();
		if ( std::exchange( g_treeChanged, false ) )
			g_visible.clear();

		ImGui::BeginChild( "##tree", ImVec2( 0, 0 ), ImGuiChildFlags_Borders );
		g_rows.clear();
		if ( g_model != nullptr )
			drawChildren( g_model->m_root, 0 );
		ImGui::EndChild();
	}
	ImGui::End();
}
