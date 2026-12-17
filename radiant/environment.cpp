/*
   Copyright (C) 2001-2006, William Joseph.
   All Rights Reserved.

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

#include "environment.h"

#include "stream/textstream.h"
#include "string/string.h"
#include "stream/stringstream.h"
#include "debugging/debugging.h"
#include "os/path.h"
#include "os/file.h"
#include "commandlib.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

int g_argc;
const char** g_argv;

void args_init( int argc, char* argv[] ){
	int i, j, k;

	for ( i = 1; i < argc; ++i )
	{
		for ( k = i; k < argc; ++k )
			if ( argv[k] != 0 ) {
				break;
			}

		if ( k > i ) {
			k -= i;
			for ( j = i + k; j < argc; ++j )
				argv[j - k] = argv[j];
			argc -= k;
		}
	}

	g_argc = argc;
	g_argv = const_cast<const char **>( argv );
}

const char *gamedetect_argv_buffer[1024];
void gamedetect_found_game( const char *game, char *path ){
	int argc;
	static char buf[128];

	if ( g_argv == gamedetect_argv_buffer ) {
		return;
	}

	globalOutputStream() << "Detected game " << game << " in " << path << '\n';

	sprintf( buf, "-%s-EnginePath", game );
	argc = 0;
	gamedetect_argv_buffer[argc++] = "-global-gamefile";
	gamedetect_argv_buffer[argc++] = game;
	gamedetect_argv_buffer[argc++] = buf;
	gamedetect_argv_buffer[argc++] = path;
	if ( (size_t) ( argc + g_argc ) >= std::size( gamedetect_argv_buffer ) - 1 ) {
		g_argc = std::size( gamedetect_argv_buffer ) - g_argc - 1;
	}
	memcpy( gamedetect_argv_buffer + 4, g_argv, sizeof( *gamedetect_argv_buffer ) * g_argc );
	g_argc += argc;
	g_argv = gamedetect_argv_buffer;
}

bool gamedetect_check_game( const char *gamefile, const char *checkfile1, const char *checkfile2, char *buf /* must have 64 bytes free after bufpos */, int bufpos ){
	buf[bufpos] = '/';

	strcpy( buf + bufpos + 1, checkfile1 );
	globalOutputStream() << "Checking for a game file in " << buf << '\n';
	if ( !file_exists( buf ) ) {
		return false;
	}

	if ( checkfile2 ) {
		strcpy( buf + bufpos + 1, checkfile2 );
		globalOutputStream() << "Checking for a game file in " << buf << '\n';
		if ( !file_exists( buf ) ) {
			return false;
		}
	}

	buf[bufpos + 1] = '\0';
	gamedetect_found_game( gamefile, buf );
	return true;
}

void gamedetect(){
	// if we're inside a Nexuiz install
	// default to nexuiz.game (unless the user used an option to inhibit this)
	bool gamedetect = false;
	int i;
	for ( i = 1; i < g_argc; ++i ){
		if ( !strcmp( g_argv[i], "-gamedetect" ) ) {
			gamedetect = true;
			//nogamedetect = !strcmp( g_argv[i + 1], "false" );
			break;
		}
	}
	if ( gamedetect ) {
		static char buf[1024 + 64];
		strncpy( buf, environment_get_app_path(), sizeof( buf ) );
		buf[sizeof( buf ) - 1 - 64] = 0;
		if ( !strlen( buf ) ) {
			return;
		}

		char *p = buf + strlen( buf ) - 1; // point directly on the slash of get_app_path
		while ( p != buf )
		{
			// TODO add more games to this

			if ( gamedetect_check_game( "q3.game", "baseq3/pak0.pk3", nullptr, buf, p - buf ) ) {
				return;
			}
			if ( gamedetect_check_game( "q1.game", "id1/pak0.pak", nullptr, buf, p - buf ) ) {
				return;
			}
			// try to detect Nexuiz installs
#if defined( WIN32 )
			if ( gamedetect_check_game( "nexuiz.game", "data/common-spog.pk3", "nexuiz.exe", buf, p - buf ) )
#elif defined( __APPLE__ )
			if ( gamedetect_check_game( "nexuiz.game", "data/common-spog.pk3", "Nexuiz.app/Contents/Info.plist", buf, p - buf ) )
#else
			if ( gamedetect_check_game( "nexuiz.game", "data/common-spog.pk3", "nexuiz-linux-glx.sh", buf, p - buf ) )
#endif
			{
				return;
			}

			// try to detect Q2World installs
			if ( gamedetect_check_game( "q2w.game", "default/quake2world.version", nullptr, buf, p - buf ) ) {
				return;
			}

			// try to detect Warsow installs
			if ( gamedetect_check_game( "warsow.game", "basewsw/dedicated_autoexec.cfg", nullptr, buf, p - buf ) ) {
				return;
			}

			// we found nothing
			// go backwards
			--p;
			while ( p != buf && *p != '/' && *p != '\\' )
				--p;
		}
	}
}

