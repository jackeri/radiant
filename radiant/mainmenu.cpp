/*
   Copyright (C) 1999-2006 Id Software, Inc. and contributors.
   For a list of contributors, see the accompanying CONTRIBUTORS file.

   This file is part of GtkRadiant.

   GtkRadiant is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.

   GtkRadiant is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with GtkRadiant; if not, write to the Free Software
   Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 */

// The main menu bar (from mainframe.cpp), built through the toolkit-free Menu by both UIs.

#include "mainmenu.h"

#include "uimenu.h"
#include "brushmanip.h"
#include "build.h"
#include "colors.h"
#include "entity.h"
#include "filters.h"
#include "grid.h"
#include "help.h"
#include "mainframe.h"
#include "mru.h"
#include "patchmanip.h"
#include "iselection.h"
#include "selection.h"
#include "uidialogs.h"
#include "xywindow.h"
#include "preferences.h"
#include "string/string.h"

namespace
{
CopiedString g_repeatTexts[4]; // Modify > Repeat: the last transform of each manipulator mode
}

static void create_file_menu( Menu& bar ){
	// File menu
	Menu* menu = bar.addMenu( "&File" );

	create_menu_item_with_mnemonic( menu, "&New Map", "NewMap" );
	menu->addSeparator();

	create_menu_item_with_mnemonic( menu, "&Open...", "OpenMap" );
	create_menu_item_with_mnemonic( menu, "&Import...", "ImportMap" );
	menu->addSeparator();
	create_menu_item_with_mnemonic( menu, "&Save", "SaveMap" );
	create_menu_item_with_mnemonic( menu, "Save &as...", "SaveMapAs" );
	create_menu_item_with_mnemonic( menu, "Save s&elected...", "SaveSelected" );
	create_menu_item_with_mnemonic( menu, "Save re&gion...", "SaveRegion" );
	menu->addSeparator();
	create_menu_item_with_mnemonic( menu, "&Pointfile", "TogglePointfile" );
	menu->addSeparator();
	MRU_constructMenu( menu );
	menu->addSeparator();
	create_menu_item_with_mnemonic( menu, "E&xit", "Exit" );
}

static void create_edit_menu( Menu& bar, const MainMenuStyle& style ){
	// Edit menu
	Menu* menu = bar.addMenu( "&Edit" );

	create_menu_item_with_mnemonic( menu, "&Undo", "Undo" );
	create_menu_item_with_mnemonic( menu, "&Redo", "Redo" );
	menu->addSeparator();
	create_menu_item_with_mnemonic( menu, "&Copy", "Copy" );
	create_menu_item_with_mnemonic( menu, "&Paste", "Paste" );
	create_menu_item_with_mnemonic( menu, "P&aste To Camera", "PasteToCamera" );
	create_menu_item_with_mnemonic( menu, "Move To Camera", "MoveToCamera" );
	menu->addSeparator();
	create_menu_item_with_mnemonic( menu, "&Duplicate", "CloneSelection" );
	create_menu_item_with_mnemonic( menu, "Duplicate, make uni&que", "CloneSelectionAndMakeUnique" );
	create_menu_item_with_mnemonic( menu, "D&elete", "DeleteSelection" );
	//create_menu_item_with_mnemonic( menu, "Pa&rent", "ParentSelection" );
	menu->addSeparator();
	create_menu_item_with_mnemonic( menu, "C&lear Selection", "UnSelectSelection" );
	create_menu_item_with_mnemonic( menu, "&Invert Selection", "InvertSelection" );
	create_menu_item_with_mnemonic( menu, "Select i&nside", "SelectInside" );
	create_menu_item_with_mnemonic( menu, "Select &touching", "SelectTouching" );

	menu->addSeparator();

	if ( style.search )
		create_menu_item_with_mnemonic( menu, "Search Entities...", "SearchEntities" );
	create_menu_item_with_mnemonic( menu, "Select All Of Type", "SelectAllOfType" );
	create_menu_item_with_mnemonic( menu, "Select Textured", "SelectTextured" );
	create_menu_item_with_mnemonic( menu, "&Expand Selection To Primitives", "ExpandSelectionToPrimitives" );
	create_menu_item_with_mnemonic( menu, "&Expand Selection To Entities", "ExpandSelectionToEntities" );
	create_menu_item_with_mnemonic( menu, "&Expand Selection To Layers", "ExpandSelectionToLayers" );
	create_menu_item_with_mnemonic( menu, "Select Connected Entities", "SelectConnectedEntities" );

	if ( style.groups ) {
		Menu* submenu = menu->addMenu( "Group" );
		create_menu_item_with_mnemonic( submenu, "Group Selected...", "GroupCreate" );
		create_menu_item_with_mnemonic( submenu, "Ungroup", "GroupUngroup" );
		create_menu_item_with_mnemonic( submenu, "Rename...", "GroupRename" );
		submenu->addSeparator();
		create_menu_item_with_mnemonic( submenu, "Open", "GroupOpen" );
		create_menu_item_with_mnemonic( submenu, "Close", "GroupClose" );
		submenu->addSeparator();
		create_menu_item_with_mnemonic( submenu, "Make Linked Copy", "GroupLinkedCopy" );
		create_menu_item_with_mnemonic( submenu, "Select Linked Copies", "GroupSelectLinked" );
		create_menu_item_with_mnemonic( submenu, "Unlink", "GroupUnlink" );
	}

	menu->addSeparator();
	if ( style.commandPalette )
		create_menu_item_with_mnemonic( menu, "Command Pa&lette...", "CommandPalette" );
	create_menu_item_with_mnemonic( menu, "&Shortcuts...", "Shortcuts" );
	create_menu_item_with_mnemonic( menu, "Pre&ferences...", "Preferences" );
}

