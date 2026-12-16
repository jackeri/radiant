/*
   The compile windows of the ImGui editor: the build messages of the last compile (Qt: feedbackdialog.cpp)
   and the build menu editor, Build > Customize... (Qt: builddialog.cpp).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "build.h"
#include "buildproject.h"
#include "feedback.h"
#include "qe3.h"
#include "scenelib.h"
#include "xml/xmlparser.h"
#include "xml/xmlwriter.h"
#include "stream/memstream.h"

#include "uidialogs.h"

#include "imgui.h"
#include "imgui_internal.h" // GetActiveID, GetInputTextState

#include <GLFW/glfw3.h>

#include <array>
#include <map>
#include <vector>

// ---- build messages ------------------------------------------------------------------------------------

namespace
{
bool g_feedbackShown = false;
bool g_feedbackFocus = false;
int g_feedbackSelected = -1;
}

void FeedbackWindow_update( bool show ){
	g_feedbackSelected = -1; // the list changed
	if ( show ) {
		g_feedbackShown = true;
		g_feedbackFocus = true;
	}
	UI_requestFrame();
}

void FeedbackWindow_draw(){
	if ( !g_feedbackShown )
		return;
	if ( std::exchange( g_feedbackFocus, false ) )
		ImGui::SetNextWindowFocus();
	ImGui::SetNextWindowSize( ImVec2( 450, 250 ), ImGuiCond_FirstUseEver );
	if ( ImGui::Begin( "Build Messages", &g_feedbackShown ) ) {
		if ( g_feedback.size() == 0 )
			ImGui::TextDisabled( "No messages from the last compile" );
		for ( std::size_t i = 0; i < g_feedback.size(); ++i ) {
			ImGui::PushID( int( i ) );
			if ( ImGui::Selectable( g_feedback.name( i ), g_feedbackSelected == int( i ) ) ) {
				g_feedbackSelected = int( i );
				UI_postCall( [i](){
					g_feedback.select( int( i ) );
					SceneChangeNotify(); // the 2D views draw the highlight
				} );
			}
			ImGui::PopID();
		}
	}
	ImGui::End();
}

// ---- build menu editor ---------------------------------------------------------------------------------

namespace
{

/// what the editor's lists keep between frames
struct BuildMenuEditor
{
	Project::iterator build;                   ///< selected build, or end
	int editedBuild = -1;                      ///< row of the build whose name is edited
	bool focusEdit = false;
	char nameBuffer[256];
	std::vector<std::pair<CopiedString, CopiedString>> constants; ///< variables, [name] = value
	std::map<CopiedString, CopiedString> toolValues;               ///< evaluated tools
	CopiedString newTool;                      ///< name entry of a new tool
	bool changed = false;                      ///< the build list changed (g_build_changed: the commands)
};
BuildMenuEditor* g_editor = nullptr;

void refreshVariables(){
	build_init_variables();
	g_editor->constants.assign( g_build_variables.begin(), g_build_variables.end() );
	build_init_tools();
	g_editor->toolValues.clear();
	for ( const auto& [name, tool] : g_build_tools )
		g_editor->toolValues[name] = g_build_variables[name];
	build_clear_variables();
}

/// the tool's definition as written in build_menu.xml, without the element around it
CopiedString toolXml( const Tool& tool ){
	StringOutputStream stream( 256 );
	{
		XMLStreamWriter writer( stream ); // its destructor writes to the stream
		tool.exportXML( writer );
	}
	const char* end = strchr( stream.c_str(), '>' ); // after the xml header
	return end != nullptr ? end + 1 : stream.c_str();
}

/// parses \p xml as a tool definition
Tool parseTool( const char* xml ){
	const auto text = StringStream( "<var name=\"DUMMY\">", xml, "</var>" );
	BufferInputStream input( text.c_str(), strlen( text.c_str() ) );
	XMLStreamParser parser( input );
	Project project;
	Tools tools;
	ProjectXMLConstructor constructor( project, tools );
	XMLParser importer( constructor );
	parser.exportXML( importer );
	return tools.empty() ? Tool() : std::move( tools.begin()->second );
}

int filterNoNewline( ImGuiInputTextCallbackData* data ){
	return ( data->EventChar == '\n' || data->EventChar == '\r' ) ? 1 : 0;
}

/// a row dropped on another one, applied after the list is drawn
struct RowDrop
{
	int from = -1, to = -1;
	bool copy = false;
};

/// Drag and drop of the rows of one list: a row dropped on another moves there; with Cmd held it is copied.
void rowDragDrop( const char* type, int row, RowDrop& drop ){
	if ( ImGui::BeginDragDropSource() ) {
		ImGui::SetDragDropPayload( type, &row, sizeof( row ) );
		ImGui::TextUnformatted( ImGui::GetIO().KeyCtrl ? "Copy" : "Move" );
		ImGui::EndDragDropSource();
	}
	if ( ImGui::BeginDragDropTarget() ) {
		if ( const ImGuiPayload* payload = ImGui::AcceptDragDropPayload( type ) )
			drop = { *static_cast<const int*>( payload->Data ), row, ImGui::GetIO().KeyCtrl };
		ImGui::EndDragDropTarget();
	}
}

/// applies \p drop to \p list; true if it changed
template<typename List>
bool applyDrop( List& list, const RowDrop& drop ){
	if ( drop.from < 0 || drop.from >= int( list.size() ) || drop.to < 0 || drop.to >= int( list.size() ) )
		return false;
	auto source = std::next( list.begin(), drop.from );
	auto target = std::next( list.begin(), drop.to );
	if ( drop.copy )
		list.insert( target, *source );
	else if ( drop.from != drop.to )
		list.splice( drop.to > drop.from ? std::next( target ) : target, list, source );
	else
		return false;
	return true;
}

void drawBuilds(){
	BuildMenuEditor& e = *g_editor;
	Project& project = g_build_project;
	RowDrop drop;
	int row = 0;
	for ( auto i = project.begin(); i != project.end(); ++row ) {
		ImGui::PushID( row );
		if ( row == e.editedBuild ) {
			if ( std::exchange( e.focusEdit, false ) )
				ImGui::SetKeyboardFocusHere();
			ImGui::SetNextItemWidth( -FLT_MIN );
			ImGui::InputText( "##name", e.nameBuffer, sizeof( e.nameBuffer ), ImGuiInputTextFlags_AutoSelectAll );
			if ( ImGui::IsItemDeactivated() ) {
				e.editedBuild = -1;
				if ( !ImGui::IsKeyPressed( ImGuiKey_Escape ) && !string_equal( e.nameBuffer, i->first.c_str() ) ) {
					i->first = e.nameBuffer;
					e.changed = true;
				}
				if ( i->first.empty() ) { // empty: delete
					if ( e.build == i )
						e.build = project.end();
					i = project.erase( i );
					e.changed = true;
					ImGui::PopID();
					continue;
				}
			}
		}
		else {
			const bool separator = is_separator( i->first, i->second );
			if ( ImGui::Selectable( separator ? "------" : i->first.c_str(), e.build == i, ImGuiSelectableFlags_AllowDoubleClick ) ) {
				e.build = i;
				if ( ImGui::IsMouseDoubleClicked( ImGuiMouseButton_Left ) ) {
					e.editedBuild = row;
					e.focusEdit = true;
					strncpy( e.nameBuffer, i->first.c_str(), sizeof( e.nameBuffer ) - 1 );
					e.nameBuffer[sizeof( e.nameBuffer ) - 1] = '\0';
				}
			}
			if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_DelayNormal ) )
				ImGui::SetTooltip( "Double click: rename (empty: delete). Drag: move, Cmd+drag: copy." );
			rowDragDrop( "BUILD", row, drop );
		}
		ImGui::PopID();
		++i;
	}
	if ( applyDrop( project, drop ) )
		e.changed = true;
	if ( ImGui::Selectable( "+" ) ) { // new build: named in place, removed if left without a name
		project.push_back( BuildPair( "", Build() ) );
		e.build = std::prev( project.end() );
		e.editedBuild = int( project.size() ) - 1;
		e.focusEdit = true;
		e.nameBuffer[0] = '\0';
	}
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "New build (\"-\" without commands: separator)" );
}

void drawCommands(){
	BuildMenuEditor& e = *g_editor;
	if ( e.build == g_build_project.end() ) {
		ImGui::TextDisabled( "Select a build" );
		return;
	}
	static std::map<int, std::array<char, 2048>> s_buffers; // per row
	Build& build = e.build->second;
	RowDrop drop;
	int row = 0;
	bool changed = false;
	for ( auto i = build.begin(); i != build.end(); ++row ) {
		ImGui::PushID( row );
		ImGui::Button( "=" );
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( "Drag: move, Cmd+drag: copy" );
		rowDragDrop( "COMMAND", row, drop );
		ImGui::SameLine();
		auto& buffer = s_buffers[row];
		const ImGuiID id = ImGui::GetID( "##command" );
		if ( ImGui::GetActiveID() != id ) {
			strncpy( buffer.data(), i->c_str(), buffer.size() - 1 );
			buffer.back() = '\0';
		}
		ImGui::SetNextItemWidth( -FLT_MIN );
		ImGui::InputText( "##command", buffer.data(), buffer.size(), ImGuiInputTextFlags_CallbackCharFilter, filterNoNewline );
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_DelayNormal ) )
			ImGui::SetTooltip( "Empty: delete the command" );
		ImGui::PopID();
		if ( ImGui::IsItemDeactivated() && !ImGui::IsKeyPressed( ImGuiKey_Escape ) && !string_equal( buffer.data(), i->c_str() ) ) {
			changed = true;
			if ( buffer[0] == '\0' ) {
				i = build.erase( i );
				continue;
			}
			i->setString( buffer.data() );
		}
		++i;
	}
	if ( applyDrop( build, drop ) )
		changed = true;
	if ( ImGui::Button( "+" ) ) {
		build.push_back( BuildCommand( "" ) );
		changed = true;
	}
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "New command" );
	if ( changed )
		g_build_changed = true;
}

void drawVariables(){
	BuildMenuEditor& e = *g_editor;
	ImGui::TextUnformatted( "Constants (click a name to copy it):" );
	if ( ImGui::BeginTable( "##constants", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV ) ) {
		ImGui::TableSetupColumn( "name", ImGuiTableColumnFlags_WidthFixed );
		ImGui::TableSetupColumn( "value", ImGuiTableColumnFlags_WidthStretch );
		for ( const auto& [name, value] : e.constants ) {
			ImGui::TableNextColumn();
			const auto text = StringStream<64>( '[', name.c_str(), ']' );
			if ( ImGui::Selectable( text ) )
				glfwSetClipboardString( UI_window(), text );
			if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
				ImGui::SetTooltip( "Copy %s", text.c_str() );
			ImGui::TableNextColumn();
			ImGui::TextUnformatted( value.c_str() );
		}
		ImGui::EndTable();
	}

	ImGui::Spacing();
	ImGui::TextUnformatted( "Editables (tools; a tool can use the tools above it):" );
	static std::map<CopiedString, std::array<char, 2048>> s_definitions;
	static std::map<CopiedString, std::array<char, 256>> s_names;
	bool changed = false;
	if ( ImGui::BeginTable( "##tools", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable ) ) {
		ImGui::TableSetupColumn( "name", ImGuiTableColumnFlags_WidthStretch, 1 );
		ImGui::TableSetupColumn( "value", ImGuiTableColumnFlags_WidthStretch, 3 );
		for ( auto i = g_build_tools.begin(); i != g_build_tools.end(); ) {
			const CopiedString name = i->first;
			ImGui::PushID( name.c_str() );
			ImGui::TableNextColumn();
			// the name: a new one renames the tool
			auto& nameBuffer = s_names[name];
			if ( ImGui::GetActiveID() != ImGui::GetID( "##name" ) )
				strncpy( nameBuffer.data(), name.c_str(), nameBuffer.size() - 1 );
			ImGui::SetNextItemWidth( -FLT_MIN );
			ImGui::InputText( "##name", nameBuffer.data(), nameBuffer.size() );
			bool renamed = false;
			if ( ImGui::IsItemDeactivated() && !ImGui::IsKeyPressed( ImGuiKey_Escape ) && nameBuffer[0] != '\0'
			  && !string_equal( nameBuffer.data(), name.c_str() ) && g_build_tools.find( nameBuffer.data() ) == g_build_tools.end() ) {
				auto node = g_build_tools.extract( i );
				node.key() = nameBuffer.data();
				i = g_build_tools.insert( std::move( node ) ).position;
				renamed = changed = true;
			}
			// the value: shown evaluated, edited as its definition
			ImGui::TableNextColumn();
			auto& definition = s_definitions[name];
			const ImGuiID id = ImGui::GetID( "##value" );
			if ( ImGui::GetActiveID() != id ) {
				const auto value = e.toolValues.find( name );
				strncpy( definition.data(), value != e.toolValues.end() ? value->second.c_str() : "", definition.size() - 1 );
				definition.back() = '\0';
			}
			ImGui::SetNextItemWidth( -FLT_MIN );
			const bool wasActive = ImGui::GetActiveID() == id;
			ImGui::InputText( "##value", definition.data(), definition.size(), ImGuiInputTextFlags_CallbackCharFilter, filterNoNewline );
			if ( ImGui::IsItemActivated() && !wasActive ) {
				// edit the definition, not the value: [variables] and conditions stay
				const auto xml = toolXml( i->second );
				strncpy( definition.data(), xml.c_str(), definition.size() - 1 );
				definition.back() = '\0';
				if ( ImGuiInputTextState* state = ImGui::GetInputTextState( id ) )
					state->ReloadUserBufAndSelectAll();
			}
			if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_DelayNormal ) )
				ImGui::SetTooltip( "Shown evaluated; edited as its definition (<cond>, <var> elements)" );
			if ( ImGui::IsItemDeactivated() && !ImGui::IsKeyPressed( ImGuiKey_Escape ) && !renamed ) {
				if ( !string_equal( definition.data(), toolXml( i->second ).c_str() ) ) {
					i->second = parseTool( definition.data() );
					changed = true;
				}
			}
			ImGui::PopID();
			++i;
		}
		// a new tool
		ImGui::TableNextColumn();
		static char s_newName[256];
		ImGui::SetNextItemWidth( -FLT_MIN );
		if ( ImGui::InputTextWithHint( "##new", "+ new tool", s_newName, sizeof( s_newName ), ImGuiInputTextFlags_EnterReturnsTrue )
		  && s_newName[0] != '\0' && g_build_tools.find( s_newName ) == g_build_tools.end() ) {
			g_build_tools[s_newName]; // insert
			s_newName[0] = '\0';
			changed = true;
		}
		ImGui::TableNextColumn();
		ImGui::EndTable();
	}
	if ( changed ) {
		g_tools_changed = true;
		s_names.clear();
		s_definitions.clear();
		refreshVariables();
	}
}

int drawBuildMenuEditor(){
	const float buttonsWidth = ImGui::GetFontSize() * 6;
	int result = 0;
	ImGui::BeginChild( "##lists", ImVec2( -buttonsWidth - ImGui::GetStyle().ItemSpacing.x, 0 ) );
	ImGui::SeparatorText( "Build menu" );
	ImGui::BeginChild( "##builds", ImVec2( 0, ImGui::GetTextLineHeightWithSpacing() * 12 ), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY );
	drawBuilds();
	ImGui::EndChild();
	ImGui::SeparatorText( "Commandline" );
	drawCommands();
	ImGui::Spacing();
	if ( ImGui::CollapsingHeader( "Build Variables" ) )
		drawVariables();
	ImGui::EndChild();

	ImGui::SameLine();
	ImGui::BeginGroup();
	if ( ImGui::Button( "OK", ImVec2( buttonsWidth, 0 ) ) )
		result = eIDOK;
	if ( ImGui::Button( "Cancel", ImVec2( buttonsWidth, 0 ) ) )
		result = eIDCANCEL;
	if ( ImGui::Button( "Reset", ImVec2( buttonsWidth, 0 ) ) )
		result = eIDNO;
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Reset to editor start state" );
	ImGui::EndGroup();
	return result;
}

} // namespace

void DoBuildMenu(){
	Project bakProj = g_build_project;
	const size_t bakLastIdx = Project_find( g_build_project, g_lastExecutedBuild );
	Tools bakTools( g_build_tools );
	const bool bakBuildChanged = g_build_changed, bakToolsChanged = g_tools_changed;

	BuildMenuEditor editor;
	editor.build = g_build_project.end();
	g_editor = &editor;
	refreshVariables();
	const int ret = UI_dialog( "Build Menu", 700, 500, drawBuildMenuEditor, eIDCANCEL );
	g_editor = nullptr;

	if ( ret == eIDCANCEL ) {
		// always: after an earlier change g_build_changed is set already and does not tell whether there is a new one
		g_build_project.swap( bakProj );
		g_lastExecutedBuild = std::next( g_build_project.cbegin(), bakLastIdx );
		g_build_tools.swap( bakTools );
		g_build_changed = bakBuildChanged;
		g_tools_changed = bakToolsChanged;
	}
	else if ( ret == eIDNO ) { // reset
		build_commands_clear();
		LoadBuildMenu();
	}
	else if ( editor.changed || g_tools_changed ) {
		g_build_changed = true;
	}
}
