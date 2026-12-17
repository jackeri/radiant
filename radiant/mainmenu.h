/*
   The main menu bar, built through the toolkit-free Menu (uimenu.h) by both UIs.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

class Menu;

/// What differs between window layouts.
struct MainMenuStyle
{
	bool viewToggles = false;     ///< View: show/hide the camera and the three 2D views (floating windows)
	bool consoleItem = true;      ///< View: Console
	bool texturesItem = true;     ///< View: Texture Browser
	bool orthoViewTypes = true;   ///< View > Orthographic: switch the type of the single 2D view
	bool commandPalette = false;  ///< Edit: Command Palette
	bool mouseHints = false; ///< Show mouse hints
	bool entityModels = false; ///< Show entity models, show see-through boxes
	bool shapes = false; ///< Shapes; Brush > Draw Shape
	bool sweep = false;       ///< Brush > Sweep Faces
	bool uvEditor = false;    ///< UV Editor
	bool entityBrowser = false; ///< Entity Browser
	bool search = false;      ///< Search Entities
	bool problemList = false; ///< Problems
	bool groups = false;      ///< Edit > Group
	bool terrain = false;     ///< Brush > Terrain
	bool isolate = false; ///< Isolate selected
	bool faceGrid = false; ///< Show grid on 3D faces
	bool outlines = false; ///< Show 3D Outlines, Fade Distant 3D Outlines, Solid 3D Selection Outlines
	bool maximizeInViews = false; ///< Maximize view over the views only
	void ( *pluginsMenu )( Menu& bar ) = nullptr; ///< adds the Plugins menu; null: none
	void ( *layoutMenu )( Menu& view ) = nullptr;  ///< adds the window layouts to the View menu; null: none
};

/// Adds the menus to \p bar: each top-level menu is bar.addMenu().
void MainMenu_construct( Menu& bar, const MainMenuStyle& style );
