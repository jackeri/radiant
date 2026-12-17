/*
   Groups: the dialog that asks for a name, and a strip in the views that tells which group is open or selected.
   What groups are and do is in radiant/groups.cpp.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "grouping.h"
#include "ui.h"

#include "commands.h"
#include "groups.h"
#include "linkedgroups.h"
#include "iselection.h"
#include "map.h"
#include "uidialogs.h"
#include "signal/isignal.h"
#include "stream/stringstream.h"

#include "imgui.h"

#include <cstring>
#include <string>
#include <utility>

namespace
{
char g_name[128] = "group";
bool g_dialogRequested = false;
bool g_renaming = false;

/// the name and the number of linked copies
std::string groupTitle( scene::Node& group ){
	std::string title( Group_getName( group ) );
	if ( const std::size_t count = LinkedGroups_count( group ); count > 1 )
		title += " (linked, " + std::to_string( count ) + " copies)";
	return title;
}

/// of the selection, for the strip and the mouse hints; found again when the selection changed, and a little
/// later when the map did
struct Selected
{
	bool dirty = true;
	bool mapChanged = false;
	double time = 0;
	std::size_t count = 0; ///< selected closed groups
	std::string name;      ///< if one
} g_selected;

void selectionChanged( const Selectable& ){
	g_selected.dirty = true;
}

void mapChanged(){
	g_selected.mapChanged = true;
}

const Selected& selected(){
	const double now = ImGui::GetTime();
	if ( g_selected.dirty || ( g_selected.mapChanged && now > g_selected.time + .25 ) ) {
		g_selected = { .dirty = false, .time = now };
		if ( Map_Valid( g_map ) && GlobalSelectionSystem().countSelected() != 0 ) {
			const std::vector<scene::Node*> groups = Groups_selected();
			g_selected.count = groups.size();
			if ( groups.size() == 1 )
				g_selected.name = groupTitle( *groups.front() );
		}
	}
	return g_selected;
}

void createDialog(){
	if ( !Groups_canCreate() ) {
		globalWarningStream() << "Group: nothing is selected that can be grouped\n";
		return;
	}
	strcpy( g_name, "group" );
	g_renaming = false;
	g_dialogRequested = true;
	UI_requestFrame();
}

void renameDialog(){
	const std::vector<scene::Node*> groups = Groups_selected();
	scene::Node* group = !groups.empty() ? groups.front() : Groups_getOpen();
	if ( group == nullptr ) {
		globalWarningStream() << "Rename Group: no group is selected or open\n";
		return;
	}
	strncpy( g_name, Group_getName( *group ), sizeof( g_name ) - 1 );
	g_renaming = true;
	g_dialogRequested = true;
	UI_requestFrame();
}

/// the map file has no way to write a quotation mark in a value
int nameFilter( ImGuiInputTextCallbackData* data ){
	return data->EventChar == '"';
}
} // namespace

void Grouping_draw(){
	if ( std::exchange( g_dialogRequested, false ) )
		ImGui::OpenPopup( "##groupname" );
	ImGui::SetNextWindowPos( ImGui::GetMousePos(), ImGuiCond_Appearing );
	if ( ImGui::BeginPopup( "##groupname" ) ) {
		ImGui::TextUnformatted( g_renaming ? "New name of the group:" : "Name of the group:" );
		if ( ImGui::IsWindowAppearing() )
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth( ImGui::GetFontSize() * 14 );
		bool ok = ImGui::InputText( "##name", g_name, sizeof( g_name ), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_CallbackCharFilter, nameFilter );
		ok |= ImGui::Button( g_renaming ? "Rename" : "Group" );
		ImGui::SameLine();
		if ( ImGui::Button( "Cancel" ) )
			ImGui::CloseCurrentPopup();
		if ( ok ) {
			const std::string name = g_name[0] != '\0' ? g_name : "group";
			UI_postCall( [name, renaming = g_renaming](){ renaming ? Groups_rename( name.c_str() ) : Groups_create( name.c_str() ); } );
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}
}

bool Grouping_isGroupSelected(){
	return selected().count == 1;
}

bool Grouping_drawStrip( const ImVec2& pos, const ImVec2& size, bool camera ){
	scene::Node* open = Groups_getOpen();
	const Selected& selection = selected();
	std::string text;
	if ( open != nullptr )
		text = "Open group: " + groupTitle( *open );
	if ( selection.count == 1 )
		text += ( text.empty() ? "Group: " : "   Selected: " ) + selection.name;
	else if ( selection.count > 1 )
		text += ( text.empty() ? "" : "   Selected: " ) + std::to_string( selection.count ) + " groups";
	if ( text.empty() )
		return false;

	const ImGuiStyle& style = ImGui::GetStyle();
	const float padding = ImGui::GetFontSize() * .5f;
	const ImVec2 textSize = ImGui::CalcTextSize( text.c_str() );
	const float buttonWidth = open != nullptr ? ImGui::CalcTextSize( "Close" ).x + style.FramePadding.x * 2 + padding : 0;
	const float height = ImGui::GetFrameHeight();
	// in 2D under the numbers along the edge
	const ImVec2 min( pos.x + padding * ( camera ? 1 : 8 ), pos.y + ( camera ? padding : height + padding ) );
	const ImVec2 max( min.x + textSize.x + padding * 2 + buttonWidth, min.y + height );
	if ( max.x > pos.x + size.x - height * 2 || max.y > pos.y + size.y )
		return false;
	ImDrawList& drawList = *ImGui::GetWindowDrawList();
	drawList.AddRectFilled( min, max, ImGui::GetColorU32( ImGuiCol_PopupBg, .85f ), style.FrameRounding );
	drawList.AddText( ImVec2( min.x + padding, min.y + ( height - textSize.y ) / 2 ), ImGui::GetColorU32( ImGuiCol_Text ), text.c_str() );
	if ( open == nullptr )
		return false;
	const ImVec2 cursor = ImGui::GetCursorScreenPos();
	ImGui::SetCursorScreenPos( ImVec2( max.x - buttonWidth + padding, min.y ) );
	if ( ImGui::Button( "Close##group" ) )
		UI_postCall( [](){ Groups_close(); } );
	const bool over = ImGui::IsItemHovered() || ImGui::IsItemActive();
	ImGui::SetItemTooltip( "Close the group (Escape with nothing selected)" );
	ImGui::SetCursorScreenPos( cursor );
	return over;
}

void Grouping_construct(){
	Groups_construct();
	GlobalCommands_insert( "GroupCreate", makeCallbackF( createDialog ), Shortcut( "Ctrl+Shift+G" ) );
	GlobalCommands_insert( "GroupRename", makeCallbackF( renameDialog ) );
	GlobalCommands_insert( "TerrainCreate", makeCallbackF( DoNewTerrainDlg ) );
	GlobalCommands_insert( "TerrainFromGround", makeCallbackF( DoTerrainFromGroundDlg ) );
	GlobalCommands_insert( "TerrainSettings", makeCallbackF( DoTerrainSettingsDlg ) );
	GlobalCommands_insert( "TerrainImport", makeCallbackF( DoTerrainImportDlg ) );
	GlobalCommands_insert( "TerrainExport", makeCallbackF( DoTerrainExportDlg ) );
	GlobalSelectionSystem().addSelectionChangeCallback( FreeCaller<void( const Selectable& ), selectionChanged>() );
	AddSceneChangeCallback( FreeCaller<void(), mapChanged>() );
}
