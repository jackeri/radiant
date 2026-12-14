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

#include "debugging/debugging.h"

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

void OpenURL( const char *url ){
	// let's put a little comment
	globalOutputStream() << "OpenURL: " << url << '\n';
	if ( !open_with_system( url ) ) {
		ui_messageBox( "Failed to launch browser!" );
	}
}