static void create_view_menu( Menu& bar, const MainMenuStyle& style ){
	// View menu
	Menu* menu = bar.addMenu( "Vie&w" );

	if ( style.viewToggles ) {
		create_check_menu_item_with_mnemonic( menu, "Camera View", "ToggleCamera" );
		create_check_menu_item_with_mnemonic( menu, "XY (Top) View", "ToggleView" );
		create_check_menu_item_with_mnemonic( menu, "XZ (Front) View", "ToggleFrontView" );
		create_check_menu_item_with_mnemonic( menu, "YZ (Side) View", "ToggleSideView" );
	}
	if ( style.layoutMenu != nullptr ) {
		style.layoutMenu( *menu );
	}
	if ( style.consoleItem ) {
		create_menu_item_with_mnemonic( menu, "Console", "ToggleConsole" );
	}
	if ( style.texturesItem ) {
		create_menu_item_with_mnemonic( menu, "Texture Browser", "ToggleTextures" );
	}
	create_menu_item_with_mnemonic( menu, "Model Browser", "ToggleModelBrowser" );
	if ( style.entityBrowser ) {
		create_menu_item_with_mnemonic( menu, "Entity Browser", "ToggleEntityBrowser" );
	}
	create_menu_item_with_mnemonic( menu, "Entity Inspector", "ToggleEntityInspector" );
	create_menu_item_with_mnemonic( menu, "Layers Browser", "ToggleLayersBrowser" );
	if ( style.shapes ) {
		create_menu_item_with_mnemonic( menu, "Shapes", "ToggleShapes" );
	}
	create_menu_item_with_mnemonic( menu, "&Surface Inspector", "SurfaceInspector" );
	if ( style.uvEditor ) {
		create_menu_item_with_mnemonic( menu, "UV Editor", "ToggleUVEditor" );
	}
	create_menu_item_with_mnemonic( menu, "Entity List", "ToggleEntityList" );
	if ( style.problemList ) {
		create_menu_item_with_mnemonic( menu, "Problems", "ToggleProblemList" );
	}

	menu->addSeparator();
	{
		Menu* submenu = menu->addMenu( "Camera" );

		create_menu_item_with_mnemonic( submenu, "Focus on Selected", "CameraFocusOnSelected" );
		create_menu_item_with_mnemonic( submenu, "&Center", "CenterView" );
		create_menu_item_with_mnemonic( submenu, "&Up Floor", "UpFloor" );
		create_menu_item_with_mnemonic( submenu, "&Down Floor", "DownFloor" );
		submenu->addSeparator();
		create_menu_item_with_mnemonic( submenu, "Far Clip Plane In", "CubicClipZoomIn" );
		create_menu_item_with_mnemonic( submenu, "Far Clip Plane Out", "CubicClipZoomOut" );
		submenu->addSeparator();
		create_menu_item_with_mnemonic( submenu, "Next leak spot", "NextLeakSpot" );
		create_menu_item_with_mnemonic( submenu, "Previous leak spot", "PrevLeakSpot" );
		//cameramodel is not implemented in instances, thus useless
//		submenu->addSeparator();
//		create_menu_item_with_mnemonic( submenu, "Look Through Selected", "LookThroughSelected" );
//		create_menu_item_with_mnemonic( submenu, "Look Through Camera", "LookThroughCamera" );
	}
	menu->addSeparator();
	{
		Menu* submenu = menu->addMenu( "Orthographic" );

		if ( style.orthoViewTypes ) {
			create_menu_item_with_mnemonic( submenu, "&Next (XY, XZ, YZ)", "NextView" );
			create_menu_item_with_mnemonic( submenu, "XY (Top)", "ViewTop" );
			create_menu_item_with_mnemonic( submenu, "XZ (Front)", "ViewFront" );
			create_menu_item_with_mnemonic( submenu, "YZ (Side)", "ViewSide" );
			submenu->addSeparator();
		}
		else{
			create_menu_item_with_mnemonic( submenu, "Center on Selected", "NextView" );
		}

		create_menu_item_with_mnemonic( submenu, "Focus on Selected", "XYFocusOnSelected" );
		create_menu_item_with_mnemonic( submenu, "Center on Selected", "CenterXYView" );
		submenu->addSeparator();
		create_menu_item_with_mnemonic( submenu, "&XY 100%", "Zoom100" );
		create_menu_item_with_mnemonic( submenu, "XY Zoom &In", "ZoomIn" );
		create_menu_item_with_mnemonic( submenu, "XY Zoom &Out", "ZoomOut" );
	}

	menu->addSeparator();

	{
		Menu* submenu = menu->addMenu( "Show" );

		create_check_menu_item_with_mnemonic( submenu, "Show Entity &Angles", "ShowAngles" );
		create_check_menu_item_with_mnemonic( submenu, "Show Entity &Names", "ShowNames" );
		create_check_menu_item_with_mnemonic( submenu, "Show Light Radiuses", "ShowLightRadiuses" );
		create_check_menu_item_with_mnemonic( submenu, "Show Entity Boxes", "ShowBboxes" );
		if ( style.entityModels ) {
			create_check_menu_item_with_mnemonic( submenu, "Show Entities as Models", "ShowEntityModels" );
			create_check_menu_item_with_mnemonic( submenu, "Show See-through Entity Boxes", "ShowSeeThroughBoxes" );
		}
		create_check_menu_item_with_mnemonic( submenu, "Show Entity Connections", "ShowConnections" );

		submenu->addSeparator();

		create_check_menu_item_with_mnemonic( submenu, "Show 2D Size Info", "ShowSize2d" );
		create_check_menu_item_with_mnemonic( submenu, "Show 3D Size Info", "ShowSize3d" );
		create_check_menu_item_with_mnemonic( submenu, "Show Crosshair", "ToggleCrosshairs" );
		create_check_menu_item_with_mnemonic( submenu, "Show Grid", "ToggleGrid" );
		if ( style.mouseHints )
			create_check_menu_item_with_mnemonic( submenu, "Show Mouse Hints", "ShowMouseHints" );
		if ( style.faceGrid )
			create_check_menu_item_with_mnemonic( submenu, "Show Grid on 3D Faces", "ShowFaceGrid" );
		if ( style.outlines ) {
			create_check_menu_item_with_mnemonic( submenu, "Show 3D Outlines", "ShowOutlines" );
			create_check_menu_item_with_mnemonic( submenu, "Fade Distant 3D Outlines", "FadeOutlines" );
			create_check_menu_item_with_mnemonic( submenu, "Solid 3D Selection Outlines", "SolidSelectionOutlines" );
		}
		create_check_menu_item_with_mnemonic( submenu, "Show Blocks", "ShowBlocks" );
		create_check_menu_item_with_mnemonic( submenu, "Show C&oordinates", "ShowCoordinates" );
		create_check_menu_item_with_mnemonic( submenu, "Show Window Outline", "ShowWindowOutline" );
		create_check_menu_item_with_mnemonic( submenu, "Show Axes", "ShowAxes" );
		create_check_menu_item_with_mnemonic( submenu, "Show 2D Workzone", "ShowWorkzone2d" );
		create_check_menu_item_with_mnemonic( submenu, "Show 3D Workzone", "ShowWorkzone3d" );
		create_check_menu_item_with_mnemonic( submenu, "Show Renderer Stats", "ShowStats" );
	}

	{
		Menu* submenu = menu->addMenu( "Filter" );

		Filters_constructMenu( submenu );
	}
	menu->addSeparator();
	{
		create_check_menu_item_with_mnemonic( menu, "Hide Selected", "HideSelected" );
		if ( style.isolate )
			create_check_menu_item_with_mnemonic( menu, "Isolate Selected", "IsolateSelected" );
		create_menu_item_with_mnemonic( menu, "Show Hidden", "ShowHidden" );
	}
	menu->addSeparator();
	{
		Menu* submenu = menu->addMenu( "Region" );

		create_menu_item_with_mnemonic( submenu, "&Off", "RegionOff" );
		create_menu_item_with_mnemonic( submenu, "&Set XY", "RegionSetXY" );
		create_menu_item_with_mnemonic( submenu, "Set &Brush", "RegionSetBrush" );
		create_check_menu_item_with_mnemonic( submenu, "Set Se&lection", "RegionSetSelection" );
	}

	//command_connect_accelerator( "CenterXYView" );
}

