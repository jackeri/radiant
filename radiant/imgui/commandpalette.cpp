/*
   The command palette, Edit > Command Palette...: an entry and a list of the editor's commands. Every word
   typed must be in a command's menu label, menu path or registered name. Return or a click runs the command.
   The commands run last from here come first.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "menutree.h"

#include "commands.h"
#include "preferencesystem.h"
#include "stringio.h"
#include "string/string.h"

#include "imgui.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr const char* c_command = "CommandPalette";
constexpr const char* c_popup = "##commandpalette";
constexpr std::size_t c_recentCount = 12;
constexpr int c_rows = 14;

struct Entry
{
	std::string label;
	std::string path;     ///< its menu; empty: in no menu
	std::string name;     ///< registered name; empty: a menu item of its own (a recent map...)
	std::string keys;
	bool check;           ///< shows its state: on or off
	bool on;
	Callback<void()> callback;
};

std::vector<Entry> g_entries;       ///< made each time the palette opens
std::vector<int> g_shown;           ///< entries that match, the best first
std::vector<std::string> g_recent;  ///< registered names, the last run first
char g_filter[128];
int g_selected = 0;
bool g_openRequested = false;
bool g_scrollToSelected = false;
bool g_ownWindow = false;   ///< in a system window, in front of the detached panels
ImGuiKey g_openKey = ImGuiKey_None;   ///< held since it opened the palette: types nothing
ImGuiKey g_closeKey = ImGuiKey_None;  ///< held since it closed the palette: no shortcut

/// "TexShiftUp" -> "Tex Shift Up", "bobToolz::MergePatches" -> "bobToolz: Merge Patches"
std::string readableName( const char* name ){
	std::string text;
	for ( const char* c = name; *c != '\0'; ++c ) {
		if ( c[0] == ':' && c[1] == ':' ) {
			text += ": ";
			++c;
			continue;
		}
		const auto is = []( int ( *test )( int ), char ch ){ return test( static_cast<unsigned char>( ch ) ) != 0; };
		if ( c != name && text.back() != ' '
		  && ( ( is( std::isupper, *c ) && ( is( std::islower, c[-1] ) || ( is( std::isupper, c[-1] ) && is( std::islower, c[1] ) ) ) )
		    || ( is( std::isdigit, *c ) && is( std::isalpha, c[-1] ) ) )
		  && std::strstr( name, "::" ) <= c ) // the plugin's name stays as it is
			text += ' ';
		text += *c == '_' ? ' ' : *c;
	}
	return text;
}

void collect(){
	g_entries.clear();
	std::set<std::string> names{ c_command };
	MainMenu_forEach( [&names]( const MenuTree::Leaf& leaf ){
		if ( !leaf.name.empty() && !names.insert( leaf.name ).second )
			return;
		g_entries.push_back( { leaf.label, leaf.path, leaf.name, Shortcut_displayText( leaf.shortcut ), leaf.check, leaf.on, leaf.callback } );
	} );
	// the commands in no menu: those whose shortcuts work in this editor
	for ( const auto& [name, value] : g_shortcuts ) {
		if ( value.type == 0 || !names.insert( name.c_str() ).second )
			continue;
		const bool toggle = value.type == 2;
		g_entries.push_back( { readableName( name.c_str() ), "", name.c_str(), Shortcut_displayText( value.accelerator ),
		                       toggle, toggle && MenuTree_toggleState( name.c_str() ),
		                       toggle ? GlobalToggles_find( name.c_str() ).m_command.m_callback : GlobalCommands_find( name.c_str() ).m_callback } );
	}
}

/// 0: \p word is not in \p text; more if it starts a word, most if it starts the text
int matchWord( const std::string& text, const char* word ){
	int best = 0;
	for ( const char* at = text.c_str(); ( at = string_in_string_nocase( at, word ) ) != nullptr; ++at ) {
		if ( at == text.c_str() )
			return 3;
		if ( !std::isalnum( static_cast<unsigned char>( at[-1] ) ) )
			best = 2;
		best = std::max( best, 1 );
	}
	return best;
}

/// 0: no match
int score( const Entry& entry, const std::vector<std::string>& words ){
	int total = 1;
	for ( const std::string& word : words ) {
		const int inLabel = matchWord( entry.label, word.c_str() );
		if ( inLabel != 0 )
			total += 10 * inLabel;
		else if ( const int other = std::max( matchWord( entry.name, word.c_str() ), matchWord( entry.path, word.c_str() ) ); other != 0 )
			total += other;
		else
			return 0;
	}
	return total;
}

void filter(){
	std::vector<std::string> words;
	for ( const char* c = g_filter; *c != '\0'; ) {
		const std::size_t length = std::strcspn( c, " " );
		if ( length != 0 )
			words.emplace_back( c, length );
		c += length + std::strspn( c + length, " " );
	}
	const auto recency = []( const Entry& entry ){ // the smaller, the more recent
		return entry.name.empty() ? g_recent.size() : std::size_t( std::find( g_recent.begin(), g_recent.end(), entry.name ) - g_recent.begin() );
	};
	struct Match { int entry, score; std::size_t recency; };
	std::vector<Match> matches;
	for ( std::size_t i = 0; i < g_entries.size(); ++i )
		if ( const int s = score( g_entries[i], words ); s != 0 )
			matches.push_back( { int( i ), s, recency( g_entries[i] ) } );
	std::stable_sort( matches.begin(), matches.end(), []( const Match& a, const Match& b ){
		return a.score != b.score ? a.score > b.score : a.recency < b.recency;
	} );
	g_shown.clear();
	for ( const Match& match : matches )
		g_shown.push_back( match.entry );
	g_selected = 0;
	g_scrollToSelected = true;
}

void noteRecent( const std::string& name ){
	std::erase( g_recent, name );
	g_recent.insert( g_recent.begin(), name );
	if ( g_recent.size() > c_recentCount )
		g_recent.resize( c_recentCount );
}

void recentImport( const char* text ){
	g_recent.clear();
	for ( const char* c = text; *c != '\0'; ) {
		const std::size_t length = std::strcspn( c, "," );
		if ( length != 0 && g_recent.size() < c_recentCount )
			g_recent.emplace_back( c, length );
		c += length + ( c[length] == ',' );
	}
}
typedef FreeCaller<void(const char*), recentImport> RecentImportCaller;

void recentExport( const StringImportCallback& importer ){
	std::string text;
	for ( const std::string& name : g_recent )
		text += ( text.empty() ? "" : "," ) + name;
	importer( text.c_str() );
}
typedef FreeCaller<void(const StringImportCallback&), recentExport> RecentExportCaller;

/// a key other than the modifiers that is down; \p except is left out
ImGuiKey keyDown( ImGuiKey except = ImGuiKey_None ){
	for ( int key = ImGuiKey_Tab; key <= ImGuiKey_KeypadEqual; ++key )
		if ( ( key < ImGuiKey_LeftCtrl || key > ImGuiKey_RightSuper ) && key != except && ImGui::IsKeyDown( ImGuiKey( key ) ) )
			return ImGuiKey( key );
	return ImGuiKey_None;
}

int entryCallback( ImGuiInputTextCallbackData* data ){
	if ( data->EventFlag == ImGuiInputTextFlags_CallbackCharFilter )
		return g_openKey != ImGuiKey_None && keyDown( g_openKey ) == ImGuiKey_None; // Option+P is a character too
	if ( data->EventFlag == ImGuiInputTextFlags_CallbackHistory && !g_shown.empty() ) {
		const int count = int( g_shown.size() );
		g_selected = ( g_selected + ( data->EventKey == ImGuiKey_DownArrow ? 1 : count - 1 ) ) % count;
		g_scrollToSelected = true;
	}
	return 0;
}

void openPalette(){ // not open(): that of the C library would be found too (Windows)
	collect();
	g_filter[0] = '\0';
	filter();
	g_openKey = keyDown();
	g_ownWindow = Viewports_detached();
	g_openRequested = true;
	UI_requestFrame();
}

void run( const Entry& entry ){
	if ( !entry.name.empty() )
		noteRecent( entry.name );
	MenuTree_runAfterFrame( entry.callback );
}

/// returns the clicked row or -1
int drawList(){
	int clicked = -1;
	const ImGuiStyle& style = ImGui::GetStyle();
	if ( g_shown.empty() )
		ImGui::TextDisabled( "No command matches" );
	ImGuiListClipper clipper;
	clipper.Begin( int( g_shown.size() ) );
	if ( g_scrollToSelected )
		clipper.IncludeItemByIndex( g_selected );
	while ( clipper.Step() ) {
		for ( int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row ) {
			const Entry& entry = g_entries[g_shown[row]];
			ImGui::PushID( row );
			const float left = ImGui::GetCursorPosX();
			const float right = left + ImGui::GetContentRegionAvail().x;
			if ( ImGui::Selectable( "##command", row == g_selected, ImGuiSelectableFlags_NoAutoClosePopups ) )
				clicked = row;
			if ( row == g_selected && std::exchange( g_scrollToSelected, false ) )
				ImGui::SetScrollHereY();
			ImGui::SameLine( left );
			ImGui::TextUnformatted( entry.label.c_str() );
			if ( !entry.path.empty() ) {
				ImGui::SameLine( 0, style.ItemSpacing.x * 2 );
				ImGui::TextDisabled( "%s", entry.path.c_str() );
			}
			std::string state = entry.check ? entry.on ? "on" : "off" : "";
			if ( !state.empty() && !entry.keys.empty() )
				state += "   ";
			const float keysWidth = ImGui::CalcTextSize( entry.keys.c_str() ).x;
			if ( !state.empty() ) {
				ImGui::SameLine( right - keysWidth - ImGui::CalcTextSize( state.c_str() ).x );
				ImGui::TextColored( ImGui::GetStyleColorVec4( entry.on ? ImGuiCol_CheckMark : ImGuiCol_TextDisabled ), "%s", state.c_str() );
			}
			if ( !entry.keys.empty() ) {
				ImGui::SameLine( right - keysWidth );
				ImGui::TextUnformatted( entry.keys.c_str() );
			}
			ImGui::PopID();
		}
	}
	return clicked;
}

} // namespace

void CommandPalette_construct(){
	GlobalCommands_insert( c_command, makeCallbackF( openPalette ), Shortcut( "Alt+P" ) );
	GlobalPreferenceSystem().registerPreference( "ImGuiPaletteRecent", RecentImportCaller(), RecentExportCaller() );
}

void CommandPalette_draw(){
	if ( g_closeKey != ImGuiKey_None ) { // Return clips and Escape deselects: not with the press that closed the palette
		if ( ImGui::IsKeyDown( g_closeKey ) )
			Shortcuts_reserveKey( g_closeKey );
		else
			g_closeKey = ImGuiKey_None;
	}
	const bool opened = std::exchange( g_openRequested, false );
	if ( opened )
		ImGui::OpenPopup( c_popup );
	if ( !ImGui::IsPopupOpen( c_popup ) )
		return;

	const ImGuiStyle& style = ImGui::GetStyle();
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	const float listHeight = c_rows * ImGui::GetTextLineHeightWithSpacing();
	const float width = std::min( ImGui::GetFontSize() * 42, viewport->WorkSize.x * 0.9f );
	ImGui::SetNextWindowPos( ImVec2( viewport->WorkPos.x + viewport->WorkSize.x / 2, viewport->WorkPos.y + viewport->WorkSize.y * 0.12f ),
	                         ImGuiCond_Always, ImVec2( 0.5f, 0 ) );
	ImGui::SetNextWindowSize( ImVec2( width, listHeight + ImGui::GetFrameHeightWithSpacing() + style.WindowPadding.y * 2 ) );
	ImGuiWindowClass windowClass;
	if ( g_ownWindow ) // the keyboard focus stays where it is
		windowClass.ViewportFlagsOverrideSet = ImGuiViewportFlags_NoAutoMerge | ImGuiViewportFlags_NoFocusOnAppearing | ImGuiViewportFlags_NoFocusOnClick;
	ImGui::SetNextWindowClass( &windowClass );
	// modal: ImGui gives other popups no window of their own when asked to (NoAutoMerge)
	if ( !ImGui::BeginPopupModal( c_popup, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoNav
	                                              | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings ) )
		return;

	if ( g_openKey != ImGuiKey_None && !ImGui::IsKeyDown( g_openKey ) )
		g_openKey = ImGuiKey_None;

	int chosen = -1;
	ImGuiKey closeKey = ImGuiKey_None;
	for ( ImGuiKey key : { ImGuiKey_Enter, ImGuiKey_KeypadEnter } )
		if ( ImGui::IsKeyPressed( key, false ) ) {
			closeKey = key;
			chosen = g_selected < int( g_shown.size() ) ? g_selected : -1;
		}
	if ( ImGui::IsKeyPressed( ImGuiKey_Escape, false ) )
		closeKey = ImGuiKey_Escape;
	if ( !g_shown.empty() ) {
		const int page = ImGui::IsKeyPressed( ImGuiKey_PageDown ) ? c_rows - 1 : ImGui::IsKeyPressed( ImGuiKey_PageUp ) ? 1 - c_rows : 0;
		if ( page != 0 ) {
			g_selected = std::clamp( g_selected + page, 0, int( g_shown.size() ) - 1 );
			g_scrollToSelected = true;
		}
	}

	if ( opened || !ImGui::IsAnyItemActive() )
		ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth( -FLT_MIN );
	if ( ImGui::InputTextWithHint( "##filter", "Type a command", g_filter, sizeof( g_filter ),
	                               ImGuiInputTextFlags_CallbackHistory | ImGuiInputTextFlags_CallbackCharFilter, entryCallback )
	     && closeKey == ImGuiKey_None )
		filter();

	if ( ImGui::BeginChild( "##list", ImVec2( 0, 0 ), ImGuiChildFlags_None, ImGuiWindowFlags_NoNav ) )
		if ( const int clicked = drawList(); clicked >= 0 )
			chosen = clicked;
	ImGui::EndChild();

	if ( chosen >= 0 )
		run( g_entries[g_shown[chosen]] );
	// the entry is active while the list is clicked
	const bool clickedOutside = !ImGui::IsWindowAppearing()
	                         && !ImGui::IsWindowHovered( ImGuiHoveredFlags_RootAndChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem )
	                         && ( ImGui::IsMouseClicked( ImGuiMouseButton_Left ) || ImGui::IsMouseClicked( ImGuiMouseButton_Right ) );
	if ( chosen >= 0 || closeKey == ImGuiKey_Escape || clickedOutside ) {
		g_closeKey = closeKey;
		ImGui::CloseCurrentPopup();
	}
	ImGui::EndPopup();
}
