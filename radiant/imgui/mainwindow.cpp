/*
   The ImGui editor's main window: MainFrame (the views and their windows), the dock space, the status bar,
   the console and the modal message boxes the core asks for.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "viewwindow.h"

#include "mainframe.h"
#include "camwindow.h"
#include "xywindow.h"
#include "grid.h"
#include "map.h"
#include "ientity.h"
#include "texturebrowser.h"
#include "texwindow.h"
#include "console.h"
#include "uidialogs.h"
#include "watchbsp.h"
#include "mainloop.h"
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
		glfwFocusWindow( UI_window() );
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
		m_frozenThisFrame = true;
		glfwSetInputMode( UI_window(), GLFW_CURSOR, GLFW_CURSOR_DISABLED );
		if ( glfwRawMouseMotionSupported() )
			glfwSetInputMode( UI_window(), GLFW_RAW_MOUSE_MOTION, GLFW_TRUE );
	}
}

void ImGuiViewWindow::unfreezePointer( bool centerize ){
	m_motionDelta = nullptr;
	m_focusOut = nullptr;
	if ( m_frozen ) {
		m_frozen = false;
		if ( glfwRawMouseMotionSupported() )
			glfwSetInputMode( UI_window(), GLFW_RAW_MOUSE_MOTION, GLFW_FALSE );
		glfwSetInputMode( UI_window(), GLFW_CURSOR, GLFW_CURSOR_NORMAL ); // GLFW puts the pointer back where it was
		if ( centerize )
			glfwSetCursorPos( UI_window(), m_screenX + m_width / m_scale / 2, m_screenY + m_height / m_scale / 2 );
	}
}

void ImGuiViewWindow::setTitle( const char* title ){
	m_title = title;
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
}

void ImGuiViewWindow::draw(){
	const bool maximized = g_maximized == this;
	if ( !maximized )
		applyFocusRequest();
	ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( 0, 0 ) );
	const bool visible = ImGui::Begin( StringStream( m_title, "###", m_name ), nullptr,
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
		ImGui::SetNextWindowPos( viewport->WorkPos );
		ImGui::SetNextWindowSize( viewport->WorkSize );
		ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( 0, 0 ) );
		ImGui::PushStyleVar( ImGuiStyleVar_WindowBorderSize, 0 );
		ImGui::Begin( StringStream( "###maximized ", m_name ), nullptr,
		              ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings
		            | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNavInputs );
		ImGui::PopStyleVar( 2 );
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
		UI_postCall( m_view.focusIn );
	m_focused = focused;
}

void ImGuiViewWindow::drawView( float sizeX, float sizeY ){
	{
		const ImVec2 size( sizeX, sizeY );
		const ImVec2 pos = ImGui::GetCursorScreenPos();
		m_scale = ImGui::GetIO().DisplayFramebufferScale.x;
		m_screenX = pos.x;
		m_screenY = pos.y;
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

		// the input area: an active item, so dragging in the view does not move the window
		ImGui::InvisibleButton( "##view", ImVec2( std::max( size.x, 1.f ), std::max( size.y, 1.f ) ),
		                        ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle );
		const bool hovered = ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenBlockedByActiveItem );
		m_hovered = hovered;
		if ( hovered && m_clipperCursor && !m_frozen )
			ImGui::SetMouseCursor( ImGuiMouseCursor_Hand );
		ImGui::GetWindowDrawList()->AddImage( ImTextureRef( ImTextureID( m_fbo.texture() ) ), pos, ImVec2( pos.x + size.x, pos.y + size.y ),
		                                      ImVec2( 0, 1 ), ImVec2( 1, 0 ) ); // GL textures are bottom up

		const ImGuiIO& io = ImGui::GetIO();
		ViewMouseEvent event;
		event.x = ( io.MousePos.x - pos.x ) * m_scale;
		event.y = ( io.MousePos.y - pos.y ) * m_scale;
		event.modifiers = currentModifiers();

		if ( m_frozen ) {
			// pointer hidden and unbounded: report motion as deltas in logical pixels
			const int dx = int( io.MouseDelta.x ), dy = int( io.MouseDelta.y );
			if ( !m_frozenThisFrame && ( dx != 0 || dy != 0 ) && m_motionDelta ) {
				event.x = m_width / 2.f;
				event.y = m_height / 2.f;
				event.buttons = heldViewButtons();
				auto motionDelta = m_motionDelta;
				UI_postCall( [motionDelta, dx, dy, event](){ motionDelta( dx, dy, event ); } );
			}
			m_frozenThisFrame = false;
		}
		else if ( m_view.mouseMotion && ( hovered || m_buttonsCaptured != 0 ) && ( io.MouseDelta.x != 0 || io.MouseDelta.y != 0 ) && io.MousePos.x != -FLT_MAX ) {
			event.buttons = heldViewButtons();
			UI_postCall( [f = m_view.mouseMotion, event](){ f( event ); } );
		}

		for ( const MouseButtonMap& b : c_mouseButtons ) {
			if ( hovered && ImGui::IsMouseClicked( b.imgui ) ) {
				m_buttonsCaptured |= b.view;
				ViewMouseEvent press = event;
				press.button = b.id;
				press.buttons = heldViewButtons();
				if ( m_view.doubleClick && ImGui::IsMouseDoubleClicked( b.imgui ) )
					UI_postCall( [f = m_view.doubleClick, press](){ f( press ); } );
				else if ( m_view.mousePress )
					UI_postCall( [f = m_view.mousePress, press](){ f( press ); } );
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
					UI_postCall( [f = m_view.mouseRelease, release](){ f( release ); } );
			}
		}

		if ( m_view.wheel && hovered && ( io.MouseWheel != 0 || io.MouseWheelH != 0 ) ) {
			ViewWheelEvent wheel;
			wheel.x = event.x;
			wheel.y = event.y;
			wheel.angleDeltaX = int( io.MouseWheelH * 120 );
			wheel.angleDeltaY = int( io.MouseWheel * 120 );
			wheel.modifiers = event.modifiers;
			UI_postCall( [f = m_view.wheel, wheel](){ f( wheel ); } );
		}
	}
}

static ImGuiViewWindow g_camWindow( "Camera" );
static ImGuiViewWindow g_xyWindow( "2D View" );

void ClipperViews_setCursor( bool isClipper ){
	g_camWindow.m_clipperCursor = g_xyWindow.m_clipperCursor = isClipper;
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
		v.drawScene = [&cam](){ CamWnd_drawScene( cam ); };
		v.drawOverlay = [&cam](){ CamWnd_drawOverlay( cam ); };
		v.mousePress = [&cam]( const ViewMouseEvent& e ){ CamWnd_onMousePress( cam, e ); };
		v.mouseMotion = [&cam]( const ViewMouseEvent& e ){ CamWnd_onMouseMotion( cam, e ); };
		v.mouseRelease = [&cam]( const ViewMouseEvent& e ){ CamWnd_onMouseRelease( cam, e ); };
		v.wheel = [&cam]( const ViewWheelEvent& e ){ CamWnd_onWheel( cam, e ); };
	}

	m_pXYWnd = new XYWnd();
	XYWnd_setWindow( *m_pXYWnd, &g_xyWindow );
	m_pXYWnd->SetViewType( XY );
	{
		XYWnd& xy = *m_pXYWnd;
		ViewCallbacks& v = g_xyWindow.m_view;
		v.sizeChanged = [&xy]( int w, int h ){ XYWnd_onSizeChanged( xy, w, h ); };
		v.msaa = XYWnd_getMSAA;
		v.hasDepth = false;
		v.drawScene = [&xy](){ XYWnd_drawScene( xy ); };
		v.drawOverlay = [&xy](){ xy.overlayDraw(); };
		v.mousePress = [&xy]( const ViewMouseEvent& e ){ XYWnd_onMousePress( xy, e ); };
		v.mouseMotion = [&xy]( const ViewMouseEvent& e ){ XYWnd_onMouseMotion( xy, e ); };
		v.mouseRelease = [&xy]( const ViewMouseEvent& e ){ XYWnd_onMouseRelease( xy, e ); };
		v.wheel = [&xy]( const ViewWheelEvent& e ){ XYWnd_onWheel( xy, e ); };
		v.focusIn = [&xy](){ XYWnd_onFocusIn( xy ); };
	}

	SetActiveXY( m_pXYWnd );

	TextureWindow_construct();
	ModelWindow_construct();

	AddGridChangeCallback( SetGridStatusCaller( *this ) );
	AddGridChangeCallback( FreeCaller<void(), XY_UpdateAllWindows>() );

	MainMenu_create();
	Toolbar_create();

	AutoSaveTimer_enable( true );
}

MainFrame::~MainFrame(){
	AutoSaveTimer_enable( false );
	Shortcuts_releaseAll();

	TextureWindow_destroy();
	ModelWindow_destroy();
	Toolbar_destroy();
	for ( ImGuiViewWindow* window : { &g_camWindow, &g_xyWindow } ) {
		window->unfreezePointer( false );
		window->m_fbo.release();
		window->m_view = ViewCallbacks();
	}
	delete std::exchange( m_pXYWnd, nullptr );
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
		if ( ImGui::BeginPopupContextWindow() ) { // as Qt's: the text menu with Copy All and Clear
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
		const bool atBottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY();
		// selecting lines: click, Shift+click, drag
		{
			const ImGuiIO& io = ImGui::GetIO();
			const float step = ImGui::GetTextLineHeightWithSpacing();
			const float top = ImGui::GetWindowPos().y + ImGui::GetCursorStartPos().y - ImGui::GetScrollY();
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
	else if ( ImGui::BeginPopupModal( id, nullptr, ImGuiWindowFlags_AlwaysAutoResize ) ) {
		ImGui::PushTextWrapPos( ImGui::GetFontSize() * 40.f );
		ImGui::TextUnformatted( modal.text.c_str() );
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		for ( std::size_t i = 0; i < modal.buttons.size(); ++i ) {
			if ( i != 0 )
				ImGui::SameLine();
			if ( i == 0 && ImGui::IsWindowAppearing() )
				ImGui::SetKeyboardFocusHere();
			if ( ImGui::Button( modal.buttons[i].label, ImVec2( ImGui::GetFontSize() * 6.f, 0 ) ) ) {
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
	Modal modal{ title, text, {}, 0 };
	if ( buttons & eIDOK )     modal.buttons.push_back( { "OK", eIDOK } );
	if ( buttons & eIDYES )    modal.buttons.push_back( { "Yes", eIDYES } );
	if ( buttons & eIDNO )     modal.buttons.push_back( { "No", eIDNO } );
	if ( buttons & eIDCANCEL ) modal.buttons.push_back( { "Cancel", eIDCANCEL } );
	modal.cancelValue = ( buttons & eIDCANCEL ) ? eIDCANCEL : ( buttons & eIDNO ) ? eIDNO : eIDOK;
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
			const float gridWidth = ImGui::CalcTextSize( g_statusText[c_status_grid].c_str() ).x;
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
			if ( const BuildStatus build = BuildMonitor_status(); build.running ) {
				BuildProgress_draw( build, x, y, stretch );
				x += stretch + gap;
			}
			else {
				field( c_status_command, stretch );
			}
			field( c_status_position, stretch );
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

void Maximize_View(){
	if ( g_maximized != nullptr ) {
		g_maximized->setFocus();
		g_maximized = nullptr;
	}
	else if ( TextureWindow_maximized() || TextureWindow_hovered() ) {
		TextureWindow_setMaximized( !TextureWindow_maximized() );
	}
	else { // the view under the pointer, else the one with the focus, else the camera
		g_maximized = g_xyWindow.m_hovered || ( !g_camWindow.m_hovered && g_xyWindow.m_focused ) ? &g_xyWindow : &g_camWindow;
		g_maximized->setFocus();
	}
	UI_requestFrame();
}

void MainWindow_focusLost(){
	Shortcuts_releaseAll();
	g_camWindow.focusLost();
	g_xyWindow.focusLost();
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
	Toolbar_draw();
	StatusBar_draw();
	FilterToolbar_draw();

	const ImGuiID dockspace = ImGui::DockSpaceOverViewport( 0, ImGui::GetMainViewport() );
	static bool s_layoutChecked = false;
	if ( !s_layoutChecked ) {
		s_layoutChecked = true;
		// default layout when imgui.ini has none: views on the left, console at the bottom right
		if ( ImGui::DockBuilderGetNode( dockspace ) == nullptr || ImGui::DockBuilderGetNode( dockspace )->IsLeafNode() ) {
			ImGui::DockBuilderRemoveNode( dockspace );
			ImGui::DockBuilderAddNode( dockspace, ImGuiDockNodeFlags_DockSpace );
			ImGui::DockBuilderSetNodeSize( dockspace, ImGui::GetMainViewport()->WorkSize );
			ImGuiID left, right;
			ImGui::DockBuilderSplitNode( dockspace, ImGuiDir_Left, 0.6f, &left, &right );
			ImGuiID leftTop, leftBottom;
			ImGui::DockBuilderSplitNode( left, ImGuiDir_Up, 0.5f, &leftTop, &leftBottom );
			ImGui::DockBuilderDockWindow( "###Camera", leftTop );
			ImGui::DockBuilderDockWindow( "###2D View", leftBottom );
			ImGuiID rightTop, rightBottom;
			ImGui::DockBuilderSplitNode( right, ImGuiDir_Up, 0.7f, &rightTop, &rightBottom );
			ImGui::DockBuilderDockWindow( "###Textures", rightTop );
			ImGui::DockBuilderDockWindow( "Entity Inspector", rightTop );
			ImGui::DockBuilderDockWindow( "Console", rightBottom );
			ImGui::DockBuilderFinish( dockspace );
		}
	}

	if ( g_pParentWnd != nullptr ) {
		g_camWindow.draw();
		g_xyWindow.draw();
		TextureWindow_draw();
		ModelWindow_draw();
		EntityInspector_draw();
		EntityList_draw();
		FeedbackWindow_draw();
		SurfaceInspector_draw();
		LayersWindow_draw();
		ToolDialogs_draw();
		ShaderEditor_draw();
		PluginWindows_draw();
		EntityMenu_draw();
	}
	Console_draw();

	Modal_draw();
	if ( g_waiting )
		Wait_draw();
}
