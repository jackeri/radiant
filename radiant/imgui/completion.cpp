/*
   Text entries completing texture and shader names (see completion.h).

   The list is a window under the entry that never takes the focus: the entry stays active while it is
   shown. A click in it leaves the entry (ImGui releases an active entry on a click elsewhere, inside
   InputText), so the click is matched against the list as it was drawn in the previous frame, and the
   name is written into the buffer before the caller looks at the deactivated entry. Escape closes the
   list first (the entry keeps the edit), then cancels the edit, as Qt.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#define IMGUI_DEFINE_MATH_OPERATORS
#include "completion.h"

#include "imgui_internal.h"

#include "texturenames.h"
#include "string/string.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace
{

/// the names of a list, read again after the list says it changed
template<typename List>
class Names
{
	std::vector<std::string> m_names;
	bool m_invalid = true;
	bool m_connected = false;

	void append( const char* name ){
		m_names.emplace_back( name );
	}
	void invalidate(){
		m_invalid = true;
	}
public:
	const std::vector<std::string>& get(){
		if ( !m_connected ) {
			List().connect( MemberCaller<Names, void(), &Names::invalidate>( *this ) );
			m_connected = true;
		}
		if ( m_invalid ) {
			m_names.clear();
			List().forEach( MemberCaller<Names, void(const char*), &Names::append>( *this ) );
			m_invalid = false;
		}
		return m_names;
	}
};

const std::vector<std::string>& names_get( NameList list ){
	static Names<TextureNameList> s_textures;
	static Names<AllShadersNameList> s_allShaders;
	static Names<ShaderList> s_shaders;
	switch ( list ) {
	case NameList::textures:
		return s_textures.get();
	case NameList::allShaders:
		return s_allShaders.get();
	case NameList::shaders:
	default:
		return s_shaders.get();
	}
}

/// the one entry being completed (only one entry is active at a time)
struct State
{
	ImGuiID id = 0;
	bool edited = false;          ///< typed since the entry became active: the list shows only then
	std::string text;             ///< the text the matches are for
	std::vector<std::string> matches;
	int selected = -1;
	bool scrollToSelected = false;
	// the list as drawn in the last frame
	bool shown = false;
	bool hovered = false;
	int hoveredRow = -1;
} s_state;

const int c_visibleRows = 7; // as QCompleter

struct CallbackData
{
	ImGuiInputTextCallback filter;
};

int callback( ImGuiInputTextCallbackData* data ){
	switch ( data->EventFlag ) {
	case ImGuiInputTextFlags_CallbackCharFilter:
		return static_cast<CallbackData*>( data->UserData )->filter( data );
	case ImGuiInputTextFlags_CallbackEdit:
		s_state.edited = true;
		return 0;
	case ImGuiInputTextFlags_CallbackHistory:
		if ( s_state.shown ) {
			const int count = int( s_state.matches.size() );
			if ( data->EventKey == ImGuiKey_DownArrow )
				s_state.selected = s_state.selected + 1 < count ? s_state.selected + 1 : -1;
			else
				s_state.selected = s_state.selected < 0 ? count - 1 : s_state.selected - 1;
			s_state.scrollToSelected = true;
		}
		return 0;
	default:
		return 0;
	}
}

void updateMatches( const char* text, NameList list ){
	if ( s_state.text == text )
		return;
	s_state.text = text;
	s_state.matches.clear();
	s_state.selected = -1;
	const std::size_t length = strlen( text );
	if ( length != 0 )
		for ( const std::string& name : names_get( list ) )
			if ( string_equal_nocase_n( name.c_str(), text, length ) )
				s_state.matches.push_back( name );
	// the text is the only match: nothing to offer
	if ( s_state.matches.size() == 1 && string_equal_nocase( s_state.matches.front().c_str(), text ) )
		s_state.matches.clear();
}

/// the list under (or above, without room below) the entry just drawn
void drawList(){
	const ImGuiStyle& style = ImGui::GetStyle();
	const ImVec2 entryMin = ImGui::GetItemRectMin();
	const ImVec2 entryMax = ImGui::GetItemRectMax();
	const int rows = std::min( c_visibleRows, int( s_state.matches.size() ) );
	const float height = rows * ImGui::GetTextLineHeightWithSpacing() - style.ItemSpacing.y + style.WindowPadding.y * 2;
	setNextListPlace( ImGui::GetWindowViewport(), entryMin.x, entryMin.y, entryMax.y, ImVec2( entryMax.x - entryMin.x, height ) );
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
	                             | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav
	                             | ImGuiWindowFlags_NoDocking;
	ImGui::Begin( "##completion", nullptr, flags );
	ImGui::BringWindowToDisplayFront( ImGui::GetCurrentWindow() );
	s_state.hovered = ImGui::IsWindowHovered();
	s_state.hoveredRow = -1;
	ImGuiListClipper clipper;
	clipper.Begin( int( s_state.matches.size() ) );
	if ( s_state.scrollToSelected && s_state.selected >= 0 )
		clipper.IncludeItemByIndex( s_state.selected );
	while ( clipper.Step() ) {
		for ( int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i ) {
			ImGui::Selectable( s_state.matches[i].c_str(), i == s_state.selected );
			if ( ImGui::IsItemHovered() )
				s_state.hoveredRow = i;
			if ( i == s_state.selected && s_state.scrollToSelected )
				ImGui::SetScrollHereY();
		}
	}
	s_state.scrollToSelected = false;
	ImGui::End();
}

} // namespace

bool NameList_contains( NameList names, const char* name ){
	return std::ranges::any_of( names_get( names ), [name]( const std::string& other ){ return string_equal_nocase( other.c_str(), name ); } );
}

void setNextListPlace( const ImGuiViewport* viewport, float x, float top, float bottom, ImVec2 size ){
	ImRect area( viewport->WorkPos, viewport->WorkPos + viewport->WorkSize );
	const bool detachable = ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable;
	if ( detachable ) { // the display
		const ImGuiPlatformMonitor* monitor = ImGui::GetViewportPlatformMonitor( const_cast<ImGuiViewport*>( viewport ) );
		area = ImRect( monitor->WorkPos, monitor->WorkPos + monitor->WorkSize );
	}
	const bool below = bottom + size.y <= area.Max.y || top - size.y < area.Min.y;
	const ImVec2 pos( x, below ? bottom : top - size.y );
	ImGui::SetNextWindowPos( pos );
	ImGui::SetNextWindowSize( size );
	if ( !detachable || ImRect( viewport->Pos, viewport->Pos + viewport->Size ).Contains( ImRect( pos, pos + size ) ) )
		ImGui::SetNextWindowViewport( viewport->ID );
}

bool InputTextCompleted( const char* label, char* buffer, std::size_t size, NameList names,
                         ImGuiInputTextFlags flags, ImGuiInputTextCallback filter, const char* hint ){
	CallbackData data{ filter };
	flags |= ImGuiInputTextFlags_CallbackEdit | ImGuiInputTextFlags_CallbackHistory;
	if ( filter != nullptr )
		flags |= ImGuiInputTextFlags_CallbackCharFilter;
	const ImGuiID id = ImGui::GetID( label );
	if ( s_state.id != id && ImGui::GetActiveID() == id ) { // starts with this entry (made active last frame)
		s_state = State();
		s_state.id = id;
	}
	// Escape with the list shown closes the list and keeps the edit (as Qt); the entry does not see the key
	if ( s_state.id == id && s_state.shown && ImGui::GetActiveID() == id && ImGui::IsKeyPressed( ImGuiKey_Escape, false ) ) {
		s_state.edited = false; // the list shows again on typing
		s_state.shown = false;
		ImGui::SetKeyOwner( ImGuiKey_Escape, ImGui::GetID( "##completion escape" ), ImGuiInputFlags_LockUntilRelease );
	}
	bool result = ImGui::InputTextWithHint( label, hint, buffer, size, flags, callback, &data );
	if ( s_state.id != id )
		return result;

	if ( ImGui::IsItemDeactivated() && s_state.shown ) {
		int taken = -1;
		if ( ImGui::IsMouseClicked( ImGuiMouseButton_Left ) && s_state.hovered )
			taken = s_state.hoveredRow;
		else if ( ImGui::IsKeyPressed( ImGuiKey_Enter ) || ImGui::IsKeyPressed( ImGuiKey_KeypadEnter ) )
			taken = s_state.selected;
		if ( taken >= 0 ) {
			strncpy( buffer, s_state.matches[taken].c_str(), size - 1 );
			buffer[size - 1] = '\0';
			result = true;
		}
	}
	if ( !ImGui::IsItemActive() ) {
		s_state = State();
		return result;
	}
	if ( s_state.edited )
		updateMatches( buffer, names );
	s_state.shown = s_state.edited && !s_state.matches.empty();
	if ( s_state.shown )
		drawList();
	else
		s_state.hovered = false;
	return result;
}
