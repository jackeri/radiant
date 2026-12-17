/*
   The main menu bar of the ImGui editor. The menus are defined once for both UIs (mainmenu.cpp, through the
   toolkit-free Menu of uimenu.h); here they are recorded into a tree at startup and drawn from it every
   frame. Dynamic sections (recent files, builds, grid sizes...) are built again each time they are drawn.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "menutree.h"

#include "uimenu.h"
#include "mainmenu.h"
#include "commands.h"
#include "uidialogs.h"
#include "version.h"
#include "string/string.h"

#include "imgui.h"

#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

/// Menu label without the mnemonic marks ("&File" -> "File", "&&" -> "&"): ImGui menus have no mnemonics.
std::string MenuTree_label( const char* mnemonic ){
	std::string label;
	for ( const char* c = mnemonic; *c != '\0'; ++c ) {
		if ( *c == '&' ) {
			if ( c[1] != '&' )
				continue;
			++c;
		}
		label += *c;
	}
	return label;
}

/// State of a registered toggle, kept up to date by the toggle (all of them are ToggleItems).
bool MenuTree_toggleState( const char* name ){
	static std::map<CopiedString, bool> s_states;
	auto [it, inserted] = s_states.try_emplace( name, false );
	if ( inserted )
		GlobalToggles_find( name ).m_exportCallback( PointerCaller<bool, void(bool), +[]( bool* state, bool value ){ *state = value; }>( &it->second ) );
	return it->second;
}

void MenuTree_runAfterFrame( const Callback<void()>& callback ){
	UI_postCall( [callback](){ callback(); } );
}

namespace
{

MenuTree g_mainMenu;

} // namespace

std::string Shortcut_displayText( const Shortcut& shortcut ){
	if ( !shortcut.isValid() )
		return {};
	// toString() writes the modifiers first, each as "Name+", then the key
	const unsigned int m = shortcut.modifiers();
	const std::string text = shortcut.toString();
	std::size_t keyStart = 0;
	for ( const auto [modifier, name] : { std::pair{ Shortcut::Ctrl, "Ctrl+" }, { Shortcut::Alt, "Alt+" }, { Shortcut::Shift, "Shift+" },
	                                       { Shortcut::Meta, "Meta+" }, { Shortcut::Keypad, "Num+" } } )
		if ( m & modifier )
			keyStart += std::strlen( name );
	std::string shown;
#if defined( __APPLE__ )
	// as in Qt, "Ctrl" is the Command key and "Meta" the Control key: show their macOS names
	if ( m & Shortcut::Meta ) shown += "Ctrl+";
	if ( m & Shortcut::Alt ) shown += "Option+";
	if ( m & Shortcut::Shift ) shown += "Shift+";
	if ( m & Shortcut::Ctrl ) shown += shortcut.key() == Shortcut::Tab ? "Ctrl+" : "Cmd+"; // Cmd+Tab is the system's (shortcuts.cpp)
#else
	if ( m & Shortcut::Ctrl ) shown += "Ctrl+";
	if ( m & Shortcut::Alt ) shown += "Alt+";
	if ( m & Shortcut::Shift ) shown += "Shift+";
	if ( m & Shortcut::Meta ) shown += "Meta+";
#endif
	if ( m & Shortcut::Keypad ) shown += "Num+";
	return shown + text.substr( keyStart );
}

void MainMenu_create(){
	MainMenuStyle style;
	style.viewToggles = true;     // the camera and three 2D views, each a window to show or hide
	style.commandPalette = true;
	style.maximizeInViews = true;
	style.groups = true;
	style.terrain = true;
	style.isolate = true;
	style.problemList = true;
	style.search = true;
	style.entityBrowser = true;
	style.shapes = true;
	style.sweep = true;
	style.uvEditor = true;
	style.entityModels = true;
	style.faceGrid = true;
	style.outlines = true;
	style.mouseHints = true;
	style.layoutMenu = ViewLayout_menu;
	style.consoleItem = true;     // focus the window
	style.texturesItem = true;
	style.orthoViewTypes = true;
	style.pluginsMenu = PluginsMenu_construct;
	MainMenu_construct( g_mainMenu, style );
	g_mainMenu.connectShortcuts();
}

void MainMenu_forEach( const std::function<void(const MenuTree::Leaf&)>& visit ){
	g_mainMenu.forEach( visit );
}

void MainMenu_draw(){
	if ( ImGui::BeginMainMenuBar() ) {
		g_mainMenu.draw(); // the items of the bar are the menus
		ImGui::EndMainMenuBar();
	}
}

// ---- about ---------------------------------------------------------------------------------------------

void DoAbout(){
	ui_messageBox( RADIANT_APP_NAME " " RADIANT_VERSION "\n" __DATE__ "\n\n" RADIANT_ABOUTMSG "\n\n"
	               "ImGui editor (radiant-imgui), Dear ImGui " IMGUI_VERSION,
	               "About " RADIANT_APP_NAME );
}
