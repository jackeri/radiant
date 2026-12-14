/*
   The main toolbar, the filter toolbar and the plugins' buttons, described once through the toolkit-free
   Toolbar and built by both UIs; the user's hidden buttons.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "string/stringfwd.h"

#include <functional>

/// Receives the toolbar's items in order. A button runs the command (GlobalCommands) \p commandName,
/// a toggle button the toggle (GlobalToggles) and shows its state. \p icon is a file name in the bitmaps
/// folders (the extension is a hint: .svg is looked for first).
class Toolbar
{
public:
	virtual void button( const char* description, const char* icon, const char* commandName ) = 0;
	virtual void toggleButton( const char* description, const char* icon, const char* commandName ) = 0;
	/// a plugin's toggle button: a command without a toggle state (Qt: checked by clicks only)
	virtual void pluginToggleButton( const char* description, const char* icon, const char* commandName ) = 0;
	virtual void separator() = 0;
	/// what a right click on the last button added does (instead of the toolbar's menu)
	virtual void rightClick( std::function<void()> action ) = 0;
};

/// What differs between window layouts.
struct MainToolbarStyle
{
	bool nextViewButton = true; ///< "Change views"
	bool consoleButton = true;
	bool texturesButton = true;
};

void MainToolbar_construct( Toolbar& toolbar, const MainToolbarStyle& style );
/// the filter toggles, the region and hide buttons (Qt: the vertical toolbar on the right); several buttons
/// do something else on a right click (make structural/detail, func_group, a common texture...)
void FilterToolbar_construct( Toolbar& toolbar );
/// The pointer came over the filter toolbar: a right click on a texture button starts again at its first
/// texture (repeated right clicks cycle through its textures).
void FilterToolbar_pointerEntered();
/// the toolbar buttons of the plugins (their command names: plugin_construct_command_name)
void PluginToolbar_construct( Toolbar& toolbar );

/// the buttons the user hid: "%CommandName%" each (preference "ToolbarHiddenButtons")
extern CopiedString g_toolbarHiddenButtons;
bool Toolbar_buttonHidden( const char* commandName );
void Toolbar_setButtonHidden( const char* commandName, bool hidden );
