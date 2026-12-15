/*
   Maps opened from outside the editor: dropped on the window (all systems), and on macOS double-clicked in
   Finder, dropped on the Dock icon or picked from the Dock menu's recent maps.

   macOS sends these as "open documents" to the application delegate. GLFW makes the delegate
   (GLFWApplicationDelegate) and finishes launching inside glfwInit, where the documents that launched
   the editor arrive, so OpenFiles_install() gives the delegate's class an application:openURLs: method
   (through the Objective-C runtime) before glfwInit. The maps are queued and opened from the main loop:
   at startup in place of the last map, later after the save question (as Recent Files). Opened and
   saved maps go to the system's recent documents (NSDocumentController), which the Dock menu lists; the
   bundle declares .map documents (Info.plist).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "objcruntime.h"

#include "environment.h"
#include "map.h"
#include "mru.h"
#include "qe3.h"
#include "os/file.h"
#include "os/path.h"

#include <GLFW/glfw3.h>

#include <cstdio>
#include <string>
#include <vector>

namespace
{
std::vector<std::string> g_queued; ///< maps to open, first first
bool g_windowMade = false;         ///< GLFW is initialized (maps that launched the editor come during glfwInit)

void queue( const char* path ){
	if ( path_extension_is( path, "map" ) ) {
		g_queued.emplace_back( path );
		if ( g_windowMade )
			glfwPostEmptyEvent(); // the main loop opens it
	}
}

#ifdef __APPLE__
id classObject( const char* name ){
	return reinterpret_cast<id>( objc_getClass( name ) );
}

/// - (void)application:(NSApplication*)application openURLs:(NSArray<NSURL*>*)urls
void openURLs( id, SEL, id, id urls ){
	const unsigned long count = send<unsigned long>( urls, "count" );
	for ( unsigned long i = 0; i < count; ++i ) {
		const id url = send( urls, "objectAtIndex:", i );
		if ( send<signed char>( url, "isFileURL" ) )
			if ( const char* path = send<const char*>( send( url, "path" ), "UTF8String" ) )
				queue( path );
	}
}
#endif
} // namespace

void OpenFiles_install(){
#ifdef __APPLE__
	Class delegate = objc_getClass( "GLFWApplicationDelegate" );
	if ( delegate == nullptr || !class_addMethod( delegate, sel_registerName( "application:openURLs:" ), reinterpret_cast<IMP>( openURLs ), "v@:@@" ) )
		fprintf( stderr, "maps opened from Finder or the Dock are not received (GLFW's application delegate changed)\n" );
	// After crashes macOS asks at startup whether to reopen the windows, ahead of the editor's own question
	// about unsaved changes (recovery.cpp). The editor places its windows itself: no window state of macOS's.
	// For this process only, nothing is written to the user's defaults.
	const id key = send( classObject( "NSString" ), "stringWithUTF8String:", "ApplePersistenceIgnoreState" );
	const id yes = send( classObject( "NSNumber" ), "numberWithBool:", (signed char)1 );
	send<void>( send( classObject( "NSUserDefaults" ), "standardUserDefaults" ), "registerDefaults:",
	            send( classObject( "NSDictionary" ), "dictionaryWithObject:forKey:", yes, key ) );
#endif
}

void OpenFiles_installDrop( GLFWwindow* window ){
	g_windowMade = true;
	glfwSetDropCallback( window, []( GLFWwindow*, int count, const char** paths ){
		for ( int i = 0; i < count; ++i )
			queue( paths[i] );
	} );
}

void OpenFiles_takeStartupMap(){
	if ( !g_queued.empty() && g_openMapByCmd.empty() ) // launched by opening a map: that one, not the last
		g_openMapByCmd = g_queued.front().c_str();
	g_queued.clear();
}

void OpenFiles_process(){
	if ( g_queued.empty() )
		return;
	const std::string path = g_queued.front(); // one map: the first one
	g_queued.clear();
	if ( !file_readable( path.c_str() ) )
		return;
	if ( ConfirmModified( "Open Map" ) ) {
		MRU_AddFile( path.c_str() );
		Map_Free();
		Map_LoadFile( path.c_str() );
	}
}

void OpenFiles_noteRecent( const char* path ){
#ifdef __APPLE__
	if ( !file_exists( path ) ) // unnamed.map
		return;
	const id string = send( classObject( "NSString" ), "stringWithUTF8String:", path );
	const id url = send( classObject( "NSURL" ), "fileURLWithPath:", string );
	const id controller = send( classObject( "NSDocumentController" ), "sharedDocumentController" );
	if ( url != nullptr && controller != nullptr )
		send<void>( controller, "noteNewRecentDocumentURL:", url );
#else
	(void)path;
#endif
}
