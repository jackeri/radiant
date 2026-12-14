/*
   The core's "implemented by the UI" functions that the ImGui editor does not have yet. Each says once on
   the console that it is missing and does nothing, or gives the answer of a cancelled dialog. They are
   replaced one by one (phase 2 steps 3-4, phase 3); see PORTING.md.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "mainframe.h"
#include "uidialogs.h"
#include "commands.h"
#include "camwindow.h"
#include "xywindow.h"
#include "surfacedialog.h"
#include "texturebrowser.h"
#include "texwindow.h"
#include "modelwindow.h"
#include "treemodel.h"
#include "theme.h"
#include "preferences.h"
#include "entityinspector.h"
#include "entitylist.h"
#include "groupdialog.h"
#include "findtexturedialog.h"
#include "layerswindow.h"
#include "pluginmenu.h"
#include "plugintoolbar.h"
#include "feedback.h"
#include "build.h"
#include "qerplugin.h"
#include "uiutil/clipboard.h"
#include "stream/memstream.h"
#include "stream/textstream.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <set>
#include <string>

namespace
{
void notYet( const char* what ){
	static std::set<std::string> reported;
	if ( reported.insert( what ).second )
		globalWarningStream() << what << ": not in the ImGui editor yet\n";
}
}

// ---- main window ---------------------------------------------------------------------------------------

void WaitWindow_show( const char* title, const char* message ){
	if ( message != nullptr )
		globalOutputStream() << message << '\n';
}
void WaitWindow_update( const char* title, const char* message ){
}
void WaitWindow_hide(){
}
bool MainFrame_mouseButtonsDown(){
	GLFWwindow* window = UI_window();
	if ( window == nullptr )
		return false;
	for ( int button = GLFW_MOUSE_BUTTON_1; button <= GLFW_MOUSE_BUTTON_LAST; ++button )
		if ( glfwGetMouseButton( window, button ) == GLFW_PRESS )
			return true;
	return false;
}
void PathsDialog_run(){
	notYet( "Engine path dialog (set EnginePath in local.pref)" );
}
void MainFrame_constructUI(){
}
void EntityInspector_ToggleShow(){ notYet( "Entity inspector" ); }
void ModelBrowser_ToggleShow(){ notYet( "Model browser" ); }
void LayersBrowser_ToggleShow(){ notYet( "Layers" ); }
void MainFrame_toggleFullscreen(){ notYet( "Fullscreen" ); }
void Maximize_View(){ notYet( "Maximize view" ); }
void ClipperViews_setCursor( bool isClipper ){
}

// ---- views ---------------------------------------------------------------------------------------------

void CamWnd_constructUI(){
}
void XYWindow_constructUI(){
}
void XYWindow_destroyUI(){
}
void XYWnd::OnContextMenu(){
	notYet( "2D view entity menu" );
}

// ---- commands and shortcuts (step 4) -------------------------------------------------------------------

void command_connect_accelerator( const char* commandName ){
}
void command_disconnect_accelerator( const char* commandName ){
}
void toggle_add_accelerator( const char* commandName ){
}
void toggle_remove_accelerator( const char* name ){
}
void KeyEvent_connect( const char* name ){
}
void KeyEvent_disconnect( const char* name ){
}
void DoCommandListDlg(){ notYet( "Shortcuts dialog" ); }
void PluginsMenu_populate(){
}
void PluginsMenu_clear(){
}
void PluginToolbar_populate(){
}
void PluginToolbar_clear(){
}

// ---- dialogs -------------------------------------------------------------------------------------------

void PluginAPI_setDialogs( _QERFuncTable_1& table ){
	// plugins (Qt) are not loaded by the ImGui editor
}
const char* ui_fileDialog( bool open, const char* title, const char* path, const char* pattern, bool want_load, bool want_import, bool want_save ){
	notYet( "File dialog" );
	return nullptr;
}
bool ui_colorDialog( Vector3& color, const char* title ){
	notYet( "Colour dialog" );
	return false;
}
bool DoLightIntensityDlg( int *intensity ){
	notYet( "Light intensity dialog" );
	return false;
}
void DoShaderView( const char *shaderFileName, const char *shaderName, bool external_editor ){ notYet( "Shader view" ); }
void DoInstallDevFilesDlg( const char *enginePath ){ notYet( "Install dev files dialog" ); }
void DoNewPatchDlg( EPatchPrefab prefab, int minrows, int mincols, int defrows, int defcols, int maxrows, int maxcols ){ notYet( "New patch dialog" ); }
void DoCapDlg(){ notYet( "Cap dialog" ); }
void DoPatchDeformDlg(){ notYet( "Patch deform dialog" ); }
void DoPatchThickenDlg(){ notYet( "Patch thicken dialog" ); }
void DoSides( EBrushPrefab type ){ notYet( "Brush sides dialog" ); }
void DoMapInfo(){ notYet( "Map info" ); }
bool OpenGLFont_dialog( const char* font, const int size, CopiedString &newfont, int &newsize ){
	notYet( "OpenGL font dialog" );
	return false;
}
void CSG_Tool(){ notYet( "CSG tool" ); }
void DoRotateDlg(){ notYet( "Rotate dialog" ); }
void DoScaleDlg(){ notYet( "Scale dialog" ); }
void DoFind(){ notYet( "Find brush" ); }
CopiedString g_TextEditor_editorCommand;
void DoBuildMenu(){ notYet( "Build menu editor" ); }

// ---- preferences ---------------------------------------------------------------------------------------

void GameDialog_run(){
	notYet( "Game selection dialog (the game from the global preferences is used)" );
}
void PreferencesDialog_showDialog(){ notYet( "Preferences" ); }
void Game_constructPreferences( PreferencesPage& page ){
}
void theme_construct(){
}
void theme_construct_menu( Menu* menu ){
}
void theme_registerGlobalPreference( PreferenceSystem& preferences ){
}

// ---- panels (phase 3) ----------------------------------------------------------------------------------

void SurfaceInspector_queueDraw(){
}
void SurfaceInspector_toggleShown(){ notYet( "Surface inspector" ); }
texdef_t SurfaceInspector_getDialogTexdef(){
	notYet( "Surface inspector values" );
	return texdef_t();
}
void SurfaceInspector_getFit( float& horizontal, float& vertical ){
	horizontal = vertical = 1;
}

void TextureBrowser_show(){
}
bool TextureBrowser_tagsShown(){
	return false;
}
void TextureBrowser_tagsSetCheckboxesForShader( const char *shader ){
}
void TextureBrowser_tagsEnableGui( bool enable ){
}
void TextureBrowser_constructTreeStore(){
}
void TextureBrowser_updateTitle(){
}
void TextureBrowser_toggleShow(){ notYet( "Texture browser" ); }
void TextureBrowser_filterModeChanged(){
}
void TextureBrowser_constructUI(){
}
void TextureBrowser_updateScrollbar( int max, int value, int page ){
}
void TextureBrowser_showScrollbar( bool show ){
}

void ModelBrowser_updateScrollbar( int max, int value, int page ){
}
void ModelBrowser_treeChanged( const ModelFS& root ){
}

GraphTreeModel* graph_tree_model_new(){
	return nullptr;
}
void graph_tree_model_delete( GraphTreeModel* model ){
}
void graph_tree_model_insert( GraphTreeModel* model, const scene::Instance& instance ){
}
void graph_tree_model_erase( GraphTreeModel* model, const scene::Instance& instance ){
}

void EntityInspector_construct(){
}
void EntityInspector_destroy(){
}
void EntityList_Construct(){
}
void EntityList_Destroy(){
}
void EntityList_toggleShown(){ notYet( "Entity list" ); }
void GroupDialog_Construct(){
}
void GroupDialog_Destroy(){
}
void FindTextureDialog_Construct(){
}
void FindTextureDialog_Destroy(){
}
bool FindTextureDialog_isOpen(){
	return false;
}
void FindTextureDialog_selectTexture( const char* name ){
}
void Layers_registerCommands(){
}
void Layers_registerShortcuts(){
}
void FeedbackWindow_update( bool show ){
}

// ---- clipboard -----------------------------------------------------------------------------------------

// Plain text: map clippings are text in the map format. The Qt editor uses its own clipboard format, so
// copying between the two editors does not work.
void clipboard_copy( ClipboardCopyFunc copy ){
	BufferOutputStream ostream;
	copy( ostream );
	const std::string text( ostream.data(), ostream.size() );
	glfwSetClipboardString( UI_window(), text.c_str() );
}

void clipboard_paste( ClipboardPasteFunc paste ){
	if ( const char* text = glfwGetClipboardString( UI_window() ) ) {
		BufferInputStream istream( text, strlen( text ) );
		paste( istream );
	}
}
