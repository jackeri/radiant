/*
   ImGui windows outside the main window (ImGui's multi-viewports): a window dragged out of the main window,
   or reaching over its edge, gets a system window of its own, made and destroyed by ImGui's GLFW backend.
   All of them share the main window's OpenGL objects; the editor draws its views in the main window's
   context, which is current outside Viewports_render().

   Added here to what the backend does:
   - events of these windows draw frames, and the editor has the focus while any of its windows has it;
   - they stay in front of the main window (dialogs in front of panels, menus in front of both), but not
     in front of other applications;
   - the pointer over a window without the keyboard focus is followed (macOS sends such a window no motion).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "objcruntime.h"

#include "mainframe.h"
#include "mainmenu.h"
#include "preferencesystem.h"
#include "stringio.h"
#include "toggleitem.h"
#include "commands.h"

#ifdef _WIN32
#include <windows.h>
#endif
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_glfw.h"

#include <algorithm>
#include <map>
#include <utility>

namespace
{
/// preference ImGuiDetachedWindows. Off on Linux: Wayland does not let windows place themselves.
#if defined( __APPLE__ ) || defined( _WIN32 )
bool g_enabled = true;
#else
bool g_enabled = false;
#endif

void exportEnabled( const BoolImportCallback& importer ){
	importer( g_enabled );
}
ToggleItem g_enabledItem{ FreeCaller<void(const BoolImportCallback&), exportEnabled>() };

int g_pullInFrames = 0; ///< frames left in which windows are moved into the main window

void toggleEnabled(){
	g_enabled = !g_enabled; // off: ImGui draws the windows in the main window from the next frame on
	g_pullInFrames = g_enabled ? 0 : 3;
	g_enabledItem.update();
	UI_requestFrame();
}

/// moves the floating windows that reach over the main window's edge into it: their title bars may be out of reach
void pullWindowsIn(){
	const ImGuiViewport* viewport = ImGui::GetMainViewport();
	for ( ImGuiWindow* window : ImGui::GetCurrentContext()->Windows ) {
		if ( !window->Active || window->DockIsActive || window->RootWindow != window
		  || ( window->Flags & ( ImGuiWindowFlags_Popup | ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_NoMove ) ) )
			continue;
		const ImVec2 pos( std::max( viewport->WorkPos.x, std::min( window->Pos.x, viewport->WorkPos.x + viewport->WorkSize.x - window->Size.x ) ),
		                  std::max( viewport->WorkPos.y, std::min( window->Pos.y, viewport->WorkPos.y + viewport->WorkSize.y - window->Size.y ) ) );
		ImGui::SetWindowPos( window, pos );
	}
}

void ( *g_backendCreateWindow )( ImGuiViewport* ) = nullptr;
void ( *g_backendDestroyWindow )( ImGuiViewport* ) = nullptr;
/// the backend's callbacks, called by ours
std::map<GLFWwindow*, GLFWwindowposfun> g_backendPos;
std::map<GLFWwindow*, GLFWwindowsizefun> g_backendSize;

GLFWwindow* g_capturing = nullptr; ///< the window the pointer is locked to
ImGuiID g_capturingViewport = 0;
ImVec2 g_capturedAt;               ///< where the pointer was locked, for ImGui
double g_capturedX, g_capturedY;   ///< GLFW's last position of the locked pointer
double g_motionX, g_motionY;       ///< its motion not yet taken (Viewports_capturedMotion)
GLFWcursorposfun g_backendCursorPos = nullptr;     ///< the window's callbacks while the pointer is not locked
GLFWcursorenterfun g_backendCursorEnter = nullptr;
bool g_focused = true;             ///< one of the windows has the focus

GLFWwindow* platformWindow( const ImGuiViewport* viewport ){
	return viewport == nullptr ? nullptr : static_cast<GLFWwindow*>( viewport->PlatformHandle );
}

bool anyWindowFocused(){
	for ( const ImGuiViewport* viewport : ImGui::GetPlatformIO().Viewports )
		if ( GLFWwindow* window = platformWindow( viewport ) )
			if ( glfwGetWindowAttrib( window, GLFW_FOCUSED ) )
				return true;
	return false;
}

#ifdef __APPLE__
/// in front of the main window while the editor has the focus, else just above it among the other applications
void placeInFront( const ImGuiViewport* viewport, bool focused ){
	const id window = static_cast<id>( viewport->PlatformHandleRaw );
	const id mainWindow = static_cast<id>( ImGui::GetMainViewport()->PlatformHandleRaw );
	if ( window == nullptr || mainWindow == nullptr )
		return;
	const long mainLevel = send<long>( mainWindow, "level" ); // above the menu bar's when fullscreen
	if ( !focused ) {
		send<void>( window, "setLevel:", mainLevel );
		if ( send<signed char>( window, "isVisible" ) && send<signed char>( mainWindow, "isVisible" ) )
			send<void>( window, "orderWindow:relativeTo:", 1L /* NSWindowAbove */, send<long>( mainWindow, "windowNumber" ) );
		return;
	}
	const ImGuiWindow* imgui = static_cast<const ImGuiViewportP*>( viewport )->Window;
	const ImGuiWindowFlags flags = imgui != nullptr ? imgui->Flags : 0;
	const int order = ( flags & ImGuiWindowFlags_Modal ) ? 2
	                : ( flags & ( ImGuiWindowFlags_Popup | ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_ChildMenu | ImGuiWindowFlags_NoFocusOnAppearing ) ) ? 3
	                : 1;
	send<void>( window, "setLevel:", mainLevel + order );
}
#endif

