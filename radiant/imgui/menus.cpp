/*
   The main menu bar of the ImGui editor. The menus are defined once for both UIs (mainmenu.cpp, through the
   toolkit-free Menu of uimenu.h); here they are recorded into a tree at startup and drawn from it every
   frame. Dynamic sections (recent files, builds, grid sizes...) are built again each time they are drawn.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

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

namespace
{

/// Menu label without the mnemonic marks ("&File" -> "File", "&&" -> "&"): ImGui menus have no mnemonics.
std::string menuLabel( const char* mnemonic ){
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
bool toggleState( const char* name ){
	static std::map<CopiedString, bool> s_states;
	auto [it, inserted] = s_states.try_emplace( name, false );
	if ( inserted )
		GlobalToggles_find( name ).m_exportCallback( PointerCaller<bool, void(bool), +[]( bool* state, bool value ){ *state = value; }>( &it->second ) );
	return it->second;
}

void runAfterFrame( const Callback<void()>& callback ){
	UI_postCall( [callback](){ callback(); } );
}

/// Menu recorded into a tree, drawn with ImGui.
class MenuTree final : public Menu
{
	struct Item
	{
		enum class Type { command, toggle, callback, label, colour, menu, separator, dynamic };
		Type type;
		std::string label;
		CopiedString name;                 // command or toggle
		Check check = Check::none;
		Callback<void()> callback;
		Callback<Vector3()> colour;
		Callback<void(Menu&)> build;
		std::unique_ptr<MenuTree> submenu;
		std::string tooltip;
	};
	std::vector<Item> m_items;

	Item& add( Item::Type type, const char* mnemonic = "" ){
		Item& item = m_items.emplace_back();
		item.type = type;
		item.label = menuLabel( mnemonic );
		return item;
	}
public:
	void addCommand( const char* mnemonic, const char* commandName, Check check ) override {
		Item& item = add( Item::Type::command, mnemonic );
		item.name = commandName;
		item.check = check;
	}
	void addToggle( const char* mnemonic, const char* toggleName ) override {
		add( Item::Type::toggle, mnemonic ).name = toggleName;
	}
	void addCallback( const char* mnemonic, const Callback<void()>& callback ) override {
		add( Item::Type::callback, mnemonic ).callback = callback;
	}
	void addLabel( const char* text ) override {
		add( Item::Type::label ).label = text;
	}
	void addColour( const char* mnemonic, const Callback<Vector3()>& getColour, const Callback<void()>& callback ) override {
		Item& item = add( Item::Type::colour, mnemonic );
		item.colour = getColour;
		item.callback = callback;
	}
	Menu* addMenu( const char* mnemonic ) override {
		return ( add( Item::Type::menu, mnemonic ).submenu = std::make_unique<MenuTree>() ).get();
	}
	void addSeparator() override {
		add( Item::Type::separator );
	}
	void setTooltip( const char* text ) override {
		if ( !m_items.empty() )
			m_items.back().tooltip = text;
	}
	void addDynamic( const Callback<void(Menu&)>& build ) override {
		add( Item::Type::dynamic ).build = build;
	}

	/// Activates the shortcuts of the commands and toggles in the menu, as the Qt menus do.
	void connectShortcuts() const {
		for ( const Item& item : m_items ) {
			switch ( item.type ) {
			case Item::Type::command: command_connect_accelerator( item.name.c_str() ); break;
			case Item::Type::toggle: toggle_add_accelerator( item.name.c_str() ); break;
			case Item::Type::menu: item.submenu->connectShortcuts(); break;
			case Item::Type::dynamic: {
				MenuTree section;
				item.build( section );
				section.connectShortcuts();
				break;
			}
			default: break;
			}
		}
	}

	/// Draws the items into the open menu; top-level items of the menu bar are menus.
	void draw() const {
		for ( std::size_t i = 0; i < m_items.size(); ++i ) {
			const Item& item = m_items[i];
			ImGui::PushID( int( i ) );
			switch ( item.type ) {
			case Item::Type::command: {
				const Command& command = GlobalCommands_find( item.name.c_str() );
				if ( ImGui::MenuItem( item.label.c_str(), Shortcut_displayText( command.m_accelerator ).c_str(), item.check == Check::on ) )
					runAfterFrame( command.m_callback );
				break;
			}
			case Item::Type::toggle: {
				const Toggle& toggle = GlobalToggles_find( item.name.c_str() );
				if ( ImGui::MenuItem( item.label.c_str(), Shortcut_displayText( toggle.m_command.m_accelerator ).c_str(), toggleState( item.name.c_str() ) ) )
					runAfterFrame( toggle.m_command.m_callback );
				break;
			}
			case Item::Type::callback:
				if ( ImGui::MenuItem( item.label.c_str() ) )
					runAfterFrame( item.callback );
				break;
			case Item::Type::label:
				ImGui::MenuItem( item.label.c_str(), nullptr, false, false );
				break;
			case Item::Type::colour: {
				if ( ImGui::MenuItem( item.label.c_str(), "      " ) ) // the shortcut column holds the swatch
					runAfterFrame( item.callback );
				const Vector3 colour = item.colour();
				const float size = ImGui::GetTextLineHeight();
				const ImVec2 max( ImGui::GetItemRectMax().x - ImGui::GetStyle().ItemSpacing.x, ImGui::GetItemRectMax().y - ( ImGui::GetItemRectSize().y - size ) / 2 );
				ImGui::GetWindowDrawList()->AddRectFilled( ImVec2( max.x - 2 * size, max.y - size ), max,
				                                           ImGui::ColorConvertFloat4ToU32( ImVec4( colour[0], colour[1], colour[2], 1 ) ) );
				break;
			}
			case Item::Type::menu:
				if ( ImGui::BeginMenu( item.label.c_str() ) ) {
					item.submenu->draw();
					ImGui::EndMenu();
				}
				break;
			case Item::Type::separator:
				ImGui::Separator();
				break;
			case Item::Type::dynamic: {
				MenuTree section;
				item.build( section );
				section.draw();
				break;
			}
			}
			if ( !item.tooltip.empty() && ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
				ImGui::SetTooltip( "%s", item.tooltip.c_str() );
			ImGui::PopID();
		}
	}
};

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
	if ( m & Shortcut::Ctrl ) shown += "Cmd+";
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
	style.viewToggles = false;    // one camera and one 2D view, always shown: their windows are docked
	style.consoleItem = true;     // focus the window
	style.texturesItem = true;
	style.orthoViewTypes = true;
	style.pluginsMenu = nullptr;  // plugins are not loaded yet (phase 4)
	MainMenu_construct( g_mainMenu, style );
	g_mainMenu.connectShortcuts();
}

void MainMenu_draw(){
	if ( ImGui::BeginMainMenuBar() ) {
		g_mainMenu.draw(); // the items of the bar are the menus
		ImGui::EndMainMenuBar();
	}
}

// ---- about ---------------------------------------------------------------------------------------------

void DoAbout(){
	ui_messageBox( "NetRadiant " RADIANT_VERSION "\n" __DATE__ "\n\n" RADIANT_ABOUTMSG "\n\n"
	               "ImGui editor (radiant-imgui), Dear ImGui " IMGUI_VERSION,
	               "About NetRadiant" );
}
