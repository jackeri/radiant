/*
   The model browser of the ImGui editor (Qt: modelwidget.cpp; the browser itself is the core's
   modelwindow.cpp): a dockable "Models" window with the folder tree on the left and the models of the
   chosen folder on the right. As in Qt: a click picks a model and gives it to the selected entities, a
   double click inserts a misc_model in front of the camera, dragging with a button held rotates the
   model, a right click without dragging resets the rotations, the wheel scrolls. The folders are scanned
   when the window is first shown (Qt: at startup); the refresh button scans them again.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "viewwindow.h"
#include "modelwindow.h"
#include "string/string.h"

#include "imgui.h"
#include "imgui_internal.h" // ScrollbarEx

#include <algorithm>
#include <vector>

namespace
{

ImGuiViewWindow g_modelWindow( "Models" );

bool g_shown = false;
bool g_treeBuilt = false;
const ModelFS* g_root = nullptr;
std::vector<CopiedString> g_selectedFolder; ///< path components of the folder shown
bool g_doubleClicked = false;               ///< the release of a double click is no click

struct
{
	int max = 0;
	int value = 0;
	int page = 1;
} g_scroll;

void drawFolder( const ModelFS& folder, std::vector<CopiedString>& path ){
	path.push_back( folder.m_folderName );
	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
	if ( folder.m_folders.empty() )
		flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
	if ( path == g_selectedFolder )
		flags |= ImGuiTreeNodeFlags_Selected;
	const bool open = ImGui::TreeNodeEx( folder.m_folderName.c_str(), flags );
	if ( ImGui::IsItemClicked( ImGuiMouseButton_Left ) && !ImGui::IsItemToggledOpen() ) {
		g_selectedFolder = path;
		UI_postCall( [path](){ ModelBrowser_showFolder( path ); } );
	}
	if ( open && !folder.m_folders.empty() ) {
		for ( const ModelFS& child : folder.m_folders )
			drawFolder( child, path );
		ImGui::TreePop();
	}
	path.pop_back();
}

void drawTree(){
	if ( ImGui::Button( "Refresh" ) ) {
		g_selectedFolder.clear();
		UI_postCall( ModelBrowser_constructTree );
	}
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Reload Model Folders Tree View" );
	ImGui::BeginChild( "##folders", ImVec2( 0, 0 ), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar );
	if ( g_root != nullptr ) {
		std::vector<CopiedString> path;
		if ( !g_root->m_files.empty() ) { // models in the root folder
			const std::vector<CopiedString> rootPath{ CopiedString( "" ) };
			if ( ImGui::Selectable( "(root)", g_selectedFolder == rootPath ) ) {
				g_selectedFolder = rootPath;
				UI_postCall( [rootPath](){ ModelBrowser_showFolder( rootPath ); } );
			}
		}
		for ( const ModelFS& folder : g_root->m_folders )
			drawFolder( folder, path );
		if ( g_root->m_folders.empty() && g_root->m_files.empty() )
			ImGui::TextDisabled( "No models found" );
	}
	ImGui::EndChild();
}

void drawModels(){
	const ImVec2 avail = ImGui::GetContentRegionAvail();
	const bool scrollShown = g_scroll.max > 0;
	const float scrollWidth = scrollShown ? ImGui::GetStyle().ScrollbarSize : 0;
	g_modelWindow.drawView( std::max( avail.x - scrollWidth, 1.f ), std::max( avail.y, 1.f ) );
	if ( scrollShown ) {
		ImGui::SameLine( 0, 0 );
		const ImVec2 pos = ImGui::GetCursorScreenPos();
		const ImRect bb( pos, ImVec2( pos.x + scrollWidth, pos.y + avail.y ) );
		const ImGuiID id = ImGui::GetID( "##scroll" );
		ImGui::ItemSize( bb );
		if ( ImGui::ItemAdd( bb, id ) ) {
			ImS64 value = g_scroll.value;
			const int page = std::max( g_scroll.page, 1 );
			if ( ImGui::ScrollbarEx( bb, id, ImGuiAxis_Y, &value, page, g_scroll.max + page ) )
				ModelBrowser_setScroll( int( value ) );
		}
	}
}

} // namespace

// ---- UI hooks of the core ------------------------------------------------------------------------------

void ModelBrowser_updateScrollbar( int max, int value, int page ){
	g_scroll.max = std::max( max, 0 );
	g_scroll.value = value;
	g_scroll.page = page;
	UI_requestFrame();
}

void ModelBrowser_treeChanged( const ModelFS& root ){
	g_root = &root;
	UI_requestFrame();
}

void ModelBrowser_ToggleShow(){
	g_shown = !g_shown;
	if ( g_shown )
		g_modelWindow.setFocus();
	UI_requestFrame();
}

// ---- the window ----------------------------------------------------------------------------------------

void ModelWindow_construct(){
	ViewCallbacks& v = g_modelWindow.m_view;
	v.sizeChanged = []( int w, int h ){ ModelBrowser_onSizeChanged( w, h ); };
	v.msaa = [](){ return ModelBrowser_getMSAA(); };
	v.hasDepth = true;
	v.drawScene = [](){ ModelBrowser_render(); };
	v.mousePress = []( const ViewMouseEvent& e ){
		g_doubleClicked = false;
		if ( e.button == c_buttonLeft || e.button == c_buttonRight )
			ModelBrowser_onTrackingPress( e.button == c_buttonLeft, e.x, e.y );
	};
	v.mouseRelease = []( const ViewMouseEvent& e ){
		if ( std::exchange( g_doubleClicked, false ) )
			return;
		if ( e.button == c_buttonLeft || e.button == c_buttonRight )
			ModelBrowser_onTrackingRelease( e.button == c_buttonLeft );
	};
	v.doubleClick = []( const ViewMouseEvent& e ){
		if ( e.button == c_buttonLeft ) {
			g_doubleClicked = true;
			ModelBrowser_insertModel();
		}
	};
	v.wheel = []( const ViewWheelEvent& e ){ ModelBrowser_onWheel( e.angleDeltaY ); };
	ModelBrowser_setWindow( &g_modelWindow );
}

void ModelWindow_destroy(){
	ModelBrowser_setWindow( nullptr );
	g_modelWindow.unfreezePointer( false );
	g_modelWindow.m_fbo.release();
	g_modelWindow.m_view = ViewCallbacks();
	g_root = nullptr;
}

void ModelWindow_focusLost(){
	g_modelWindow.focusLost();
}

void ModelWindow_draw(){
	if ( !g_shown )
		return;
	if ( !std::exchange( g_treeBuilt, true ) )
		ModelBrowser_constructTree(); // scans the archives: only when the window is first wanted

	g_modelWindow.applyFocusRequest();
	ImGui::SetNextWindowSize( ImVec2( 700, 500 ), ImGuiCond_FirstUseEver );
	ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( 0, 0 ) );
	const bool visible = ImGui::Begin( "Models###Models", &g_shown, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse );
	ImGui::PopStyleVar();
	g_modelWindow.trackFocus();
	if ( visible ) {
		ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImGui::GetStyle().FramePadding );
		ImGui::BeginChild( "##left", ImVec2( 200, 0 ), ImGuiChildFlags_ResizeX | ImGuiChildFlags_AlwaysUseWindowPadding );
		ImGui::PopStyleVar();
		drawTree();
		ImGui::EndChild();
		ImGui::SameLine( 0, 0 );
		ImGui::BeginChild( "##models", ImVec2( 0, 0 ), ImGuiChildFlags_None,
		                   ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNavInputs );
		drawModels();
		ImGui::EndChild();
	}
	ImGui::End();
}
