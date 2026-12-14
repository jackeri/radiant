/*
   Entity inspector window of the ImGui editor (Qt: entityinspector.cpp). From the top: the entity classes
   (a double click gives the selection that class), the class description, the spawnflags, the key values
   of the selection, key and value entries with their buttons, and an editor for each attribute of the
   class. The editing itself is shared with the Qt inspector (entityinspectorcore.cpp).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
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
#include <map>
#include <optional>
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
bool valueEntry( const char* id, const char* current, CopiedString& edited, float width = -FLT_MIN, std::optional<NameList> names = {} ){
	static std::map<ImGuiID, std::array<char, 1024>> s_buffers;
	const ImGuiID itemId = ImGui::GetID( id );
	auto& buffer = s_buffers[itemId];
	if ( ImGui::GetActiveID() != itemId ) {
		strncpy( buffer.data(), current, buffer.size() - 1 );
		buffer.back() = '\0';
	}
	ImGui::SetNextItemWidth( width );
	if ( names )
		InputTextCompleted( id, buffer.data(), buffer.size(), *names, 0, filterValueChar );
	else
		ImGui::InputText( id, buffer.data(), buffer.size(), ImGuiInputTextFlags_CallbackCharFilter, filterValueChar );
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

// ---- attribute editors ---------------------------------------------------------------------------------

void drawAttribute( const char* key, const EntityClassAttribute& attribute ){
	const ListAttributeType* listType = nullptr;
	const EntityAttributeKind kind = EntityAttribute_kind( attribute.m_type.c_str(), &listType );
	if ( kind == EntityAttributeKind::none )
		return;
	const char* value = SelectedEntity_getValueForKey( key );

	ImGui::TableNextRow();
	ImGui::TableNextColumn();
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted( key );
	tooltip( attribute.m_name.c_str(), attribute.m_description.c_str() );
	ImGui::TableNextColumn();
	ImGui::PushID( key );
	CopiedString edited;
	switch ( kind ) {
	case EntityAttributeKind::boolean: {
		bool checked = atoi( value ) != 0; // atoi( empty ) is also 0
		if ( ImGui::Checkbox( "##value", &checked ) )
			setKeyValue( key, checked ? "1" : "" );
		break;
	}
	case EntityAttributeKind::string:
		if ( valueEntry( "##value", value, edited ) )
			setKeyValue( key, edited.c_str() );
		break;
	case EntityAttributeKind::shader:
	case EntityAttributeKind::texture: {
		// as the Qt inspector: textures without "textures/" only for games showing wads
		const NameList names = kind == EntityAttributeKind::shader ? NameList::shaders
		                     : string_empty( GlobalRadiant().getGameDescriptionKeyValue( "show_wads" ) ) ? NameList::allShaders
		                     : NameList::textures;
		if ( valueEntry( "##value", value, edited, -FLT_MIN, names ) )
			setKeyValue( key, edited.c_str() );
		break;
	}
	case EntityAttributeKind::color:
	case EntityAttributeKind::model:
	case EntityAttributeKind::sound: {
		if ( valueEntry( "##value", value, edited, rowItemWidth( 1, "..." ) ) )
			setKeyValue( key, edited.c_str() );
		ImGui::SameLine();
		if ( ImGui::Button( "..." ) ) {
			run( [kind, key = CopiedString( key ), value = CopiedString( value )](){
				if ( kind == EntityAttributeKind::color ) {
					Vector3 color( 1, 1, 1 );
					string_parse_vector3( value.c_str(), color );
					if ( ui_colorDialog( color ) ) {
						char buffer[64];
						snprintf( buffer, sizeof( buffer ), "%g %g %g", color[0], color[1], color[2] );
						Scene_EntitySetKeyValue_Selected_Undoable( key.c_str(), buffer );
					}
				}
				else {
					const char* filename = kind == EntityAttributeKind::model ? misc_model_dialog( value.c_str() ) : EntityInspector_browseSound( value.c_str() );
					if ( filename != nullptr )
						Scene_EntitySetKeyValue_Selected_Undoable( key.c_str(), filename );
				}
			} );
		}
		break;
	}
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
		const auto current = listType->findValue( value );
		const char* shown = current != listType->end() ? current->first.c_str() : ( listType->begin() != listType->end() ? listType->begin()->first.c_str() : "" );
		ImGui::SetNextItemWidth( -FLT_MIN );
		if ( ImGui::BeginCombo( "##value", shown ) ) {
			for ( auto i = listType->begin(); i != listType->end(); ++i )
				if ( ImGui::Selectable( i->first.c_str(), i == current ) )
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
	const int flags = atoi( SelectedEntity_getValueForKey( "spawnflags" ) );
	if ( ImGui::BeginTable( "##spawnflags", 4 ) ) {
		for ( int i = 0; i < count; ++i ) {
			ImGui::TableNextColumn();
			bool checked = flags & ( 1 << flagBits[i] );
			if ( ImGui::Checkbox( StringStream<64>( LowerCase( g_currentClass->flagnames[flagBits[i]] ) ), &checked ) ) {
				// as the Qt inspector: the flags of the class, the others are dropped
				int newFlags = 0;
				for ( int j = 0; j < count; ++j )
					if ( j == i ? checked : ( flags & ( 1 << flagBits[j] ) ) != 0 )
						newFlags |= 1 << flagBits[j];
				run( [newFlags](){ EntityInspector_setSpawnflags( newFlags ); } );
			}
			if ( const EntityClassAttribute* attribute = g_currentClass->flagAttributes[flagBits[i]] )
				tooltip( attribute->m_name.c_str(), attribute->m_description.c_str() );
		}
		ImGui::EndTable();
	}
}

void deleteSelectedKey(){
	if ( !g_selectedKey.empty() )
		run( [key = g_selectedKey](){ EntityInspector_deleteKey( key.c_str() ); } );
}

void drawKeyValues(){
	ImGui::BeginChild( "##keyvalues", ImVec2( 0, ImGui::GetTextLineHeightWithSpacing() * 7 ), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY );
	if ( ImGui::BeginTable( "##keyvalues", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable ) ) {
		ImGui::TableSetupColumn( "key", ImGuiTableColumnFlags_WidthFixed );
		ImGui::TableSetupColumn( "value", ImGuiTableColumnFlags_WidthStretch );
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

void drawAttributes(){
	ImGui::BeginChild( "##attributes", ImVec2( 0, 0 ), ImGuiChildFlags_Borders );
	if ( g_currentClass != nullptr && ImGui::BeginTable( "##attributes", 2, ImGuiTableFlags_Resizable ) ) {
		ImGui::TableSetupColumn( "key", ImGuiTableColumnFlags_WidthStretch, 1 );
		ImGui::TableSetupColumn( "editor", ImGuiTableColumnFlags_WidthStretch, 3 );
		for ( const auto& [key, attribute] : g_currentClass->m_attributes )
			drawAttribute( key.c_str(), attribute );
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
	GlobalEntityClassManager().attach( g_entityClassObserver );
}

void EntityInspector_destroy(){
	GlobalEntityClassManager().detach( g_entityClassObserver );
}

void EntityInspector_keyValueChanged(){
	g_dirty = true;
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
		drawClassList();
		drawComment();
		drawSpawnflags();
		drawKeyValues();
		drawKeyValueEntries();
		drawButtons();
		drawAttributes();
	}
	ImGui::End();
}