void createWindow( ImGuiViewport* viewport ){
	g_backendCreateWindow( viewport );
	GLFWwindow* window = platformWindow( viewport );
	if ( window == nullptr )
		return;
	glfwSetWindowRefreshCallback( window, []( GLFWwindow* ){ UI_requestFrame(); } );
	g_backendPos[window] = glfwSetWindowPosCallback( window, []( GLFWwindow* window, int x, int y ){
		g_backendPos[window]( window, x, y );
		UI_requestFrame();
	} );
	g_backendSize[window] = glfwSetWindowSizeCallback( window, []( GLFWwindow* window, int width, int height ){
		g_backendSize[window]( window, width, height );
		UI_requestFrame();
	} );
	OpenFiles_installDrop( window );
#ifdef __APPLE__
	// these windows have no close button: this is Quit, which asks every window; the main window answers
	glfwSetWindowCloseCallback( window, []( GLFWwindow* window ){ glfwSetWindowShouldClose( window, GLFW_FALSE ); } );
	// may be shown with a fullscreen main window
	send<void>( static_cast<id>( viewport->PlatformHandleRaw ), "setCollectionBehavior:", 1UL << 8 /* NSWindowCollectionBehaviorFullScreenAuxiliary */ );
	placeInFront( viewport, g_focused );
#elif defined( _WIN32 )
	// owned by the main window: Windows keeps it in front
	::SetWindowLongPtr( static_cast<HWND>( viewport->PlatformHandleRaw ), GWLP_HWNDPARENT,
	                    reinterpret_cast<LONG_PTR>( ImGui::GetMainViewport()->PlatformHandleRaw ) );
#endif
}

void destroyWindow( ImGuiViewport* viewport ){
	GLFWwindow* window = platformWindow( viewport );
	const bool owned = window != nullptr && window != UI_window();
	bool focused = false;
	if ( owned ) {
		focused = glfwGetWindowAttrib( window, GLFW_FOCUSED );
		if ( window == g_capturing )
			Viewports_releasePointer();
		g_backendPos.erase( window );
		g_backendSize.erase( window );
	}
	g_backendDestroyWindow( viewport );
	if ( focused ) // else no window may have it, and the shortcuts would stop
		glfwFocusWindow( UI_window() );
}

} // namespace

void Viewports_install(){
	ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
	if ( !( ImGui::GetIO().BackendFlags & ImGuiBackendFlags_PlatformHasViewports ) ) // Wayland
		return;
	ImGui::GetIO().ConfigViewportsNoTaskBarIcon = true;
	ImGui_ImplGlfw_SetCallbacksChainForAllWindows( true ); // main.cpp's callbacks: something happened, focus
	g_backendCreateWindow = platform.Platform_CreateWindow;
	g_backendDestroyWindow = platform.Platform_DestroyWindow;
	platform.Platform_CreateWindow = createWindow;
	platform.Platform_DestroyWindow = destroyWindow;
	// fullscreen: the main window stays when another window of the editor gets the focus
	glfwSetWindowAttrib( UI_window(), GLFW_AUTO_ICONIFY, GLFW_FALSE );
}

void Viewports_construct(){
	GlobalPreferenceSystem().registerPreference( "ImGuiDetachedWindows", BoolImportStringCaller( g_enabled ), BoolExportStringCaller( g_enabled ) );
	GlobalToggles_insert( "DetachedWindows", makeCallbackF( toggleEnabled ), ToggleItem::AddCallbackCaller( g_enabledItem ) );
}

void Viewports_newFrame(){
	ImGuiIO& io = ImGui::GetIO();
	if ( g_enabled && g_backendCreateWindow != nullptr )
		io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
	else
		io.ConfigFlags &= ~ImGuiConfigFlags_ViewportsEnable;
}

void Viewports_render(){
	ImGui::UpdatePlatformWindows();
	if ( ImGui::GetPlatformIO().Viewports.Size > 1 )
		ImGui::RenderPlatformWindowsDefault();
	if ( glfwGetCurrentContext() != UI_window() ) // making a window changes it too
		glfwMakeContextCurrent( UI_window() );
	if ( g_pullInFrames > 0 ) {
		--g_pullInFrames;
		pullWindowsIn();
		UI_requestFrame();
	}
}

