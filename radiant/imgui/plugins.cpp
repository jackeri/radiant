/*
   Plugins in the ImGui editor: the Plugins menu, the plugin API's dialog functions and the dialog contents
   plugins describe with UIForm (include/iuiform.h), drawn here with ImGui as modal dialogs or windows.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "problemlist.h"

#include "qerplugin.h"
#include "iuiform.h"
#include "pluginmanager.h"
#include "uidialogs.h"
#include "uimenu.h"
#include "commands.h"
#include "stream/stringstream.h"

#include "imgui.h"
#include "imgui_internal.h" // GetActiveID, FindRenderedTextEnd

#include <algorithm>
#include <cstring>
#include <set>
#include <stack>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{

// ---- UIForm with ImGui ---------------------------------------------------------------------------------

/// edited text of the entries, by ImGui id, while they are active
std::unordered_map<ImGuiID, std::string> g_entryText;
/// values set by a posted file or folder dialog: their next pathEntry() reports the change
std::set<const void*> g_changedPaths;

int textCallback( ImGuiInputTextCallbackData* data ){
	if ( data->EventFlag == ImGuiInputTextFlags_CallbackResize ) {
		auto* text = static_cast<std::string*>( data->UserData );
		text->resize( data->BufTextLen );
		data->Buf = text->data();
	}
	return 0;
}

class ImGuiForm final : public UIForm
{
	float m_nextWidth = 0; ///< em, 0: the default
	std::vector<bool> m_groupDisabled; ///< per open group: it disabled its contents

	void applyWidth( float defaultEms = 12 ){
		const float ems = m_nextWidth != 0 ? m_nextWidth : defaultEms;
		m_nextWidth = 0;
		ImGui::SetNextItemWidth( ems * ImGui::GetFontSize() );
	}
	/// an entry for \p value: true when edited and left (or Return pressed), not when Escape cancels
	bool entry( const char* label, CopiedString& value ){
		const ImGuiID id = ImGui::GetID( label );
		std::string& text = g_entryText[id];
		if ( ImGui::GetActiveID() != id )
			text = value.c_str();
		ImGui::InputText( label, text.data(), text.capacity() + 1, ImGuiInputTextFlags_CallbackResize, textCallback, &text );
		if ( ImGui::IsItemDeactivatedAfterEdit() && !ImGui::IsKeyPressed( ImGuiKey_Escape ) && text != value.c_str() ) {
			value = text.c_str();
			return true;
		}
		return false;
	}
public:
	void label( const char* text ) override {
		if ( ImGui::GetCurrentWindow()->DC.IsSameLine ) // beside a widget: wrapping would break it after each letter
			ImGui::TextUnformatted( text );
		else
			ImGui::TextWrapped( "%s", text );
	}
	void separator( const char* title ) override {
		if ( title != nullptr )
			ImGui::SeparatorText( title );
		else
			ImGui::Separator();
	}
	void sameLine() override {
		ImGui::SameLine();
	}
	void nextWidth( float ems ) override {
		m_nextWidth = ems;
	}
	void tooltip( const char* text ) override {
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled ) )
			ImGui::SetTooltip( "%s", text );
	}
	bool beginGroup( const char* title, bool* enabled ) override {
		bool changed = false;
		if ( enabled != nullptr )
			changed = ImGui::Checkbox( title, enabled );
		else
			ImGui::SeparatorText( title );
		ImGui::PushID( title );
		ImGui::Indent();
		const bool disable = enabled != nullptr && !*enabled;
		if ( disable )
			ImGui::BeginDisabled();
		m_groupDisabled.push_back( disable );
		return changed;
	}
	void endGroup() override {
		if ( m_groupDisabled.empty() )
			return;
		if ( m_groupDisabled.back() )
			ImGui::EndDisabled();
		m_groupDisabled.pop_back();
		ImGui::Unindent();
		ImGui::PopID();
	}
	void beginDisabled( bool disabled ) override {
		ImGui::BeginDisabled( disabled );
	}
	void endDisabled() override {
		ImGui::EndDisabled();
	}

	bool button( const char* label ) override {
		m_nextWidth = 0;
		return ImGui::Button( label );
	}
	bool checkbox( const char* label, bool& value ) override {
		return ImGui::Checkbox( label, &value );
	}
	bool radio( const char* label, int& value, int buttonValue ) override {
		return ImGui::RadioButton( label, &value, buttonValue );
	}
	bool combo( const char* label, int& index, const std::vector<CopiedString>& items ) override {
		applyWidth();
		bool changed = false;
		const char* preview = index >= 0 && index < int( items.size() ) ? items[index].c_str() : "";
		if ( ImGui::BeginCombo( label, preview ) ) {
			for ( int i = 0; i < int( items.size() ); ++i ) {
				if ( ImGui::Selectable( items[i].c_str(), i == index ) && i != index ) {
					index = i;
					changed = true;
				}
			}
			ImGui::EndCombo();
		}
		return changed;
	}
	bool comboEntry( const char* label, CopiedString& value, const std::vector<CopiedString>& items ) override {
		const float arrow = ImGui::GetFrameHeight();
		const float ems = m_nextWidth != 0 ? m_nextWidth : 12;
		m_nextWidth = 0;
		ImGui::PushID( label );
		ImGui::SetNextItemWidth( ems * ImGui::GetFontSize() - arrow );
		bool changed = entry( "##entry", value );
		ImGui::SameLine( 0, 0 );
		if ( ImGui::BeginCombo( "##items", nullptr, ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft ) ) {
			for ( const CopiedString& item : items ) {
				if ( ImGui::Selectable( item.c_str(), item == value ) && item != value ) {
					value = item;
					changed = true;
				}
			}
			ImGui::EndCombo();
		}
		ImGui::PopID();
		if ( const char* end = ImGui::FindRenderedTextEnd( label ); end != label ) {
			ImGui::SameLine( 0, ImGui::GetStyle().ItemInnerSpacing.x );
			ImGui::TextUnformatted( label, end );
		}
		return changed;
	}
	bool intEntry( const char* label, int& value, int min, int max, int step ) override {
		applyWidth( 8 );
		const bool changed = ImGui::InputInt( label, &value, step, step * 10 );
		value = std::clamp( value, min, max );
		return changed;
	}
	bool floatEntry( const char* label, float& value, float min, float max, float step, const char* format ) override {
		applyWidth( 8 );
		const bool changed = ImGui::InputFloat( label, &value, step, step * 10, format );
		value = std::clamp( value, min, max );
		return changed;
	}
	bool slider( const char* label, int& value, int min, int max, const char* format ) override {
		applyWidth();
		return ImGui::SliderInt( label, &value, min, max, format, ImGuiSliderFlags_AlwaysClamp );
	}
	bool floatSlider( const char* label, float& value, float min, float max, const char* format ) override {
		applyWidth();
		return ImGui::SliderFloat( label, &value, min, max, format, ImGuiSliderFlags_AlwaysClamp );
	}
	bool textEntry( const char* label, CopiedString& value ) override {
		applyWidth();
		return entry( label, value );
	}
	bool pathEntry( const char* label, CopiedString& value, const char* pattern, bool open ) override {
		const float button = ImGui::CalcTextSize( "..." ).x + ImGui::GetStyle().FramePadding.x * 2;
		const float ems = m_nextWidth != 0 ? m_nextWidth : 20;
		m_nextWidth = 0;
		ImGui::PushID( label );
		ImGui::SetNextItemWidth( ems * ImGui::GetFontSize() - button - ImGui::GetStyle().ItemInnerSpacing.x );
		bool changed = entry( "##path", value );
		ImGui::SameLine( 0, ImGui::GetStyle().ItemInnerSpacing.x );
		if ( ImGui::Button( "..." ) ) {
			UI_postCall( [&value, pattern = CopiedString( pattern != nullptr ? pattern : "" ), folder = pattern == nullptr, open, title = CopiedString( label )](){
				const char* chosen = folder ? UI_folderDialog( title.c_str(), value.c_str() )
				                            : ui_fileDialog( open, title.c_str(), value.c_str(), pattern.c_str() );
				if ( chosen != nullptr && value != chosen ) {
					value = chosen;
					g_changedPaths.insert( &value );
				}
			} );
		}
		ImGui::PopID();
		if ( const char* end = ImGui::FindRenderedTextEnd( label ); end != label ) {
			ImGui::SameLine( 0, ImGui::GetStyle().ItemInnerSpacing.x );
			ImGui::TextUnformatted( label, end );
		}
		return g_changedPaths.erase( &value ) != 0 || changed;
	}
	bool colour( const char* label, Vector3& value ) override {
		return ImGui::ColorEdit3( label, value.data(), ImGuiColorEditFlags_NoInputs );
	}
	bool list( const char* label, int& selected, const std::vector<CopiedString>& items, int rows ) override {
		const float ems = m_nextWidth != 0 ? m_nextWidth : 16;
		m_nextWidth = 0;
		bool changed = false;
		if ( ImGui::BeginListBox( label, ImVec2( ems * ImGui::GetFontSize(), rows * ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().FramePadding.y * 2 ) ) ) {
			for ( int i = 0; i < int( items.size() ); ++i ) {
				ImGui::PushID( i );
				if ( ImGui::Selectable( items[i].c_str(), i == selected ) && i != selected ) {
					selected = i;
					changed = true;
				}
				ImGui::PopID();
			}
			ImGui::EndListBox();
		}
		return changed;
	}
	bool table( const char* label, const std::vector<CopiedString>& columns, const std::vector<std::vector<CopiedString>>& rows,
	            int& selected, int visibleRows, int sortColumn, bool sortDescending ) override {
		const int columnCount = int( columns.size() );
		if ( columnCount == 0 )
			return false;
		const float width = m_nextWidth != 0 ? m_nextWidth * ImGui::GetFontSize() : 0;
		m_nextWidth = 0;
		const float height = ( visibleRows + 1 ) * ImGui::GetTextLineHeightWithSpacing() + ImGui::GetStyle().CellPadding.y * 2;
		if ( !ImGui::BeginTable( label, columnCount, ImGuiTableFlags_Sortable | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY
		                       | ImGuiTableFlags_BordersOuter | ImGuiTableFlags_SizingFixedFit, ImVec2( width, height ) ) )
			return false;
		if ( ImGui::IsWindowAppearing() )
			ImGui::SetWindowFocus(); // Up / Down work at once
		ImGui::TableSetupScrollFreeze( 0, 1 );
		for ( int c = 0; c < columnCount; ++c ) {
			ImGuiTableColumnFlags flags = ImGuiTableColumnFlags_None;
			if ( c == sortColumn )
				flags |= ImGuiTableColumnFlags_DefaultSort | ( sortDescending ? ImGuiTableColumnFlags_PreferSortDescending : 0 );
			ImGui::TableSetupColumn( columns[c].c_str(), flags );
		}
		ImGui::TableHeadersRow();

		// the order of the rows, kept while the sort and the row count stay
		struct Order { std::vector<int> rows; std::size_t count = std::size_t( -1 ); };
		static std::unordered_map<ImGuiID, Order> s_orders;
		Order& order = s_orders[ImGui::GetID( "##order" )];
		ImGuiTableSortSpecs* sort = ImGui::TableGetSortSpecs();
		if ( order.count != rows.size() || ( sort != nullptr && sort->SpecsDirty ) ) {
			order.count = rows.size();
			order.rows.resize( rows.size() );
			for ( int i = 0; i < int( rows.size() ); ++i )
				order.rows[i] = i;
			if ( sort != nullptr && sort->SpecsCount > 0 ) {
				const int column = sort->Specs[0].ColumnIndex;
				const bool descending = sort->Specs[0].SortDirection == ImGuiSortDirection_Descending;
				const auto cell = [&rows, column]( int row ) -> const char* {
					return column < int( rows[row].size() ) ? rows[row][column].c_str() : "";
				};
				const auto less = [&]( int a, int b ){
					const char* x = cell( a );
					const char* y = cell( b );
					char* xEnd;
					char* yEnd;
					const double xn = strtod( x, &xEnd ), yn = strtod( y, &yEnd );
					if ( xEnd != x && *xEnd == '\0' && yEnd != y && *yEnd == '\0' ) // both numbers
						return xn < yn;
					return string_less( x, y );
				};
				std::ranges::stable_sort( order.rows, [&]( int a, int b ){ return descending ? less( b, a ) : less( a, b ); } );
			}
			if ( sort != nullptr )
				sort->SpecsDirty = false;
		}

		bool changed = false;
		// Up / Down move the selection in the shown order
		int scrollTo = -1;
		if ( ImGui::IsWindowFocused() && !ImGui::IsAnyItemActive() && !order.rows.empty() ) {
			const int step = ImGui::IsKeyPressed( ImGuiKey_DownArrow ) ? 1 : ImGui::IsKeyPressed( ImGuiKey_UpArrow ) ? -1 : 0;
			if ( step != 0 ) {
				const auto at = std::ranges::find( order.rows, selected );
				const int position = at == order.rows.end() ? ( step > 0 ? 0 : int( order.rows.size() ) - 1 )
				                                             : std::clamp( int( at - order.rows.begin() ) + step, 0, int( order.rows.size() ) - 1 );
				if ( order.rows[position] != selected ) {
					selected = order.rows[position];
					changed = true;
				}
				scrollTo = position;
			}
		}

		ImGuiListClipper clipper;
		clipper.Begin( int( order.rows.size() ) );
		if ( scrollTo >= 0 )
			clipper.IncludeItemByIndex( scrollTo );
		while ( clipper.Step() ) {
			for ( int position = clipper.DisplayStart; position < clipper.DisplayEnd; ++position ) {
				const int row = order.rows[position];
				ImGui::TableNextRow();
				ImGui::PushID( row );
				for ( int c = 0; c < columnCount; ++c ) {
					ImGui::TableSetColumnIndex( c );
					const char* text = c < int( rows[row].size() ) ? rows[row][c].c_str() : "";
					if ( c == 0 ) {
						if ( ImGui::Selectable( text, row == selected, ImGuiSelectableFlags_SpanAllColumns ) && row != selected ) {
							selected = row;
							changed = true;
						}
						if ( position == scrollTo )
							ImGui::SetScrollHereY();
					}
					else {
						ImGui::TextUnformatted( text );
					}
				}
				ImGui::PopID();
			}
		}
		ImGui::EndTable();
		return changed;
	}
	int okCancel( const char* ok, const char* cancel ) override {
		ImGui::Spacing();
		const float width = ImGui::GetFontSize() * 5;
		int result = 0;
		if ( ImGui::Button( ok, ImVec2( width, 0 ) ) )
			result = eIDOK;
		ImGui::SameLine();
		if ( ImGui::Button( cancel, ImVec2( width, 0 ) ) )
			result = eIDCANCEL;
		if ( ImGui::IsWindowFocused( ImGuiFocusedFlags_RootAndChildWindows ) && !ImGui::IsAnyItemActive() ) {
			if ( ImGui::IsKeyPressed( ImGuiKey_Enter ) || ImGui::IsKeyPressed( ImGuiKey_KeypadEnter ) )
				result = eIDOK;
			else if ( ImGui::IsKeyPressed( ImGuiKey_Escape ) )
				result = eIDCANCEL;
		}
		return result;
	}

	void post( std::function<void()> call ) override {
		UI_postCall( std::move( call ) );
	}
	void* imguiContext() override {
		return ImGui::GetCurrentContext();
	}

	/// closes what the plugin left open
	void endFrame(){
		while ( !m_groupDisabled.empty() )
			endGroup();
		m_nextWidth = 0;
	}
};

// ---- plugin windows ------------------------------------------------------------------------------------

struct FormWindow
{
	CopiedString id;
	CopiedString title;
	std::function<bool( UIForm& )> draw;
	std::function<void()> closed;
	bool focus = true;
};
std::vector<FormWindow> g_windows;

int formDialog( const char* title, const std::function<int( UIForm& )>& draw ){
	ImGuiForm form;
	return UI_dialog( title, 0, 0, [&](){
		// Escape cancels dialogs without okCancel() too; not while it ends the editing of an entry
		const bool cancel = ImGui::IsKeyPressed( ImGuiKey_Escape ) && !ImGui::IsAnyItemActive()
		                 && ImGui::IsWindowFocused( ImGuiFocusedFlags_RootAndChildWindows );
		const int result = draw( form );
		form.endFrame();
		return result == 0 && cancel ? int( eIDCANCEL ) : result;
	}, eIDCANCEL );
}

void formWindow( const char* id, const char* title, const std::function<bool( UIForm& )>& draw, const std::function<void()>& closed ){
	const auto it = std::ranges::find_if( g_windows, [id]( const FormWindow& w ){ return w.id == id; } );
	if ( it != g_windows.end() ) {
		it->title = title;
		it->draw = draw;
		it->closed = closed;
		it->focus = true;
	}
	else {
		g_windows.push_back( { id, title, draw, closed } );
	}
	UI_requestFrame();
}

/// \p text without the HTML the plugins use in their About texts (for Qt's message box): line breaks and links
std::string plainText( const char* text ){
	std::string result;
	while ( *text != '\0' ) {
		const char* end = *text == '<' ? strchr( text, '>' ) : nullptr;
		if ( end != nullptr && string_equal_prefix( text, "<br" ) )
			result += '\n';
		else if ( end == nullptr || !( string_equal_prefix( text, "<a " ) || string_equal_prefix( text, "</a>" ) ) ) {
			result += *text++;
			continue;
		}
		text = end + 1;
	}
	while ( !result.empty() && result.back() == '\n' )
		result.pop_back();
	return result;
}

/// a modal plugin dialog asked for while a frame is drawn: it cannot open
bool refuseInFrame( const char* what ){
	if ( !UI_inFrame() )
		return false;
	globalErrorStream() << "plugin: " << what << " opened from a draw function; open it with UIForm::post()\n";
	return true;
}

// ---- Plugins menu --------------------------------------------------------------------------------------

void addPluginItem( Menu& menu, const char* text, IPlugIn& plugin, std::size_t n ){
	if ( plugin.isToggle( n ) )
		menu.addToggle( text, plugin.getGlobalCommand( n ) );
	else
		menu.addCommand( text, plugin.getGlobalCommand( n ) );
}

/// the menu of \p plugin, as the Qt editor builds it (pluginmenu.cpp)
void addPluginMenu( Menu& pluginsMenu, IPlugIn& plugin ){
	std::size_t count = plugin.getCommandCount();
	if ( count > 1 ) {
		Menu* menu = pluginsMenu.addMenu( plugin.getMenuName() );
		std::stack<Menu*> menus;
		while ( count > 0 ) {
			const char* text = plugin.getCommandTitle( --count );
			if ( text == nullptr || string_empty( text ) )
				continue;
			if ( plugin_menu_separator( text ) ) {
				menu->addSeparator();
			}
			else if ( plugin_submenu_in( text ) ) {
				text = plugin.getCommandTitle( --count );
				if ( plugin_menu_special( text ) ) {
					globalErrorStream() << plugin.getMenuName() << " Invalid title (" << text << ") for submenu.\n";
					continue;
				}
				menus.push( menu );
				menu = menu->addMenu( text );
			}
			else if ( plugin_submenu_out( text ) ) {
				if ( !menus.empty() ) {
					menu = menus.top();
					menus.pop();
				}
				else {
					globalErrorStream() << plugin.getMenuName() << ": Attempt to end non-existent submenu ignored.\n";
				}
			}
			else {
				addPluginItem( *menu, text, plugin, count );
			}
		}
		if ( !menus.empty() )
			globalErrorStream() << plugin.getMenuName() << " mismatched > <. " << menus.size() << " submenu(s) not closed.\n";
	}
	else if ( count == 1 ) {
		const char* text = plugin.getCommandTitle( 0 );
		if ( text != nullptr && !string_empty( text ) )
			addPluginItem( pluginsMenu, text, plugin, 0 );
	}
}

} // namespace

void PluginAPI_setDialogs( _QERFuncTable_1& table ){
	// plugins pass their main window (null in this editor) as parent: unused
	table.m_pfnMessageBox = []( void*, const char* text, const char* caption, EMessageBoxType type, int buttons ){
		if ( refuseInFrame( "message box" ) )
			return buttons & eIDCANCEL ? eIDCANCEL : buttons & eIDNO ? eIDNO : eIDOK;
		return ui_messageBox( plainText( text ).c_str(), caption, type, buttons );
	};
	table.m_pfnFileDialog = []( void*, bool open, const char* title, const char* path, const char* pattern, bool want_load, bool want_import, bool want_save ) -> const char* {
		if ( refuseInFrame( "file dialog" ) )
			return nullptr;
		return ui_fileDialog( open, title, path, pattern, want_load, want_import, want_save );
	};
	table.m_pfnDirDialog = []( void*, const char* path ) -> const char* {
		if ( refuseInFrame( "folder dialog" ) )
			return nullptr;
		return UI_folderDialog( "Choose Directory", path );
	};
	table.m_pfnColorDialog = []( void*, Vector3& color, const char* title ){
		if ( refuseInFrame( "colour dialog" ) )
			return false;
		return ui_colorDialog( color, title );
	};
	table.m_pfnFormDialog = []( const char* title, const std::function<int( UIForm& )>& draw ){
		if ( refuseInFrame( "form dialog" ) )
			return int( eIDCANCEL );
		return formDialog( title, draw );
	};
	table.m_pfnFormWindow = formWindow;
	table.mapCheck_add = ProblemList_addCheck;
	table.mapCheck_remove = ProblemList_removeCheck;
}

void PluginsMenu_construct( Menu& bar ){
	Menu* menu = bar.addMenu( "&Plugins" );
	menu->addDynamic( makeCallbackF( +[]( Menu& section ){ // rebuilt when shown: follows a plugin restart
		class Visitor : public PluginsVisitor
		{
			Menu& m_menu;
		public:
			Visitor( Menu& menu ) : m_menu( menu ){
			}
			void visit( IPlugIn& plugin ) override {
				addPluginMenu( m_menu, plugin );
			}
		} visitor( section );
		GetPlugInMgr().constructMenu( visitor );
	} ) );
}

void Plugins_init(){
	GetPlugInMgr().Init( nullptr ); // registers the plugins' commands
}

void Plugins_connectShortcuts(){
	class Visitor : public PluginsVisitor
	{
	public:
		void visit( IPlugIn& plugin ) override {
			for ( std::size_t i = 0; i < plugin.getCommandCount(); ++i ) {
				if ( plugin.isToggle( i ) )
					toggle_add_accelerator( plugin.getGlobalCommand( i ) );
				else if ( !plugin_menu_special( plugin.getCommand( i ) ) )
					command_connect_accelerator( plugin.getGlobalCommand( i ) );
			}
		}
	} visitor;
	GetPlugInMgr().constructMenu( visitor );
}

void PluginWindows_draw(){
	ImGuiForm form;
	for ( std::size_t i = 0; i < g_windows.size(); ) {
		FormWindow& window = g_windows[i];
		if ( std::exchange( window.focus, false ) )
			ImGui::SetNextWindowFocus();
		bool open = true;
		bool keep = true;
		const auto draw = window.draw; // the draw function may show this window again, replacing it
		const CopiedString id = window.id;
		if ( ImGui::Begin( StringStream( window.title, "###plugin ", window.id ), &open,
		                   ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoCollapse ) ) {
			ImGui::PushID( id.c_str() );
			keep = draw( form );
			form.endFrame();
			ImGui::PopID();
		}
		ImGui::End();
		// the vector may have grown while drawing: find the window again
		const auto it = std::ranges::find_if( g_windows, [&id]( const FormWindow& w ){ return w.id == id; } );
		if ( it != g_windows.end() && ( !open || !keep ) ) {
			if ( it->closed )
				UI_postCall( it->closed );
			g_windows.erase( it );
			continue;
		}
		++i;
	}
}