static void create_selection_menu( Menu& bar ){
	// Selection menu
	Menu* menu = bar.addMenu( "M&odify" );

	{
		Menu* submenu = menu->addMenu( "Components" );

		create_check_menu_item_with_mnemonic( submenu, "&Edges", "DragEdges" );
		create_check_menu_item_with_mnemonic( submenu, "&Vertices", "DragVertices" );
		create_check_menu_item_with_mnemonic( submenu, "&Faces", "DragFaces" );
	}

	menu->addSeparator();
	create_menu_item_with_mnemonic( menu, "Snap To Grid", "SnapToGrid" );

	menu->addSeparator();

	{
		Menu* submenu = menu->addMenu( "Nudge" );

		create_menu_item_with_mnemonic( submenu, "Nudge Left", "SelectNudgeLeft" );
		create_menu_item_with_mnemonic( submenu, "Nudge Right", "SelectNudgeRight" );
		create_menu_item_with_mnemonic( submenu, "Nudge Up", "SelectNudgeUp" );
		create_menu_item_with_mnemonic( submenu, "Nudge Down", "SelectNudgeDown" );
		submenu->addSeparator();
		create_menu_item_with_mnemonic( submenu, "Nudge +Z", "MoveSelectionUP" );
		create_menu_item_with_mnemonic( submenu, "Nudge -Z", "MoveSelectionDOWN" );
	}
	{
		Menu* submenu = menu->addMenu( "Rotate" );

		create_menu_item_with_mnemonic( submenu, "Rotate X", "RotateSelectionX" );
		create_menu_item_with_mnemonic( submenu, "Rotate Y", "RotateSelectionY" );
		create_menu_item_with_mnemonic( submenu, "Rotate Z", "RotateSelectionZ" );
		submenu->addSeparator();
		create_menu_item_with_mnemonic( submenu, "Rotate Clockwise", "RotateSelectionClockwise" );
		create_menu_item_with_mnemonic( submenu, "Rotate Anticlockwise", "RotateSelectionAnticlockwise" );
	}
	{
		Menu* submenu = menu->addMenu( "Flip" );

		create_menu_item_with_mnemonic( submenu, "Flip &X", "MirrorSelectionX" );
		create_menu_item_with_mnemonic( submenu, "Flip &Y", "MirrorSelectionY" );
		create_menu_item_with_mnemonic( submenu, "Flip &Z", "MirrorSelectionZ" );
		submenu->addSeparator();
		create_menu_item_with_mnemonic( submenu, "Flip Horizontally", "MirrorSelectionHorizontally" );
		create_menu_item_with_mnemonic( submenu, "Flip Vertically", "MirrorSelectionVertically" );
	}
	menu->addSeparator();
	create_menu_item_with_mnemonic( menu, "Arbitrary rotation...", "ArbitraryRotation" );
	create_menu_item_with_mnemonic( menu, "Arbitrary scale...", "ArbitraryScale" );
	menu->addSeparator();
	{
		Menu* submenu = menu->addMenu( "Repeat" );

		create_menu_item_with_mnemonic( submenu, "Repeat Transforms", "RepeatTransforms" );

		// the items name the last transforms: their labels change, so they are rebuilt every time the menu shows
		submenu->addDynamic( makeCallbackF( +[]( Menu& section ){
			const auto addItem = [&section]<SelectionSystem::EManipulatorMode mode>(){
				section.addCallback( g_repeatTexts[mode].c_str(), makeCallbackF( +[](){ GlobalSelectionSystem().resetTransforms( mode ); } ) );
			};
			addItem.operator()<SelectionSystem::eTranslate>();
			addItem.operator()<SelectionSystem::eRotate>();
			addItem.operator()<SelectionSystem::eScale>();
			addItem.operator()<SelectionSystem::eSkew>();
		} ) );
		SelectionSystem_connectTransformsCallbacks( { makeCallbackF( +[]( const char* text ){ g_repeatTexts[SelectionSystem::eTranslate] = text; } ),
		                                              makeCallbackF( +[]( const char* text ){ g_repeatTexts[SelectionSystem::eRotate] = text; } ),
		                                              makeCallbackF( +[]( const char* text ){ g_repeatTexts[SelectionSystem::eScale] = text; } ),
		                                              makeCallbackF( +[]( const char* text ){ g_repeatTexts[SelectionSystem::eSkew] = text; } ) } );
		GlobalSelectionSystem().resetTransforms(); // init texts immediately

		create_menu_item_with_mnemonic( submenu, "Reset Transforms", "ResetTransforms" );
	}
}