bool Viewports_detached(){
	const ImVector<ImGuiViewport*>& viewports = ImGui::GetPlatformIO().Viewports;
	for ( int i = 1; i < viewports.Size; ++i )
		if ( viewports[i]->PlatformHandle != nullptr )
			return true;
	return false;
}

bool UI_focused(){
	return g_focused;
}

void Viewports_updateFocus(){
	const bool focused = anyWindowFocused();
	if ( focused == g_focused )
		return;
	g_focused = focused;
#ifdef __APPLE__
	const ImVector<ImGuiViewport*>& viewports = ImGui::GetPlatformIO().Viewports;
	for ( int i = 1; i < viewports.Size; ++i )
		if ( viewports[i]->PlatformHandle != nullptr )
			placeInFront( viewports[i], focused );
#endif
	if ( focused )
		Editor_activated();
	else
		MainWindow_focusLost();
}

bool Viewports_pointerMoved(){
	static double s_x, s_y;
	for ( const ImGuiViewport* viewport : ImGui::GetPlatformIO().Viewports ) {
		GLFWwindow* window = platformWindow( viewport );
		if ( window == nullptr || !glfwGetWindowAttrib( window, GLFW_HOVERED ) )
			continue;
		double x, y;
		int windowX, windowY;
		glfwGetCursorPos( window, &x, &y );
		glfwGetWindowPos( window, &windowX, &windowY );
		x += windowX;
		y += windowY;
		const bool moved = x != s_x || y != s_y;
		s_x = x;
		s_y = y;
		return moved;
	}
	return false;
}

bool Viewports_mouseButtonsDown(){
	for ( const ImGuiViewport* viewport : ImGui::GetPlatformIO().Viewports )
		if ( GLFWwindow* window = platformWindow( viewport ) )
			for ( int button = GLFW_MOUSE_BUTTON_1; button <= GLFW_MOUSE_BUTTON_LAST; ++button )
				if ( glfwGetMouseButton( window, button ) == GLFW_PRESS )
					return true;
	return false;
}

GLFWwindow* Viewports_window( unsigned id ){
	GLFWwindow* window = platformWindow( ImGui::FindViewportByID( id ) );
	return window != nullptr ? window : UI_window();
}

void Viewports_capturePointer( GLFWwindow* window, unsigned viewport ){
	if ( !glfwGetWindowAttrib( window, GLFW_FOCUSED ) ) // a right click does not focus; GLFW locks the focused window's only
		glfwFocusWindow( window );
	g_capturing = window;
	g_capturingViewport = viewport;
	g_capturedAt = ImGui::GetIO().MousePos;
	ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange; // the backend would show the pointer again
	glfwSetInputMode( window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN ); // first: GLFW moves the pointer to the window's middle
	glfwSetInputMode( window, GLFW_CURSOR, GLFW_CURSOR_DISABLED );
	if ( glfwRawMouseMotionSupported() )
		glfwSetInputMode( window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE );
	// GLFW's position is unbounded now: ImGui does not get it, else the clicks would go to what is there
	glfwGetCursorPos( window, &g_capturedX, &g_capturedY );
	g_motionX = g_motionY = 0;
	g_backendCursorPos = glfwSetCursorPosCallback( window, []( GLFWwindow*, double x, double y ){
		g_motionX += x - std::exchange( g_capturedX, x );
		g_motionY += y - std::exchange( g_capturedY, y );
		UI_requestFrame();
	} );
	g_backendCursorEnter = glfwSetCursorEnterCallback( window, []( GLFWwindow*, int ){} ); // GLFW moved the pointer, not the user
}

void Viewports_releasePointer(){
	GLFWwindow* window = std::exchange( g_capturing, nullptr );
	if ( window == nullptr )
		return;
	ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouseCursorChange;
	if ( glfwRawMouseMotionSupported() )
		glfwSetInputMode( window, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE );
	glfwSetInputMode( window, GLFW_CURSOR, GLFW_CURSOR_HIDDEN ); // GLFW puts the pointer back where it was, not seen
	glfwSetInputMode( window, GLFW_CURSOR, GLFW_CURSOR_NORMAL );
	glfwSetCursorPosCallback( window, g_backendCursorPos );
	glfwSetCursorEnterCallback( window, g_backendCursorEnter );
}

void Viewports_capturedMotion( int& x, int& y ){
	x = int( g_motionX ); // the fractions stay for the next time
	y = int( g_motionY );
	g_motionX -= x;
	g_motionY -= y;
}

void Viewports_platformFrame(){
	if ( g_capturing == nullptr )
		return;
	// The backend reports the window under the real pointer, which GLFW keeps in the middle of the capturing
	// window: another one can be in front there. It also asks GLFW for the position, the unbounded one, when no
	// window has told it that the pointer entered. These later events replace both before ImGui uses them.
	ImGui::GetIO().AddMousePosEvent( g_capturedAt.x, g_capturedAt.y );
	ImGui::GetIO().AddMouseViewportEvent( g_capturingViewport );
}
