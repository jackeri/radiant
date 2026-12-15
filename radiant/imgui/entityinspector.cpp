/*
   Entity inspector window of the ImGui editor (Qt: entityinspector.cpp). From the top: the entity classes
   (a double click gives the selection that class), the class description, the spawnflags, the key values
   of the selection, key and value entries with their buttons, and an editor for each attribute of the
   class and for the other keys that are set. The editing itself is in entityinspectorcore.cpp, partly
   shared with the Qt inspector.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "problemlist.h"
#include "search.h"
#include "entitybrowser.h"
#include "completion.h"

#include "entityinspectorcore.h"
#include "entityinspector.h"
#include "ieclass.h"
#include "ientity.h"
#include "stringio.h"
#include "signal/signal.h"
#include "iselection.h"
#include "eclasslib.h"
#include "moduleobserver.h"
#include "imodel.h"
#include "preferencesystem.h"
#include "stream/stringstream.h"
#include "string/string.h"

#include "entity.h"
#include "mainframe.h"
#include "select.h"
#include "uidialogs.h"
#include "qerplugin.h"

#include "imgui.h"
#include "imgui_internal.h" // GetActiveID

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace
{

bool g_focusRequested = false;
bool g_dirty = true;                     ///< the key values of the selection are read again before drawing

bool g_classesRealised = false;          ///< the entity classes are loaded
std::vector<EntityClass*> g_classes;     ///< sorted by name
EntityClass* g_currentClass = nullptr;   ///< class of the selection
EntityClass* g_listedClass = nullptr;    ///< class selected in the list: its description is shown
bool g_scrollToClass = false;
char g_classFilter[64];

char g_key[256];
char g_value[1024];
bool g_focusValue = false;
CopiedString g_selectedKey;              ///< row of the key value list
bool g_autoFocus = false;                ///< focus the views on the entities selected by the buttons

/// parts of the window that can be folded (bits of the preference ImGuiEntityInspectorFolded)
enum Section { c_sectionClasses, c_sectionDescription, c_sectionKeys, c_sectionAttributes };
int g_folded = 0;

bool section( Section id, const char* title ){
	ImGui::SetNextItemOpen( ( g_folded & ( 1 << id ) ) == 0 );
	const bool open = ImGui::CollapsingHeader( title );
	g_folded = open ? g_folded & ~( 1 << id ) : g_folded | ( 1 << id );
	return open;
}

void run( std::function<void()> f ){
	UI_postCall( std::move( f ) );
}

void setKeyValue( const char* key, const char* value ){
	run( [key = CopiedString( key ), value = CopiedString( value )](){ Scene_EntitySetKeyValue_Selected_Undoable( key.c_str(), value.c_str() ); } );
}

// ---- entries -------------------------------------------------------------------------------------------

int filterValueChar( ImGuiInputTextCallbackData* data ){
	return ( data->EventChar == '\n' || data->EventChar == '\r' || data->EventChar == '"' ) ? 1 : 0;
}
int filterKeyChar( ImGuiInputTextCallbackData* data ){
	return ( data->EventChar <= ' ' || data->EventChar == '"' ) ? 1 : 0;
}

/// Entry showing \p current. The edit is returned in \p edited when the entry is left (Return, Tab or a
/// click elsewhere) and differs; Escape cancels it.
/// \p hint is shown while the entry is empty.
bool valueEntry( const char* id, const char* current, CopiedString& edited, float width = -FLT_MIN, std::optional<NameList> names = {}, const char* hint = nullptr ){
	static std::map<ImGuiID, std::array<char, 1024>> s_buffers;
	const ImGuiID itemId = ImGui::GetID( id );
	auto& buffer = s_buffers[itemId];
	if ( ImGui::GetActiveID() != itemId ) {
		strncpy( buffer.data(), current, buffer.size() - 1 );
		buffer.back() = '\0';
	}
	ImGui::SetNextItemWidth( width );
	if ( names )
		InputTextCompleted( id, buffer.data(), buffer.size(), *names, 0, filterValueChar, hint );
	else
		ImGui::InputTextWithHint( id, hint != nullptr ? hint : "", buffer.data(), buffer.size(), ImGuiInputTextFlags_CallbackCharFilter, filterValueChar );
	if ( ImGui::IsItemDeactivated() && !ImGui::IsKeyPressed( ImGuiKey_Escape ) && !string_equal( buffer.data(), current ) ) {
		edited = buffer.data();
		return true;
	}
	return false;
}

/// a number formatted as the Qt inspector does
CopiedString number( double value ){
	return StringStream<32>( value ).c_str();
}
CopiedString angleText( const char* value ){
	return string_empty( value ) ? CopiedString( "0" ) : number( angle_normalised( atof( value ) ) );
}

/// width of the entries in a row of \p count entries followed by a button labelled \p button
float rowItemWidth( int count, const char* button = nullptr ){
	const ImGuiStyle& style = ImGui::GetStyle();
	float avail = ImGui::GetContentRegionAvail().x;
	if ( button != nullptr )
		avail -= ImGui::CalcTextSize( button ).x + style.FramePadding.x * 2 + style.ItemSpacing.x;
	return std::max( 20.f, ( avail - style.ItemSpacing.x * ( count - 1 ) ) / count );
}

bool cameraButton(){
	ImGui::SameLine();
	const bool pressed = ImGui::Button( "<-cam" );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Angles of the camera" );
	return pressed;
}

void tooltip( const char* name, const char* description ){
	if ( ( string_not_empty( name ) || string_not_empty( description ) ) && ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) ) {
		ImGui::BeginTooltip();
		ImGui::PushTextWrapPos( ImGui::GetFontSize() * 30 );
		if ( string_not_empty( name ) )
			ImGui::TextColored( ImGui::GetStyleColorVec4( ImGuiCol_PlotHistogram ), "%s", name );
		if ( string_not_empty( description ) )
			ImGui::TextUnformatted( description );
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}
}

// ---- choosing a value from a list ----------------------------------------------------------------------

struct Choice
{
	CopiedString value;
	std::string detail; ///< shown dimmed after the value
};

/// The list popup of the rows' "v" buttons: one is open at a time.
struct Chooser
{
	std::vector<Choice> choices;
	std::vector<int> shown;      ///< indices of the choices matching the filter
	char filter[128] = "";
	bool filterChanged = true;
	bool scrollToCurrent = true;
} g_chooser;

void chooser_open( std::vector<Choice> choices ){
	g_chooser = Chooser();
	g_chooser.choices = std::move( choices );
	ImGui::OpenPopup( "##chooser" );
}

/// Draws the popup while open. Returns true when a value was chosen: it is in \p chosen.
/// \p drawExtra draws the buttons above the list.
template<typename Functor>
bool chooser_draw( const char* current, const char* emptyText, CopiedString& chosen, const Functor& drawExtra ){
	bool result = false;
	ImGui::SetNextWindowSize( ImVec2( ImGui::GetFontSize() * 32, ImGui::GetFontSize() * 24 ), ImGuiCond_Appearing );
	if ( !ImGui::BeginPopup( "##chooser" ) )
		return false;
	if ( ImGui::IsWindowAppearing() )
		ImGui::SetKeyboardFocusHere();
	ImGui::SetNextItemWidth( -FLT_MIN );
	const bool entered = ImGui::InputTextWithHint( "##filter", "Filter (Return takes the first)", g_chooser.filter, sizeof( g_chooser.filter ), ImGuiInputTextFlags_EnterReturnsTrue );
	if ( ImGui::IsItemEdited() )
		g_chooser.filterChanged = true;
	if ( g_chooser.filterChanged ) {
		g_chooser.filterChanged = false;
		g_chooser.shown.clear();
		for ( int i = 0; i < int( g_chooser.choices.size() ); ++i )
			if ( string_empty( g_chooser.filter )
			  || string_in_string_nocase( g_chooser.choices[i].value.c_str(), g_chooser.filter )
			  || string_in_string_nocase( g_chooser.choices[i].detail.c_str(), g_chooser.filter ) )
				g_chooser.shown.push_back( i );
	}
	drawExtra();
	ImGui::BeginChild( "##list", ImVec2( 0, 0 ), ImGuiChildFlags_Borders );
	if ( g_chooser.shown.empty() )
		ImGui::TextDisabled( "%s", g_chooser.choices.empty() ? emptyText : "No match" );
	ImGuiListClipper clipper;
	clipper.Begin( int( g_chooser.shown.size() ) );
	int currentRow = -1;
	if ( g_chooser.scrollToCurrent ) {
		for ( int row = 0; row < int( g_chooser.shown.size() ) && currentRow < 0; ++row )
			if ( string_equal_nocase( g_chooser.choices[g_chooser.shown[row]].value.c_str(), current ) )
				currentRow = row;
		if ( currentRow >= 0 )
			clipper.IncludeItemByIndex( currentRow );
		g_chooser.scrollToCurrent = false;
	}
	while ( clipper.Step() ) {
		for ( int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row ) {
			const Choice& choice = g_chooser.choices[g_chooser.shown[row]];
			ImGui::PushID( row );
			if ( ImGui::Selectable( "##choice", string_equal_nocase( choice.value.c_str(), current ) ) ) {
				chosen = choice.value;
				result = true;
			}
			if ( row == currentRow )
				ImGui::SetScrollHereY();
			ImGui::SameLine( 0, 0 );
			ImGui::TextUnformatted( choice.value.c_str() );
			if ( !choice.detail.empty() ) {
				ImGui::SameLine();
				ImGui::TextDisabled( "%s", choice.detail.c_str() );
			}
			ImGui::PopID();
		}
	}
	ImGui::EndChild();
	if ( entered && !result && !g_chooser.shown.empty() ) {
		chosen = g_chooser.choices[g_chooser.shown.front()].value;
		result = true;
	}
	if ( result )
		ImGui::CloseCurrentPopup();
	ImGui::EndPopup();
	return result;
}

bool chooserButton( const char* tip ){
	ImGui::SameLine();
	const bool pressed = ImGui::ArrowButton( "##choose", ImGuiDir_Down );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "%s", tip );
	return pressed;
}

/// width of an entry followed by \p buttons square buttons
float widthBeforeButtons( int buttons ){
	return std::max( 20.f, ImGui::GetContentRegionAvail().x - buttons * ( ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x ) );
}

// ---- names of the entities -----------------------------------------------------------------------------

EntityLinks g_links;
bool g_linksDirty = true;

/// the targetnames and targets of the map, read again after a change
const EntityLinks& links(){
	if ( g_linksDirty ) {
		g_linksDirty = false;
		g_links = EntityLinks_collect();
	}
	return g_links;
}

const ImVec4 c_warningColor( 1.f, 0.6f, 0.2f, 1.f );

/// names to target, or (\p names) names that are targeted and no entity has
std::vector<Choice> linkChoices( bool names ){
	std::vector<Choice> choices;
	for ( const auto& [name, link] : links() ) {
		if ( names ? link.named != 0 : link.named == 0 )
			continue;
		std::string detail = names ? std::string( "targeted by " ) + link.classname.c_str() : std::string( link.classname.c_str() );
		const int count = names ? link.targeting : link.named;
		if ( count > 1 )
			detail += " (" + std::to_string( count ) + ")";
		choices.push_back( { name, std::move( detail ) } );
	}
	return choices;
}

// ---- attribute editors ---------------------------------------------------------------------------------

/// the value is a single number; an empty value counts as 0
bool parseNumber( const char* value, double& number ){
	char* end;
	number = strtod( value, &end );
	while ( *end == ' ' )
		++end;
	return *end == '\0' && std::isfinite( number );
}

/// the number being changed by dragging the name of its key
struct LabelDrag
{
	ImGuiID id = 0;
	double start = 0;
	CopiedString value; ///< shown in the entry during the drag
} g_drag;

/// \p start changed by a drag of \p pixels. Shift: ten times faster, Alt: ten times finer (real numbers).
double draggedNumber( EntityAttributeKind kind, double start, float pixels ){
	const ImGuiIO& io = ImGui::GetIO();
	if ( kind == EntityAttributeKind::integer )
		return std::round( start ) + std::round( pixels / 4 ) * ( io.KeyShift ? 10 : 1 );
	if ( kind == EntityAttributeKind::angle ) {
		const double step = io.KeyShift ? 15 : 1;
		return angle_normalised( std::round( ( start + pixels / 2 ) / step ) * step );
	}
	const double size = std::fabs( start );
	const double step = ( size >= 100 ? 1 : size >= 10 || size == 0 ? 0.1 : 0.01 ) * ( io.KeyShift ? 10 : io.KeyAlt ? 0.1 : 1 );
	return std::round( ( start + std::round( pixels / 2 ) * step ) / step ) * step;
}

CopiedString dragText( double value ){
	char buffer[64];
	snprintf( buffer, sizeof( buffer ), "%.7g", value + 0.0 ); // + 0.0: no "-0"
	return buffer;
}

/// The key's name, dimmed while the entity has no such key. Dragging it changes a number. A right click
/// opens its menu. \p value is replaced by the dragged one during a drag.
void drawLabel( const char* key, const EntityClassAttribute* attribute, EntityAttributeKind kind, bool isSet, bool mixed, CopiedString& value ){
	double start = 0;
	const bool draggable = !mixed
	    && ( kind == EntityAttributeKind::integer || kind == EntityAttributeKind::real || kind == EntityAttributeKind::angle )
	    && parseNumber( value.c_str(), start );

	const ImVec2 pos = ImGui::GetCursorScreenPos();
	ImGui::InvisibleButton( "##label", ImVec2( std::max( 1.f, ImGui::GetContentRegionAvail().x ), ImGui::GetFrameHeight() ) );
	const ImGuiID id = ImGui::GetItemID();
	const float right = ImGui::GetItemRectMax().x;
	ImGui::GetWindowDrawList()->AddText( ImVec2( pos.x, pos.y + ImGui::GetStyle().FramePadding.y ),
	                                     ImGui::GetColorU32( isSet ? ImGuiCol_Text : ImGuiCol_TextDisabled ), key );

	if ( draggable && ImGui::IsItemActivated() ) {
		g_drag.id = id;
		g_drag.start = start;
		g_drag.value = value;
	}
	if ( g_drag.id == id ) {
		if ( ImGui::IsItemActive() ) {
			const float pixels = ImGui::GetMouseDragDelta( ImGuiMouseButton_Left ).x;
			g_drag.value = pixels != 0 ? dragText( draggedNumber( kind, g_drag.start, pixels ) ) : value;
		}
		else {
			if ( !( g_drag.value == value ) )
				setKeyValue( key, g_drag.value.c_str() );
			g_drag.id = 0;
		}
		value = g_drag.value;
	}
	if ( draggable && ( ImGui::IsItemHovered() || ImGui::IsItemActive() ) )
		ImGui::SetMouseCursor( ImGuiMouseCursor_ResizeEW );

	if ( g_drag.id == 0 && ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) ) {
		ImGui::BeginTooltip();
		ImGui::PushTextWrapPos( ImGui::GetFontSize() * 30 );
		const bool named = attribute != nullptr && !attribute->m_name.empty();
		ImGui::TextColored( ImGui::GetStyleColorVec4( ImGuiCol_PlotHistogram ), "%s", named ? attribute->m_name.c_str() : key );
		if ( attribute == nullptr )
			ImGui::TextUnformatted( "Not described by the entity class" );
		else if ( !attribute->m_description.empty() )
			ImGui::TextUnformatted( attribute->m_description.c_str() );
		if ( mixed )
			ImGui::TextDisabled( "The selected entities have different values; an edit sets all of them" );
		else if ( !isSet )
			ImGui::TextDisabled( attribute != nullptr && !attribute->m_value.empty() ? "Not set: the default is shown" : "Not set" );
		if ( draggable )
			ImGui::TextDisabled( kind == EntityAttributeKind::real ? "Drag: change (Shift: faster, Alt: finer)"
			                   : kind == EntityAttributeKind::angle ? "Drag: change (Shift: steps of 15)" : "Drag: change (Shift: faster)" );
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}

	if ( ImGui::BeginPopupContextItem( "##label menu" ) ) {
		ImGui::TextDisabled( "%s", key );
		ImGui::Separator();
		if ( ImGui::MenuItem( "Reset (delete the key)", nullptr, false, isSet ) )
			run( [key = CopiedString( key )](){ EntityInspector_deleteKey( key.c_str() ); } );
		if ( ImGui::MenuItem( "Copy value", nullptr, false, !value.empty() ) )
			ImGui::SetClipboardText( value.c_str() );
		if ( ImGui::MenuItem( "Select entities with this key" , nullptr, false, isSet ) )
			run( [key = CopiedString( key )](){ Select_EntitiesByKeyValue( key.c_str(), nullptr ); } );
		if ( ImGui::MenuItem( "Select entities with this value", nullptr, false, isSet && !mixed ) )
			run( [key = CopiedString( key ), value = value](){ Select_EntitiesByKeyValue( key.c_str(), value.c_str() ); } );
		ImGui::EndPopup();
	}
	if ( mixed ) { // a mark at the right end of the name
		const char* mark = "*";
		const float width = ImGui::CalcTextSize( mark ).x;
		ImGui::GetWindowDrawList()->AddText( ImVec2( right - width, pos.y + ImGui::GetStyle().FramePadding.y ),
		                                     ImGui::GetColorU32( c_warningColor ), mark );
	}
}

/// entry, list of the targets in the map, and a button selecting the entities targeted
void drawTarget( const char* key, const char* value, const char* hint ){
	CopiedString edited;
	const auto link = links().find( value );
	const bool missing = !string_empty( value ) && ( link == links().end() || link->second.named == 0 );
	if ( missing )
		ImGui::PushStyleColor( ImGuiCol_Text, c_warningColor );
	if ( valueEntry( "##value", value, edited, widthBeforeButtons( 2 ), {}, hint ) )
		setKeyValue( key, edited.c_str() );
	if ( missing ) {
		ImGui::PopStyleColor();
		ImGui::SetItemTooltip( "No entity has this %s", EntityLinks_nameKey() );
	}
	if ( chooserButton( "Choose from the names in the map" ) )
		chooser_open( linkChoices( false ) );
	if ( chooser_draw( value, "No entity of the map has a name", edited, [](){} ) )
		setKeyValue( key, edited.c_str() );
	ImGui::SameLine();
	ImGui::BeginDisabled( string_empty( value ) || missing );
	if ( ImGui::ArrowButton( "##go", ImGuiDir_Right ) )
		run( [value = CopiedString( value )](){
			Select_EntitiesByKeyValue( EntityLinks_nameKey(), value.c_str() );
			if ( g_autoFocus )
				FocusAllViews();
		} );
	ImGui::EndDisabled();
	ImGui::SetItemTooltip( "Select the target" );
}

/// entry, and a list of the names that are targeted but missing
void drawTargetname( const char* key, const char* value, const char* hint ){
	CopiedString edited;
	if ( valueEntry( "##value", value, edited, widthBeforeButtons( 1 ), {}, hint ) )
		setKeyValue( key, edited.c_str() );
	if ( const auto link = links().find( value ); link != links().end() )
		ImGui::SetItemTooltip( "Entities with this name: %i\nTargeted by: %i", link->second.named, link->second.targeting );
	if ( chooserButton( "Make a new name, or choose one that is targeted but missing" ) )
		chooser_open( linkChoices( true ) );
	if ( chooser_draw( value, "No targeted name is missing", edited, [key](){
		if ( ImGui::Button( "New unique name", ImVec2( -FLT_MIN, 0 ) ) ) {
			run( [key = CopiedString( key )](){ EntityInspector_setUniqueName( key.c_str() ); } );
			ImGui::CloseCurrentPopup();
		}
	} ) )
		setKeyValue( key, edited.c_str() );
}

/// entry, and a list of the game's models or sounds
void drawFile( const char* key, const char* value, const char* hint, bool model ){
	CopiedString edited;
	if ( valueEntry( "##value", value, edited, widthBeforeButtons( 1 ), {}, hint ) )
		setKeyValue( key, edited.c_str() );
	if ( chooserButton( model ? "Choose a model" : "Choose a sound" ) ) {
		std::vector<Choice> choices;
		for ( CopiedString& file : model ? GameFiles_list( ModelLoader::Name, "models/" ) : GameFiles_list( "sound", "sound/" ) )
			choices.push_back( { std::move( file ), {} } );
		chooser_open( std::move( choices ) );
	}
	if ( chooser_draw( value, model ? "No models in the game's files" : "No sounds in the game's files", edited, [key, value, model](){
		if ( ImGui::Button( "Browse the disk...", ImVec2( -FLT_MIN, 0 ) ) ) {
			run( [model, key = CopiedString( key ), value = CopiedString( value )](){
				if ( const char* filename = model ? misc_model_dialog( value.c_str() ) : EntityInspector_browseSound( value.c_str() ) )
					Scene_EntitySetKeyValue_Selected_Undoable( key.c_str(), filename );
			} );
			ImGui::CloseCurrentPopup();
		}
	} ) )
		setKeyValue( key, edited.c_str() );
}

/// entry, and the colour itself: a click opens a picker. Each change made with the mouse is an undo step.
void drawColor( const char* key, const char* value, const char* hint ){
	static float s_color[3];
	static bool s_edited = false;
	CopiedString edited;
	if ( valueEntry( "##value", value, edited, widthBeforeButtons( 1 ), {}, hint ) )
		setKeyValue( key, edited.c_str() );
	Vector3 color( 1, 1, 1 );
	if ( !string_parse_vector3( value, color ) )
		color = Vector3( 1, 1, 1 );
	if ( const float max = vector3_max_component( color ); max > 1 ) // the compiler normalises colours too
		color /= max;
	ImGui::SameLine();
	if ( ImGui::ColorButton( "##color", ImVec4( color[0], color[1], color[2], 1 ), ImGuiColorEditFlags_NoTooltip, ImVec2( ImGui::GetFrameHeight(), ImGui::GetFrameHeight() ) ) ) {
		std::copy_n( color.data(), 3, s_color );
		s_edited = false;
		ImGui::OpenPopup( "##color picker" );
	}
	ImGui::SetItemTooltip( "Choose the colour" );
	if ( ImGui::BeginPopup( "##color picker" ) ) {
		ImGui::SetNextItemWidth( ImGui::GetFontSize() * 14 );
		s_edited |= ImGui::ColorPicker3( "##picker", s_color, ImGuiColorEditFlags_Float | ImGuiColorEditFlags_PickerHueWheel );
		if ( s_edited && !ImGui::IsAnyItemActive() ) {
			s_edited = false;
			char buffer[64];
			snprintf( buffer, sizeof( buffer ), "%.3g %.3g %.3g", s_color[0], s_color[1], s_color[2] );
			setKeyValue( key, buffer );
		}
		ImGui::EndPopup();
	}
}

/// \p attribute is null for a key the class does not describe.
void drawAttribute( const char* key, const EntityClassAttribute* attribute, EntityAttributeKind kind, const ListAttributeType* listType ){
	const bool isSet = SelectedEntity_keyValues().contains( key );
	const bool mixed = SelectedEntity_isMixed( key );
	CopiedString current( isSet || attribute == nullptr ? SelectedEntity_getValueForKey( key ) : attribute->m_value.c_str() );

	ImGui::TableNextRow();
	ImGui::PushID( key );
	ImGui::TableNextColumn();
	drawLabel( key, attribute, kind, isSet, mixed, current );
	ImGui::TableNextColumn();
	const char* value = current.c_str();
	const char* text = mixed ? "" : value; // text entries are empty then: what is typed goes to all
	const char* hint = mixed ? "different values" : nullptr;
	CopiedString edited;
	switch ( kind ) {
	case EntityAttributeKind::boolean: {
		bool checked = atoi( value ) != 0; // atoi( empty ) is also 0
		ImGui::PushItemFlag( ImGuiItemFlags_MixedValue, mixed );
		if ( ImGui::Checkbox( "##value", &checked ) ) // a default of 1 is turned off by a 0, else the key is deleted
			setKeyValue( key, checked ? "1" : attribute != nullptr && atoi( attribute->m_value.c_str() ) != 0 ? "0" : "" );
		ImGui::PopItemFlag();
		break;
	}
	case EntityAttributeKind::string:
	case EntityAttributeKind::integer:
	case EntityAttributeKind::real:
		if ( valueEntry( "##value", text, edited, -FLT_MIN, {}, hint ) )
			setKeyValue( key, edited.c_str() );
		break;
	case EntityAttributeKind::target:
		drawTarget( key, text, hint );
		break;
	case EntityAttributeKind::targetname:
		drawTargetname( key, text, hint );
		break;
	case EntityAttributeKind::shader:
	case EntityAttributeKind::texture: {
		// as the Qt inspector: textures without "textures/" only for games showing wads
		const NameList names = kind == EntityAttributeKind::shader ? NameList::shaders
		                     : string_empty( GlobalRadiant().getGameDescriptionKeyValue( "show_wads" ) ) ? NameList::allShaders
		                     : NameList::textures;
		if ( valueEntry( "##value", text, edited, -FLT_MIN, names, hint ) )
			setKeyValue( key, edited.c_str() );
		break;
	}
	case EntityAttributeKind::color:
		drawColor( key, text, hint );
		break;
	case EntityAttributeKind::model:
	case EntityAttributeKind::sound:
		drawFile( key, text, hint, kind == EntityAttributeKind::model );
		break;
	case EntityAttributeKind::angle: {
		if ( valueEntry( "##value", angleText( value ).c_str(), edited, rowItemWidth( 1, "<-cam" ) ) )
			setKeyValue( key, number( angle_normalised( atof( edited.c_str() ) ) ).c_str() );
		if ( cameraButton() )
			setKeyValue( key, number( angle_normalised( EntityInspector_cameraAngles()[1] ) ).c_str() );
		break;
	}
	case EntityAttributeKind::direction: {
		const float f = string_empty( value ) ? 0 : atof( value );
		const int mode = f == -1 ? 0 : f == -2 ? 1 : 2;
		if ( ImGui::RadioButton( "up", mode == 0 ) && mode != 0 )
			setKeyValue( key, "-1" );
		ImGui::SameLine();
		if ( ImGui::RadioButton( "down", mode == 1 ) && mode != 1 )
			setKeyValue( key, "-2" );
		ImGui::SameLine();
		if ( ImGui::RadioButton( "yaw", mode == 2 ) && mode != 2 )
			setKeyValue( key, "0" );
		ImGui::SameLine();
		ImGui::BeginDisabled( mode != 2 );
		if ( valueEntry( "##value", mode == 2 ? angleText( value ).c_str() : "", edited, rowItemWidth( 1, "<-cam" ) ) )
			setKeyValue( key, number( angle_normalised( atof( edited.c_str() ) ) ).c_str() );
		ImGui::EndDisabled();
		if ( cameraButton() )
			setKeyValue( key, number( angle_normalised( EntityInspector_cameraAngles()[1] ) ).c_str() );
		break;
	}
	case EntityAttributeKind::angles:
	case EntityAttributeKind::vector3: {
		const bool angles = kind == EntityAttributeKind::angles;
		DoubleVector3 v( 0, 0, 0 );
		if ( !string_empty( value ) && !string_parse_vector3( value, v ) )
			v = DoubleVector3( 0, 0, 0 );
		if ( angles )
			v = DoubleVector3( angle_normalised( v.x() ), angle_normalised( v.y() ), angle_normalised( v.z() ) );
		const float width = rowItemWidth( 3, angles ? "<-cam" : nullptr );
		bool changed = false;
		for ( int i = 0; i < 3; ++i ) {
			if ( i != 0 )
				ImGui::SameLine();
			ImGui::PushID( i );
			if ( valueEntry( "##value", number( v[i] ).c_str(), edited, width ) ) {
				v[i] = angles ? angle_normalised( atof( edited.c_str() ) ) : atof( edited.c_str() );
				changed = true;
			}
			ImGui::PopID();
		}
		if ( angles && cameraButton() ) {
			const Vector3 cam = EntityInspector_cameraAngles();
			v = DoubleVector3( angle_normalised( cam[0] ), angle_normalised( cam[1] ), 0 );
			changed = true;
		}
		if ( changed )
			setKeyValue( key, StringStream<64>( number( v.x() ), ' ', number( v.y() ), ' ', number( v.z() ) ) );
		break;
	}
	case EntityAttributeKind::list: {
		const auto item = listType->findValue( value );
		// a value that is not in the list is shown as it is
		const char* shown = mixed ? "different values" : item != listType->end() ? item->first.c_str() : value;
		ImGui::SetNextItemWidth( -FLT_MIN );
		if ( ImGui::BeginCombo( "##value", shown ) ) {
			for ( auto i = listType->begin(); i != listType->end(); ++i )
				if ( ImGui::Selectable( i->first.c_str(), !mixed && i == item ) )
					setKeyValue( key, i->second.c_str() );
			ImGui::EndCombo();
		}
		break;
	}
	case EntityAttributeKind::none:
		break;
	}
	ImGui::PopID();
}

// ---- parts of the window -------------------------------------------------------------------------------

void drawClassList(){
	ImGui::SetNextItemWidth( -FLT_MIN );
	ImGui::InputTextWithHint( "##class filter", "Filter classes", g_classFilter, sizeof( g_classFilter ), ImGuiInputTextFlags_EscapeClearsAll );
	ImGui::BeginChild( "##classes", ImVec2( 0, ImGui::GetTextLineHeightWithSpacing() * 8 ), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY );
	for ( EntityClass* eclass : g_classes ) {
		if ( g_classFilter[0] != '\0' && !string_in_string_nocase( eclass->name(), g_classFilter ) )
			continue;
		if ( ImGui::Selectable( eclass->name(), eclass == g_listedClass, ImGuiSelectableFlags_AllowDoubleClick ) ) {
			g_listedClass = eclass;
			if ( ImGui::IsMouseDoubleClicked( ImGuiMouseButton_Left ) )
				run( [name = CopiedString( eclass->name() )](){ Scene_EntitySetClassname_Selected( name.c_str() ); } );
		}
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( "Double click: give the selection this class" );
		if ( g_scrollToClass && eclass == g_listedClass ) {
			ImGui::SetScrollHereY();
			g_scrollToClass = false;
		}
	}
	g_scrollToClass = false;
	ImGui::EndChild();
}

/// Lines like "key : text" describe keys and spawnflags: their names are highlighted, for readability.
void drawComment(){
	ImGui::BeginChild( "##comment", ImVec2( 0, ImGui::GetTextLineHeightWithSpacing() * 6 ), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY );
	if ( g_listedClass != nullptr ) {
		ImGui::PushTextWrapPos( 0 );
		const char* text = g_listedClass->comments();
		while ( *text != '\0' ) {
			const char* end = strchr( text, '\n' );
			if ( end == nullptr )
				end = text + strlen( text );
			const char* name = text;
			while ( name < end && ( *name == ' ' || *name == '\t' ) )
				++name;
			const char* nameEnd = name;
			while ( nameEnd < end && ( isalnum( static_cast<unsigned char>( *nameEnd ) ) || *nameEnd == '_' ) )
				++nameEnd;
			const char* colon = nameEnd;
			while ( colon < end && ( *colon == ' ' || *colon == '\t' ) )
				++colon;
			if ( nameEnd != name && colon < end && *colon == ':' ) {
				ImGui::PushStyleColor( ImGuiCol_Text, ImGui::GetStyleColorVec4( ImGuiCol_PlotHistogram ) );
				ImGui::TextUnformatted( text, nameEnd );
				ImGui::PopStyleColor();
				ImGui::SameLine( 0, 0 );
				ImGui::TextUnformatted( nameEnd, end );
			}
			else {
				ImGui::TextUnformatted( text, end );
			}
			text = *end == '\n' ? end + 1 : end;
		}
		ImGui::PopTextWrapPos();
	}
	ImGui::EndChild();
}

void drawSpawnflags(){
	if ( g_currentClass == nullptr )
		return;
	int flagBits[MAX_FLAGS];
	int count = 0;
	for ( int i = 0; i < MAX_FLAGS; ++i )
		if ( !string_empty( g_currentClass->flagnames[i] ) )
			flagBits[count++] = i;
	if ( count == 0 )
		return;
	const SelectedSpawnflags flags = SelectedEntity_spawnflags();
	int known = 0;
	if ( ImGui::BeginTable( "##spawnflags", 4 ) ) {
		for ( int i = 0; i < count; ++i ) {
			ImGui::TableNextColumn();
			const int bit = flagBits[i];
			const int mask = 1 << bit;
			known |= mask;
			bool checked = ( flags.all & mask ) != 0;
			ImGui::PushItemFlag( ImGuiItemFlags_MixedValue, !checked && ( flags.any & mask ) != 0 );
			if ( ImGui::Checkbox( StringStream<64>( LowerCase( g_currentClass->flagnames[bit] ) ), &checked ) )
				run( [bit, checked](){ EntityInspector_setSpawnflag( bit, checked ); } );
			ImGui::PopItemFlag();
			if ( const EntityClassAttribute* attribute = g_currentClass->flagAttributes[flagBits[i]] )
				tooltip( attribute->m_name.c_str(), attribute->m_description.c_str() );
		}
		ImGui::EndTable();
	}
	if ( const int others = flags.any & ~known; others != 0 ) {
		ImGui::TextDisabled( "Other flags set: %i", others );
		ImGui::SetItemTooltip( "Flags the entity class does not describe; they are kept" );
	}
}

void deleteSelectedKey(){
	if ( !g_selectedKey.empty() )
		run( [key = g_selectedKey](){ EntityInspector_deleteKey( key.c_str() ); } );
}

void drawKeyValues(){
	ImGui::BeginChild( "##keyvalues", ImVec2( 0, ImGui::GetTextLineHeightWithSpacing() * 7 ), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY );
	if ( ImGui::BeginTable( "##keys", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable ) ) {
		ImGui::TableSetupColumn( "key", ImGuiTableColumnFlags_WidthStretch, 1 );
		ImGui::TableSetupColumn( "value", ImGuiTableColumnFlags_WidthStretch, 3 ); // as the attributes
		for ( const auto& [key, value] : SelectedEntity_keyValues() ) {
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			if ( ImGui::Selectable( key.c_str(), key == g_selectedKey, ImGuiSelectableFlags_SpanAllColumns ) ) {
				g_selectedKey = key;
				strncpy( g_key, key.c_str(), sizeof( g_key ) - 1 );
				strncpy( g_value, value.c_str(), sizeof( g_value ) - 1 );
			}
			ImGui::TableNextColumn();
			ImGui::TextUnformatted( value.c_str() );
		}
		ImGui::EndTable();
	}
	// Delete removes the selected key while the list has the focus
	if ( ImGui::IsWindowFocused() ) {
		Shortcuts_reserveKey( ImGuiKey_Delete );
		if ( ImGui::IsKeyPressed( ImGuiKey_Delete, false ) )
			deleteSelectedKey();
	}
	ImGui::EndChild();
}

void drawKeyValueEntries(){
	const float labelWidth = ImGui::CalcTextSize( "Value" ).x + ImGui::GetStyle().ItemSpacing.x;
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted( "Key" );
	ImGui::SameLine( labelWidth + ImGui::GetStyle().WindowPadding.x );
	ImGui::SetNextItemWidth( -FLT_MIN );
	if ( ImGui::InputText( "##key", g_key, sizeof( g_key ), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackCharFilter, filterKeyChar ) )
		g_focusValue = true;

	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted( "Value" );
	ImGui::SameLine( labelWidth + ImGui::GetStyle().WindowPadding.x );
	if ( g_focusValue ) {
		ImGui::SetKeyboardFocusHere();
		g_focusValue = false;
	}
	ImGui::SetNextItemWidth( -FLT_MIN );
	if ( ImGui::InputText( "##value", g_value, sizeof( g_value ), ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackCharFilter, filterValueChar ) )
		run( [key = CopiedString( g_key ), value = CopiedString( g_value )](){ EntityInspector_setKeyValue( key.c_str(), value.c_str() ); } );

	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted( "Select by" );
	ImGui::SameLine();
	if ( ImGui::SmallButton( "key" ) )
		run( [key = CopiedString( g_key )](){ Select_EntitiesByKeyValue( key.c_str(), nullptr ); } );
	ImGui::SameLine();
	if ( ImGui::SmallButton( "value" ) )
		run( [value = CopiedString( g_value )](){ Select_EntitiesByKeyValue( nullptr, value.c_str() ); } );
	ImGui::SameLine();
	if ( ImGui::SmallButton( "key + value" ) )
		run( [key = CopiedString( g_key ), value = CopiedString( g_value )](){ Select_EntitiesByKeyValue( key.c_str(), value.c_str() ); } );
}

void drawButtons(){
	if ( ImGui::Button( "Clear All" ) )
		run( EntityInspector_clearAllKeyValues );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Delete all keys except classname and origin" );
	ImGui::SameLine();
	if ( ImGui::Button( "Delete Key" ) )
		deleteSelectedKey();
	ImGui::SameLine();
	struct { const char* label; const char* tip; bool targeting, targets; } const connections[] = {
		{ "<-", "Select targeting entities", true, false },
		{ "<->", "Select connected entities", true, true },
		{ "->", "Select targets", false, true },
	};
	for ( const auto& c : connections ) {
		if ( ImGui::Button( c.label ) )
			run( [c](){ Select_ConnectedEntities( c.targeting, c.targets, g_autoFocus ); } );
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( "%s", c.tip );
		ImGui::SameLine();
	}
	if ( ImGui::Checkbox( "Focus", &g_autoFocus ) && g_autoFocus )
		run( FocusAllViews );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "AutoFocus on Selection" );
}

/// A definition may name a key with its short forms ("_castshadows;_cs"): the one that is set, else the first.
CopiedString attributeKey( const char* names ){
	const char* const firstEnd = strchr( names, ';' );
	if ( firstEnd == nullptr )
		return names;
	for ( const char* name = names; ; ) {
		const char* end = strchr( name, ';' );
		const CopiedString key = end != nullptr ? CopiedString( StringRange( name, end ) ) : CopiedString( name );
		if ( SelectedEntity_keyValues().contains( key ) )
			return key;
		if ( end == nullptr )
			return StringRange( names, firstEnd );
		name = end + 1;
	}
}

void drawAttributes(){
	// at least some rows: the window scrolls when the parts above leave less
	const float height = std::max( ImGui::GetContentRegionAvail().y, ImGui::GetFrameHeightWithSpacing() * 8 );
	ImGui::BeginChild( "##attributes", ImVec2( 0, height ), ImGuiChildFlags_Borders );
	if ( g_currentClass != nullptr && ImGui::BeginTable( "##attributes", 2, ImGuiTableFlags_Resizable ) ) {
		ImGui::TableSetupColumn( "key", ImGuiTableColumnFlags_WidthStretch, 1 );
		ImGui::TableSetupColumn( "editor", ImGuiTableColumnFlags_WidthStretch, 3 );
		std::set<CopiedString> drawn;
		for ( const auto& [names, attribute] : g_currentClass->m_attributes ) {
			const CopiedString key = attributeKey( names.c_str() );
			const ListAttributeType* listType = nullptr;
			const EntityAttributeKind kind = EntityAttribute_kind( attribute.m_type.c_str(), &listType );
			if ( kind != EntityAttributeKind::none && drawn.insert( key ).second )
				drawAttribute( key.c_str(), &attribute, kind, listType );
		}
		// keys that are set but not described by the class
		const bool hasFlags = std::ranges::any_of( g_currentClass->flagnames, []( const char* name ){ return !string_empty( name ); } );
		for ( const auto& [key, value] : SelectedEntity_keyValues() )
			if ( !drawn.contains( key ) && !string_equal( key.c_str(), "classname" ) && !string_equal( key.c_str(), "origin" )
			  && !( hasFlags && string_equal( key.c_str(), "spawnflags" ) ) )
				drawAttribute( key.c_str(), nullptr, EntityKey_kind( key.c_str() ), nullptr );
		ImGui::EndTable();
	}
	ImGui::EndChild();
}

void update(){
	if ( !g_dirty )
		return;
	g_dirty = false;
	SelectedEntity_updateKeyValues();
	if ( !g_classesRealised ) {
		g_currentClass = nullptr;
		return;
	}
	const auto classname = SelectedEntity_keyValues().find( "classname" );
	EntityClass* eclass = GlobalEntityClassManager().findOrInsert( classname != SelectedEntity_keyValues().end() ? classname->second.c_str() : "", false );
	if ( eclass != g_currentClass ) {
		g_currentClass = eclass;
		g_listedClass = eclass;
		g_scrollToClass = true;
	}
}

/// the entity classes are loaded and unloaded with the game's definitions
class EntityClassObserver : public ModuleObserver
{
	std::size_t m_unrealised = 1;
public:
	void realise() override {
		if ( --m_unrealised == 0 ) {
			g_classes.clear();
			class Append : public EntityClassVisitor
			{
			public:
				void visit( EntityClass* e ) override {
					g_classes.push_back( e );
				}
			} append;
			GlobalEntityClassManager().forEach( append );
			std::ranges::sort( g_classes, []( const EntityClass* a, const EntityClass* b ){ return string_less_nocase( a->name(), b->name() ); } );
			g_classesRealised = true;
			EntityInspector_keyValueChanged();
		}
	}
	void unrealise() override {
		if ( ++m_unrealised == 1 ) {
			g_classesRealised = false;
			g_classes.clear();
			g_currentClass = g_listedClass = nullptr;
		}
	}
} g_entityClassObserver;

} // namespace

void EntityInspector_construct(){
	GlobalPreferenceSystem().registerPreference( "ImGuiEntityInspectorFolded", IntImportStringCaller( g_folded ), IntExportStringCaller( g_folded ) );
	GlobalEntityClassManager().attach( g_entityClassObserver );
	EntityBrowser_attachClasses();
}

void EntityInspector_destroy(){
	EntityBrowser_detachClasses();
	GlobalEntityClassManager().detach( g_entityClassObserver );
}

void EntityInspector_keyValueChanged(){
	ProblemList_keyValueChanged();
	Search_keyValueChanged();
	g_dirty = true;
	g_linksDirty = true;
	UI_requestFrame();
}

void EntityInspector_selectionChanged( const Selectable& ){
	EntityInspector_keyValueChanged();
}

void EntityInspector_ToggleShow(){
	g_focusRequested = true;
	UI_requestFrame();
}

void EntityInspector_create(){
	GlobalSelectionSystem().addSelectionChangeCallback( FreeCaller<void(const Selectable&), EntityInspector_selectionChanged>() );
	GlobalEntityCreator().setKeyValueChangedFunc( EntityInspector_keyValueChanged );
}

void EntityInspector_draw(){
	if ( g_focusRequested ) {
		ImGui::SetNextWindowFocus();
		g_focusRequested = false;
	}
	if ( ImGui::Begin( "Entity Inspector" ) ) {
		update();
		if ( section( c_sectionClasses, "Class" ) )
			drawClassList();
		if ( section( c_sectionDescription, "Description" ) )
			drawComment();
		drawSpawnflags();
		if ( section( c_sectionKeys, "Keys" ) ) {
			drawKeyValues();
			drawKeyValueEntries();
		}
		drawButtons();
		if ( section( c_sectionAttributes, "Attributes" ) )
			drawAttributes();
	}
	ImGui::End();
}