static void create_bsp_menu( Menu& bar ){
	// BSP menu
	Menu* menu = bar.addMenu( "&Build" );

	create_menu_item_with_mnemonic( menu, "Customize...", "BuildMenuCustomize" );
	create_menu_item_with_mnemonic( menu, "Run recent build", "Build_runRecentExecutedBuild" );

	menu->addSeparator();

	Build_constructMenu( menu );
}

static void create_grid_menu( Menu& bar ){
	// Grid menu
	Menu* menu = bar.addMenu( "&Grid" );

	Grid_constructMenu( menu );
}

static void create_misc_menu( Menu& bar, const MainMenuStyle& style ){
	// Misc menu
	Menu* menu = bar.addMenu( "M&isc" );

#if 0
	create_menu_item_with_mnemonic( menu, "&Benchmark", makeCallbackF( GlobalCamera_Benchmark ) );
#endif
	create_colours_menu( menu );

	create_menu_item_with_mnemonic( menu, "Find Entity/Brush...", "FindBrush" );
	create_menu_item_with_mnemonic( menu, "Map Info...", "MapInfo" );
	create_menu_item_with_mnemonic( menu, "&Refresh models", "RefreshReferences" );
	create_menu_item_with_mnemonic( menu, "Set 2D &Background image...", makeCallbackF( WXY_SetBackgroundImage ) );
	create_menu_item_with_mnemonic( menu, "Fullscreen", "Fullscreen" );
	create_menu_item_with_mnemonic( menu, "Maximize view", "MaximizeView" );
	if ( style.maximizeInViews )
		create_menu_item_with_mnemonic( menu, "Maximize view, keep panels", "MaximizeViewInViews" );
}