namespace
{
// directories
CopiedString home_path;
CopiedString app_path;
// executable file path
CopiedString app_filepath;
}

const char* environment_get_home_path(){
	return home_path.c_str();
}

const char* environment_get_app_path(){
	return app_path.c_str();
}

const char* environment_get_app_filepath(){
	return app_filepath.c_str();
}

namespace
{
CopiedString settings_copied_from; ///< empty: not copied in this run
bool settings_copied_all = true;

namespace fs = std::filesystem;

/// what another run makes again, or what only its own run needs
bool isLeftover( const fs::path& name ){
	for ( const char* other : { "radiant.log", "junk.txt", "qe3bsp.sh", "qe3bsp.bat", "manual-link.html", "bitmaps_light", "plugins" } )
		if ( name == other )
			return true;
	return name.extension() == ".pid";
}

/// \returns false if something could not be copied
bool copySettings( const fs::path& from, const fs::path& to ){
	std::error_code error;
	bool copied = true;
	fs::create_directories( to, error );
	for ( fs::directory_iterator i( from, error ), end; !error && i != end; i.increment( error ) ) {
		const fs::path name = i->path().filename();
		if ( isLeftover( name ) )
			continue;
		std::error_code fileError;
		if ( i->is_directory( fileError ) )
			copied &= copySettings( i->path(), to / name );
		else if ( !fs::exists( to / name, fileError ) )
			fs::copy_file( i->path(), to / name, fileError );
		copied &= !fileError;
	}
	return copied && !error;
}

/// Sets the folder for the settings. At its first use (there is no log yet) the settings are copied from the first folder
/// of \p former that exists.
void settings_setup( const std::string& folder, const std::vector<std::string>& former ){
	home_path = folder.c_str();
	std::error_code error;
	if ( fs::exists( fs::path( folder ) / "radiant.log", error ) )
		return;
	for ( const std::string& other : former )
		if ( fs::is_directory( other, error ) ) {
			settings_copied_all = copySettings( other, folder );
			settings_copied_from = other.c_str();
			return;
		}
	fs::create_directories( folder, error );
}

/// The folder in the place of the system for settings. \p systemFolder and the results end with '/'.
void settings_setup( const std::string& systemFolder, const std::string& netRadiantFolder ){
	const auto folderFor = [&systemFolder]( std::string_view appName ){
		std::string name( appName );
#if defined( POSIX ) && !defined( __APPLE__ ) // the custom there
		for ( char& c : name )
			c = c == ' ' ? '-' : std::tolower( static_cast<unsigned char>( c ) );
#endif
		return systemFolder + name + '/';
	};
	std::vector<std::string> former;
	for ( std::string_view names = RADIANT_FORMER_APP_NAMES; !names.empty(); ) {
		const std::size_t length = std::min( names.find( ',' ), names.size() );
		former.push_back( folderFor( names.substr( 0, length ) ) );
		names.remove_prefix( std::min( length + 1, names.size() ) );
	}
	former.push_back( netRadiantFolder );
	settings_setup( folderFor( RADIANT_APP_NAME ), former );
}

/// "settings/" beside the editor, if it exists
bool portable_app_setup(){
	const std::string folder = StringStream( app_path, "settings/" ).c_str();
	if ( !file_exists( folder.c_str() ) )
		return false;
	settings_setup( folder, std::vector<std::string>{ folder + "1.6.0/" } );
	return true;
}
}

void environment_log_settings_copy(){
	if ( settings_copied_from.empty() )
		return;
	globalOutputStream() << "The settings were copied from " << settings_copied_from << " to " << home_path << '\n';
	if ( !settings_copied_all )
		globalWarningStream() << "Some of them could not be copied\n";
}


CopiedString g_openMapByCmd;

void cmdMap(){
	for ( int i = 1; i < g_argc; ++i )
		if( path_extension_is( g_argv[i], "map" ) ){
			std::error_code err; // a path relative to the working folder: made absolute (maps must be)
			const std::string path = std::filesystem::absolute( g_argv[i], err ).string();
			g_openMapByCmd = StringStream( PathCleaned( err ? g_argv[i] : path.c_str() ) );
			return;
		}
}

#if defined( POSIX )

#include <cstdlib>
#include <pwd.h>
#include <unistd.h>
#include <string_view>

