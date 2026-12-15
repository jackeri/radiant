/*
   The shortcuts dialog of the ImGui editor, Help > Shortcuts... (Qt: commandlistdialog.cpp): the commands
   with their keys, filtered by command name or by keys. Edit (or a double click) takes the next key
   pressed; Clear removes the key; Reset gives back the default; Reset All all defaults. A key used by
   another command asks whether to take it from that one. Changed keys are marked with "*". The list is
   also written to commandlist.txt in the settings folder, as in Qt.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "commands.h"
#include "mainframe.h"
#include "uidialogs.h"
#include "shortcut.h"
#include "stream/stringstream.h"
#include "stream/textfilestream.h"

#include "imgui.h"

#include <vector>

namespace
{

CopiedString g_selected;     ///< command of the selected row
CopiedString g_captureFor;   ///< command whose new key is awaited; empty: none

/// Gives \p name the key \p shortcut, an invalid one gives back its default. A key used by another
/// command asks first (as Qt): Yes takes it from that one, No keeps both, Cancel gives up.
void alter( const CopiedString& name, Shortcut shortcut ){
	const auto it = g_shortcuts.find( name );
	if ( it == g_shortcuts.end() )
		return;
	const Shortcut newShortcut = shortcut.isValid() ? shortcut : it->second.accelerator_default;
	for ( auto& [other, value] : g_shortcuts ) {
		if ( other == name || !value.accelerator.isValid() || value.accelerator != newShortcut )
			continue;
		const auto message = StringStream( "The command ", other.c_str(), " is already assigned to the key ",
		                                   Shortcut_displayText( value.accelerator ).c_str(), ".\n\nDo you want to unassign ", other.c_str(), " first?" );
		const EMessageBoxReturn answer = ui_messageBox( message, "Key already used", EMessageBoxType::Question, eIDYES | eIDNO | eIDCANCEL );
		if ( answer == eIDCANCEL )
			return;
		if ( answer == eIDYES ) {
			disconnect_accelerator( other.c_str() );
			value.accelerator = {};
		}
	}
	disconnect_accelerator( name.c_str() );
	it->second.accelerator = newShortcut;
	connect_accelerator( name.c_str() );
}

void clear( const CopiedString& name ){
	disconnect_accelerator( name.c_str() );
	if ( const auto it = g_shortcuts.find( name ); it != g_shortcuts.end() )
		it->second.accelerator = {};
}

void resetAll(){
	if ( ui_messageBox( "Surely reset all shortcuts now?", "Boo!", EMessageBoxType::Question ) != eIDYES )
		return;
	for ( const auto& [name, value] : g_shortcuts ) // first all off, so that no keys conflict while connecting
		if ( value.accelerator != value.accelerator_default )
			disconnect_accelerator( name.c_str() );
	for ( auto& [name, value] : g_shortcuts ) {
		if ( value.accelerator != value.accelerator_default ) {
			value.accelerator = value.accelerator_default;
			connect_accelerator( name.c_str() );
		}
	}
}

void writeCommandList(){
	const auto path = StringStream( SettingsPath_get(), "commandlist.txt" );
	globalOutputStream() << "Writing the command list to " << path << '\n';
	TextFileOutputStream commandList( path );
	if ( commandList.failed() )
		return;
	for ( const auto& [name, value] : g_shortcuts ) {
		int l = strlen( name.c_str() );
		commandList << name.c_str();
		while ( l++ < 32 )
			commandList << ' ';
		commandList << value.accelerator << '\n';
	}
}

int draw(){
	static char s_byName[64], s_byKey[64];
	const float buttons = ImGui::GetFontSize() * 6;
	ImGui::SetNextItemWidth( ImGui::GetContentRegionAvail().x * 0.6f );
	ImGui::InputTextWithHint( "##byname", "by command name", s_byName, sizeof( s_byName ) );
	ImGui::SameLine();
	ImGui::SetNextItemWidth( -buttons - ImGui::GetStyle().ItemSpacing.x );
	ImGui::InputTextWithHint( "##bykey", "by keys", s_byKey, sizeof( s_byKey ) );

	ImGui::BeginChild( "##list", ImVec2( -buttons - ImGui::GetStyle().ItemSpacing.x, 0 ) );
	if ( ImGui::BeginTable( "##commands", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersOuter ) ) {
		ImGui::TableSetupScrollFreeze( 0, 1 );
		ImGui::TableSetupColumn( "Command", ImGuiTableColumnFlags_WidthStretch, 3 );
		ImGui::TableSetupColumn( "Key", ImGuiTableColumnFlags_WidthStretch, 2 );
		ImGui::TableHeadersRow();
		for ( const auto& [name, value] : g_shortcuts ) {
			const std::string keys = Shortcut_displayText( value.accelerator );
			if ( s_byName[0] != '\0' && string_in_string_nocase( name.c_str(), s_byName ) == nullptr )
				continue;
			if ( s_byKey[0] != '\0' && string_in_string_nocase( keys.c_str(), s_byKey ) == nullptr )
				continue;
			ImGui::TableNextColumn();
			if ( ImGui::Selectable( name.c_str(), name == g_selected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick ) ) {
				g_selected = name;
				if ( ImGui::IsMouseDoubleClicked( ImGuiMouseButton_Left ) )
					g_captureFor = name;
			}
			ImGui::TableNextColumn();
			if ( name == g_captureFor )
				ImGui::TextColored( ImGui::GetStyleColorVec4( ImGuiCol_PlotHistogram ), "press a key..." );
			else
				ImGui::Text( "%s%s", keys.c_str(), value.accelerator != value.accelerator_default ? "  *" : "" );
		}
		ImGui::EndTable();
	}
	ImGui::EndChild();

	ImGui::SameLine();
	ImGui::BeginGroup();
	const bool selected = !g_selected.empty();
	ImGui::BeginDisabled( !selected );
	if ( ImGui::Button( g_captureFor.empty() ? "Edit" : "Stop", ImVec2( buttons, 0 ) ) )
		g_captureFor = g_captureFor.empty() ? g_selected : CopiedString();
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled ) )
		ImGui::SetTooltip( "Edit or a double click: the next key pressed becomes the command's (Escape too)\nChanged keys are marked with *" );
	if ( ImGui::Button( "Clear", ImVec2( buttons, 0 ) ) )
		UI_postCall( [name = g_selected](){ clear( name ); } );
	if ( ImGui::Button( "Reset", ImVec2( buttons, 0 ) ) )
		UI_postCall( [name = g_selected](){ alter( name, {} ); } );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "The default key" );
	ImGui::EndDisabled();
	if ( ImGui::Button( "Reset All", ImVec2( buttons, 0 ) ) )
		UI_postCall( resetAll );
	ImGui::Spacing();
	const bool close = ImGui::Button( "Close", ImVec2( buttons, 0 ) );
	ImGui::EndGroup();

	// the awaited key: any key with its modifiers, while no entry is edited
	if ( !g_captureFor.empty() && !ImGui::IsAnyItemActive() ) {
		const Shortcut pressed = Shortcuts_pressed();
		if ( pressed.isValid() ) {
			UI_postCall( [name = g_captureFor, pressed](){ alter( name, pressed ); } );
			g_captureFor = CopiedString();
		}
	}
	else if ( g_captureFor.empty() && !ImGui::IsAnyItemActive() && ImGui::IsKeyPressed( ImGuiKey_Escape ) ) {
		return 1;
	}
	return close ? 1 : 0;
}

} // namespace

void DoCommandListDlg(){
	writeCommandList();
	g_captureFor = CopiedString();
	UI_dialog( "Mapped Commands", 640, 560, draw, 1 );
	g_captureFor = CopiedString();
}
