/*
   Menu (uimenu.h) recorded into a tree and drawn with ImGui: the main menu bar and the popup menus.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "ui.h"
#include "uimenu.h"
#include "commands.h"
#include "string/string.h"

#include "imgui.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

/// Menu label without the mnemonic marks ("&File" -> "File", "&&" -> "&"): ImGui menus have no mnemonics.
std::string MenuTree_label( const char* mnemonic );
/// State of a registered toggle, kept up to date by the toggle (all of them are ToggleItems).
bool MenuTree_toggleState( const char* name );
void MenuTree_runAfterFrame( const Callback<void()>& callback );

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
		item.label = MenuTree_label( mnemonic );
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
	void addCallback( const char* mnemonic, const Callback<void()>& callback, Check check ) override {
		Item& item = add( Item::Type::callback, mnemonic );
		item.callback = callback;
		item.check = check;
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

	/// an item that runs something
	struct Leaf
	{
		std::string label;
		std::string path;   // the menus it is in, "Brush > Primitives"
		std::string name;   // command or toggle; empty: neither
		Shortcut shortcut;
		bool check;         // a check item
		bool on;
		Callback<void()> callback;
	};
	/// Calls \p visit with the items that run something, those of the dynamic sections as they are now.
	void forEach( const std::function<void(const Leaf&)>& visit, const std::string& path = {} ) const {
		for ( const Item& item : m_items ) {
			switch ( item.type ) {
			case Item::Type::command: {
				const Command& command = GlobalCommands_find( item.name.c_str() );
				visit( { item.label, path, item.name.c_str(), command.m_accelerator, item.check != Check::none, item.check == Check::on, command.m_callback } );
				break;
			}
			case Item::Type::toggle: {
				const Command& command = GlobalToggles_find( item.name.c_str() ).m_command;
				visit( { item.label, path, item.name.c_str(), command.m_accelerator, true, MenuTree_toggleState( item.name.c_str() ), command.m_callback } );
				break;
			}
			case Item::Type::callback:
			case Item::Type::colour:
				visit( { item.label, path, {}, {}, item.check != Check::none, item.check == Check::on, item.callback } );
				break;
			case Item::Type::menu:
				item.submenu->forEach( visit, path.empty() ? item.label : path + " > " + item.label );
				break;
			case Item::Type::dynamic: {
				MenuTree section;
				item.build( section );
				section.forEach( visit, path );
				break;
			}
			case Item::Type::label:
			case Item::Type::separator:
				break;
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
					MenuTree_runAfterFrame( command.m_callback );
				break;
			}
			case Item::Type::toggle: {
				const Toggle& toggle = GlobalToggles_find( item.name.c_str() );
				if ( ImGui::MenuItem( item.label.c_str(), Shortcut_displayText( toggle.m_command.m_accelerator ).c_str(), MenuTree_toggleState( item.name.c_str() ) ) )
					MenuTree_runAfterFrame( toggle.m_command.m_callback );
				break;
			}
			case Item::Type::callback:
				if ( ImGui::MenuItem( item.label.c_str(), nullptr, item.check == Check::on ) )
					MenuTree_runAfterFrame( item.callback );
				break;
			case Item::Type::label:
				ImGui::MenuItem( item.label.c_str(), nullptr, false, false );
				break;
			case Item::Type::colour: {
				if ( ImGui::MenuItem( item.label.c_str(), "      " ) ) // the shortcut column holds the swatch
					MenuTree_runAfterFrame( item.callback );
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

/// the items of the main menu, see MenuTree::forEach
void MainMenu_forEach( const std::function<void(const MenuTree::Leaf&)>& visit );
