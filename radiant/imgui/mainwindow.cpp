/*
   The ImGui editor's main window: MainFrame (the views and their windows), the dock space, the status bar,
   the console and the modal message boxes the core asks for.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "viewwindow.h"

#include "mainframe.h"
#include "camwindow.h"
#include "renderstate.h"
#include "clippertool.h"
#include "xywindow.h"
#include "grid.h"
#include "map.h"
#include "recovery.h"
#include "ientity.h"
#include "texturebrowser.h"
#include "texwindow.h"
#include "console.h"
#include "uidialogs.h"
#include "watchbsp.h"
#include "mainloop.h"
#include "viewhints.h"
#include "problemlist.h"
#include "search.h"
#include "entitybrowser.h"
#include "entityfigures.h"
#include "shapes.h"
#include "sculpt.h"
#include "sweep.h"
#include "grouping.h"
#include "texturereplace.h"
#include "uveditor.h"
#include "select.h"
#include "selection.h"
#include "windowobservers.h"
#include "commands.h"
#include "uimenu.h"
#include "toggleitem.h"
#include "preferencesystem.h"
#include "stringio.h"
#include "string/string.h"
#include "stream/stringstream.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "imgui.h"
#include "imgui_internal.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// ---- view windows --------------------------------------------------------------------------------------

void ImGuiViewWindow::queueDraw(){
	m_redraw = true;
	UI_requestFrame();
}

void ImGuiViewWindow::setFocus(){
	m_focusRequested = true;
	UI_requestFrame();
}

void ImGuiViewWindow::activate(){
	if ( UI_window() != nullptr )
		glfwFocusWindow( Viewports_window( m_viewport ) );
	setFocus();
}

WindowVector ImGuiViewWindow::centre() const {
	return WindowVector( m_width / 2.f, m_height / 2.f );
}

void ImGuiViewWindow::freezePointer( std::function<void( int, int, const ViewMouseEvent& )> motionDelta, std::function<void()> focusOut ){
	m_motionDelta = std::move( motionDelta );
	m_focusOut = std::move( focusOut );
	if ( !m_frozen ) {
		m_frozen = true;
		Viewports_capturePointer( Viewports_window( m_viewport ), m_viewport );
	}
}

void ImGuiViewWindow::unfreezePointer( bool ){ // not centred as in Qt: the pointer stays where it was
	m_motionDelta = nullptr;
	m_focusOut = nullptr;
	if ( m_frozen ) {
		m_frozen = false;
		Viewports_releasePointer();
	}
}

void ImGuiViewWindow::setTitle( const char* title ){
	m_title = title;
}

void ImGuiViewWindow::post( std::function<void()> call ){
	UI_postCall( [scale = m_scale, call = std::move( call )](){
		OpenGLFont_setScale( scale * UI_glFontScale );
		call();
	} );
}

void ImGuiViewWindow::focusLost(){
	if ( m_focusOut ) {
		auto focusOut = m_focusOut;
		UI_postCall( [focusOut](){ focusOut(); } );
	}
}

namespace
{
ModifierFlags currentModifiers(){
	const ImGuiIO& io = ImGui::GetIO();
	ModifierFlags modifiers = c_modifierNone;
	if ( io.KeyShift ) modifiers |= c_modifierShift;
	if ( io.KeyCtrl ) modifiers |= c_modifierControl; // Cmd on macOS (ImGui swaps them), as in the Qt editor
	if ( io.KeyAlt ) modifiers |= c_modifierAlt;
	return modifiers;
}

/// Direction of a single step for a wheel event, or 0. A notch is a step, however small its delta (macOS
/// accelerates the wheel); a touchpad sends many events for one swipe: a step per 120 of delta, not too fast.
int wheelStep( int delta ){
	static double s_lastEvent = -1, s_lastStep = -1;
	static int s_sum = 0;
	if ( delta == 0 )
		return 0;
	const double now = ImGui::GetTime();
	const bool apart = now - s_lastEvent > .1;
	s_lastEvent = now;
	if ( apart || ( s_sum > 0 ) != ( delta > 0 ) )
		s_sum = 0;
	s_sum += delta;
	if ( !apart && ( std::abs( s_sum ) < 120 || now - s_lastStep < .08 ) )
		return 0;
	s_sum = 0;
	s_lastStep = now;
	return delta > 0 ? 1 : -1;
}

unsigned heldViewButtons(){
	return ( ImGui::IsMouseDown( ImGuiMouseButton_Left ) ? c_viewButtonLeft : 0 )
	     | ( ImGui::IsMouseDown( ImGuiMouseButton_Middle ) ? c_viewButtonMiddle : 0 )
	     | ( ImGui::IsMouseDown( ImGuiMouseButton_Right ) ? c_viewButtonRight : 0 );
}

struct MouseButtonMap
{
	ImGuiMouseButton imgui;
	unsigned view;
	ButtonIdentifier id;
};
const MouseButtonMap c_mouseButtons[] = {
	{ ImGuiMouseButton_Left, c_viewButtonLeft, c_buttonLeft },
	{ ImGuiMouseButton_Right, c_viewButtonRight, c_buttonRight },
	{ ImGuiMouseButton_Middle, c_viewButtonMiddle, c_buttonMiddle },
};
}

namespace
{
ImGuiViewWindow* g_maximized = nullptr; ///< the view shown over the whole work area (View > Maximize view)
bool g_maximizedInViews = false;        ///< over the space of the views instead: the docked panels stay
ImGuiID g_dockspace = 0;

bool isView( const ImGuiWindow* window );
void maximizeViewInViews();

/// the rectangles of the docked panels shown, with the separators around them
void panelRects( const ImGuiDockNode* node, std::vector<ImRect>& rects ){
	if ( node == nullptr || !node->IsVisible )
		return;
	if ( !node->IsLeafNode() ) {
		panelRects( node->ChildNodes[0], rects );
		panelRects( node->ChildNodes[1], rects );
	}
	else if ( node->VisibleWindow != nullptr && !isView( node->VisibleWindow ) ) {
		ImRect rect = node->Rect();
		rect.Expand( ImGui::GetStyle().DockingSeparatorSize );
		rects.push_back( rect );
	}
}

ImRect workRect(){
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	return ImRect( viewport->WorkPos.x, viewport->WorkPos.y, viewport->WorkPos.x + viewport->WorkSize.x, viewport->WorkPos.y + viewport->WorkSize.y );
}

/// the largest rectangle of the dock space without panels: that of the docked views, if they form one
ImRect viewsRect(){
	const ImRect work = workRect();
	std::vector<ImRect> panels;
	panelRects( ImGui::DockBuilderGetNode( g_dockspace ), panels );
	std::vector<float> xs{ work.Min.x, work.Max.x }, ys{ work.Min.y, work.Max.y };
	for ( const ImRect& panel : panels ) {
		for ( float x : { panel.Min.x, panel.Max.x } )
			xs.push_back( std::clamp( x, work.Min.x, work.Max.x ) );
		for ( float y : { panel.Min.y, panel.Max.y } )
			ys.push_back( std::clamp( y, work.Min.y, work.Max.y ) );
	}
	ImRect best( work.Min, work.Min );
	for ( float left : xs )
		for ( float right : xs )
			for ( float top : ys )
				for ( float bottom : ys ) {
					const ImRect rect( left, top, right, bottom );
					if ( right > left && bottom > top && rect.GetArea() > best.GetArea()
					  && std::ranges::none_of( panels, [&rect]( const ImRect& panel ){ return panel.Overlaps( rect ); } ) )
						best = rect;
				}
	const float least = ImGui::GetFontSize() * 10;
	return best.GetWidth() < least || best.GetHeight() < least ? work : best; // panels everywhere: over them
}

/// \p window in front of the floating views, behind the floating panels
void placeBehindPanels( ImGuiWindow* window ){
	ImGui::BringWindowToDisplayFront( window );
	std::vector<ImGuiWindow*> panels;
	for ( ImGuiWindow* other : ImGui::GetCurrentContext()->Windows )
		if ( other != window && other->Active && other->RootWindowDockTree == other && !isView( other )
		  && !( other->Flags & ( ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_ChildWindow ) ) )
			panels.push_back( other );
	for ( ImGuiWindow* panel : panels )
		ImGui::BringWindowToDisplayFront( panel );
}
}

void ImGuiViewWindow::draw( bool* open ){
	const bool maximized = g_maximized == this;
	if ( !maximized )
		applyFocusRequest();
	if ( std::exchange( m_placePending, false ) ) {
		ImGui::SetNextWindowPos( ImVec2( m_place[0], m_place[1] ) );
		ImGui::SetNextWindowSize( ImVec2( m_place[2], m_place[3] ) );
	}
	else {
		ImGui::SetNextWindowSize( ImVec2( 400, 300 ), ImGuiCond_FirstUseEver ); // shown first undocked: it has no contents size
	}
	ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( 0, 0 ) );
	const bool visible = ImGui::Begin( StringStream( m_title, "###", m_name ), open,
	                                   ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNavInputs );
	ImGui::PopStyleVar();
	if ( !maximized )
		trackFocus();
	if ( visible ) {
		const ImVec2 size = ImGui::GetContentRegionAvail();
		if ( maximized )
			ImGui::TextDisabled( " maximized" );
		else
			drawView( size.x, size.y );
	}
	ImGui::End();

	if ( maximized ) { // over the docked windows, which keep their layout
		applyFocusRequest();
		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		const ImRect rect = g_maximizedInViews ? viewsRect() : workRect();
		ImGui::SetNextWindowPos( rect.Min );
		ImGui::SetNextWindowSize( rect.GetSize() );
		ImGui::SetNextWindowViewport( viewport->ID );
		ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( 0, 0 ) );
		ImGui::PushStyleVar( ImGuiStyleVar_WindowBorderSize, 0 );
		ImGui::Begin( StringStream( g_maximizedInViews ? "###maximized in views " : "###maximized ", m_name ), nullptr,
		              ( g_maximizedInViews ? ImGuiWindowFlags_NoBringToFrontOnFocus : 0 ) | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings
		            | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNavInputs );
		ImGui::PopStyleVar( 2 );
		if ( g_maximizedInViews && ImGui::IsWindowAppearing() )
			placeBehindPanels( ImGui::GetCurrentWindow() );
		trackFocus();
		const ImVec2 size = ImGui::GetContentRegionAvail();
		drawView( size.x, size.y );
		ImGui::End();
	}
}

void ImGuiViewWindow::applyFocusRequest(){
	if ( m_focusRequested ) {
		ImGui::SetNextWindowFocus();
		m_focusRequested = false;
	}
}

void ImGuiViewWindow::trackFocus(){
	const bool focused = ImGui::IsWindowFocused( ImGuiFocusedFlags_RootAndChildWindows );
	if ( focused && !m_focused && m_view.focusIn )
		post( m_view.focusIn );
	m_focused = focused;
}

void ImGuiViewWindow::drawView( float sizeX, float sizeY ){
	{
		const ImVec2 size( sizeX, sizeY );
		const ImVec2 pos = ImGui::GetCursorScreenPos();
		const ImGuiViewport* viewport = ImGui::GetWindowViewport();
		m_viewport = viewport->ID;
		m_scale = viewport->FramebufferScale.x;
		m_screenX = pos.x;
		m_screenY = pos.y;
		OpenGLFont_setScale( m_scale * UI_glFontScale );
		Renderer_setLineScale( m_scale );
		const int width = std::max( 1, int( size.x * m_scale ) );
		const int height = std::max( 1, int( size.y * m_scale ) );
		if ( width != m_width || height != m_height ) {
			m_width = width;
			m_height = height;
			m_view.sizeChanged( width, height );
			m_redraw = true;
		}
		if ( m_fbo.ensure( m_width, m_height, ViewFBO::supportedSamples( m_view.msaa() ), m_view.hasDepth ) )
			m_redraw = true;

		if ( m_redraw && Map_Valid( g_map ) && ScreenUpdates_Enabled() ) {
			m_redraw = false;
			GLFunctions& f = gl();
			// the view code changes GL state freely; ImGui draws with the same context afterwards
			f.glPushAttrib( GL_ALL_ATTRIB_BITS );
			f.glPushClientAttrib( GL_CLIENT_ALL_ATTRIB_BITS );
			f.glMatrixMode( GL_TEXTURE );
			f.glPushMatrix();
			f.glMatrixMode( GL_PROJECTION );
			f.glPushMatrix();
			f.glMatrixMode( GL_MODELVIEW );
			f.glPushMatrix();

			m_fbo.bindScene();
			m_view.drawScene();
			m_fbo.resolve();
			if ( m_view.drawOverlay )
				m_view.drawOverlay();
			m_fbo.unbind();
			f.glUseProgram( 0 );

			f.glMatrixMode( GL_TEXTURE );
			f.glPopMatrix();
			f.glMatrixMode( GL_PROJECTION );
			f.glPopMatrix();
			f.glMatrixMode( GL_MODELVIEW );
			f.glPopMatrix();
			f.glPopClientAttrib();
			f.glPopAttrib();
			GlobalOpenGL_debugAssertNoErrors();
		}

		// the button comes first to get the clicks before the view, but is drawn over it
		ImDrawList& drawList = *ImGui::GetWindowDrawList();
		drawList.ChannelsSplit( 2 );
		bool overButton = false;
		const float buttonSize = ImGui::GetFrameHeight();
		if ( m_view.cornerButton && !m_frozen && size.x > buttonSize * 4 && size.y > buttonSize * 3 ) {
			drawList.ChannelsSetCurrent( 1 );
			ImGui::SetCursorScreenPos( ImVec2( pos.x + size.x - buttonSize * 1.5f, pos.y + buttonSize * .25f ) );
			if ( m_view.cornerButton() )
				post( m_view.cornerButtonClicked );
			overButton = ImGui::IsItemHovered() || ImGui::IsItemActive();
			ImGui::SetCursorScreenPos( pos );
		}
		if ( m_view.mouseHints && !m_frozen ) {
			drawList.ChannelsSetCurrent( 1 );
			overButton |= Grouping_drawStrip( pos, size, m_view.camera );
		}
		drawList.ChannelsSetCurrent( 0 );

		// the input area: an active item, so dragging in the view does not move the window
		ImGui::InvisibleButton( "##view", ImVec2( std::max( size.x, 1.f ), std::max( size.y, 1.f ) ),
		                        ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle );
		const bool hovered = m_frozen || ( !overButton && ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenBlockedByActiveItem ) );
		m_hovered = hovered || overButton;
		if ( hovered && m_clipperCursor && !m_frozen )
			ImGui::SetMouseCursor( ImGuiMouseCursor_Hand );
		drawList.AddImage( ImTextureRef( ImTextureID( m_fbo.texture() ) ), pos, ImVec2( pos.x + size.x, pos.y + size.y ),
		                                      ImVec2( 0, 1 ), ImVec2( 1, 0 ) ); // GL textures are bottom up
		if ( m_view.drawCursor )
			m_view.drawCursor( drawList, hovered && !m_frozen && m_buttonsCaptured == 0 );
		if ( m_view.dropOrigin )
			EntityBrowser_dropTarget( *this, drawList );

		const ImGuiIO& io = ImGui::GetIO();
		ViewMouseEvent event;
		event.x = ( io.MousePos.x - pos.x ) * m_scale;
		event.y = ( io.MousePos.y - pos.y ) * m_scale;
		event.modifiers = currentModifiers();

		if ( m_frozen ) {
			// pointer hidden and locked: report motion as deltas in logical pixels
			int dx, dy;
			Viewports_capturedMotion( dx, dy );
			if ( ( dx != 0 || dy != 0 ) && m_motionDelta ) {
				event.x = m_width / 2.f;
				event.y = m_height / 2.f;
				event.buttons = heldViewButtons();
				auto motionDelta = m_motionDelta;
				post( [motionDelta, dx, dy, event](){ motionDelta( dx, dy, event ); } );
			}
		}
		else if ( m_view.mouseMotion && ( hovered || m_buttonsCaptured != 0 ) && ( io.MouseDelta.x != 0 || io.MouseDelta.y != 0 ) && io.MousePos.x != -FLT_MAX ) {
			event.buttons = heldViewButtons();
			post( [f = m_view.mouseMotion, event](){ f( event ); } );
		}

		for ( const MouseButtonMap& b : c_mouseButtons ) {
			if ( hovered && ImGui::IsMouseClicked( b.imgui ) ) {
				m_buttonsCaptured |= b.view;
				if ( b.view == c_viewButtonLeft && m_view.mouseHints ) {
					m_newBrushDrag = event.modifiers == c_modifierNone && ViewHints_startsBrush( m_view.camera );
					m_plainDrag = event.modifiers == c_modifierNone || ViewHints_duplicates( event.modifiers );
				}
				ViewMouseEvent press = event;
				press.button = b.id;
				press.buttons = heldViewButtons();
				if ( m_view.doubleClick && ImGui::IsMouseDoubleClicked( b.imgui ) )
					post( [f = m_view.doubleClick, press](){ f( press ); } );
				else if ( m_view.mousePress )
					post( [f = m_view.mousePress, press](){ f( press ); } );
			}
			if ( ( m_buttonsCaptured & b.view ) && ImGui::IsMouseReleased( b.imgui ) ) {
				m_buttonsCaptured &= ~b.view;
				ViewMouseEvent release = event;
				release.button = b.id;
				release.buttons = heldViewButtons();
				if ( m_frozen ) {
					release.x = m_width / 2.f;
					release.y = m_height / 2.f;
				}
				if ( m_view.mouseRelease )
					post( [f = m_view.mouseRelease, release](){ f( release ); } );
			}
		}

		if ( m_view.mouseHints && ( hovered || m_buttonsCaptured != 0 ) ) {
			ViewHintsState state;
			state.camera = m_view.camera;
			state.flying = m_frozen;
			state.dragging = m_buttonsCaptured == c_viewButtonLeft && m_plainDrag;
			state.newBrush = m_newBrushDrag;
			state.otherButton = m_buttonsCaptured != 0;
			state.modifiers = event.modifiers;
			ViewHints_draw( drawList, pos, ImVec2( pos.x + size.x, pos.y + size.y ), state );
		}
		drawList.ChannelsMerge();

		if ( m_view.wheel && hovered && ( io.MouseWheel != 0 || io.MouseWheelH != 0 ) ) {
			ViewWheelEvent wheel;
			wheel.x = event.x;
			wheel.y = event.y;
			wheel.angleDeltaX = int( io.MouseWheelH * 120 );
			wheel.angleDeltaY = int( io.MouseWheel * 120 );
			wheel.modifiers = event.modifiers;
			post( [f = m_view.wheel, wheel](){ f( wheel ); } );
		}
	}
}

// The camera and three 2D views, each in a window that can be closed (View: Camera View, XY (Top) View...).
// The first 2D view is the one of the earlier single-view editor (its window id is kept); the other two
// start as front and side views. The 2D views' types can change (View > Orthographic) except in the
// Split layout, as in Qt.
static ImGuiViewWindow g_camWindow( "Camera" );
static ImGuiViewWindow g_xyWindow( "2D View" );
static ImGuiViewWindow g_xzWindow( "2D View 2" );
static ImGuiViewWindow g_yzWindow( "2D View 3" );

namespace
{
ImGuiViewWindow* const c_views[] = { &g_camWindow, &g_xyWindow, &g_xzWindow, &g_yzWindow };
constexpr int c_viewCount = 4;

bool isView( const ImGuiWindow* window ){
	const char* id = std::strstr( window->Name, "###" );
	return id != nullptr && std::ranges::any_of( c_views, [id]( const ImGuiViewWindow* view ){ return string_equal( id + 3, view->m_name ); } );
}

int g_viewsShown = 0b0011; ///< bit i: c_views[i] is shown (preference ImGuiViewsShown)

bool View_shown( int i ){
	return g_viewsShown & ( 1 << i );
}

template<int i>
void View_exportShown( const BoolImportCallback& importer ){
	importer( View_shown( i ) );
}
ToggleItem g_viewShownItems[] = {
	ToggleItem( FreeCaller<void(const BoolImportCallback&), View_exportShown<0>>() ),
	ToggleItem( FreeCaller<void(const BoolImportCallback&), View_exportShown<1>>() ),
	ToggleItem( FreeCaller<void(const BoolImportCallback&), View_exportShown<2>>() ),
	ToggleItem( FreeCaller<void(const BoolImportCallback&), View_exportShown<3>>() ),
};

void View_setShown( int i, bool shown ){
	if ( shown == View_shown( i ) )
		return;
	g_viewsShown ^= 1 << i;
	ImGuiViewWindow& window = *c_views[i];
	if ( shown ) {
		window.m_redraw = true;
		window.setFocus();
	}
	else { // the view no longer gets input: forget its state
		if ( g_maximized == &window )
			g_maximized = nullptr;
		window.unfreezePointer( false );
		window.focusLost();
		window.m_hovered = window.m_focused = false;
		window.m_buttonsCaptured = 0;
	}
	g_viewShownItems[i].update();
	UI_requestFrame();
}

template<int i>
void View_toggleShown(){
	View_setShown( i, !View_shown( i ) );
}

// ---- window layouts (View > Layout) ----
// Starting arrangements of the views and panels, after the Qt editor's window layouts (Preferences >
// Layout there, applied at the next start); here they are applied at once and the windows can be moved
// again. Applying one rebuilds the dock space: the panels it does not place come undocked.

enum ViewLayout { c_layoutDefault, c_layoutRegular, c_layoutRegularLeft, c_layoutSplit, c_layoutFloating, c_layoutCount };
struct ViewLayoutInfo
{
	const char* label;
	const char* toggle;
	MainFrame::EViewStyle style;
};
constexpr ViewLayoutInfo c_layouts[c_layoutCount] = {
	{ "Default", "ViewLayoutDefault", MainFrame::eRegular },
	{ "Regular", "ViewLayoutRegular", MainFrame::eRegular },
	{ "Regular Left", "ViewLayoutRegularLeft", MainFrame::eRegularLeft },
	{ "Split (4 views)", "ViewLayoutSplit", MainFrame::eSplit },
	{ "Floating views", "ViewLayoutFloating", MainFrame::eFloating },
};
int g_viewLayout = c_layoutDefault; ///< the last layout applied (preference ImGuiViewLayout)
int g_layoutPending = -1;           ///< applied in the next frame, before the windows are drawn

template<int layout>
void ViewLayout_export( const BoolImportCallback& importer ){
	importer( g_viewLayout == layout );
}
ToggleItem g_layoutItems[] = {
	ToggleItem( FreeCaller<void(const BoolImportCallback&), ViewLayout_export<0>>() ),
	ToggleItem( FreeCaller<void(const BoolImportCallback&), ViewLayout_export<1>>() ),
	ToggleItem( FreeCaller<void(const BoolImportCallback&), ViewLayout_export<2>>() ),
	ToggleItem( FreeCaller<void(const BoolImportCallback&), ViewLayout_export<3>>() ),
	ToggleItem( FreeCaller<void(const BoolImportCallback&), ViewLayout_export<4>>() ),
};

template<int layout>
void ViewLayout_request(){
	g_layoutPending = layout;
	UI_requestFrame();
}

void ViewLayout_construct( MainFrame& frame ){ // in MainFrame(): before g_pParentWnd is set
	GlobalPreferenceSystem().registerPreference( "ImGuiViewLayout", IntImportStringCaller( g_viewLayout ), IntExportStringCaller( g_viewLayout ) );
	g_viewLayout = std::clamp( g_viewLayout, 0, c_layoutCount - 1 );
	frame.SetCurrentStyle( c_layouts[g_viewLayout].style );
	const Callback<void()> requests[] = { makeCallbackF( ViewLayout_request<0> ), makeCallbackF( ViewLayout_request<1> ), makeCallbackF( ViewLayout_request<2> ),
	                                      makeCallbackF( ViewLayout_request<3> ), makeCallbackF( ViewLayout_request<4> ) };
	for ( int i = 0; i < c_layoutCount; ++i )
		GlobalToggles_insert( c_layouts[i].toggle, requests[i], ToggleItem::AddCallbackCaller( g_layoutItems[i] ) );
}

void dockAll( std::initializer_list<const char*> windows, ImGuiID node ){
	for ( const char* window : windows )
		ImGui::DockBuilderDockWindow( window, node );
}

/// splits \p node: the part on side \p dir gets \p ratio of it
std::pair<ImGuiID, ImGuiID> split( ImGuiID node, ImGuiDir dir, float ratio ){
	ImGuiID first, second;
	ImGui::DockBuilderSplitNode( node, dir, ratio, &first, &second );
	return { first, second };
}

void ViewLayout_apply( ImGuiID dockspace, int layout ){
	g_viewLayout = layout;
	for ( ToggleItem& item : g_layoutItems )
		item.update();
	g_pParentWnd->SetCurrentStyle( c_layouts[layout].style );

	const bool fourViews = layout == c_layoutSplit || layout == c_layoutFloating;
	for ( int i = 0; i < c_viewCount; ++i )
		View_setShown( i, i < 2 || fourViews );
	g_pParentWnd->GetXYWnd()->SetViewType( XY );
	g_pParentWnd->GetXZWnd()->SetViewType( XZ );
	g_pParentWnd->GetYZWnd()->SetViewType( YZ );
	g_maximized = nullptr;
	TextureWindow_setMaximized( false );

	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	ImGui::DockBuilderRemoveNode( dockspace );
	ImGui::DockBuilderAddNode( dockspace, ImGuiDockNodeFlags_DockSpace );
	ImGui::DockBuilderSetNodeSize( dockspace, viewport->WorkSize );
	switch ( layout )
	{
	case c_layoutDefault: { // views on the left, the console at the bottom right
		const auto [left, right] = split( dockspace, ImGuiDir_Left, 0.6f );
		const auto [leftTop, leftBottom] = split( left, ImGuiDir_Up, 0.5f );
		ImGui::DockBuilderDockWindow( "###Camera", leftTop );
		ImGui::DockBuilderDockWindow( "###2D View", leftBottom );
		const auto [rightTop, rightBottom] = split( right, ImGuiDir_Up, 0.7f );
		dockAll( { "###Textures", "Entity Inspector" }, rightTop );
		ImGui::DockBuilderDockWindow( "Console", rightBottom );
		break;
	}
	case c_layoutRegular:
	case c_layoutRegularLeft: { // Qt: the 2D view over the console, the camera over the textures, then the panels
		const auto [views, panels] = split( dockspace, ImGuiDir_Left, 0.75f );
		auto [xyColumn, camColumn] = split( views, ImGuiDir_Left, 0.5f );
		if ( layout == c_layoutRegularLeft )
			std::swap( xyColumn, camColumn );
		const auto [xy, console] = split( xyColumn, ImGuiDir_Up, 0.7f );
		const auto [cam, textures] = split( camColumn, ImGuiDir_Up, 0.5f );
		ImGui::DockBuilderDockWindow( "###2D View", xy );
		ImGui::DockBuilderDockWindow( "Console", console );
		ImGui::DockBuilderDockWindow( "###Camera", cam );
		dockAll( { "###Models", "###Textures" }, textures );
		dockAll( { "Layers", "Entity Inspector" }, panels );
		break;
	}
	case c_layoutSplit: { // Qt: camera over side view, top view over front view, then the panels
		const auto [views, panels] = split( dockspace, ImGuiDir_Left, 0.72f );
		const auto [leftColumn, rightColumn] = split( views, ImGuiDir_Left, 0.5f );
		const auto [cam, yz] = split( leftColumn, ImGuiDir_Up, 0.5f );
		const auto [xy, xz] = split( rightColumn, ImGuiDir_Up, 0.5f );
		ImGui::DockBuilderDockWindow( "###Camera", cam );
		ImGui::DockBuilderDockWindow( "###2D View 3", yz );
		ImGui::DockBuilderDockWindow( "###2D View", xy );
		ImGui::DockBuilderDockWindow( "###2D View 2", xz );
		const auto [panelsTop, console] = split( panels, ImGuiDir_Up, 0.75f );
		dockAll( { "###Models", "Layers", "Entity Inspector", "###Textures" }, panelsTop );
		ImGui::DockBuilderDockWindow( "Console", console );
		break;
	}
	case c_layoutFloating: { // Qt: each view in a window of its own; here over the free part of the dock space
		const auto [panels, free] = split( dockspace, ImGuiDir_Right, 0.35f );
		const auto [textures, rest] = split( panels, ImGuiDir_Up, 0.45f );
		const auto [inspector, console] = split( rest, ImGuiDir_Up, 0.6f );
		dockAll( { "###Models", "###Textures" }, textures );
		dockAll( { "Layers", "Entity Inspector" }, inspector );
		ImGui::DockBuilderDockWindow( "Console", console );
		// camera top left, top view top right, side view bottom left, front view bottom right (as Qt places them)
		const float gap = ImGui::GetFontSize();
		const float width = ( viewport->WorkSize.x * 0.65f - gap * 3 ) / 2;
		const float height = ( viewport->WorkSize.y - gap * 3 ) / 2;
		const ImGuiViewWindow* const places[] = { &g_camWindow, &g_xyWindow, &g_yzWindow, &g_xzWindow };
		for ( int i = 0; i < 4; ++i ) {
			ImGuiViewWindow& window = *const_cast<ImGuiViewWindow*>( places[i] );
			window.m_place[0] = viewport->WorkPos.x + gap + ( i % 2 ) * ( width + gap );
			window.m_place[1] = viewport->WorkPos.y + gap + ( i / 2 ) * ( height + gap );
			window.m_place[2] = width;
			window.m_place[3] = height;
			window.m_placePending = true;
		}
		break;
	}
	}
	ImGui::DockBuilderFinish( dockspace );
	UpdateAllWindows(); // the 2D views' frames are coloured by type except in the Split layout
}
} // namespace

void ViewLayout_menu( Menu& view ){
	Menu* menu = view.addMenu( "Layout" );
	for ( const ViewLayoutInfo& layout : c_layouts )
		create_check_menu_item_with_mnemonic( menu, layout.label, layout.toggle );
	menu->addSeparator();
	create_check_menu_item_with_mnemonic( menu, "Windows Outside the Main Window", "DetachedWindows" );
	view.addSeparator();
}

void ClipperViews_setCursor( bool isClipper ){
	for ( ImGuiViewWindow* view : c_views )
		view->m_clipperCursor = isClipper;
	UI_requestFrame();
}
// ---- MainFrame -----------------------------------------------------------------------------------------

namespace
{
CopiedString g_statusText[c_status__count];
}

MainFrame::MainFrame() : m_idleRedrawStatusText( RedrawStatusTextCaller( *this ) ){
	m_nCurrentStyle = eRegular;

	Plugins_init();
	user_shortcuts_init();
	register_shortcuts();
	Plugins_connectShortcuts();

	// the entity module calls its key changed function on every key change (unset: crash)
	EntityInspector_create();
	ProblemList_create();
	Search_create();
	Sweep_create();
	TextureReplace_create();
	SurfaceInspector_create();

	m_pCamWnd = CamWnd_new();
	CamWnd_setWindow( *m_pCamWnd, &g_camWindow );
	GlobalCamera_setCamWnd( *m_pCamWnd );
	{
		CamWnd& cam = *m_pCamWnd;
		ViewCallbacks& v = g_camWindow.m_view;
		v.sizeChanged = [&cam]( int w, int h ){ CamWnd_onSizeChanged( cam, w, h ); };
		v.msaa = CamWnd_getMSAA;
		v.hasDepth = true;
		v.mouseHints = v.camera = true;
		v.drawScene = [&cam](){ CamWnd_drawScene( cam ); };
		v.drawOverlay = [&cam](){ CamWnd_drawOverlay( cam ); };
		v.mousePress = [&cam]( const ViewMouseEvent& e ){
			if ( !Sculpt_mousePress( cam, e ) )
				CamWnd_onMousePress( cam, e );
		};
		v.mouseMotion = [&cam]( const ViewMouseEvent& e ){
			if ( !Sculpt_mouseMotion( cam, e ) )
				CamWnd_onMouseMotion( cam, e );
		};
		v.mouseRelease = [&cam]( const ViewMouseEvent& e ){
			if ( !Sculpt_mouseRelease( e ) )
				CamWnd_onMouseRelease( cam, e );
		};
		v.drawCursor = []( ImDrawList& drawList, bool hovered ){ Sculpt_drawCursor( drawList, g_camWindow, hovered ); };
		v.wheel = [&cam]( const ViewWheelEvent& e ){
			if ( Sculpt_wheel( e ) )
				return;
			if ( e.modifiers != c_modifierControl || !CamWnd_canSelectBehind( cam ) )
				CamWnd_onWheel( cam, e );
			else if ( const int step = wheelStep( e.angleDeltaY ) )
				CamWnd_selectBehind( cam, e, step > 0 );
		};
		v.cornerButton = [](){
			const float padding = ImGui::GetStyle().FramePadding.y;
			ImGui::PushStyleVar( ImGuiStyleVar_FramePadding, ImVec2( padding, padding ) );
			const bool clicked = UI_iconButton( "##flat", "view_flat", ImGui::GetFontSize(), CamWnd_isFlat(), "Flat" );
			ImGui::PopStyleVar();
			ImGui::SetItemTooltip( CamWnd_isFlat() ? "Flat shading: on\nClick to go back to the mode before it" : "Flat shading: plain colours instead of textures" );
			return clicked;
		};
		v.cornerButtonClicked = CamWnd_toggleFlat;
		v.view = [&cam]() -> const View& { return CamWnd_getView( cam ); };
		v.dropOrigin = [&cam]( float x, float y, const AABB& bounds ){ return EntityBrowser_originOnSurface( CamWnd_getView( cam ), x / CamWnd_getWidth( cam ), y / CamWnd_getHeight( cam ), bounds ); };
	}

	const auto newXYWnd = []( ImGuiViewWindow& window, VIEWTYPE type ){
		XYWnd* xywnd = new XYWnd();
		XYWnd_setWindow( *xywnd, &window );
		xywnd->SetViewType( type );
		XYWnd_onSizeChanged( *xywnd, 400, 300 ); // a size until it is shown: the views are focused on things while hidden
		XYWnd& xy = *xywnd;
		ViewCallbacks& v = window.m_view;
		v.sizeChanged = [&xy]( int w, int h ){ XYWnd_onSizeChanged( xy, w, h ); };
		v.msaa = XYWnd_getMSAA;
		v.hasDepth = false;
		v.mouseHints = true;
		v.drawScene = [&xy](){ XYWnd_drawScene( xy ); };
		v.drawOverlay = [&xy](){ xy.overlayDraw(); };
		v.mousePress = [&xy]( const ViewMouseEvent& e ){ XYWnd_onMousePress( xy, e ); };
		v.mouseMotion = [&xy]( const ViewMouseEvent& e ){ XYWnd_onMouseMotion( xy, e ); };
		v.mouseRelease = [&xy]( const ViewMouseEvent& e ){ XYWnd_onMouseRelease( xy, e ); };
		v.wheel = [&xy]( const ViewWheelEvent& e ){ XYWnd_onWheel( xy, e ); };
		v.focusIn = [&xy](){ XYWnd_onFocusIn( xy ); };
		v.view = [&xy]() -> const View& { return xy.getView(); };
		v.dropOrigin = [&xy]( float x, float y, const AABB& ){
			Vector3 point;
			XYWnd_MouseToPoint( &xy, int( x ), int( y ), point );
			return point;
		};
		return xywnd;
	};
	m_pXYWnd = newXYWnd( g_xyWindow, XY );
	m_pXZWnd = newXYWnd( g_xzWindow, XZ );
	m_pYZWnd = newXYWnd( g_yzWindow, YZ );

	SetActiveXY( m_pXYWnd );

	GlobalToggles_insert( "ToggleCamera", makeCallbackF( View_toggleShown<0> ), ToggleItem::AddCallbackCaller( g_viewShownItems[0] ), Shortcut( "Ctrl+Shift+C" ) );
	GlobalToggles_insert( "ToggleView", makeCallbackF( View_toggleShown<1> ), ToggleItem::AddCallbackCaller( g_viewShownItems[1] ) );
	GlobalToggles_insert( "ToggleFrontView", makeCallbackF( View_toggleShown<2> ), ToggleItem::AddCallbackCaller( g_viewShownItems[2] ) );
	GlobalToggles_insert( "ToggleSideView", makeCallbackF( View_toggleShown<3> ), ToggleItem::AddCallbackCaller( g_viewShownItems[3] ) );
	GlobalPreferenceSystem().registerPreference( "ImGuiViewsShown", IntImportStringCaller( g_viewsShown ), IntExportStringCaller( g_viewsShown ) );
	ViewLayout_construct( *this );
	Viewports_construct();
	CommandPalette_construct();
	CamWnd_constructFaceGrid();
	CamWnd_constructOutlines();
	CamWnd_constructSelectionTint();
	ViewHints_construct();
	ProblemList_construct();
	Search_construct();
	EntityBrowser_construct();
	EntityFigures_construct();
	Shapes_construct();
	Sweep_construct();
	Sculpt_construct();
	Grouping_construct();
	UVEditor_construct();
	Select_constructIsolate();
	SelectionSystem_constructFaceCornerSnap();
	Clipper_constructMatchFace();
	GlobalCommands_insert( "MaximizeViewInViews", makeCallbackF( maximizeViewInViews ), Shortcut( "Alt+W" ) );

	TextureWindow_construct();
	ModelWindow_construct();

	AddGridChangeCallback( SetGridStatusCaller( *this ) );
	AddGridChangeCallback( FreeCaller<void(), XY_UpdateAllWindows>() );

	MainMenu_create();
	Toolbar_create();

	AutoSaveTimer_enable( true );
}

MainFrame::~MainFrame(){
	Sweep_destroy();
	AutoSaveTimer_enable( false );
	Shortcuts_releaseAll();

	EntityBrowser_destroy();
	TextureWindow_destroy();
	ModelWindow_destroy();
	Toolbar_destroy();
	for ( ImGuiViewWindow* window : c_views ) {
		window->unfreezePointer( false );
		window->m_fbo.release();
		window->m_view = ViewCallbacks();
	}
	delete std::exchange( m_pXYWnd, nullptr );
	delete std::exchange( m_pXZWnd, nullptr );
	delete std::exchange( m_pYZWnd, nullptr );
	CamWnd_delete( std::exchange( m_pCamWnd, nullptr ) );

	user_shortcuts_save();
}

void MainFrame::RedrawStatusText(){
	for ( int i = 0; i < c_status__count; ++i )
		g_statusText[i] = m_status[i];
	UI_requestFrame();
}

/// the map's name; on Windows and Linux after the editor's name, which the taskbar shows (on macOS the
/// menu bar and the Dock show the bundle's name)
void Sys_SetTitle( const char* text, bool modified ){
	if ( !Recovery_opening() )
		OpenFiles_noteRecent( text ); // called when a map is loaded, renamed or saved: a recent document
	if ( UI_window() != nullptr )
#ifdef __APPLE__
		glfwSetWindowTitle( UI_window(), StringStream( text, modified ? " *" : "" ) );
#else
		glfwSetWindowTitle( UI_window(), StringStream( UI_appName, " - ", text, modified ? " *" : "" ) );
#endif
}

// ---- console -------------------------------------------------------------------------------------------

namespace
{
struct ConsoleLine
{
	int level;
	std::string text;
};
std::vector<ConsoleLine> g_consoleLines;
bool g_consoleLineOpen = false; ///< the last line has no newline yet
bool g_consoleScrollToBottom = false;
int g_consoleAnchor = -1, g_consoleCursor = -1; ///< the selected lines, from one to the other; -1: none
bool g_consoleDragging = false;

bool Console_hasSelection(){
	return g_consoleAnchor >= 0 && g_consoleCursor >= 0;
}
/// the lines \p first to \p last, each with its newline
std::string Console_text( int first, int last ){
	std::string text;
	for ( int i = std::max( first, 0 ); i <= last && i < int( g_consoleLines.size() ); ++i )
		text.append( g_consoleLines[i].text ).append( 1, '\n' );
	return text;
}
void Console_copySelection(){
	if ( Console_hasSelection() )
		ImGui::SetClipboardText( Console_text( std::min( g_consoleAnchor, g_consoleCursor ), std::max( g_consoleAnchor, g_consoleCursor ) ).c_str() );
}
}

void Console_write( int level, const char* buf, std::size_t length, bool newline ){
	const char* end = buf + length;
	while ( buf != end ) {
		const char* eol = std::find( buf, end, '\n' );
		if ( !g_consoleLineOpen ) {
			g_consoleLines.push_back( { level, {} } );
		}
		g_consoleLines.back().text.append( buf, eol );
		if ( level > g_consoleLines.back().level ) // warnings and errors colour the whole line
			g_consoleLines.back().level = level;
		g_consoleLineOpen = eol == end;
		buf = eol == end ? end : eol + 1;
	}
	g_consoleScrollToBottom = true;
	UI_requestFrame();
}

namespace
{
bool g_consoleFocusRequested = false;
}

void Console_ToggleShow(){
	g_consoleFocusRequested = true;
	UI_requestFrame();
}

static void Console_draw(){
	if ( g_consoleFocusRequested ) {
		ImGui::SetNextWindowFocus();
		g_consoleFocusRequested = false;
	}
	if ( ImGui::Begin( "Console" ) ) {
		// Cmd+C / Cmd+A while the console has the focus and lines are selected (else they stay shortcuts)
		if ( ImGui::IsWindowFocused( ImGuiFocusedFlags_RootAndChildWindows ) && Console_hasSelection() ) {
			if ( ImGui::GetIO().KeyCtrl ) { // reserved for the next frame: Cmd is held before the letter
				Shortcuts_reserveKey( ImGuiKey_C );
				Shortcuts_reserveKey( ImGuiKey_A );
			}
			Shortcuts_reserveKey( ImGuiKey_Escape );
			if ( ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed( ImGuiKey_C, false ) )
				Console_copySelection();
			if ( ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed( ImGuiKey_A, false ) ) {
				g_consoleAnchor = 0;
				g_consoleCursor = int( g_consoleLines.size() ) - 1;
			}
			if ( ImGui::IsKeyPressed( ImGuiKey_Escape, false ) )
				g_consoleAnchor = g_consoleCursor = -1;
		}
		ImGui::BeginChild( "##lines", ImVec2( 0, 0 ), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar );
		if ( ImGui::BeginPopupContextWindow() ) { // in the child, which has the pointer; as Qt's: the text menu with Copy All and Clear
			if ( ImGui::MenuItem( "Copy", "Cmd+C", false, Console_hasSelection() ) )
				Console_copySelection();
			if ( ImGui::MenuItem( "Copy All" ) )
				ImGui::SetClipboardText( Console_text( 0, int( g_consoleLines.size() ) - 1 ).c_str() );
			if ( ImGui::MenuItem( "Select All", "Cmd+A", false, !g_consoleLines.empty() ) ) {
				g_consoleAnchor = 0;
				g_consoleCursor = int( g_consoleLines.size() ) - 1;
			}
			ImGui::Separator();
			if ( ImGui::MenuItem( "Clear" ) ) {
				g_consoleLines.clear();
				g_consoleLineOpen = false;
				g_consoleAnchor = g_consoleCursor = -1;
			}
			ImGui::EndPopup();
		}
		// at the bottom, also when the area has just become smaller (a horizontal scroll bar appears, docking)
		static float s_scrollMax = 0; // of the last frame
		const float scrollMax = ImGui::GetScrollMaxY();
		const bool atBottom = ImGui::GetScrollY() >= std::min( scrollMax, s_scrollMax ) - 1;
		if ( atBottom && scrollMax > s_scrollMax )
			g_consoleScrollToBottom = true;
		s_scrollMax = scrollMax;
		// selecting lines: click, Shift+click, drag
		{
			const ImGuiIO& io = ImGui::GetIO();
			const float step = ImGui::GetTextLineHeightWithSpacing();
			const float top = ImGui::GetWindowPos().y + ImGui::GetCursorStartPos().y; // scrolled already
			const int count = int( g_consoleLines.size() );
			const int lineAtMouse = count == 0 ? -1 : std::clamp( int( std::floor( ( io.MousePos.y - top ) / step ) ), 0, count - 1 );
			const bool overText = ImGui::IsWindowHovered() && ImGui::GetCurrentWindow()->InnerRect.Contains( io.MousePos ); // not the scroll bars
			if ( overText && ImGui::IsMouseClicked( ImGuiMouseButton_Left ) ) {
				if ( lineAtMouse < 0 || io.MousePos.y >= top + count * step ) { // below the text: nothing
					g_consoleAnchor = g_consoleCursor = -1;
				}
				else {
					if ( !io.KeyShift || g_consoleAnchor < 0 )
						g_consoleAnchor = lineAtMouse;
					g_consoleCursor = lineAtMouse;
					g_consoleDragging = true;
				}
			}
			if ( g_consoleDragging ) {
				if ( ImGui::IsMouseDown( ImGuiMouseButton_Left ) ) {
					g_consoleCursor = lineAtMouse;
					const ImRect inner = ImGui::GetCurrentWindow()->InnerRect;
					if ( io.MousePos.y < inner.Min.y )
						ImGui::SetScrollY( ImGui::GetScrollY() - step );
					else if ( io.MousePos.y > inner.Max.y )
						ImGui::SetScrollY( ImGui::GetScrollY() + step );
				}
				else {
					g_consoleDragging = false;
				}
			}
		}
		const int selFirst = Console_hasSelection() ? std::min( g_consoleAnchor, g_consoleCursor ) : -1;
		const int selLast = Console_hasSelection() ? std::max( g_consoleAnchor, g_consoleCursor ) : -2;
		ImGuiListClipper clipper;
		clipper.Begin( int( g_consoleLines.size() ) );
		while ( clipper.Step() ) {
			for ( int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i ) {
				const ConsoleLine& line = g_consoleLines[i];
				if ( i >= selFirst && i <= selLast ) { // the whole row
					const ImVec2 pos = ImGui::GetCursorScreenPos();
					const ImGuiWindow* window = ImGui::GetCurrentWindow();
					ImGui::GetWindowDrawList()->AddRectFilled( ImVec2( window->InnerRect.Min.x, pos.y ),
					                                           ImVec2( std::max( window->InnerRect.Max.x, pos.x + ImGui::CalcTextSize( line.text.c_str() ).x ), pos.y + ImGui::GetTextLineHeightWithSpacing() ),
					                                           ImGui::GetColorU32( ImGuiCol_TextSelectedBg ) );
				}
				if ( line.level == SYS_ERR )
					ImGui::PushStyleColor( ImGuiCol_Text, ImVec4( 1.f, 0.3f, 0.3f, 1.f ) );
				else if ( line.level == SYS_WRN )
					ImGui::PushStyleColor( ImGuiCol_Text, ImVec4( 1.f, 0.6f, 0.2f, 1.f ) );
				ImGui::TextUnformatted( line.text.data(), line.text.data() + line.text.size() );
				if ( line.level == SYS_ERR || line.level == SYS_WRN )
					ImGui::PopStyleColor();
			}
		}
		if ( g_consoleScrollToBottom && atBottom )
			ImGui::SetScrollHereY( 1.f );
		g_consoleScrollToBottom = false;
		ImGui::EndChild();
	}
	ImGui::End();
}

// ---- modal message boxes -------------------------------------------------------------------------------

namespace
{
struct ModalButton
{
	const char* label;
	int value;
};
struct Modal
{
	CopiedString title;
	CopiedString text;
	std::vector<ModalButton> buttons;
	int cancelValue; ///< the answer when the window is closed or Escape is pressed
	int result = 0;
	std::function<int()> body = {}; ///< draws the contents of a dialog, in place of text and buttons
	float width = 0, height = 0;     ///< first size of a dialog
	bool ownWindow = Viewports_detached(); ///< in a system window, in front of the detached panels
};
/// the open dialogs, the last on top: a dialog can open another (by UI_postCall from its contents)
std::vector<Modal*> g_modals;

int runModal( Modal& modal ){
	g_modals.push_back( &modal );
	const bool ran = UI_runModal( [&modal](){ return modal.result != 0; } );
	g_modals.pop_back();
	if ( !ran ) {
		globalWarningStream() << "No window for the dialog \"" << modal.title << "\": " << modal.text << '\n';
		return modal.cancelValue;
	}
	return modal.result;
}

bool beginMessageBox( const char* id ){
	ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( ImGui::GetFontSize() * 1.25f, ImGui::GetFontSize() * 0.75f ) );
	const bool open = ImGui::BeginPopupModal( id, nullptr, ImGuiWindowFlags_AlwaysAutoResize );
	ImGui::PopStyleVar();
	return open;
}

/// draws dialog \p level, the ones above it inside it (ImGui stacks modal popups by nesting)
void drawModal( std::size_t level ){
	if ( level >= g_modals.size() )
		return;
	Modal& modal = *g_modals[level];
	const bool top = level + 1 == g_modals.size();
	const auto id = StringStream( modal.title, "##modal" );
	if ( !ImGui::IsPopupOpen( id ) )
		ImGui::OpenPopup( id );
	ImGui::SetNextWindowPos( ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2( 0.5f, 0.5f ) );
	ImGuiWindowClass windowClass;
	if ( modal.ownWindow )
		windowClass.ViewportFlagsOverrideSet = ImGuiViewportFlags_NoAutoMerge;
	ImGui::SetNextWindowClass( &windowClass );
	if ( modal.body ) {
		const bool fit = modal.width == 0 && modal.height == 0; // the size of the contents
		if ( !fit )
			ImGui::SetNextWindowSize( ImVec2( modal.width, modal.height ), ImGuiCond_FirstUseEver );
		bool open = true;
		if ( ImGui::BeginPopupModal( id, &open, fit ? ImGuiWindowFlags_AlwaysAutoResize : ImGuiWindowFlags_None ) ) {
			const int result = modal.body();
			if ( top )
				modal.result = result;
			drawModal( level + 1 );
			if ( modal.result != 0 )
				ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		if ( !open && modal.result == 0 )
			modal.result = modal.cancelValue;
	}
	else if ( beginMessageBox( id ) ) {
		// the text and the row of buttons, each in the middle
		const ImGuiStyle& style = ImGui::GetStyle();
		const float wrap = ImGui::GetFontSize() * 40.f;
		const float textWidth = ImGui::CalcTextSize( modal.text.c_str(), nullptr, false, wrap ).x;
		const float buttonWidth = ImGui::GetFontSize() * 6.f;
		const float buttonsWidth = modal.buttons.size() * ( buttonWidth + style.ItemSpacing.x ) - style.ItemSpacing.x;
		const float width = std::max( { textWidth, buttonsWidth, ImGui::CalcTextSize( modal.title.c_str() ).x } );
		const float left = ImGui::GetCursorPosX();
		ImGui::Dummy( ImVec2( width, 0 ) );
		ImGui::SetCursorPosX( left + std::floor( ( width - textWidth ) / 2 ) );
		ImGui::PushTextWrapPos( ImGui::GetCursorPosX() + wrap );
		ImGui::TextUnformatted( modal.text.c_str() );
		ImGui::PopTextWrapPos();
		ImGui::Dummy( ImVec2( 0, ImGui::GetFontSize() * 0.5f ) );
		ImGui::SetCursorPosX( left + std::floor( ( width - buttonsWidth ) / 2 ) );
		for ( std::size_t i = 0; i < modal.buttons.size(); ++i ) {
			if ( i != 0 )
				ImGui::SameLine();
			if ( i == 0 && ImGui::IsWindowAppearing() )
				ImGui::SetKeyboardFocusHere();
			if ( ImGui::Button( modal.buttons[i].label, ImVec2( buttonWidth, 0 ) ) ) {
				modal.result = modal.buttons[i].value;
			}
		}
		if ( top && ImGui::IsKeyPressed( ImGuiKey_Escape ) )
			modal.result = modal.cancelValue;
		drawModal( level + 1 );
		if ( modal.result != 0 )
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
	if ( glfwWindowShouldClose( UI_window() ) && modal.result == 0 )
		modal.result = modal.cancelValue;
}

void Modal_draw(){
	drawModal( 0 );
}
}

EMessageBoxReturn ui_messageBox( const char* text, const char* title, EMessageBoxType type, int buttons ){
	if ( buttons == 0 )
		buttons = type == EMessageBoxType::Question ? eIDYES | eIDNO : eIDOK;
	const int cancelValue = ( buttons & eIDCANCEL ) ? eIDCANCEL : ( buttons & eIDNO ) ? eIDNO : eIDOK;
	if ( ImGui::GetCurrentContext() == nullptr ) {
		UI_systemMessage( title, text );
		return static_cast<EMessageBoxReturn>( cancelValue );
	}
	Modal modal{ title, text, {}, cancelValue };
	if ( buttons & eIDOK )     modal.buttons.push_back( { "OK", eIDOK } );
	if ( buttons & eIDYES )    modal.buttons.push_back( { "Yes", eIDYES } );
	if ( buttons & eIDNO )     modal.buttons.push_back( { "No", eIDNO } );
	if ( buttons & eIDCANCEL ) modal.buttons.push_back( { "Cancel", eIDCANCEL } );
	return static_cast<EMessageBoxReturn>( runModal( modal ) );
}

int UI_dialog( const char* title, float width, float height, std::function<int()> draw, int cancelValue ){
	Modal modal{ title, "", {}, cancelValue, 0, std::move( draw ), width, height };
	return runModal( modal );
}

ESaveChanges ui_saveChangesDialog( const char* title, const char* text ){
	enum { save = 1, discard, cancel };
	Modal modal{ title, text, { { "Save", save }, { "Discard", discard }, { "Cancel", cancel } }, cancel };
	switch ( runModal( modal ) )
	{
	case save: return ESaveChanges::save;
	case discard: return ESaveChanges::discard;
	default: return ESaveChanges::cancel;
	}
}

// ---- main window ---------------------------------------------------------------------------------------

namespace
{
/// a build step's command line made short: paths cut to their file names, the monitoring address left out
std::string shortCommand( const char* command ){
	std::string result, token;
	bool quoted = false, skipNext = false;
	const auto flush = [&](){
		if ( token.empty() )
			return;
		if ( std::exchange( skipNext, false ) ) {
		}
		else if ( token == "-connect" ) {
			skipNext = true;
		}
		else {
			if ( const std::size_t slash = token.find_last_of( "/\\" ); slash != std::string::npos )
				token.erase( 0, slash + 1 );
			result.append( result.empty() ? "" : " " ).append( token );
		}
		token.clear();
	};
	for ( const char* c = command; *c != '\0'; ++c ) {
		if ( *c == '"' )
			quoted = !quoted;
		else if ( *c == ' ' && !quoted )
			flush();
		else
			token += *c;
	}
	flush();
	return result;
}

/// redraws the status bar each second while a build runs (its time)
MainLoopTimer g_buildRedraw( makeCallbackF( UI_requestFrame ), 1000, false );

/// the running build in place of the command field: step, command, time and a Stop button
void BuildProgress_draw( const BuildStatus& status, float x, float y, float width ){
	const ImGuiStyle& style = ImGui::GetStyle();
	const float buttonWidth = ImGui::CalcTextSize( "Stop" ).x + style.FramePadding.x * 2;
	ImGui::SetCursorScreenPos( ImVec2( x, y ) );
	ImGui::PushStyleVar( ImGuiStyleVar_FramePadding, ImVec2( style.FramePadding.x, 0 ) );
	if ( ImGui::SmallButton( "Stop" ) )
		UI_postCall( BuildMonitor_stop );
	ImGui::PopStyleVar();
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Stop the build: the running step ends, the next ones are not run" );
	const auto text = StringStream<256>( "Compiling ", status.step + 1, '/', status.steps, " (", status.seconds / 60, ':',
	                                     status.seconds % 60 < 10 ? "0" : "", status.seconds % 60, "): ", shortCommand( status.command ).c_str() );
	const ImVec2 min( x + buttonWidth + style.ItemSpacing.x, y + ( ImGui::GetFrameHeight() - ImGui::GetTextLineHeight() ) / 2 );
	const ImVec2 max( x + width, y + ImGui::GetFrameHeight() );
	ImGui::PushStyleColor( ImGuiCol_Text, style.Colors[ImGuiCol_PlotHistogram] );
	ImGui::RenderTextEllipsis( ImGui::GetWindowDrawList(), min, max, max.x, text.c_str(), nullptr, nullptr );
	ImGui::PopStyleColor();
	if ( ImGui::IsMouseHoveringRect( min, max ) && ImGui::IsWindowHovered() )
		ImGui::SetTooltip( "%s", status.command );
	if ( !g_buildRedraw.isActive() )
		g_buildRedraw.start();
}

// The last build's result, in place of the command field for a minute after it ended (a click hides it).
unsigned g_resultSerial = 0;         ///< of the result seen
bool g_resultShown = false;
MainLoopTimer g_resultExpiry( makeCallbackF( +[](){ g_resultShown = false; UI_requestFrame(); } ), 60000, false );

std::string shortcutOf( const char* command ){
	const std::string text = Shortcut_displayText( GlobalCommands_find( command ).m_accelerator );
	return text.empty() ? std::string( "(no shortcut)" ) : text;
}

/// a build ended: show its result, the console when it failed, and ask for attention if the editor is behind
void BuildResult_noticed( const BuildResult& result ){
	g_resultShown = true;
	g_resultExpiry.start();
	if ( result.outcome == BuildResult::failed )
		Console_ToggleShow();
	if ( result.outcome != BuildResult::stopped && !UI_focused() )
		glfwRequestWindowAttention( UI_window() ); // macOS: the Dock icon bounces; Windows: the taskbar button flashes
}

/// true if the result was drawn (in place of the command field)
/// \p width: the field's, which grows up to \p maxWidth if the text needs it
bool BuildResult_draw( float x, float y, float& width, float maxWidth ){
	const BuildResult result = BuildMonitor_result();
	if ( result.serial != g_resultSerial ) {
		g_resultSerial = result.serial;
		BuildResult_noticed( result );
	}
	if ( !g_resultShown || result.outcome == BuildResult::none )
		return false;

	const bool light = ImGui::GetStyle().Colors[ImGuiCol_WindowBg].x > 0.5f;
	const auto time = StringStream<32>( " (", result.seconds / 60, ':', result.seconds % 60 < 10 ? "0" : "", result.seconds % 60, ")" );
	std::string text;
	ImVec4 colour;
	switch ( result.outcome )
	{
	case BuildResult::finished:
		text = std::string( "Build finished" ) + time.c_str();
		colour = light ? ImVec4( 0.1f, 0.5f, 0.2f, 1 ) : ImVec4( 0.4f, 0.85f, 0.45f, 1 );
		break;
	case BuildResult::leaked:
		text = std::string( "Map leaked" ) + time.c_str() + ". Follow the red line: "
		     + shortcutOf( "NextLeakSpot" ) + " / " + shortcutOf( "PrevLeakSpot" );
		colour = light ? ImVec4( 0.7f, 0.35f, 0, 1 ) : ImVec4( 1, 0.65f, 0.25f, 1 );
		break;
	case BuildResult::stopped:
		text = std::string( "Build stopped" ) + time.c_str();
		colour = light ? ImVec4( 0.7f, 0.35f, 0, 1 ) : ImVec4( 1, 0.65f, 0.25f, 1 );
		break;
	default:
		text = std::string( "Build failed" ) + time.c_str() + ( *result.message != '\0' ? ": " : "" ) + result.message;
		colour = light ? ImVec4( 0.75f, 0.1f, 0.1f, 1 ) : ImVec4( 1, 0.4f, 0.35f, 1 );
		break;
	}
	width = std::clamp( ImGui::CalcTextSize( text.c_str() ).x + 1, width, std::max( width, maxWidth ) );
	const ImVec2 min( x, y + ( ImGui::GetFrameHeight() - ImGui::GetTextLineHeight() ) / 2 );
	const ImVec2 max( x + width, y + ImGui::GetFrameHeight() );
	ImGui::PushStyleColor( ImGuiCol_Text, colour );
	ImGui::RenderTextEllipsis( ImGui::GetWindowDrawList(), min, max, max.x, text.c_str(), nullptr, nullptr );
	ImGui::PopStyleColor();
	if ( ImGui::IsMouseHoveringRect( ImVec2( x, y ), max ) && ImGui::IsWindowHovered() ) {
		ImGui::SetTooltip( "%s\n\nClick to hide (the console has the compiler's output)", text.c_str() );
		if ( ImGui::IsMouseClicked( ImGuiMouseButton_Left ) )
			g_resultShown = false;
	}
	return true;
}
} // namespace

/// The fields as Qt's status bar: the command, the position and the texture share the free width (cut
/// with "..." when too long); the brush, patch and entity counts with their icons and the grid field have
/// their own width.
static void StatusBar_draw(){
	const float height = ImGui::GetFrameHeight();
	if ( ImGui::BeginViewportSideBar( "##statusbar", ImGui::GetMainViewport(), ImGuiDir_Down, height,
	                                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar ) ) {
		if ( ImGui::BeginMenuBar() ) {
			const ImGuiStyle& style = ImGui::GetStyle();
			const float gap = ImGui::GetFontSize();
			const float iconSize = std::round( ImGui::GetFontSize() );
			const float countWidth = ImGui::CalcTextSize( "99999" ).x;
			const float countsWidth = 3 * ( iconSize + style.ItemInnerSpacing.x + countWidth ) + 2 * style.ItemSpacing.x;
			const float gridWidth = ImGui::CalcTextSize( g_statusText[c_status_grid].c_str() ).x + 1; // rounding must not cut it
			const float left = ImGui::GetCursorScreenPos().x;
			const float right = ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - style.WindowPadding.x;
			const float stretch = std::max( 0.f, ( right - left - countsWidth - gridWidth - 4 * gap ) / 3 );
			const float y = ImGui::GetCursorScreenPos().y;
			const ImVec2 textPadding( 0, ( ImGui::GetFrameHeight() - ImGui::GetTextLineHeight() ) / 2 ); // menu bar text: centred
			float x = left;
			const auto field = [&]( int status, float width ){ // text cut to the width
				const char* text = g_statusText[status].c_str();
				const ImVec2 min( x, y + textPadding.y ), max( x + width, y + ImGui::GetFrameHeight() );
				ImGui::RenderTextEllipsis( ImGui::GetWindowDrawList(), min, max, max.x, text, nullptr, nullptr );
				if ( ImGui::IsMouseHoveringRect( min, max ) && ImGui::CalcTextSize( text ).x > width && ImGui::IsWindowHovered() )
					ImGui::SetTooltip( "%s", text );
				x += width + gap;
			};
			float positionWidth = stretch;
			float resultWidth = stretch;
			if ( const BuildStatus build = BuildMonitor_status(); build.running ) {
				BuildProgress_draw( build, x, y, stretch );
				x += stretch + gap;
			}
			else if ( BuildResult_draw( x, y, resultWidth, stretch * 2 - ImGui::GetFontSize() * 14 ) ) { // the position keeps some room
				x += resultWidth + gap;
				positionWidth -= resultWidth - stretch;
			}
			else {
				field( c_status_command, stretch );
			}
			field( c_status_position, positionWidth );
			// the counts with their pictures
			ImGui::SetCursorScreenPos( ImVec2( x, y ) );
			const char* icons[3] = { "status_brush", "status_patch", "status_entity" };
			for ( int i = 0; i < 3; ++i ) {
				if ( i != 0 )
					ImGui::SameLine();
				ImGui::BeginGroup();
				ImGui::SetCursorScreenPos( ImVec2( ImGui::GetCursorScreenPos().x, y + ( ImGui::GetFrameHeight() - iconSize ) / 2 ) );
				if ( !UI_icon( icons[i], iconSize ) )
					ImGui::Dummy( ImVec2( iconSize, iconSize ) );
				ImGui::SameLine( 0, style.ItemInnerSpacing.x );
				ImGui::SetCursorScreenPos( ImVec2( ImGui::GetCursorScreenPos().x, y + textPadding.y ) );
				ImGui::TextUnformatted( g_statusText[c_status_brushcount + i].c_str() );
				ImGui::SameLine( 0, 0 );
				ImGui::Dummy( ImVec2( std::max( 0.f, countWidth - ImGui::CalcTextSize( g_statusText[c_status_brushcount + i].c_str() ).x ), 1 ) );
				ImGui::EndGroup();
			}
			x += countsWidth + gap;
			field( c_status_texture, stretch );
			field( c_status_grid, gridWidth );
			if ( ImGui::IsMouseHoveringRect( ImVec2( x - gap - gridWidth, y ), ImVec2( x - gap, y + height ) ) && ImGui::IsWindowHovered() )
				ImGui::SetTooltip( "G: Grid size\nF: map Format\nC: camera Clip distance\nL: texture Lock" );
			ImGui::EndMenuBar();
		}
	}
	ImGui::End();
}

// ---- fullscreen and maximized view ---------------------------------------------------------------------

void MainFrame_toggleFullscreen(){
	GLFWwindow* window = UI_window();
	static int s_x, s_y, s_width, s_height; // the window before going fullscreen
	if ( glfwGetWindowMonitor( window ) != nullptr ) {
		glfwSetWindowMonitor( window, nullptr, s_x, s_y, s_width, s_height, 0 );
		return;
	}
	glfwGetWindowPos( window, &s_x, &s_y );
	glfwGetWindowSize( window, &s_width, &s_height );
	// the monitor with the window's centre
	const int cx = s_x + s_width / 2, cy = s_y + s_height / 2;
	int count = 0;
	GLFWmonitor** monitors = glfwGetMonitors( &count );
	GLFWmonitor* monitor = glfwGetPrimaryMonitor();
	for ( int i = 0; i < count; ++i ) {
		int mx, my;
		glfwGetMonitorPos( monitors[i], &mx, &my );
		const GLFWvidmode* mode = glfwGetVideoMode( monitors[i] );
		if ( cx >= mx && cx < mx + mode->width && cy >= my && cy < my + mode->height )
			monitor = monitors[i];
	}
	const GLFWvidmode* mode = glfwGetVideoMode( monitor );
	glfwSetWindowMonitor( window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate );
}

namespace
{
/// the view under the pointer, else the one with the focus, else the first one shown
void maximizeView( bool inViews ){
	g_maximizedInViews = inViews;
	for ( const auto wanted : { &ImGuiViewWindow::m_hovered, &ImGuiViewWindow::m_focused } )
		for ( int i = 0; i < c_viewCount && g_maximized == nullptr; ++i )
			if ( View_shown( i ) && c_views[i]->*wanted )
				g_maximized = c_views[i];
	for ( int i = 0; i < c_viewCount && g_maximized == nullptr; ++i )
		if ( View_shown( i ) )
			g_maximized = c_views[i];
	if ( g_maximized != nullptr )
		g_maximized->setFocus();
}

/// shows the maximized view in its place again; maximized the other way, it changes to \p inViews
void toggleMaximized( bool inViews ){
	g_maximized->setFocus();
	if ( g_maximizedInViews == inViews )
		g_maximized = nullptr;
	g_maximizedInViews = inViews;
}

void maximizeViewInViews(){
	TextureWindow_setMaximized( false );
	if ( g_maximized != nullptr )
		toggleMaximized( true );
	else
		maximizeView( true );
	UI_requestFrame();
}
}

bool Maximize_nextView(){
	// in the split layout the 2D views keep their types, Next centers them all
	if ( g_maximized == nullptr || g_maximized == &g_camWindow || g_pParentWnd->CurrentStyle() != MainFrame::eSplit )
		return false;
	const int current = std::ranges::find( c_views, g_maximized ) - c_views;
	for ( int i = 1; i < c_viewCount - 1; ++i ) {
		const int next = 1 + ( current - 1 + i ) % ( c_viewCount - 1 );
		if ( View_shown( next ) ) {
			g_maximized = c_views[next];
			g_maximized->setFocus();
			UI_requestFrame();
			return true;
		}
	}
	return false;
}

void Maximize_View(){
	if ( g_maximized != nullptr ) {
		toggleMaximized( false );
	}
	else if ( TextureWindow_maximized() || TextureWindow_hovered() ) {
		TextureWindow_setMaximized( !TextureWindow_maximized() );
	}
	else {
		maximizeView( false );
	}
	UI_requestFrame();
}

void MainWindow_focusLost(){
	Shortcuts_releaseAll();
	for ( ImGuiViewWindow* view : c_views )
		view->focusLost();
	TextureWindow_focusLost();
	ModelWindow_focusLost();
}

// ---- wait window ---------------------------------------------------------------------------------------

// Shown during long operations (ScopeDisableScreenUpdates: loading and saving maps, models...). The operation
// runs outside the frame loop, so showing or changing the window draws a frame there, without mouse and
// keyboard input (Qt: an application modal window, painted by processing the events). The views are not
// rendered meanwhile (ScreenUpdates_Enabled), as in Qt.
namespace
{
bool g_waiting = false;
CopiedString g_waitTitle;
CopiedString g_waitText;

void waitFrames( int count ){
	if ( UI_window() == nullptr || UI_inFrame() ) // inside a frame: no window until the next one
		return;
	ImGuiIO& io = ImGui::GetIO();
	const ImGuiConfigFlags flags = io.ConfigFlags;
	io.ConfigFlags |= ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoKeyboard;
	for ( int i = 0; i < count; ++i )
		UI_frame();
	io.ConfigFlags = flags;
}

void Wait_draw(){
	const ImGuiStyle& style = ImGui::GetStyle();
	const float padding = ImGui::GetFontSize() * 1.5f;
	const ImVec2 text = ImGui::CalcTextSize( g_waitText.c_str() );
	const ImVec2 size( std::max( text.x, ImGui::GetFontSize() * 15 ) + padding * 2,
	                   text.y + ImGui::GetFrameHeight() + style.WindowPadding.y * 2 + padding );
	ImGui::SetNextWindowPos( ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2( 0.5f, 0.5f ) );
	ImGui::SetNextWindowSize( size );
	ImGui::SetNextWindowViewport( ImGui::GetMainViewport()->ID );
	const ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove
	                             | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoScrollbar
	                             | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
	if ( ImGui::Begin( StringStream( g_waitTitle, "###wait" ), nullptr, flags ) ) {
		ImGui::BringWindowToDisplayFront( ImGui::GetCurrentWindow() );
		ImGui::SetCursorPos( ImVec2( padding, ImGui::GetCursorPosY() + padding / 2 ) );
		ImGui::TextUnformatted( g_waitText.c_str() );
	}
	ImGui::End();
}
} // namespace

void WaitWindow_show( const char* title, const char* message ){
	g_waiting = true;
	g_waitTitle = title;
	g_waitText = message;
	Shortcuts_releaseAll(); // no key input while waiting: held keys are seen released afterwards
	waitFrames( 2 ); // a new window is laid out in its first frame
}

void WaitWindow_update( const char* title, const char* message ){
	if ( title != nullptr )
		g_waitTitle = title;
	g_waitText = message;
	waitFrames( 1 );
}

void WaitWindow_hide(){
	g_waiting = false;
	UI_requestFrame();
}

void MainWindow_draw(){
	if ( !g_waiting )
		Shortcuts_frame();
	MainMenu_draw();
	if ( g_pParentWnd != nullptr ) { // else a question at the start, as after a failed one: the icons need the OpenGL module
		Toolbar_draw();
		StatusBar_draw();
		FilterToolbar_draw();
	}

	const ImGuiID dockspace = g_dockspace = ImGui::DockSpaceOverViewport( 0, ImGui::GetMainViewport() );
	static bool s_layoutChecked = false;
	if ( !s_layoutChecked && g_pParentWnd != nullptr ) {
		s_layoutChecked = true;
		// imgui.ini has no windows (the first start): the chosen layout. The dock space may hold one window or
		// none later too, with the others detached.
		if ( ImGui::FindWindowSettingsByID( ImHashStr( "Console" ) ) == nullptr )
			g_layoutPending = g_viewLayout;
	}
	// not in the first frames: the work area leaves out the menu and tool bars from the next frame on
	if ( g_layoutPending >= 0 && g_pParentWnd != nullptr && ImGui::GetFrameCount() > 2 )
		ViewLayout_apply( dockspace, std::exchange( g_layoutPending, -1 ) );

	if ( g_pParentWnd != nullptr ) {
		// the selection code keeps the modifiers held (g_modifiers): tell it before the views' mouse events
		static ModifierFlags s_modifiers = c_modifierNone;
		if ( const ModifierFlags modifiers = currentModifiers(); modifiers != s_modifiers ) {
			s_modifiers = modifiers;
			UI_postCall( [modifiers](){ GlobalWindowObservers_updateModifiers( modifiers ); } );
		}
		for ( int i = 0; i < c_viewCount; ++i ) {
			if ( !View_shown( i ) )
				continue;
			bool open = true;
			c_views[i]->draw( &open );
			if ( !open )
				UI_postCall( [i](){ View_setShown( i, false ); } );
		}
		TextureWindow_draw();
		ModelWindow_draw();
		EntityInspector_draw();
		EntityList_draw();
		ProblemList_draw();
		Search_draw();
		EntityBrowser_draw();
		Shapes_draw();
		Sweep_draw();
		Sculpt_draw();
		UVEditor_draw();
		FeedbackWindow_draw();
		SurfaceInspector_draw();
		LayersWindow_draw();
		TextureReplace_draw();
		ToolDialogs_draw();
		ShaderEditor_draw();
		PluginWindows_draw();
		EntityMenu_draw();
		Grouping_draw();
		CommandPalette_draw();
	}
	Console_draw();

	Modal_draw();
	if ( g_waiting )
		Wait_draw();
}
