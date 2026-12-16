/*
   Layers window of the ImGui editor (Qt: layerswindow.cpp). Each layer of the map is a row: the current
   layer mark (in the layer's colour), the name in the layer tree, the select button and the visibility
   check box. Clicking select selects the layer's nodes; with Cmd it adds them, with Option it deselects
   them, with Shift it moves the selection into the layer. A layer dragged onto another becomes its sub
   layer, onto the upper or lower edge of a row its sibling before or after it; dropped below the list,
   the last top layer. The right click menu moves the selection,
   adds, deletes, renames and colours layers. Shift+Q opens the "move to layer" menu at the mouse.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "layers.h"
#include "layerops.h"
#include "layerswindow.h"
#include "commands.h"
#include "iselection.h"
#include "map.h"
#include "mapfile.h"
#include "mainframe.h"
#include "uidialogs.h"
#include "math/vector.h"
#include "stream/stringstream.h"
#include "generic/callback.h"
#include "signal/signal.h"

#include "imgui.h"

#include <unordered_set>

namespace
{

bool g_shown = false;
bool g_focusRequested = false;
std::unordered_set<const Layer*> g_hidden; ///< layers hidden by this window
bool g_moveToMenuRequested = false;

/// a layer move by drag and drop, applied after the list is drawn
Layer* g_dragged = nullptr;
Layer* g_dropTarget = nullptr;   ///< the layer dropped on; the layers root for the top
enum class DropPlace { into, before, after };
DropPlace g_dropPlace = DropPlace::into; ///< as the last sub layer of the target, or its sibling
bool g_dropped = false;

/// layer name dialog state
Layer* g_renamed = nullptr;      ///< the renamed layer; null: a new layer
Layer* g_newParent = nullptr;    ///< parent of a new layer
char g_nameBuffer[128];
bool g_nameDialog = false;

Layers* layers(){
	return Node_getLayers( GlobalSceneGraph().root() );
}

/// A change of the layers is a change of the map: without this, Save does nothing after layer work alone
/// (as in Qt, which loses it). There is no undo for it.
void layersChanged(){
	if ( MapFile* map = Node_getMapFile( GlobalSceneGraph().root() ) )
		map->setUnsaved();
}

void assignSelection( Layer* layer ){
	if ( GlobalSelectionSystem().countSelected() == 0 )
		return;
	Layers_assignSelection( layer );
	layersChanged();
}

void mapValidChanged(){
	g_hidden.clear(); // a new map: its layers are shown
}

void setVisible( const std::vector<Layer*>& list, bool visible ){
	for ( Layer* layer : list ) {
		if ( visible )
			g_hidden.erase( layer );
		else
			g_hidden.insert( layer );
	}
	Layers_setVisible( list, visible );
}

void setVisibleAll( bool visible ){
	std::vector<Layer*> all;
	layers()->forEach( [&all]( Layer& layer ){ all.push_back( &layer ); } );
	setVisible( all, visible );
}

void openNameDialog( Layer* renamed, Layer* parent ){
	g_renamed = renamed;
	g_newParent = parent;
	strncpy( g_nameBuffer, renamed != nullptr ? renamed->m_name.c_str() : "UnnamedLayer", sizeof( g_nameBuffer ) - 1 );
	g_nameDialog = true;
}

void applyName(){
	std::string name( g_nameBuffer );
	std::erase( name, '"' ); // the map format's string bounds
	if ( name.empty() )
		return;
	if ( g_renamed != nullptr ) {
		g_renamed->m_name = name.c_str();
	}
	else {
		Layer* parent = g_newParent != nullptr ? g_newParent : layers();
		parent->m_children.emplace_back( name.c_str(), parent );
		layers()->m_currentLayer = &parent->m_children.back(); // a new layer is current
	}
	layersChanged();
}

void deleteLayer( Layer* layer ){
	Layers& root = *layers();
	const std::vector<Layer*> deleted = Layer_withChildren( *layer );
	// the current layer receives the nodes: not one of the deleted
	if ( std::ranges::find( deleted, root.m_currentLayer ) != deleted.cend() )
		root.m_currentLayer = &root.m_children.front();
	Layers_reassignNodes( deleted, root.m_currentLayer );
	for ( Layer* l : deleted )
		g_hidden.erase( l );
	auto& siblings = layer->m_parent->m_children;
	siblings.erase( std::ranges::find_if( siblings, [layer]( const Layer& l ){ return &l == layer; } ) );
	layersChanged();
}

void chooseColour( Layer* layer ){
	Vector3 colour( layer->m_color[0] / 255.f, layer->m_color[1] / 255.f, layer->m_color[2] / 255.f );
	if ( ui_colorDialog( colour ) ) {
		for ( int i = 0; i < 3; ++i )
			layer->m_color[i] = colour[i] * 255;
		layersChanged();
	}
}

bool isAncestor( const Layer* ancestor, const Layer* layer ){
	for ( ; layer != nullptr; layer = layer->m_parent )
		if ( layer == ancestor )
			return true;
	return false;
}

/// moves g_dragged to the end of g_dropTarget's sub layers, or before or after g_dropTarget
void applyDrop(){
	if ( g_dragged == nullptr || g_dropTarget == nullptr || g_dragged == g_dropTarget )
		return;
	Layer* parent = g_dropPlace == DropPlace::into ? g_dropTarget : g_dropTarget->m_parent;
	if ( parent == nullptr || isAncestor( g_dragged, parent ) )
		return;
	auto& source = g_dragged->m_parent->m_children;
	const auto it = std::ranges::find_if( source, []( const Layer& l ){ return &l == g_dragged; } );
	auto position = parent->m_children.end();
	if ( g_dropPlace != DropPlace::into ) {
		position = std::ranges::find_if( parent->m_children, []( const Layer& l ){ return &l == g_dropTarget; } );
		if ( g_dropPlace == DropPlace::after )
			++position;
	}
	parent->m_children.splice( position, source, it );
	g_dragged->m_parent = parent;
	layersChanged();
}

void dragDrop( Layer& layer ){
	if ( ImGui::BeginDragDropSource() ) {
		Layer* p = &layer;
		ImGui::SetDragDropPayload( "LAYER", &p, sizeof( p ) );
		ImGui::Text( "Move %s", layer.m_name.c_str() );
		ImGui::EndDragDropSource();
	}
	if ( ImGui::BeginDragDropTarget() ) {
		// the upper and lower quarters of the row: before or after it, as a sibling; else inside it
		const ImVec2 min = ImGui::GetItemRectMin(), max = ImGui::GetItemRectMax();
		const float y = ImGui::GetMousePos().y, quarter = ( max.y - min.y ) / 4;
		const DropPlace place = y < min.y + quarter ? DropPlace::before : y > max.y - quarter ? DropPlace::after : DropPlace::into;
		if ( const ImGuiPayload* payload = ImGui::AcceptDragDropPayload( "LAYER", ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect ) ) {
			const ImU32 colour = ImGui::GetColorU32( ImGuiCol_DragDropTarget );
			const float left = ImGui::GetWindowPos().x, right = left + ImGui::GetWindowWidth(); // the whole row
			ImDrawList* draw = ImGui::GetForegroundDrawList();
			if ( place == DropPlace::into )
				draw->AddRect( ImVec2( min.x, min.y ), ImVec2( right, max.y ), colour, 0.f, ImDrawFlags_None, 2.f );
			else
				draw->AddLine( ImVec2( left, place == DropPlace::before ? min.y : max.y ), ImVec2( right, place == DropPlace::before ? min.y : max.y ), colour, 2.f );
			if ( payload->IsDelivery() ) {
				g_dragged = *static_cast<Layer* const*>( payload->Data );
				g_dropTarget = &layer;
				g_dropPlace = place;
				g_dropped = true;
			}
		}
		ImGui::EndDragDropTarget();
	}
}

void contextMenu( Layer* layer ){
	Layers& root = *layers();
	if ( ImGui::MenuItem( "Move Selection to This Layer", nullptr, false, layer != nullptr ) )
		assignSelection( layer );
	if ( ImGui::MenuItem( "New Layer" ) )
		openNameDialog( nullptr, layer );
	const bool onlyTop = layer != nullptr && layer->m_parent == &root && root.m_children.size() == 1;
	if ( ImGui::MenuItem( "Delete", nullptr, false, layer != nullptr && !onlyTop ) )
		UI_postCall( [layer](){ deleteLayer( layer ); } );
	if ( ImGui::MenuItem( "Rename", nullptr, false, layer != nullptr ) )
		openNameDialog( layer, nullptr );
	if ( ImGui::MenuItem( "Color", nullptr, false, layer != nullptr ) )
		UI_postCall( [layer](){ chooseColour( layer ); } );
}

/// the select button's action, by the modifiers held
const char* selectLabel(){
	const ImGuiIO& io = ImGui::GetIO();
	return io.KeyShift ? "->" : io.KeyCtrl ? "+" : io.KeyAlt ? "-" : "Sel";
}

void drawLayer( Layer& layer ){
	Layers& root = *layers();
	ImGui::PushID( &layer );
	ImGui::TableNextRow();

	// current
	ImGui::TableNextColumn();
	const bool coloured = layer.m_color[0] != 0 || layer.m_color[1] != 0 || layer.m_color[2] != 0;
	if ( coloured )
		ImGui::TableSetBgColor( ImGuiTableBgTarget_CellBg, IM_COL32( layer.m_color[0], layer.m_color[1], layer.m_color[2], 255 ) );
	if ( ImGui::RadioButton( "##current", root.m_currentLayer == &layer ) )
		root.m_currentLayer = &layer;
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Set current layer" );

	// name
	ImGui::TableNextColumn();
	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_OpenOnArrow;
	if ( layer.m_children.empty() )
		flags |= ImGuiTreeNodeFlags_Leaf;
	const bool open = ImGui::TreeNodeEx( "##layer", flags, "%s", layer.m_name.c_str() );
	dragDrop( layer );
	if ( ImGui::BeginPopupContextItem( "##menu" ) ) {
		contextMenu( &layer );
		ImGui::EndPopup();
	}

	// select
	ImGui::TableNextColumn();
	if ( ImGui::SmallButton( selectLabel() ) ) {
		const ImGuiIO& io = ImGui::GetIO();
		const bool shift = io.KeyShift, ctrl = io.KeyCtrl, alt = io.KeyAlt;
		Layer* p = &layer;
		UI_postCall( [p, shift, ctrl, alt](){
			if ( shift ) {
				assignSelection( p );
			}
			else {
				if ( !ctrl && !alt )
					GlobalSelectionSystem().setSelectedAll( false );
				Layers_select( Layer_withChildren( *p ), !alt );
			}
		} );
	}
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Click: select\nCmd: add to the selection\nOption: deselect\nShift: move the selection to this layer" );

	// visible
	ImGui::TableNextColumn();
	bool visible = !g_hidden.contains( &layer );
	if ( ImGui::Checkbox( "##visible", &visible ) ) {
		Layer* p = &layer;
		UI_postCall( [p, visible](){ setVisible( Layer_withChildren( *p ), visible ); } );
	}
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Visible (with the sub layers)" );

	if ( open ) {
		for ( Layer& child : layer.m_children )
			drawLayer( child );
		ImGui::TreePop();
	}
	ImGui::PopID();
}

void drawNameDialog(){
	if ( std::exchange( g_nameDialog, false ) )
		ImGui::OpenPopup( "Layer Name" );
	ImGui::SetNextWindowPos( ImGui::GetMousePos(), ImGuiCond_Appearing );
	if ( ImGui::BeginPopup( "Layer Name" ) ) {
		ImGui::TextUnformatted( "Enter layer name:" );
		if ( ImGui::IsWindowAppearing() )
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth( ImGui::GetFontSize() * 14 );
		bool ok = ImGui::InputText( "##name", g_nameBuffer, sizeof( g_nameBuffer ), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll );
		ok |= ImGui::Button( "OK" );
		ImGui::SameLine();
		if ( ImGui::Button( "Cancel" ) )
			ImGui::CloseCurrentPopup();
		if ( ok ) {
			applyName();
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
}

/// the "move to layer" menu at the mouse (Shift+Q)
void drawMoveToMenu(){
	if ( std::exchange( g_moveToMenuRequested, false ) )
		ImGui::OpenPopup( "##movetolayer" );
	if ( ImGui::BeginPopup( "##movetolayer" ) ) {
		const bool selection = GlobalSelectionSystem().countSelected() != 0;
		layers()->forEach( [selection]( Layer& layer ){
			if ( ImGui::MenuItem( StringStream<128>( "-> ", layer.m_name.c_str() ), nullptr, false, selection ) )
				assignSelection( &layer );
		} );
		ImGui::EndPopup();
	}
}

} // namespace

void LayersBrowser_ToggleShow(){
	g_shown = !g_shown;
	g_focusRequested = g_shown;
	UI_requestFrame();
}

void Layers_registerCommands(){
	GlobalCommands_insert( "ExpandSelectionToLayers", makeCallbackF( Scene_ExpandSelectionToLayers ), Shortcut( "Ctrl+Q" ) );
	GlobalCommands_insert( "LayersMenu", makeCallbackF( +[](){
		g_moveToMenuRequested = true;
		UI_requestFrame();
	} ), Shortcut( "Shift+Q" ) );
	Map_addValidCallback( g_map, FreeCaller<void(), mapValidChanged>() );
}

void Layers_registerShortcuts(){
	command_connect_accelerator( "LayersMenu" );
}

void LayersWindow_draw(){
	if ( !Map_Valid( g_map ) || layers() == nullptr )
		return;
	drawMoveToMenu();
	if ( !g_shown )
		return;
	if ( std::exchange( g_focusRequested, false ) )
		ImGui::SetNextWindowFocus();
	ImGui::SetNextWindowSize( ImVec2( 300, 400 ), ImGuiCond_FirstUseEver );
	if ( ImGui::Begin( "Layers", &g_shown ) ) {
		const float buttons = ImGui::GetFrameHeightWithSpacing();
		ImGui::BeginChild( "##list", ImVec2( 0, -buttons ), ImGuiChildFlags_Borders );
		if ( ImGui::BeginTable( "##layers", 4, ImGuiTableFlags_RowBg ) ) {
			ImGui::TableSetupColumn( "current", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_IndentDisable );
			ImGui::TableSetupColumn( "name", ImGuiTableColumnFlags_WidthStretch | ImGuiTableColumnFlags_IndentEnable ); // the tree is here
			ImGui::TableSetupColumn( "select", ImGuiTableColumnFlags_WidthFixed );
			ImGui::TableSetupColumn( "visible", ImGuiTableColumnFlags_WidthFixed );
			for ( Layer& layer : layers()->m_children )
				drawLayer( layer );
			ImGui::EndTable();
		}
		// below the list: drop a layer here to make it a top layer; right click for a new top layer
		ImGui::Dummy( ImVec2( ImGui::GetContentRegionAvail().x, std::max( ImGui::GetContentRegionAvail().y, ImGui::GetFrameHeight() ) ) );
		if ( ImGui::BeginDragDropTarget() ) {
			if ( const ImGuiPayload* payload = ImGui::AcceptDragDropPayload( "LAYER" ) ) {
				g_dragged = *static_cast<Layer* const*>( payload->Data );
				g_dropTarget = layers();
				g_dropPlace = DropPlace::into;
				g_dropped = true;
			}
			ImGui::EndDragDropTarget();
		}
		if ( ImGui::BeginPopupContextItem( "##emptymenu" ) ) {
			contextMenu( nullptr );
			ImGui::EndPopup();
		}
		ImGui::EndChild();
		if ( std::exchange( g_dropped, false ) )
			applyDrop();

		if ( ImGui::Button( "New Layer" ) )
			openNameDialog( nullptr, nullptr );
		ImGui::SameLine();
		if ( ImGui::Button( "Show All" ) )
			UI_postCall( [](){ setVisibleAll( true ); } );
		ImGui::SameLine();
		if ( ImGui::Button( "Hide All" ) )
			UI_postCall( [](){ setVisibleAll( false ); } );
		drawNameDialog();
	}
	ImGui::End();
}
