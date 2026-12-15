/*
   GUI themes of the ImGui editor (Qt: theme.cpp): ImGui's built-in styles, chosen in the Colors menu
   ("GUI Theme") and kept in the preference ImGuiTheme. The light theme uses the icons darkened as Qt's
   light icons (toolbar.cpp).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "theme.h"
#include "uimenu.h"
#include "preferencesystem.h"
#include "stringio.h"
#include "generic/callback.h"

#include "imgui.h"

namespace
{

enum Theme { Dark, Light, Classic, Count };
const char* const c_names[Count] = { "Dark", "Light", "Classic" };

int g_theme = Dark;

void theme_set( int theme ){
	g_theme = ( 0 <= theme && theme < Count ) ? theme : Dark;
	Theme_apply();
	Toolbar_iconsChanged();
	UI_requestFrame();
}

} // namespace

void Theme_apply(){
	if ( ImGui::GetCurrentContext() == nullptr )
		return;
	switch ( g_theme ) {
	case Light: ImGui::StyleColorsLight(); break;
	case Classic: ImGui::StyleColorsClassic(); break;
	default: ImGui::StyleColorsDark(); break;
	}
	// opaque: a window with a system window of its own has nothing behind it
	ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w = 1;
	ImGui::GetStyle().Colors[ImGuiCol_PopupBg].w = 1;
}

bool Theme_lightIcons(){
	return g_theme == Light;
}

void theme_construct(){
	Theme_apply(); // the preferences are loaded before the window: main.cpp applies it again then
}

void theme_construct_menu( Menu* menu ){
	Menu* submenu = menu->addMenu( "GUI Theme" );
	submenu->addDynamic( makeCallbackF( +[]( Menu& section ){
		for ( int i = 0; i < Count; ++i ) {
			static int s_themes[Count] = { Dark, Light, Classic };
			section.addCallback( c_names[i], PointerCaller<int, void(), +[]( int* theme ){ theme_set( *theme ); }>( &s_themes[i] ),
			                     i == g_theme ? Menu::Check::on : Menu::Check::off );
		}
	} ) );
}

void theme_registerGlobalPreference( PreferenceSystem& preferences ){
	// not GUITheme: the Qt editor's themes are other ones
	preferences.registerPreference( "ImGuiTheme", IntImportStringCaller( g_theme ), IntExportStringCaller( g_theme ) );
}