static void create_entity_menu( Menu& bar ){
	// Entity menu
	Menu* menu = bar.addMenu( "E&ntity" );

	Entity_constructMenu( menu );
}

static void create_brush_menu( Menu& bar, const MainMenuStyle& style ){
	// Brush menu
	Menu* menu = bar.addMenu( "Brush" );

	if ( style.shapes ) {
		Menu* submenu = menu->addMenu( "Draw Shape" );

		create_check_menu_item_with_mnemonic( submenu, "Box", "DrawShapeBox" );
		create_check_menu_item_with_mnemonic( submenu, "Stairs", "DrawShapeStairs" );
		create_check_menu_item_with_mnemonic( submenu, "Arch", "DrawShapeArch" );
		create_check_menu_item_with_mnemonic( submenu, "Cylinder", "DrawShapeCylinder" );
		create_check_menu_item_with_mnemonic( submenu, "Hollow Cylinder", "DrawShapeHollowCylinder" );
		if ( style.sweep )
			create_menu_item_with_mnemonic( menu, "Sweep Faces...", "ToggleSweep" );
		menu->addSeparator();
	}

	if ( style.terrain ) {
		Menu* submenu = menu->addMenu( "Terrain" );
		create_menu_item_with_mnemonic( submenu, "Make Terrain...", "TerrainCreate" );
		create_menu_item_with_mnemonic( submenu, "Make Terrain from Ground...", "TerrainFromGround" );
		create_menu_item_with_mnemonic( submenu, "Terrain Settings...", "TerrainSettings" );
		create_menu_item_with_mnemonic( submenu, "Sculpt and Paint Terrain...", "ToggleSculpt" );
		submenu->addSeparator();
		create_menu_item_with_mnemonic( submenu, "Import Height Picture...", "TerrainImport" );
		create_menu_item_with_mnemonic( submenu, "Export Height Picture...", "TerrainExport" );
		menu->addSeparator();
	}

	Brush_constructMenu( menu );
}

