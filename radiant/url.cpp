/*
   Copyright (C) 1999-2006 Id Software, Inc. and contributors.
   For a list of contributors, see the accompanying CONTRIBUTORS file.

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

#include "url.h"
#include "uidialogs.h"
#include "mainframe.h" // SettingsPath_get

#include "debugging/debugging.h"
#include "string/string.h"
#include "stream/stringstream.h"
#include "stream/textfilestream.h"

#if defined( WIN32 )
#include <windows.h>
#include <shellapi.h>
#else
#include <spawn.h>
extern char **environ;
#endif

/// Opens a URL or a local path with the system's default application (web browser, file manager...).
static bool open_with_system( const char* url ){
#if defined( WIN32 )
	return reinterpret_cast<INT_PTR>( ShellExecuteA( nullptr, "open", url, nullptr, nullptr, SW_SHOW ) ) > 32;
#else
#if defined( __APPLE__ )
	const char* opener = "open";
#else
	const char* opener = "xdg-open";
#endif
	// spawned with an argument vector: no shell quoting of urls or paths with spaces
	char* argv[] = { const_cast<char*>( opener ), const_cast<char*>( url ), nullptr };
	pid_t pid;
	return posix_spawnp( &pid, opener, nullptr, nullptr, argv, environ ) == 0;
#endif
}

/// The systems' openers leave out the "#anchor" of a local page: writes a page that forwards to \p url.
/// Returns its path, or an empty string if it cannot be written.
static CopiedString write_forwarding_page( const char* url ){
	StringOutputStream target( 256 );
	for ( const char* c = url; *c != '\0'; ++c ) {
		switch ( *c )
		{
		case ' ': target << "%20"; break;
		case '"': target << "%22"; break;
		case '<': target << "%3C"; break;
		case '>': target << "%3E"; break;
		case '&': target << "&amp;"; break;
		case '\\': target << '/'; break;
		default: target << *c;
		}
	}
	const auto path = StringStream( SettingsPath_get(), "manual-link.html" );
	TextFileOutputStream file( path );
	if ( file.failed() )
		return {};
	file << "<!DOCTYPE html>\n<meta charset=\"utf-8\">\n<meta http-equiv=\"refresh\" content=\"0; url=" << target
	     << "\">\n<title>Manual</title>\n<a href=\"" << target << "\">Open the manual</a>\n";
	return path.c_str();
}

void OpenURL( const char *url ){
	// let's put a little comment
	globalOutputStream() << "OpenURL: " << url << '\n';
	CopiedString forwarding;
	if ( string_equal_prefix( url, "file://" ) && strchr( url, '#' ) != nullptr )
		forwarding = write_forwarding_page( url );
	else if ( string_equal_prefix( url, "file://" ) )
		url += strlen( "file://" ); // as a path: it is not encoded as a URL has to be
	if ( !open_with_system( forwarding.empty() ? url : forwarding.c_str() ) ) {
		ui_messageBox( "Failed to launch browser!" );
	}
}
