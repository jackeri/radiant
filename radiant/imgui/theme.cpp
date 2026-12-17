/*
   GUI themes of the ImGui editor (Qt: theme.cpp): the editor's own, "Radiant" (the default), and ImGui's
   built-in styles, chosen in the Colors menu ("GUI Theme") and kept in the preference ImGuiTheme. The light theme uses the icons darkened as Qt's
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

/// the preference's values. 0 was Dark, the default before: profiles that kept it get the new default.
enum Theme { Radiant, Light, Classic, Dark, Count };
const char* const c_names[Count] = { RADIANT_APP_NAME, "Light", "Classic", "Dark" };

int g_theme = Radiant;

/// 0xRRGGBB
ImVec4 rgb( unsigned int colour, float alpha = 1 ){
	return ImVec4( ( colour >> 16 & 0xff ) / 255.f, ( colour >> 8 & 0xff ) / 255.f, ( colour & 0xff ) / 255.f, alpha );
}

/// Graphite surfaces, darker where something is typed or listed and lighter where it is pressed, so that the
/// views and textures stand out; blue for what is selected or active, amber for what asks for attention.
void styleRadiant( ImGuiStyle& style ){
	ImGui::StyleColorsDark( &style ); // for colours that later ImGui versions add

	const ImVec4 deep = rgb( 0x14171a ), base = rgb( 0x1e2226 ), raised = rgb( 0x24292e );
	const ImVec4 button = rgb( 0x353d45 ), buttonHovered = rgb( 0x434e59 );
	const ImVec4 line = rgb( 0x363d44 );
	const ImVec4 accent = rgb( 0x4f9fe6 ), accentBright = rgb( 0x7cbcf5 ), accentDeep = rgb( 0x2b5a86 );
	const ImVec4 amber = rgb( 0xf2a33a );

	ImVec4* colors = style.Colors;
	colors[ImGuiCol_Text] = rgb( 0xdce1e6 );
	colors[ImGuiCol_TextDisabled] = rgb( 0x87919b );
	colors[ImGuiCol_TextLink] = accentBright;
	colors[ImGuiCol_TextSelectedBg] = rgb( 0x4f9fe6, 0.35f );
	colors[ImGuiCol_InputTextCursor] = accentBright;

	colors[ImGuiCol_WindowBg] = base;
	colors[ImGuiCol_ChildBg] = ImVec4( 0, 0, 0, 0 );
	colors[ImGuiCol_PopupBg] = raised;
	colors[ImGuiCol_MenuBarBg] = deep;
	colors[ImGuiCol_DockingEmptyBg] = deep;
	colors[ImGuiCol_Border] = line;
	colors[ImGuiCol_BorderShadow] = ImVec4( 0, 0, 0, 0 );
	colors[ImGuiCol_TitleBg] = deep;
	colors[ImGuiCol_TitleBgActive] = deep;
	colors[ImGuiCol_TitleBgCollapsed] = deep;

	colors[ImGuiCol_FrameBg] = deep;
	colors[ImGuiCol_FrameBgHovered] = rgb( 0x1a2026 );
	colors[ImGuiCol_FrameBgActive] = rgb( 0x1c2833 );
	colors[ImGuiCol_CheckMark] = accentBright;
	colors[ImGuiCol_CheckboxSelectedBg] = accentDeep;
	colors[ImGuiCol_SliderGrab] = accent;
	colors[ImGuiCol_SliderGrabActive] = accentBright;

	colors[ImGuiCol_Button] = button;
	colors[ImGuiCol_ButtonHovered] = buttonHovered;
	colors[ImGuiCol_ButtonActive] = accentDeep; // the toolbars' switched on buttons too: the icons are mostly orange
	colors[ImGuiCol_Header] = rgb( 0x2c3f52 );
	colors[ImGuiCol_HeaderHovered] = rgb( 0x35495d );
	colors[ImGuiCol_HeaderActive] = accentDeep;

	colors[ImGuiCol_Separator] = line;
	colors[ImGuiCol_SeparatorHovered] = accent;
	colors[ImGuiCol_SeparatorActive] = accentBright;
	colors[ImGuiCol_ResizeGrip] = line;
	colors[ImGuiCol_ResizeGripHovered] = accent;
	colors[ImGuiCol_ResizeGripActive] = accentBright;
	colors[ImGuiCol_ScrollbarBg] = ImVec4( 0, 0, 0, 0 );
	colors[ImGuiCol_ScrollbarGrab] = rgb( 0x434c55 );
	colors[ImGuiCol_ScrollbarGrabHovered] = rgb( 0x566069 );
	colors[ImGuiCol_ScrollbarGrabActive] = accent;

	colors[ImGuiCol_Tab] = deep;
	colors[ImGuiCol_TabHovered] = buttonHovered;
	colors[ImGuiCol_TabSelected] = button;
	colors[ImGuiCol_TabSelectedOverline] = accent;
	colors[ImGuiCol_TabDimmed] = deep;
	colors[ImGuiCol_TabDimmedSelected] = raised;
	colors[ImGuiCol_TabDimmedSelectedOverline] = rgb( 0x4b5560 );
	colors[ImGuiCol_DockingPreview] = rgb( 0x4f9fe6, 0.45f );
	colors[ImGuiCol_UnsavedMarker] = amber;

	colors[ImGuiCol_PlotLines] = accent;
	colors[ImGuiCol_PlotLinesHovered] = amber;
	colors[ImGuiCol_PlotHistogram] = amber; // the editor's highlighted text too
	colors[ImGuiCol_PlotHistogramHovered] = rgb( 0xffbf69 );
	colors[ImGuiCol_TableHeaderBg] = raised;
	colors[ImGuiCol_TableBorderStrong] = line;
	colors[ImGuiCol_TableBorderLight] = rgb( 0x2b3137 );
	colors[ImGuiCol_TableRowBg] = ImVec4( 0, 0, 0, 0 );
	colors[ImGuiCol_TableRowBgAlt] = ImVec4( 1, 1, 1, 0.025f );
	colors[ImGuiCol_TreeLines] = line;
	colors[ImGuiCol_DragDropTarget] = amber;
	colors[ImGuiCol_DragDropTargetBg] = rgb( 0xf2a33a, 0.12f );
	colors[ImGuiCol_NavCursor] = accent;
	colors[ImGuiCol_NavWindowingHighlight] = rgb( 0x7cbcf5, 0.7f );
	colors[ImGuiCol_NavWindowingDimBg] = rgb( 0x0b0d0f, 0.5f );
	colors[ImGuiCol_ModalWindowDimBg] = rgb( 0x0b0d0f, 0.5f );

	style.WindowRounding = 6;
	style.ChildRounding = 4;
	style.PopupRounding = 5;
	style.FrameRounding = 4;
	style.GrabRounding = 3;
	style.TabRounding = 4;
	style.ScrollbarRounding = 6;
	style.MenuItemRounding = 3;
	style.WindowPadding = ImVec2( 8, 7 );
	style.FramePadding = ImVec2( 6, 4 );
	style.ItemSpacing = ImVec2( 7, 5 );
	style.ItemInnerSpacing = ImVec2( 5, 4 );
	style.CellPadding = ImVec2( 5, 3 );
	style.ScrollbarSize = 12;
	style.GrabMinSize = 12;
	style.TabBarOverlineSize = 2;
	style.DockingSeparatorSize = 3;
	style.WindowMenuButtonPosition = ImGuiDir_Right;
}

void theme_set( int theme ){
	g_theme = ( 0 <= theme && theme < Count ) ? theme : Radiant;
	Theme_apply();
	Toolbar_iconsChanged();
	UI_requestFrame();
}

} // namespace

void Theme_apply(){
	if ( ImGui::GetCurrentContext() == nullptr )
		return;
	ImGuiStyle& current = ImGui::GetStyle();
	ImGuiStyle style; // ImGui's sizes: another theme may have changed them. The font's stay.
	style.FontSizeBase = current.FontSizeBase;
	style.FontScaleMain = current.FontScaleMain;
	style.FontScaleDpi = current.FontScaleDpi;
	style._NextFrameFontSizeBase = current._NextFrameFontSizeBase;
	switch ( g_theme ) {
	case Light: ImGui::StyleColorsLight( &style ); break;
	case Classic: ImGui::StyleColorsClassic( &style ); break;
	case Dark: ImGui::StyleColorsDark( &style ); break;
	default: styleRadiant( style ); break;
	}
	current = style;
	// opaque: a window with a system window of its own has nothing behind it
	ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w = 1;
	ImGui::GetStyle().Colors[ImGuiCol_PopupBg].w = 1;
}

bool Theme_flatToolbars(){
	return g_theme == Radiant;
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
		static int s_themes[Count] = { Radiant, Dark, Light, Classic }; // the menu's order
		for ( int& theme : s_themes ) {
			section.addCallback( c_names[theme], PointerCaller<int, void(), +[]( int* theme ){ theme_set( *theme ); }>( &theme ),
			                     theme == g_theme ? Menu::Check::on : Menu::Check::off );
		}
	} ) );
}

void theme_registerGlobalPreference( PreferenceSystem& preferences ){
	// not GUITheme: the Qt editor's themes are other ones
	preferences.registerPreference( "ImGuiTheme", IntImportStringCaller( g_theme ), IntExportStringCaller( g_theme ) );
}
