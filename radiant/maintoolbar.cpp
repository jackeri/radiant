/*
   The main toolbar, the filter toolbar and the plugins' buttons (see maintoolbar.h). Moved from
   mainframe.cpp, camwidget.cpp, filterbar.cpp, plugintoolbar.cpp and qtmisc.cpp (upstream).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "maintoolbar.h"

#include "commands.h"
#include "debugging/debugging.h"
#include "entity.h"
#include "math/vector.h"
#include "select.h"
#include "itoolbar.h"
#include "modulesystem.h"
#include "plugin.h"
#include "pluginmanager.h"
#include "preferences.h"
#include "stream/stringstream.h"
#include "string/string.h"

#include <cstring>
#include <memory>
#include <vector>

CopiedString g_toolbarHiddenButtons =
	"%OpenMap%"
	"%SaveMap%"
	"%Undo%"
	"%Redo%"
	"%SelectTouching%"
	"%SelectInside%"
	"%NextView%"
	"%ToggleCubicClip%"
	"%CapCurrentCurve%"
	"%ToggleEntityInspector%"
	"%ToggleConsole%"
	"%ToggleTextures%"
	"%RefreshReferences%"
	"%bobToolz::PolygonBuilder%"
	"%bobToolz::TreePlanter%"
	"%bobToolz::PlotSplines%"
	"%bobToolz::DropEntity%"
	"%bobToolz::FlipTerrain%";

bool Toolbar_buttonHidden( const char* commandName ){
	return strstr( g_toolbarHiddenButtons.c_str(), StringStream<64>( '%', commandName, '%' ) ) != nullptr;
}

// modifies the entry only, so that the entries of buttons of other layouts stay
void Toolbar_setButtonHidden( const char* commandName, bool hidden ){
	auto& entries = g_toolbarHiddenButtons;
	const auto entry = StringStream<64>( '%', commandName, '%' );
	const char *found = strstr( entries.c_str(), entry );
	if ( !hidden && found != nullptr ) // shown = wipe
		entries = StringStream( StringRange( entries.c_str(), found ), found + string_length( entry ) );
	if ( hidden && found == nullptr ) // hidden = add
		entries = StringStream( entries, entry );
}

void MainToolbar_construct( Toolbar& toolbar, const MainToolbarStyle& style ){
	toolbar.button( "Open an existing map", "file_open.png", "OpenMap" );
	toolbar.button( "Save the active map", "file_save.png", "SaveMap" );
	toolbar.separator();

	toolbar.button( "Undo", "undo.png", "Undo" );
	toolbar.button( "Redo", "redo.png", "Redo" );
	toolbar.separator();

	toolbar.button( "Flip Horizontally", "brush_flip_hor.png", "MirrorSelectionHorizontally" );
	toolbar.button( "Flip Vertically", "brush_flip_vert.png", "MirrorSelectionVertically" );
	toolbar.button( "Rotate Anticlockwise", "brush_rotate_anti.png", "RotateSelectionAnticlockwise" );
	toolbar.button( "Rotate Clockwise", "brush_rotate_clock.png", "RotateSelectionClockwise" );
	toolbar.separator();

	toolbar.button( "Select touching", "selection_selecttouching.png", "SelectTouching" );
	toolbar.button( "Select inside", "selection_selectinside.png", "SelectInside" );
	toolbar.separator();

	toolbar.button( "CSG Subtract", "selection_csgsubtract.png", "CSGSubtract" );
	toolbar.button( "CSG Wrap Merge", "selection_csgmerge.png", "CSGWrapMerge" );
	toolbar.button( "Room", "selection_makeroom.png", "CSGroom" );
	toolbar.button( "CSG Tool", "ellipsis.png", "CSGTool" );
	toolbar.separator();

	toolbar.toggleButton( "Select Vertices", "modify_vertices.png", "DragVertices" );
	toolbar.toggleButton( "Select Edges", "modify_edges.png", "DragEdges" );
	toolbar.toggleButton( "Select Faces", "modify_faces.png", "DragFaces" );
	toolbar.separator();

	if ( style.nextViewButton ) {
		toolbar.button( "Change views", "view_change.png", "NextView" );
		toolbar.separator();
	}

	toolbar.toggleButton( "Cubic clip the camera view", "view_cubicclipping.png", "ToggleCubicClip" );
	toolbar.separator();

	toolbar.toggleButton( "Resize (Q)", "select_mouseresize.png", "MouseDrag" ); // hardcoded shortcut tip of "MouseDragOrTransform"...
	toolbar.toggleButton( "Clipper", "select_clipper.png", "ToggleClipper" );
	toolbar.toggleButton( "Translate", "select_mousetranslate.png", "MouseTranslate" );
	toolbar.toggleButton( "Rotate", "select_mouserotate.png", "MouseRotate" );
	toolbar.toggleButton( "Scale", "select_mousescale.png", "MouseScale" );
	toolbar.toggleButton( "Transform (Q)", "select_mousetransform.png", "MouseTransform" ); // hardcoded shortcut tip of "MouseDragOrTransform"...
	toolbar.toggleButton( "UV Tool", "select_mouseuv.png", "MouseUV" );
	toolbar.separator();

	if ( !string_equal( g_pGameDescription->getKeyValue( "no_patch" ), "1" ) ) {
		toolbar.button( "Put caps on the current patch", "curve_cap.png", "CapCurrentCurve" );
		toolbar.separator();
	}

	toolbar.toggleButton( "Texture Lock", "texture_lock.png", "TogTexLock" );
	toolbar.toggleButton( "Texture Vertex Lock", "texture_vertexlock.png", "TogTexVertexLock" );
	toolbar.separator();

	toolbar.button( "Entities", "entities.png", "ToggleEntityInspector" );
	if ( style.consoleButton )
		toolbar.button( "Console", "console.png", "ToggleConsole" );
	if ( style.texturesButton )
		toolbar.button( "Texture Browser", "texture_browser.png", "ToggleTextures" );

	// TODO: call light inspector
	//toolbar.button( "Light Inspector", "lightinspector.png", "ToggleLightInspector" );

	toolbar.separator();
	toolbar.button( "Refresh Models", "refresh_models.png", "RefreshReferences" );
}

namespace
{
/// the filter toolbar's right click actions; the last one run, for cycling through textures
const void* g_recentFilterAction = nullptr;

/// sets the selection's texture; repeated clicks (without leaving the toolbar) take the next texture
std::function<void()> commonShaders( std::vector<const char*> names ){
	auto next = std::make_shared<std::size_t>( 0 );
	return [names = std::move( names ), next](){
		if ( g_recentFilterAction != next.get() ) {
			*next = 0;
			g_recentFilterAction = next.get();
		}
		else {
			*next %= names.size();
		}
		SetCommonShader( names[( *next )++] );
	};
}
std::function<void()> command( const char* commandName ){
	return [commandName](){
		GlobalCommands_find( commandName ).m_callback();
		g_recentFilterAction = nullptr;
	};
}
} // namespace

void FilterToolbar_pointerEntered(){
	g_recentFilterAction = nullptr;
}

void FilterToolbar_construct( Toolbar& toolbar ){
	toolbar.toggleButton( "World", "f-world.png", "FilterWorldBrushes" );
	toolbar.toggleButton( "Structural\nRightClick: MakeStructural", "f-structural.png", "FilterStructural" );
	toolbar.rightClick( command( "MakeStructural" ) );
	toolbar.toggleButton( "Details\nRightClick: MakeDetail", "f-details.png", "FilterDetails" );
	toolbar.rightClick( command( "MakeDetail" ) );
	toolbar.toggleButton( "Func_Groups\nRightClick: create func_group", "f-funcgroups.png", "FilterFuncGroups" );
	toolbar.rightClick( [](){
		Entity_createFromSelection( "func_group", g_vector3_identity );
		g_recentFilterAction = nullptr;
	} );
	toolbar.toggleButton( "Patches", "f-patches.png", "FilterPatches" );
	toolbar.separator();

	toolbar.toggleButton( "Translucent\nRightClick: toggle tex\n\tnoDraw\n\tnoDrawNonSolid", "f-translucent.png", "FilterTranslucent" );
	toolbar.rightClick( commonShaders( { "nodraw", "nodrawnonsolid" } ) );
	toolbar.toggleButton( "Liquids\nRightClick: toggle tex\n\twaterCaulk\n\tlavaCaulk\n\tslimeCaulk", "f-liquids.png", "FilterLiquids" );
	toolbar.rightClick( commonShaders( { "watercaulk", "lavacaulk", "slimecaulk" } ) );
	toolbar.toggleButton( "Caulk\nRightClick: tex Caulk", "f-caulk.png", "FilterCaulk" );
	toolbar.rightClick( commonShaders( { "caulk" } ) );
	toolbar.toggleButton( "Clips\nRightClick: toggle tex\n\tplayerClip\n\tweapClip", "f-clip.png", "FilterClips" );
	toolbar.rightClick( commonShaders( { "clip", "weapclip" } ) );
	toolbar.toggleButton( "HintsSkips\nRightClick: toggle tex\n\thint\n\thintLocal\n\thintSkip", "f-hint.png", "FilterHintsSkips" );
	toolbar.rightClick( commonShaders( { "hint", "hintlocal", "hintskip" } ) );
	toolbar.toggleButton( "Sky", "f-sky.png", "FilterSky" );
	toolbar.separator();

	toolbar.toggleButton( "Entities", "f-entities.png", "FilterEntities" );
	toolbar.toggleButton( "Point Entities", "f-pointentities.png", "FilterPointEntities" );
	toolbar.toggleButton( "Lights", "f-lights.png", "FilterLights" );
	toolbar.toggleButton( "Models", "f-models.png", "FilterModels" );
	toolbar.toggleButton( "Triggers\nRightClick: tex Trigger", "f-triggers.png", "FilterTriggers" );
	toolbar.rightClick( commonShaders( { "trigger" } ) );
	toolbar.separator();

	toolbar.button( "ResetFilters", "f-reset.png", "ResetFilters" );
	toolbar.separator();

	toolbar.toggleButton( "Region Set Selection\nRightClick: Region Off", "f-region.png", "RegionSetSelection" );
	toolbar.rightClick( command( "RegionOff" ) );
	toolbar.toggleButton( "Hide Selected\nRightClick: Show Hidden", "f-hide.png", "HideSelected" );
	toolbar.rightClick( command( "ShowHidden" ) );
}

void PluginToolbar_construct( Toolbar& toolbar ){
	class Visitor : public ToolbarModules::Visitor
	{
		Toolbar& m_toolbar;
	public:
		Visitor( Toolbar& toolbar ) : m_toolbar( toolbar ){
		}
		void visit( const char* name, const _QERPlugToolbarTable& table ) const override {
			const std::size_t count = table.m_pfnToolbarButtonCount();
			for ( std::size_t i = 0; i < count; ++i )
			{
				const IToolbarButton* button = table.m_pfnGetToolbarButton( i );
				//. fixme need consistent plugin command names (same in menu and toolbar) for the current command system
				// now they are defined in 3 places, also must be used in menu to work in toolbar
				// (a space has no text)
				const auto command = [&](){ return plugin_construct_command_name( name, button->getText() ); };
				switch ( button->getType() )
				{
				case IToolbarButton::eSpace:
					m_toolbar.separator();
					break;
				case IToolbarButton::eButton:
					m_toolbar.button( button->getTooltip(), button->getImage(), command().c_str() );
					break;
				case IToolbarButton::eToggleButton:
					m_toolbar.pluginToggleButton( button->getTooltip(), button->getImage(), command().c_str() );
					break;
				case IToolbarButton::eRadioButton:
					ERROR_MESSAGE( "IToolbarButton::eRadioButton not implemented" );
					break;
				default:
					ERROR_MESSAGE( "invalid toolbar button type" );
					break;
				}
			}
		}
	} visitor( toolbar );
	Radiant_getToolbarModules().foreachModule( visitor );
}
