/*
   Keyboard of the ImGui editor: shortcuts of the registered commands and toggles, and key events (key down
   and key up handlers, e.g. camera movement). As in the Qt editor:
   - a shortcut works once its command is connected: by a menu, or by command_connect_accelerator();
   - a key event fires for a key pressed without modifiers; it goes before the shortcuts, and its key down
     handler runs once (auto-repeat is swallowed);
   - shortcuts are off while text is typed in an ImGui field.
   Handlers run after the frame (UI_postCall): a command may open a modal dialog.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "sculpt.h"

#include "commands.h"
#include "string/string.h"
#include "stream/textstream.h"

#include "imgui.h"
#include "imgui_internal.h" // SetKeyOwner

#include <map>
#include <set>

namespace
{

/// connected commands and toggles, by name
std::map<CopiedString, const Command*> g_connected;
/// key events: handlers by shortcut
std::map<Shortcut, Callback<void()>> g_keyDown;
std::map<Shortcut, Callback<void()>> g_keyUp;
/// keys of key events held down, whose key up handler is due
std::set<ImGuiKey> g_heldKeys;
/// keys an ImGui panel takes: reserved during a frame, kept from the shortcuts in the next one
std::set<ImGuiKey> g_reservedKeys, g_reservedNow;

struct KeyMapping
{
	ImGuiKey imgui;
	unsigned int key;
	bool keypad;
};

std::vector<KeyMapping> makeKeyMappings(){
	std::vector<KeyMapping> keys;
	for ( int i = 0; i < 26; ++i )
		keys.push_back( { ImGuiKey( ImGuiKey_A + i ), unsigned( 'A' + i ), false } );
	for ( int i = 0; i < 10; ++i ) {
		keys.push_back( { ImGuiKey( ImGuiKey_0 + i ), unsigned( '0' + i ), false } );
		keys.push_back( { ImGuiKey( ImGuiKey_Keypad0 + i ), unsigned( '0' + i ), true } );
	}
	for ( int i = 0; i < 24; ++i )
		keys.push_back( { ImGuiKey( ImGuiKey_F1 + i ), Shortcut::F1 + i, false } );
	const KeyMapping named[] = {
		{ ImGuiKey_Apostrophe, '\'', false }, { ImGuiKey_Comma, ',', false }, { ImGuiKey_Minus, '-', false },
		{ ImGuiKey_Period, '.', false }, { ImGuiKey_Slash, '/', false }, { ImGuiKey_Semicolon, ';', false },
		{ ImGuiKey_Equal, '=', false }, { ImGuiKey_LeftBracket, '[', false }, { ImGuiKey_Backslash, '\\', false },
		{ ImGuiKey_RightBracket, ']', false }, { ImGuiKey_GraveAccent, '`', false },
		{ ImGuiKey_Escape, Shortcut::Escape, false }, { ImGuiKey_Tab, Shortcut::Tab, false },
		{ ImGuiKey_Backspace, Shortcut::Backspace, false }, { ImGuiKey_Enter, Shortcut::Return, false },
		{ ImGuiKey_Insert, Shortcut::Insert, false }, { ImGuiKey_Delete, Shortcut::Delete, false },
		{ ImGuiKey_Pause, Shortcut::Pause, false }, { ImGuiKey_PrintScreen, Shortcut::Print, false },
		{ ImGuiKey_Home, Shortcut::Home, false }, { ImGuiKey_End, Shortcut::End, false },
		{ ImGuiKey_LeftArrow, Shortcut::Left, false }, { ImGuiKey_UpArrow, Shortcut::Up, false },
		{ ImGuiKey_RightArrow, Shortcut::Right, false }, { ImGuiKey_DownArrow, Shortcut::Down, false },
		{ ImGuiKey_PageUp, Shortcut::PageUp, false }, { ImGuiKey_PageDown, Shortcut::PageDown, false },
		{ ImGuiKey_Space, Shortcut::Space, false },
		{ ImGuiKey_KeypadDecimal, '.', true }, { ImGuiKey_KeypadDivide, '/', true }, { ImGuiKey_KeypadMultiply, '*', true },
		{ ImGuiKey_KeypadSubtract, '-', true }, { ImGuiKey_KeypadAdd, '+', true }, { ImGuiKey_KeypadEnter, Shortcut::Enter, true },
		{ ImGuiKey_KeypadEqual, '=', true },
	};
	keys.insert( keys.end(), std::begin( named ), std::end( named ) );
	return keys;
}

const std::vector<KeyMapping>& keyMappings(){
	static const std::vector<KeyMapping> keys = makeKeyMappings();
	return keys;
}

/// keys that move the keyboard navigation of ImGui windows; not Escape: it deselects, also right after using a panel
bool isNavigationKey( ImGuiKey key ){
	switch ( key ) {
	case ImGuiKey_LeftArrow: case ImGuiKey_RightArrow: case ImGuiKey_UpArrow: case ImGuiKey_DownArrow:
	case ImGuiKey_PageUp: case ImGuiKey_PageDown: case ImGuiKey_Home: case ImGuiKey_End:
	case ImGuiKey_Space: case ImGuiKey_Enter: case ImGuiKey_KeypadEnter: case ImGuiKey_Tab:
		return true;
	default:
		return false;
	}
}

/// The modifiers held (Shortcut::Modifier) for \p mapping. macOS keeps Cmd+Tab ("Ctrl+Tab") for switching
/// applications: there the Control key stands for it with Tab.
unsigned int heldModifiers( const KeyMapping& mapping ){
	const ImGuiIO& io = ImGui::GetIO();
	unsigned int modifiers = 0;
	if ( io.KeyCtrl ) modifiers |= Shortcut::Ctrl;
	if ( io.KeyAlt ) modifiers |= Shortcut::Alt;
	if ( io.KeyShift ) modifiers |= Shortcut::Shift;
	if ( io.KeySuper ) modifiers |= Shortcut::Meta;
	if ( mapping.keypad ) modifiers |= Shortcut::Keypad;
#if defined( __APPLE__ )
	if ( mapping.key == Shortcut::Tab && ( modifiers & Shortcut::Meta ) )
		modifiers = ( modifiers & ~Shortcut::Meta ) | Shortcut::Ctrl;
#endif
	return modifiers;
}

void runAfterFrame( const Callback<void()>& callback ){
	UI_postCall( [callback](){ callback(); } );
}

void connect( const char* name, const Command& command ){
	g_connected.insert_or_assign( name, &command );
}

} // namespace

void command_connect_accelerator( const char* commandName ){
	GlobalShortcuts_register( commandName, 1 );
	connect( commandName, GlobalCommands_find( commandName ) );
}
void command_disconnect_accelerator( const char* commandName ){
	g_connected.erase( commandName );
}
void toggle_add_accelerator( const char* commandName ){
	GlobalShortcuts_register( commandName, 2 );
	connect( commandName, GlobalToggles_find( commandName ).m_command );
}
void toggle_remove_accelerator( const char* name ){
	g_connected.erase( name );
}

void KeyEvent_connect( const char* name ){
	const KeyEvent& keyEvent = GlobalKeyEvents_find( name );
	if ( !keyEvent.m_accelerator.isValid() )
		return;
	if ( !g_keyDown.try_emplace( keyEvent.m_accelerator, keyEvent.m_keyDown ).second )
		globalErrorStream() << "keydown_accelerators_add: already exists: " << Quoted( keyEvent.m_accelerator.toString().c_str() ) << '\n';
	if ( !g_keyUp.try_emplace( keyEvent.m_accelerator, keyEvent.m_keyUp ).second )
		globalErrorStream() << "keyup_accelerators_add: already exists: " << Quoted( keyEvent.m_accelerator.toString().c_str() ) << '\n';
}
void KeyEvent_disconnect( const char* name ){
	const KeyEvent& keyEvent = GlobalKeyEvents_find( name );
	if ( !keyEvent.m_accelerator.isValid() )
		return;
	if ( g_keyDown.erase( keyEvent.m_accelerator ) == 0 )
		globalErrorStream() << "keydown_accelerators_remove: not found: " << Quoted( keyEvent.m_accelerator.toString().c_str() ) << '\n';
	if ( g_keyUp.erase( keyEvent.m_accelerator ) == 0 )
		globalErrorStream() << "keyup_accelerators_remove: not found: " << Quoted( keyEvent.m_accelerator.toString().c_str() ) << '\n';
}

void Shortcuts_releaseAll(){
	for ( ImGuiKey key : std::exchange( g_heldKeys, {} ) )
		for ( const KeyMapping& mapping : keyMappings() )
			if ( mapping.imgui == key )
				if ( auto up = g_keyUp.find( Shortcut( mapping.key, 0 ) ); up != g_keyUp.end() )
					up->second();
}

void Shortcuts_reserveKey( int key ){
	g_reservedNow.insert( ImGuiKey( key ) );
}

Shortcut Shortcuts_pressed(){
	for ( const KeyMapping& mapping : keyMappings() ) {
		if ( !ImGui::IsKeyPressed( mapping.imgui, false ) )
			continue;
		return Shortcut( mapping.key, heldModifiers( mapping ) );
	}
	return {};
}

void Shortcuts_frame(){
	const ImGuiIO& io = ImGui::GetIO();
	g_reservedKeys = std::exchange( g_reservedNow, {} );
#if defined( __APPLE__ )
	if ( io.KeySuper ) // Control: Tab is a shortcut then (heldModifiers), and does not move to a panel's next entry
		ImGui::SetKeyOwner( ImGuiKey_Tab, ImGui::GetID( "##shortcuts tab" ) );
#endif

	// key ups: also while typing, so that no movement goes on
	for ( auto it = g_heldKeys.begin(); it != g_heldKeys.end(); ) {
		if ( ImGui::IsKeyDown( *it ) ) {
			++it;
			continue;
		}
		for ( const KeyMapping& mapping : keyMappings() )
			if ( mapping.imgui == *it )
				if ( auto up = g_keyUp.find( Shortcut( mapping.key, 0 ) ); up != g_keyUp.end() )
					runAfterFrame( up->second );
		it = g_heldKeys.erase( it );
	}

	if ( Sculpt_busy() )
		return;
	if ( io.WantTextInput || ImGui::IsPopupOpen( "", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel ) )
		return; // typing, or a menu or dialog is open: the keys are theirs

	const bool noModifiers = !io.KeyCtrl && !io.KeyAlt && !io.KeyShift && !io.KeySuper;
	bool held = false;
	for ( const KeyMapping& mapping : keyMappings() ) {
		if ( !ImGui::IsKeyDown( mapping.imgui ) )
			continue;
		held = true;
		if ( !ImGui::IsKeyPressed( mapping.imgui, true ) )
			continue;

		// key events: a key without modifiers (keypad keys have one)
		if ( noModifiers && !mapping.keypad ) {
			const Shortcut plain( mapping.key, 0 );
			if ( auto down = g_keyDown.find( plain ); down != g_keyDown.end() ) {
				if ( g_heldKeys.insert( mapping.imgui ).second )
					runAfterFrame( down->second );
				continue; // auto-repeat too
			}
		}

		if ( g_reservedKeys.contains( mapping.imgui ) )
			continue;

		// keyboard navigation of an ImGui window (not the views) keeps its keys
		if ( io.NavActive && isNavigationKey( mapping.imgui ) && !io.KeyCtrl && !io.KeyAlt && !io.KeySuper )
			continue;

		const Shortcut shortcut( mapping.key, heldModifiers( mapping ) );
		for ( const auto& [name, command] : g_connected ) {
			if ( command->m_accelerator == shortcut ) {
				runAfterFrame( command->m_callback );
				break;
			}
		}
	}
	if ( held )
		UI_requestFrame(); // ImGui repeats held keys on its frames
}