static void create_patch_menu( Menu& bar ){
	// Curve menu
	Menu* menu = bar.addMenu( "&Curve" );

	Patch_constructMenu( menu );
}

static void create_help_menu( Menu& bar ){
	// Help menu
	Menu* menu = bar.addMenu( "&Help" );

	create_menu_item_with_mnemonic( menu, "&Manual", "OpenManual" );

	// this creates all the per-game drop downs for the game pack helps
	// it will take care of hooking the Sys_OpenURL calls etc.
	create_game_help_menu( menu );

	create_menu_item_with_mnemonic( menu, "Bug report", makeCallbackF( OpenBugReportURL ) );
	create_menu_item_with_mnemonic( menu, "Check for NetRadiant update", "CheckForUpdate" ); // FIXME
	create_menu_item_with_mnemonic( menu, "&About", makeCallbackF( DoAbout ) );
}

void MainMenu_construct( Menu& bar, const MainMenuStyle& style ){
	create_file_menu( bar );
	create_edit_menu( bar, style );
	create_view_menu( bar, style );
	create_selection_menu( bar );
	create_bsp_menu( bar );
	create_grid_menu( bar );
	create_misc_menu( bar, style );
	create_entity_menu( bar );
	create_brush_menu( bar, style );
	if ( !string_equal( g_pGameDescription->getKeyValue( "no_patch" ), "1" ) )
		create_patch_menu( bar );
	if ( style.pluginsMenu != nullptr )
		style.pluginsMenu( bar );
	create_help_menu( bar );
}
