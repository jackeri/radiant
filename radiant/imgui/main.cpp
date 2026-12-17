/*
   main() of the ImGui editor: a GLFW window with one OpenGL 2.1 context, Dear ImGui with docking, and the
   main loop. The loop sleeps until an event or the next MainLoopTimer is due, runs the due timers, then
   draws frames while something changes. The editor startup itself is in startup.cpp.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "startup.h"
#include "mainframe.h"
#include "igl.h"
#include "mainloop.h"
#include "stream/stringstream.h"
#include "os/file.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl2.h"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <utility>

namespace
{
GLFWwindow* g_window = nullptr;
GLFunctions g_glFunctions; ///< loaded once the context exists; the core uses them after Startup_core()
int g_framesToDraw = 2; ///< ImGui needs a few frames to settle after a change (layout, hover...)
std::vector<std::function<void()>> g_postedCalls;
ImFont* g_monospaceFont = nullptr;
CopiedString g_iniPath;
volatile std::sig_atomic_t g_terminate = 0; ///< SIGTERM: quit as if the window was closed, without asking

void onTerminateSignal( int ){
	g_terminate = 1;
}

void onEvent(){
	g_framesToDraw = std::max( g_framesToDraw, 3 );
}

// Installed before the ImGui backend, which chains to them: they only note that something happened.
void cb_windowRefresh( GLFWwindow* ){ onEvent(); }
void cb_windowSize( GLFWwindow*, int, int ){ onEvent(); }
void cb_windowFocus( GLFWwindow*, int ){ onEvent(); } // Viewports_updateFocus: it may go to another window of the editor
void cb_cursorPos( GLFWwindow*, double, double ){ onEvent(); }
void cb_cursorEnter( GLFWwindow*, int ){ onEvent(); }
void cb_mouseButton( GLFWwindow*, int, int, int ){ onEvent(); }
void cb_scroll( GLFWwindow*, double, double ){ onEvent(); }
void cb_key( GLFWwindow*, int, int, int, int ){ onEvent(); }
void cb_char( GLFWwindow*, unsigned int ){ onEvent(); }

void cb_windowClose( GLFWwindow* window ){
	// the editor decides: it asks to save the map, then calls MainFrame_quit()
	glfwSetWindowShouldClose( window, GLFW_FALSE );
	UI_postCall( Exit );
}

void glfwError( int code, const char* description ){
	fprintf( stderr, "GLFW error %d: %s\n", code, description );
}

bool g_wakeUpPosted = false; ///< since the events were handled last

/// One is enough: each changed object asks for a frame, and thousands of events take seconds (macOS).
void wakeUp(){
	if ( !std::exchange( g_wakeUpPosted, true ) )
		glfwPostEmptyEvent();
}

/// MainLoopTimer wakeup: the loop computes its wait from the timers, so only interrupt the wait
void mainLoopWakeup( int delayMsec ){
	wakeUp();
}

void runPostedCalls(){
	while ( !g_postedCalls.empty() ) {
		auto calls = std::move( g_postedCalls );
		g_postedCalls.clear();
		for ( auto& call : calls )
			call();
	}
}

bool createWindow(){
	glfwSetErrorCallback( glfwError );
	OpenFiles_install(); // before glfwInit, where a map that launched the editor arrives (macOS)
#ifdef GLFW_COCOA_CHDIR_RESOURCES
	glfwInitHint( GLFW_COCOA_CHDIR_RESOURCES, GLFW_FALSE ); // in the bundle: keep the working folder (relative map paths)
#endif
	if ( !glfwInit() ) {
		return false;
	}
	// no version hints: a legacy (compatibility) context, the renderer uses fixed-function OpenGL
	glfwWindowHint( GLFW_DEPTH_BITS, 24 );
#ifdef GLFW_X11_CLASS_NAME // Linux taskbars name and group windows by these
	glfwWindowHintString( GLFW_X11_CLASS_NAME, UI_appName ); // WM_CLASS: the class, then the instance
	glfwWindowHintString( GLFW_X11_INSTANCE_NAME, "radiant" );
#endif
#ifdef GLFW_WAYLAND_APP_ID
	glfwWindowHintString( GLFW_WAYLAND_APP_ID, "radiant" );
#endif
	g_window = glfwCreateWindow( 1600, 1000, UI_appName, nullptr, nullptr );
	if ( g_window == nullptr ) {
		glfwTerminate();
		return false;
	}
	glfwMakeContextCurrent( g_window );
	glfwSwapInterval( 1 );
	AppIcon_set( g_window );
	OpenFiles_installDrop( g_window );

	const int missing = g_glFunctions.load(
		[]( const char* name ) -> void* {
			return reinterpret_cast<void*>( glfwGetProcAddress( name ) );
		},
		[]( const char* name ){
			fprintf( stderr, "OpenGL function not found: %s\n", name );
		} );
	if ( missing != 0 ) {
		fprintf( stderr, "failed to load %d OpenGL functions\n", missing );
	}

	glfwSetWindowRefreshCallback( g_window, cb_windowRefresh );
	glfwSetWindowSizeCallback( g_window, cb_windowSize );
	glfwSetWindowFocusCallback( g_window, cb_windowFocus );
	glfwSetCursorPosCallback( g_window, cb_cursorPos );
	glfwSetCursorEnterCallback( g_window, cb_cursorEnter );
	glfwSetMouseButtonCallback( g_window, cb_mouseButton );
	glfwSetScrollCallback( g_window, cb_scroll );
	glfwSetKeyCallback( g_window, cb_key );
	glfwSetCharCallback( g_window, cb_char );
	glfwSetWindowCloseCallback( g_window, cb_windowClose );

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	// no window switcher of ImGui's on Ctrl+Tab: it is a shortcut of the editor (NextView)
	ImGui::GetCurrentContext()->ConfigNavWindowingKeyNext = ImGui::GetCurrentContext()->ConfigNavWindowingKeyPrev = ImGuiKey_None;
	g_iniPath = StringStream( SettingsPath_get(), "imgui.ini" );
	io.IniFilename = g_iniPath.c_str();

	Theme_apply();
	if ( const auto font = StringStream( AppPath_get(), "bitmaps/MyriadPro-Regular.ttf" ); file_exists( font ) ) {
		io.Fonts->AddFontFromFileTTF( font, UI_fontSize );
	}
	g_monospaceFont = io.Fonts->AddFontDefaultVector(); // after the main font: that one stays the default

	ImGui_ImplGlfw_InitForOpenGL( g_window, true ); // chains to the callbacks above
	ImGui_ImplOpenGL2_Init();
	Viewports_install();
	return true;
}

void destroyWindow(){
	ImGui_ImplOpenGL2_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
	glfwDestroyWindow( g_window );
	g_window = nullptr;
	glfwTerminate();
}

/// the core's GL setup, as the Qt editor does when its first GL widget is created
void glContextCreated(){
	GlobalOpenGL().funcs = &g_glFunctions;
	GlobalOpenGL().contextValid = true;
	{ // the views are drawn in framebuffer pixels: the font at the display's scale (updated in MainWindow_draw)
		int width, height, framebufferWidth, framebufferHeight;
		glfwGetWindowSize( g_window, &width, &height );
		glfwGetFramebufferSize( g_window, &framebufferWidth, &framebufferHeight );
		if ( width > 0 )
			OpenGLFont_setScale( float( framebufferWidth ) / width * UI_glFontScale );
	}
	GlobalGL_sharedContextCreated();
}

void glContextDestroyed(){
	GlobalGL_sharedContextDestroyed();
	GlobalOpenGL().funcs = nullptr;
	GlobalOpenGL().contextValid = false;
}

/// while windows are detached: how often the pointer is looked at (Viewports_pointerMoved)
constexpr int c_pointerCheckMsec = 16;

/// waits for events or the next timer, runs the due timers
void waitAndRunTimers(){
	constexpr int c_signalCheckMsec = 500; // the signal handler cannot wake the loop
	const int timerMsec = MainLoop_msecUntilNext();
	if ( g_framesToDraw > 0 || timerMsec == 0 ) {
		glfwPollEvents();
		g_wakeUpPosted = false;
	}
	else {
		const int checkMsec = Viewports_detached() && UI_focused() ? c_pointerCheckMsec : c_signalCheckMsec;
		glfwWaitEventsTimeout( ( timerMsec > 0 ? std::min( timerMsec, checkMsec ) : checkMsec ) / 1000.0 );
		g_wakeUpPosted = false;
	}
	if ( Viewports_detached() && Viewports_pointerMoved() )
		onEvent();
	Viewports_updateFocus();
	MainLoop_run();
	runPostedCalls();
	if ( g_terminate ) {
		globalOutputStream() << "Terminated: quitting without saving the map\n";
		glfwSetWindowShouldClose( g_window, GLFW_TRUE );
	}
}
} // namespace


ImFont* UI_monospaceFont(){
	return g_monospaceFont;
}

GLFWwindow* UI_window(){
	return g_window;
}

void UI_requestFrame(){
	onEvent();
	if ( g_window != nullptr )
		wakeUp();
}

bool UI_inFrame(){
	return ImGui::GetCurrentContext() != nullptr && ImGui::GetCurrentContext()->WithinFrameScope;
}

void UI_postCall( std::function<void()> call ){
	if ( UI_inFrame() ) {
		g_postedCalls.push_back( std::move( call ) );
		UI_requestFrame();
	}
	else {
		call();
	}
}

void UI_frame(){
	Viewports_newFrame();
	ImGui_ImplOpenGL2_NewFrame();
	ImGui_ImplGlfw_NewFrame();
	Viewports_platformFrame();
	ImGui::NewFrame();

	MainWindow_draw();

	ImGui::Render();

	int width, height;
	glfwGetFramebufferSize( g_window, &width, &height );
	g_glFunctions.glViewport( 0, 0, width, height );
	g_glFunctions.glClearColor( 0.1f, 0.1f, 0.1f, 1.f );
	g_glFunctions.glClear( GL_COLOR_BUFFER_BIT );
	ImGui_ImplOpenGL2_RenderDrawData( ImGui::GetDrawData() );
	glfwSwapBuffers( g_window );
	Viewports_render(); // after the swap: it flushes what the views drew, for the other windows' contexts
}

bool UI_runModal( const std::function<bool()>& done ){
	if ( g_window == nullptr || UI_inFrame() ) {
		return false;
	}
	while ( !done() ) {
		glfwWaitEventsTimeout( Viewports_detached() ? c_pointerCheckMsec / 1000.0 : 0.1 );
		g_wakeUpPosted = false;
		Viewports_updateFocus();
		UI_frame();
		runPostedCalls(); // a dialog's contents can open another dialog
		if ( g_terminate ) // the dialogs see the closed window and cancel
			glfwSetWindowShouldClose( g_window, GLFW_TRUE );
	}
	UI_requestFrame();
	return true;
}

void MainFrame_quit(){
	glfwSetWindowShouldClose( g_window, GLFW_TRUE );
	glfwPostEmptyEvent();
}

void process_gui(){
	// keeps the window responsive during long operations; no frame is drawn here, it may be inside one
	if ( g_window != nullptr ) {
		glfwPollEvents();
		g_wakeUpPosted = false;
	}
}


int main( int argc, char* argv[] ){
	if ( !Startup_begin( argc, argv ) ) {
		return EXIT_FAILURE;
	}

	if ( !createWindow() ) {
		fprintf( stderr, "could not create the main window\n" );
		return EXIT_FAILURE;
	}
	MainLoop_setWakeup( mainLoopWakeup );
	std::signal( SIGTERM, onTerminateSignal );

	Startup_core();

	g_pParentWnd = new MainFrame();
	glContextCreated();

	OpenFiles_takeStartupMap();
	Startup_openMap();

	while ( !glfwWindowShouldClose( g_window ) ) {
		waitAndRunTimers();
		OpenFiles_process(); // outside a frame: the save question is a dialog
		if ( g_framesToDraw > 0 ) {
			--g_framesToDraw;
			UI_frame();
		}
	}

	Shutdown_map();

	delete g_pParentWnd;
	g_pParentWnd = nullptr;
	glContextDestroyed();

	Shutdown_core();
	globalOutputStream() << "Shutdown complete\n";

	MainLoop_setWakeup( nullptr );
	destroyWindow();
	return EXIT_SUCCESS;
}
