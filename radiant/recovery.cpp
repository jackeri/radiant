/*
   Recovery of unsaved work after the editor ended without closing properly.

   Each running editor has a record, <settings>/<game>/recovery/<time>-<pid>.session, which names its map and
   the newest copy of its unsaved changes. The editor keeps it locked and removes it when it closes; a record
   nobody has locked is of an editor that crashed or was killed. The next start offers its copy.

   The copy is the last autosave or snapshot, or one written by the crash handler next to the record. Saving
   in a crash handler can fail in any way (it allocates, the scene may be half changed), so it writes to a
   temporary name first, never touches the map or the autosave, and is given up after a time.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "recovery.h"

#include "debugging/debugging.h"
#include "iscenegraph.h"
#include "mapfile.h"
#include "imap.h"
#include "os/file.h"
#include "os/dir.h"
#include "os/path.h"
#include "commandlib.h"
#include "stream/stringstream.h"
#include "stream/textfilestream.h"

#include "map.h"
#include "terrain.h"
#include "mainframe.h"
#include "preferences.h"
#include "uidialogs.h"

#include <algorithm>
#include <csignal>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include <fcntl.h>
#ifdef WIN32
#include <io.h>
#include <process.h>
#include <share.h>
#include <sys/stat.h>
#else
#include <sys/file.h>
#include <unistd.h>
#endif

namespace
{
constexpr char c_extension[] = "session";

std::string g_base;     ///< the record's path without extension; empty: no record
int g_file = -1;        ///< the record, open and locked
std::string g_recordMap, g_recordCopy; ///< what is in it
bool g_dying = false;
bool g_opening = false;

std::string recoveryDirectory(){
	return StringStream( SettingsPath_get(), g_pGameDescription->mGameFile, "/recovery/" ).c_str();
}

/// opens and locks a record; returns -1 if another editor has it. The lock ends with the process.
int record_open( const char* path, bool create ){
#ifdef WIN32
	int file = -1;
	_sopen_s( &file, path, _O_RDWR | _O_BINARY | _O_NOINHERIT | ( create ? _O_CREAT : 0 ), _SH_DENYRW, _S_IREAD | _S_IWRITE );
	return file;
#else
	const int file = open( path, O_RDWR | O_CLOEXEC | ( create ? O_CREAT : 0 ), 0644 ); // the compilers must not inherit the lock
	if ( file != -1 && flock( file, LOCK_EX | LOCK_NB ) != 0 ) {
		close( file );
		return -1;
	}
	return file;
#endif
}

void record_write( const std::string& map, const std::string& copy ){
	if ( g_file == -1 )
		return;
	g_recordMap = map;
	g_recordCopy = copy;
	const std::string text = map + '\n' + copy + '\n';
#ifdef WIN32
	_lseek( g_file, 0, SEEK_SET );
	const bool written = _write( g_file, text.data(), unsigned( text.size() ) ) == int( text.size() ) && _chsize( g_file, long( text.size() ) ) == 0;
#else
	const bool written = pwrite( g_file, text.data(), text.size(), 0 ) == ssize_t( text.size() ) && ftruncate( g_file, off_t( text.size() ) ) == 0;
#endif
	if ( !written && !g_dying )
		globalWarningStream() << "The recovery record could not be written\n";
}

/// reads the lines of an open record and closes it
void record_readAndClose( int file, std::string& map, std::string& copy ){
	std::string text;
	char buffer[1024];
#ifdef WIN32
	for ( int length; ( length = _read( file, buffer, sizeof( buffer ) ) ) > 0; )
		text.append( buffer, length );
	_close( file );
#else
	for ( ssize_t length; ( length = read( file, buffer, sizeof( buffer ) ) ) > 0; )
		text.append( buffer, length );
	close( file );
#endif
	const std::size_t first = text.find( '\n' );
	const std::size_t second = first == std::string::npos ? first : text.find( '\n', first + 1 );
	if ( second == std::string::npos )
		return;
	map = text.substr( 0, first );
	copy = text.substr( first + 1, second - first - 1 );
}

void openCopy( const std::string& map, const std::string& copy ){
	g_opening = true;
	Map_LoadFile( copy.c_str() );
	g_opening = false;
	Map_RenameAbsolute( map.c_str() ); // the map of that name on the disk is not touched before a save
	SceneChangeNotify();
}

#ifndef WIN32
const int c_signals[] = { SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT, SIGTRAP };
volatile std::sig_atomic_t g_signal = 0; ///< being handled

[[noreturn]] void die( int signal ){ // as without a handler, with the system's crash report
	std::signal( signal, SIG_DFL );
	raise( signal );
	_exit( 128 + signal );
}

void onTimeout( int ){
	die( g_signal );
}

void onCrash( int signal ){
	if ( g_signal != 0 ) // the save crashed too
		die( signal );
	g_signal = signal;
	std::signal( SIGALRM, onTimeout ); // it can wait forever for a lock the crashed code holds
	alarm( 20 );
	Recovery_emergencySave();
	die( signal );
}

void installHandlers(){
	static char s_stack[1 << 20]; // after a stack overflow there is no other
	stack_t stack{};
	stack.ss_sp = s_stack;
	stack.ss_size = sizeof( s_stack );
	sigaltstack( &stack, nullptr );

	struct sigaction action{};
	action.sa_handler = onCrash;
	action.sa_flags = SA_ONSTACK | SA_NODEFER;
	sigemptyset( &action.sa_mask );
	for ( const int signal : c_signals )
		sigaction( signal, &action, nullptr );
}
#endif
} // namespace

bool Recovery_offer(){
	const std::string directory = recoveryDirectory();
	std::vector<std::string> names;
	if ( file_is_directory( directory.c_str() ) )
		Directory_forEach( directory.c_str(), [&]( const char* name ){
			if ( path_extension_is( name, c_extension ) )
				names.emplace_back( name );
		} );
	std::ranges::sort( names, std::greater<>() ); // the names start with the time: the last session first

	for ( const std::string& name : names ) {
		const std::string record = directory + name;
		const int file = record_open( record.c_str(), false );
		if ( file == -1 ) // that editor is running
			continue;
		std::string map, copy;
		record_readAndClose( file, map, copy );

		const FileTime time = copy.empty() ? c_invalidFileTime : file_modified( copy.c_str() );
		if ( map.empty() || time == c_invalidFileTime || time < file_modified( map.c_str() ) ) { // nothing unsaved
			file_remove( record.c_str() );
			continue;
		}

		char when[64];
		std::strftime( when, sizeof( when ), "%Y-%m-%d %H:%M", std::localtime( &time ) );
		const bool unnamed = string_equal( map.c_str(), "unnamed.map" );
		const auto message = StringStream(
			RADIANT_APP_NAME " did not close properly. This map had unsaved changes, kept at ", when, ":\n\n",
			unnamed ? "A new map, not saved yet" : map.c_str(), "\n\n"
			"Do you want to open it with these changes?",
			unnamed ? "" : " The saved map stays as it is until you save.", "\n\n"
			"No gives the changes up. Cancel asks again the next time " RADIANT_APP_NAME " starts." );
		const EMessageBoxReturn answer = ui_messageBox( message, "Recover unsaved changes", EMessageBoxType::Question, eIDYES | eIDNO | eIDCANCEL );
		if ( answer == eIDCANCEL )
			continue;
		file_remove( record.c_str() ); // before the copy is loaded: if that crashes, the next start works
		if ( answer == eIDNO )
			globalOutputStream() << "The unsaved changes given up are in " << copy.c_str() << '\n';
		if ( answer == eIDYES ) {
			globalOutputStream() << "Recovering unsaved changes from " << copy.c_str() << '\n';
			openCopy( map, copy );
			record_write( map, copy ); // still unsaved
			return true;
		}
	}
	return false;
}

void Recovery_begin(){
	const std::string directory = recoveryDirectory();
	Q_mkdir( directory.c_str() );
	char time[32];
	const std::time_t now = std::time( nullptr );
	std::strftime( time, sizeof( time ), "%Y%m%d-%H%M%S", std::localtime( &now ) );
#ifdef WIN32
	const int pid = _getpid();
#else
	const int pid = getpid();
#endif
	g_base = directory + time + '-' + std::to_string( pid );
	g_file = record_open( ( g_base + '.' + c_extension ).c_str(), true );
	if ( g_file == -1 ) {
		globalWarningStream() << "No recovery record could be made in " << directory.c_str() << '\n';
		g_base.clear();
		return;
	}
#ifndef WIN32
	installHandlers();
#endif
}

void Recovery_end(){
	if ( g_file == -1 )
		return;
#ifdef WIN32
	_close( g_file ); // an open file cannot be removed
#endif
	file_remove( ( g_base + '.' + c_extension ).c_str() );
#ifndef WIN32
	close( g_file );
#endif
	g_file = -1;
	g_base.clear();
}

void Recovery_check(){
	if ( g_file == -1 || !Map_Valid( g_map ) )
		return;
	const char* map = Map_Name( g_map );
	const bool modified = Map_Modified( g_map );
	if ( g_recordMap != map || ( !modified && !g_recordCopy.empty() ) )
		record_write( map, modified && g_recordMap == map ? g_recordCopy : std::string() );
}

bool Recovery_opening(){
	return g_opening;
}

void Recovery_setCopy( const char* copy ){
	record_write( Map_Name( g_map ), copy );
}

void Recovery_emergencySave(){
	if ( g_dying || g_file == -1 || !Map_Valid( g_map ) || !Map_Modified( g_map ) )
		return;
	g_dying = true;
	const char* map = Map_Name( g_map );
	const std::string temporary = g_base + ".tmp";
	const std::string copy = g_base + '.' + path_get_extension( map );
	{
		// not Map_SaveFile: it draws a message
		TextFileOutputStream file( temporary.c_str() );
		if ( file.failed() )
			return;
		Map_getFormat( g_map ).writeGraph( GlobalSceneGraph().root(), Map_Traverse, file );
	}
	if ( std::rename( temporary.c_str(), copy.c_str() ) == 0 ) {
		Terrain_saveFile( GlobalSceneGraph().root(), Map_Traverse, copy.c_str() );
		record_write( map, copy );
		std::fprintf( stderr, "unsaved changes written to %s\n", copy.c_str() );
	}
}