#include <glib.h>

const char* LINK_NAME =
#if defined ( __linux__ )
    "/proc/self/exe"
#else // FreeBSD and OSX
    "/proc/curproc/file"
#endif
    ;

#if defined( __APPLE__ )
#include <mach-o/dyld.h>
#endif

/// brief Returns the filename of the executable belonging to the current process, or empty string, if not found.
const char* getexename( char *buf ){
#if defined( __APPLE__ ) // no /proc on macOS
	char path[PATH_MAX];
	uint32_t size = sizeof( path );
	if ( _NSGetExecutablePath( path, &size ) == 0 && realpath( path, buf ) != 0 )
		return buf;
#endif
	/* Now read the symbolic link */
	const int ret = readlink( LINK_NAME, buf, PATH_MAX - 1 );

	if ( ret == -1 ) {
		globalWarningStream() << "getexename: falling back to argv[0]: " << Quoted( g_argv[0] );
		if( realpath( g_argv[0], buf ) == 0 )
			*buf = '\0'; /* In case of an error, leave the handling up to the caller */
	}
	else{
		/* Ensure proper NUL termination */
		buf[ret] = 0;
	}
	return buf;
}

void environment_init( int argc, char* argv[] ){
	// Give away unnecessary root privileges.
	// Important: must be done before calling gtk_init().
	char *loginname;
	struct passwd *pw;
	seteuid( getuid() );
	if ( geteuid() == 0 && ( loginname = getlogin() ) != 0 &&
	     ( pw = getpwnam( loginname ) ) != 0 ) {
		setuid( pw->pw_uid );
	}

	args_init( argc, argv );

	{
		char real[PATH_MAX];
		app_filepath = getexename( real );
		ASSERT_MESSAGE( !app_filepath.empty(), "failed to deduce app path" );
		// NOTE: we build app path with a trailing '/'
		// it's a general convention in Radiant to have the slash at the end of directories
		app_path = PathFilenameless( real );
#if defined( __APPLE__ )
		// an application bundle (Radiant.app/Contents/MacOS/): the data files are in its Contents/Resources/
		// (a self-contained bundle, setup/macos/package.cmake), else next to the bundle (build/install/)
		const std::string_view path( app_path.c_str() );
		constexpr std::string_view bundleTail = ".app/Contents/MacOS/";
		if ( path.size() > bundleTail.size() && path.ends_with( bundleTail ) ) {
			const std::string_view contents = path.substr( 0, path.size() - std::string_view( "MacOS/" ).size() ); // ".../X.app/Contents/"
			const std::string_view bundle = path.substr( 0, path.size() - bundleTail.size() + 4 ); // ".../X.app"
			if ( const auto resources = StringStream( StringRange( contents.data(), contents.data() + contents.size() ), "Resources/" );
			     file_exists( StringStream( resources, "modules" ) ) )
				app_path = resources;
			else
				app_path = StringStream( StringRange( bundle.data(), bundle.data() + bundle.rfind( '/' ) + 1 ) );
		}
#endif
	}

	if ( !portable_app_setup() ) {
		const std::string home = StringStream( DirectoryCleaned( g_get_home_dir() ) ).c_str();
#if defined( __APPLE__ )
		const std::string folder = home + "Library/Application Support/";
#else
		const std::string folder = StringStream( DirectoryCleaned( g_get_user_config_dir() ) ).c_str(); // XDG_CONFIG_HOME
#endif
		settings_setup( folder, home + ".netradiant/1.6.0/" );
	}
	gamedetect();
	cmdMap();
}

#elif defined( WIN32 )

#include <windows.h>

void environment_init( int argc, char* argv[] ){
	args_init( argc, argv );

	{
		// get path to the editor
		char filename[MAX_PATH * 3 + 1] = ""; // UTF-8: up to three bytes for a character
		GetModuleFileNameA( 0, filename, sizeof( filename ) - 1 );

		app_filepath = StringStream( PathCleaned( filename ) );
		app_path = PathFilenameless( app_filepath.c_str() );
	}

	if ( !portable_app_setup() ) {
		const char *appdata = getenv( "APPDATA" );
		if ( !appdata || string_empty( appdata ) ) {
			ERROR_MESSAGE( "Application Data folder not available.\n"
			               RADIANT_APP_NAME " will use C:\\ for user preferences.\n" );
			appdata = "C:";
		}
		const std::string folder = std::string( StringStream( PathCleaned( appdata ) ).c_str() ) + '/';
		settings_setup( folder, folder + "NetRadiantSettings/1.6.0/" );
	}
	gamedetect();
	cmdMap();
}

#else
#error "unsupported platform"
#endif
