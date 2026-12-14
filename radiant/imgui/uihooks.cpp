/*
   The core's "implemented by the UI" functions that need little or nothing in the ImGui editor (the Qt
   editor builds widgets there). The others are implemented with the windows they belong to.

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

#include <string>


// ---- main window ---------------------------------------------------------------------------------------

bool MainFrame_mouseButtonsDown(){
	GLFWwindow* window = UI_window();
	if ( window == nullptr )
		return false;
	for ( int button = GLFW_MOUSE_BUTTON_1; button <= GLFW_MOUSE_BUTTON_LAST; ++button )
		if ( glfwGetMouseButton( window, button ) == GLFW_PRESS )
			return true;
	return false;
}
void MainFrame_constructUI(){
}

// ---- views ---------------------------------------------------------------------------------------------

void CamWnd_constructUI(){
}

// ---- plugins -------------------------------------------------------------------------------------------

void PluginsMenu_populate(){ // the Plugins menu is rebuilt whenever shown (plugins.cpp)
}
void PluginsMenu_clear(){
}
void PluginToolbar_populate(){ // the plugins' buttons are recorded with the toolbar (toolbar.cpp)
}
void PluginToolbar_clear(){
}

// ---- dialogs -------------------------------------------------------------------------------------------

void DoShaderInfoDlg( const char* name, const char* filename, const char* title ){
	ui_messageBox( StringStream( "The selected shader\n", name, "\nis located in file\n", filename ), title );
}

void GroupDialog_Construct(){
}
void GroupDialog_Destroy(){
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
