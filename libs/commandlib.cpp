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

//
// start of shared cmdlib stuff
//

#include "commandlib.h"

#include <cstring>
#include <cstdio>


#if defined ( POSIX )

#include <cstdlib>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <csignal>


bool Q_Exec( const char *cmd, char *cmdline, const char *, bool, bool waitfor ){
	char fullcmd[2048];
	char *pCmd;

	pid_t pid;
#ifdef _DEBUG
	printf( "Q_Exec damnit\n" );
#endif
	switch ( ( pid = fork() ) )
	{
	default:
		if ( waitfor ) {
			waitpid( pid, nullptr, 0 );
		}
		break;
	case -1:
		return true;
		break;
	case 0:
		// XXX : if we run q3map2 with '-connect' - redirect stdout and stderr
		//		 to /dev/null - aka build monitoring - as it's already going to
		//		 be written to stdout via 'radiant/console.cpp → Sys_print
		if ( cmdline != nullptr && ( strstr( cmdline, "q3map2" ) != nullptr ) && ( strstr( cmdline, "-connect" ) != nullptr ) ) {
			int devNullFd = open( "/dev/null", 0 );
			if ( devNullFd != -1 ) {
				dup2( devNullFd, 1 );
				dup2( devNullFd, 2 );
			}
		}

		// always concat the command on linux
		if ( cmd ) {
			strcpy( fullcmd, cmd );
		}
		else{
			fullcmd[0] = '\0';
		}
		if ( cmdline ) {
			strcat( fullcmd, " " );
			strcat( fullcmd, cmdline );
		}
		pCmd = fullcmd;
		while ( *pCmd == ' ' )
			pCmd++;
#ifdef _DEBUG
		printf( "Running system...\n" );
		printf( "Command: %s\n", pCmd );
#endif
		system( pCmd );
#ifdef _DEBUG
		printf( "system() returned\n" );
#endif
		_exit( 0 );
		break;
	}
	return true;
}

QProcess Q_ExecProcess( const char *cmdline, bool ){
	const pid_t pid = fork();
	if ( pid == -1 )
		return c_noProcess;
	if ( pid == 0 ) {
		setpgid( 0, 0 ); // a process group of its own: the shell and the compiler stop together
		// as Q_Exec: the monitored q3map2 writes its output through the network, not to stdout
		if ( strstr( cmdline, "q3map2" ) != nullptr && strstr( cmdline, "-connect" ) != nullptr ) {
			const int devNullFd = open( "/dev/null", 0 );
			if ( devNullFd != -1 ) {
				dup2( devNullFd, 1 );
				dup2( devNullFd, 2 );
			}
		}
		while ( *cmdline == ' ' )
			++cmdline;
		execl( "/bin/sh", "sh", "-c", cmdline, static_cast<char*>( nullptr ) );
		_exit( 127 );
	}
	setpgid( pid, pid ); // also here: whichever runs first
	return pid;
}

bool Q_ProcessRunning( QProcess process ){
	return waitpid( pid_t( process ), nullptr, WNOHANG ) == 0; // ended (and reaped) or not ours: false
}

void Q_KillProcess( QProcess process ){
	killpg( pid_t( process ), SIGTERM );
}

#elif defined( WIN32 )

#include <windows.h>
#include <vector>

// NOTE TTimo windows is VERY nitpicky about the syntax in CreateProcess
bool Q_Exec( const char *cmd, char *cmdline, const char *execdir, bool bCreateConsole, bool waitfor ){
	PROCESS_INFORMATION ProcessInformation;
	STARTUPINFO startupinfo;
	DWORD dwCreationFlags;
	GetStartupInfo( &startupinfo );
	if ( bCreateConsole ) {
		dwCreationFlags = CREATE_NEW_CONSOLE | NORMAL_PRIORITY_CLASS;
	}
	else{
		dwCreationFlags = DETACHED_PROCESS | NORMAL_PRIORITY_CLASS;
	}
	const char *pCmd;
	char *pCmdline;
	pCmd = cmd;
	if ( pCmd ) {
		while ( *pCmd == ' ' )
			pCmd++;
	}
	pCmdline = cmdline;
	if ( pCmdline ) {
		while ( *pCmdline == ' ' )
			pCmdline++;
	}

	if ( CreateProcess(
	         pCmd,
	         pCmdline,
	         nullptr,
	         nullptr,
	         FALSE,
	         dwCreationFlags,
	         nullptr,
	         execdir,
	         &startupinfo,
	         &ProcessInformation
	     ) ) {
		if ( waitfor ) {
			WaitForSingleObject( ProcessInformation.hProcess, INFINITE );
		}
		return true;
	}
	return false;
}

QProcess Q_ExecProcess( const char *cmdline, bool bCreateConsole ){
	STARTUPINFO startupinfo;
	PROCESS_INFORMATION information;
	GetStartupInfo( &startupinfo );
	while ( *cmdline == ' ' )
		++cmdline;
	std::vector<char> line( cmdline, cmdline + strlen( cmdline ) + 1 ); // CreateProcess may change it
	if ( !CreateProcess( nullptr, line.data(), nullptr, nullptr, FALSE,
	                     ( bCreateConsole ? CREATE_NEW_CONSOLE : DETACHED_PROCESS ) | NORMAL_PRIORITY_CLASS,
	                     nullptr, nullptr, &startupinfo, &information ) )
		return c_noProcess;
	CloseHandle( information.hThread );
	return reinterpret_cast<QProcess>( information.hProcess );
}

bool Q_ProcessRunning( QProcess process ){
	const HANDLE handle = reinterpret_cast<HANDLE>( process );
	if ( WaitForSingleObject( handle, 0 ) == WAIT_TIMEOUT )
		return true;
	CloseHandle( handle );
	return false;
}

void Q_KillProcess( QProcess process ){
	TerminateProcess( reinterpret_cast<HANDLE>( process ), 1 );
}

#endif

#include <filesystem>

bool Q_mkdir( const char* path ){
	std::error_code err;
	std::filesystem::create_directories( path, err );
	return !err;
}
