/*
   File, folder and colour dialogs of the ImGui editor (Qt: libs/qtutil/filechooser.cpp), drawn with ImGui over
   std::filesystem. The filters are the file types of the modules for a module type ("map", "sound"...)
   or the explicit "*.ext" patterns given, as in Qt: an open dialog offers all supported formats first;
   a chosen name without extension gets the one of the chosen filter; another extension is refused.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "uidialogs.h"
#include "ifiletypes.h"
#include "mainframe.h"
#include "os/path.h"
#include "stream/stringstream.h"
#include "string/string.h"
#include "math/vector.h"

#include "imgui.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <list>
#include <vector>

namespace fs = std::filesystem;

namespace
{

struct Filter
{
	std::string label;
	std::vector<std::string> extensions; ///< without the dot; empty: all files
};

class TypeList : public IFileTypeList
{
public:
	std::vector<Filter> filters;
	void addType( const char* moduleName, filetype_t type ) override {
		Filter filter{ StringStream<64>( type.name, " (", type.pattern, ')' ).c_str(), {} };
		filter.extensions.emplace_back( path_get_extension( type.pattern ) );
		filters.push_back( std::move( filter ) );
	}
};

/// the filters of \p pattern, as the Qt dialog makes them
std::vector<Filter> makeFilters( const char* pattern, bool open, bool want_load, bool want_import, bool want_save ){
	std::vector<Filter> filters;
	if ( string_equal( pattern, "*" ) ) {
		filters.push_back( { "All files", {} } );
		return filters;
	}
	TypeList types;
	GlobalFiletypes().getTypeList( pattern, &types, want_load, want_import, want_save );
	if ( !types.filters.empty() ) { // a module type
		if ( open && types.filters.size() > 1 ) {
			Filter all{ "All supported formats", {} };
			for ( const Filter& f : types.filters )
				all.extensions.push_back( f.extensions.front() );
			filters.push_back( std::move( all ) );
		}
		filters.insert( filters.end(), types.filters.begin(), types.filters.end() );
	}
	else { // explicit patterns: "*.ext" in any text
		Filter filter{ pattern, {} };
		for ( const char* p = pattern; ( p = strstr( p, "*." ) ) != nullptr; ) {
			const char* end = p + 2;
			while ( std::isalnum( static_cast<unsigned char>( *end ) ) )
				++end;
			filter.extensions.emplace_back( p + 2, end );
			p = end;
		}
		filters.push_back( std::move( filter ) );
	}
	return filters;
}

bool extensionMatches( const std::string& filename, const std::vector<std::string>& extensions ){
	if ( extensions.empty() )
		return true;
	const char* extension = path_get_extension( filename.c_str() );
	return std::ranges::any_of( extensions, [extension]( const std::string& e ){ return extension_equal( extension, e.c_str() ); } );
}

struct Entry
{
	std::string name;
	bool directory;
};

struct FileDialog
{
	bool open;            ///< an existing file is chosen (else a name to save)
	bool folder;          ///< a folder is chosen
	std::vector<Filter> filters;
	int filter = 0;
	fs::path directory;
	std::vector<Entry> entries;
	char name[512] = "";
	char location[1024] = "";
	std::string message;  ///< error, or the overwrite question
	bool confirmOverwrite = false;
	std::string result;

	void enter( const fs::path& dir ){
		std::error_code err;
		const fs::path canonical = fs::weakly_canonical( dir, err );
		directory = err ? dir : canonical;
		strncpy( location, directory.string().c_str(), sizeof( location ) - 1 );
		message.clear();
		confirmOverwrite = false;
		list();
	}
	void list(){
		entries.clear();
		std::error_code err;
		for ( const auto& e : fs::directory_iterator( directory, fs::directory_options::skip_permission_denied, err ) ) {
			const std::string filename = e.path().filename().string();
			if ( filename.empty() || filename[0] == '.' )
				continue;
			std::error_code typeErr;
			const bool isDirectory = e.is_directory( typeErr );
			if ( !isDirectory && ( folder || !extensionMatches( filename, filters[filter].extensions ) ) )
				continue;
			entries.push_back( { filename, isDirectory } );
		}
		if ( err )
			message = StringStream( "Cannot list the folder: ", err.message().c_str() ).c_str();
		std::ranges::sort( entries, []( const Entry& a, const Entry& b ){
			return a.directory != b.directory ? a.directory : string_less_nocase( a.name.c_str(), b.name.c_str() );
		} );
	}

	/// the chosen name as a path, checked; true if the dialog can close
	bool accept(){
		if ( folder ) {
			result = directory.string();
			return true;
		}
		if ( string_empty( name ) ) {
			message = "Choose a file";
			return false;
		}
		fs::path file = fs::path( name ).is_absolute() ? fs::path( name ) : directory / name;
		std::error_code err;
		if ( fs::is_directory( file, err ) ) {
			enter( file );
			name[0] = '\0';
			return false;
		}
		std::string path = file.string();
		const Filter& f = filters[filter];
		if ( !f.extensions.empty() ) {
			if ( string_empty( path_get_extension( path.c_str() ) ) ) {
				path += '.';
				path += f.extensions.front();
			}
			else if ( !std::ranges::any_of( filters, [&path]( const Filter& f ){ return extensionMatches( path, f.extensions ); } ) ) {
				message = StringStream( '"', path_get_extension( path.c_str() ), "\" is unsupported file type for requested operation" ).c_str();
				return false;
			}
		}
		if ( open && !fs::is_regular_file( path, err ) ) {
			message = "The file does not exist";
			return false;
		}
		if ( !open && !confirmOverwrite && fs::exists( path, err ) ) {
			confirmOverwrite = true;
			message = StringStream( path_get_filename_start( path.c_str() ), " exists already. Replace it?" ).c_str();
			return false;
		}
		result = path;
		return true;
	}
};

FileDialog* g_dialog = nullptr;

void drawPlaces( FileDialog& d ){
	struct Place { const char* label; std::string path; };
	std::vector<Place> places;
#ifdef WIN32
	const char* home = getenv( "USERPROFILE" );
#else
	const char* home = getenv( "HOME" );
#endif
	if ( home != nullptr )
		places.push_back( { "Home", home } );
	places.push_back( { "Engine", EnginePath_get() } );
	places.push_back( { "Editor", AppPath_get() } );
	for ( const Place& place : places ) {
		if ( place.path.empty() )
			continue;
		if ( ImGui::Selectable( place.label ) )
			d.enter( place.path );
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( "%s", place.path.c_str() );
	}
}

int drawDialog(){
	FileDialog& d = *g_dialog;
	enum { none, ok, cancel };
	int result = none;

	// the folder: up, and its path (Return goes there)
	if ( ImGui::ArrowButton( "##up", ImGuiDir_Up ) && d.directory.has_parent_path() )
		d.enter( d.directory.parent_path() );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Parent folder" );
	ImGui::SameLine();
	ImGui::SetNextItemWidth( -FLT_MIN );
	if ( ImGui::InputText( "##location", d.location, sizeof( d.location ), ImGuiInputTextFlags_EnterReturnsTrue ) )
		d.enter( d.location );

	const float bottom = ImGui::GetFrameHeightWithSpacing() * ( d.folder ? 2 : 3 ) + ImGui::GetStyle().ItemSpacing.y;
	ImGui::BeginChild( "##places", ImVec2( ImGui::GetFontSize() * 8, -bottom ), ImGuiChildFlags_Borders );
	drawPlaces( d );
	ImGui::EndChild();
	ImGui::SameLine();
	ImGui::BeginChild( "##entries", ImVec2( 0, -bottom ), ImGuiChildFlags_Borders );
	fs::path enterDir;
	for ( const Entry& e : d.entries ) {
		const auto label = StringStream<256>( e.directory ? "[ ] " : "    ", e.name.c_str(), e.directory ? "/" : "" );
		if ( ImGui::Selectable( label, !e.directory && e.name == d.name, ImGuiSelectableFlags_AllowDoubleClick ) ) {
			if ( e.directory ) {
				if ( ImGui::IsMouseDoubleClicked( ImGuiMouseButton_Left ) )
					enterDir = d.directory / e.name;
			}
			else {
				strncpy( d.name, e.name.c_str(), sizeof( d.name ) - 1 );
				d.confirmOverwrite = false;
				d.message.clear();
				if ( ImGui::IsMouseDoubleClicked( ImGuiMouseButton_Left ) && d.accept() )
					result = ok;
			}
		}
	}
	if ( d.entries.empty() )
		ImGui::TextDisabled( d.folder ? "No folders" : "No matching files" );
	ImGui::EndChild();
	if ( !enterDir.empty() )
		d.enter( enterDir );

	// the name and the filter
	if ( !d.folder ) {
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( "Name" );
		ImGui::SameLine();
		ImGui::SetNextItemWidth( -ImGui::GetFontSize() * 16 );
		if ( ImGui::IsWindowAppearing() && !d.open )
			ImGui::SetKeyboardFocusHere();
		if ( ImGui::InputText( "##name", d.name, sizeof( d.name ), ImGuiInputTextFlags_EnterReturnsTrue ) && d.accept() )
			result = ok;
		if ( ImGui::IsItemEdited() ) {
			d.confirmOverwrite = false;
			d.message.clear();
		}
		ImGui::SameLine();
		ImGui::SetNextItemWidth( -FLT_MIN );
		if ( ImGui::BeginCombo( "##filter", d.filters[d.filter].label.c_str() ) ) {
			for ( int i = 0; i < int( d.filters.size() ); ++i ) {
				if ( ImGui::Selectable( d.filters[i].label.c_str(), i == d.filter ) ) {
					d.filter = i;
					d.list();
				}
			}
			ImGui::EndCombo();
		}
	}

	// the message and the buttons
	if ( !d.message.empty() )
		ImGui::TextColored( ImVec4( 1, 0.6f, 0.3f, 1 ), "%s", d.message.c_str() );
	else
		ImGui::TextUnformatted( "" );
	const float width = ImGui::GetFontSize() * 6;
	ImGui::SetCursorPosX( ImGui::GetContentRegionMax().x - width * 2 - ImGui::GetStyle().ItemSpacing.x );
	const char* label = d.confirmOverwrite ? "Replace" : d.folder ? "Choose" : d.open ? "Open" : "Save";
	if ( ImGui::Button( label, ImVec2( width, 0 ) ) && d.accept() )
		result = ok;
	ImGui::SameLine();
	if ( ImGui::Button( "Cancel", ImVec2( width, 0 ) ) )
		result = cancel;
	if ( ImGui::IsKeyPressed( ImGuiKey_Escape ) && !ImGui::IsAnyItemActive() )
		result = cancel;
	return result;
}

std::string g_result;

/// runs \p dialog starting at \p path (a folder or a file in one); null if cancelled
const char* run( FileDialog& dialog, const char* title, const char* path ){
	fs::path start = path != nullptr && !string_empty( path ) ? fs::path( path ) : fs::path( EnginePath_get() );
	std::error_code err;
	if ( !fs::is_directory( start, err ) ) {
		if ( !dialog.folder )
			strncpy( dialog.name, start.filename().string().c_str(), sizeof( dialog.name ) - 1 );
		start = start.parent_path();
	}
	if ( start.empty() || !fs::is_directory( start, err ) )
		start = EnginePath_get();
	dialog.enter( start );

	g_dialog = &dialog;
	const int ret = UI_dialog( title, 720, 460, drawDialog, 2 );
	g_dialog = nullptr;
	if ( ret != 1 )
		return nullptr;
	g_result = dialog.result;
	std::ranges::replace( g_result, '\\', '/' );
	return g_result.c_str();
}

} // namespace

const char* ui_fileDialog( bool open, const char* title, const char* path, const char* pattern, bool want_load, bool want_import, bool want_save ){
	FileDialog dialog;
	dialog.open = open;
	dialog.folder = false;
	dialog.filters = makeFilters( pattern != nullptr ? pattern : "*", open, want_load, want_import, want_save );
	return run( dialog, title, path );
}

const char* UI_folderDialog( const char* title, const char* path ){
	FileDialog dialog;
	dialog.open = true;
	dialog.folder = true;
	dialog.filters.push_back( { "Folders", {} } );
	const char* result = run( dialog, title, path );
	if ( result != nullptr && !g_result.empty() && g_result.back() != '/' ) {
		g_result += '/'; // the editor's folder paths end with a slash
		result = g_result.c_str();
	}
	return result;
}

bool ui_colorDialog( Vector3& color, const char* title ){
	float rgb[3] = { color[0], color[1], color[2] };
	const float original[3] = { rgb[0], rgb[1], rgb[2] };
	const int ret = UI_dialog( title, 340, 400, [&rgb, &original](){
		ImGui::ColorPicker3( "##color", rgb, ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_DisplayHex | ImGuiColorEditFlags_Float );
		ImGui::TextUnformatted( "Original" );
		ImGui::SameLine();
		ImGui::ColorButton( "##original", ImVec4( original[0], original[1], original[2], 1 ) );
		ImGui::Spacing();
		const float width = ImGui::GetFontSize() * 6;
		int result = 0;
		if ( ImGui::Button( "OK", ImVec2( width, 0 ) ) )
			result = eIDOK;
		ImGui::SameLine();
		if ( ImGui::Button( "Cancel", ImVec2( width, 0 ) ) )
			result = eIDCANCEL;
		if ( !ImGui::IsAnyItemActive() && ImGui::IsKeyPressed( ImGuiKey_Escape ) )
			result = eIDCANCEL;
		return result;
	}, eIDCANCEL );
	if ( ret != eIDOK )
		return false;
	color = Vector3( rgb[0], rgb[1], rgb[2] );
	return true;
}
