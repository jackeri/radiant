/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "generic/callback.h"
#include "math/vector.h"

/// A menu being built, independent of the UI toolkit. Each UI implements it: the Qt UI builds QMenus once,
/// the ImGui UI runs the same construction code every frame the menu is open.
/// Labels mark the mnemonic letter with '&' ("&File"); "&&" is a literal '&'.
class Menu
{
public:
	enum class Check { none, off, on };

	virtual ~Menu() = default;
	/// Item running a registered command (GlobalCommands_insert), showing its shortcut.
	/// \p check makes it a check (radio) item.
	virtual void addCommand( const char* mnemonic, const char* commandName, Check check = Check::none ) = 0;
	/// Check item for a registered toggle (GlobalToggles_insert), showing its shortcut.
	virtual void addToggle( const char* mnemonic, const char* toggleName ) = 0;
	/// Item running a callback, without shortcut. \p check makes it a check (radio) item.
	virtual void addCallback( const char* mnemonic, const Callback<void()>& callback, Check check = Check::none ) = 0;
	/// Disabled item showing text.
	virtual void addLabel( const char* text ) = 0;
	/// Item showing a colour swatch, running a callback.
	virtual void addColour( const char* mnemonic, const Callback<Vector3()>& getColour, const Callback<void()>& callback ) = 0;
	virtual Menu* addMenu( const char* mnemonic ) = 0;
	virtual void addSeparator() = 0;
	/// Tooltip of the item added last.
	virtual void setTooltip( const char* text ) = 0;
	/// Items that change while the editor runs (recent files, current grid size): \p build adds them, and runs
	/// again every time the menu is shown.
	virtual void addDynamic( const Callback<void(Menu&)>& build ) = 0;
};

inline void create_menu_item_with_mnemonic( Menu* menu, const char* mnemonic, const char* commandName ){
	menu->addCommand( mnemonic, commandName );
}
inline void create_check_menu_item_with_mnemonic( Menu* menu, const char* mnemonic, const char* toggleName ){
	menu->addToggle( mnemonic, toggleName );
}
inline void create_menu_item_with_mnemonic( Menu* menu, const char* mnemonic, const Callback<void()>& callback ){
	menu->addCallback( mnemonic, callback );
}
