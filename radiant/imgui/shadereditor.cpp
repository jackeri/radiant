/*
   The shader file viewer and editor of the ImGui editor (Qt: TextEditor in qtdialogs.cpp), opened from
   the texture browser: the shader file, scrolled to the shader. Files in a folder can be edited and
   saved (Save, Cmd+S); files in archives are read only. Cmd+F goes to the find entry (with the selected
   text), Return there finds the next match, Cmd+G / F3 the next, with Shift the previous one; searches
   ignore case and wrap around. Closing it or opening another file with unsaved changes asks to save.
   With "external editor" and a Shader Editor Command set, the command opens the file instead.
   Not ported: the syntax highlighting, completion and links to the shader manual of the Qt editor.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "uidialogs.h"
#include "ifilesystem.h"
#include "iarchive.h"
#include "idatastream.h"
#include "commandlib.h"
#include "os/file.h"
#include "string/string.h"
#include "stream/stringstream.h"

#include "imgui.h"
#include "imgui_internal.h" // SetScrollY of the text's child window

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>

CopiedString g_TextEditor_editorCommand;

namespace
{

struct
{
	bool shown = false;
	bool focusWindow = false;
	std::string text;
	CopiedString filename;
	bool editable = false;
	bool modified = false;
	int cursor = 0;                 ///< of the text entry, while it is active
	int selectionStart = 0, selectionEnd = 0;
	int pendingStart = -1, pendingEnd = -1; ///< selection to set once the entry is active
	bool pendingScrollTop = false;  ///< put the pending selection's line at the top
	bool focusText = false;
	bool focusFind = false;
	char find[256] = "";
} g_editor;

bool save(){
	FILE* f = fopen( g_editor.filename.c_str(), "wt" );
	if ( f == nullptr ) {
		globalErrorStream() << "Error saving file" << Quoted( g_editor.filename ) << '\n';
		return false;
	}
	fwrite( g_editor.text.data(), 1, g_editor.text.size(), f );
	fclose( f );
	g_editor.modified = false;
	return true;
}

/// true if the changes were saved or may be dropped
bool ensureSaved(){
	if ( !g_editor.modified )
		return true;
	const EMessageBoxReturn ret = ui_messageBox( "Document has been modified.\nSave it?", "Save", EMessageBoxType::Question, eIDYES | eIDNO | eIDCANCEL );
	if ( ret == eIDYES )
		return save();
	if ( ret == eIDNO ) {
		g_editor.modified = false;
		return true;
	}
	return false;
}

void select( int start, int end, bool scrollTop = false ){
	g_editor.pendingStart = start;
	g_editor.pendingEnd = end;
	g_editor.pendingScrollTop = scrollTop;
	g_editor.focusText = true;
}

std::size_t findNoCase( const std::string& text, const std::string& what, std::size_t from, bool backwards ){
	const auto equal = []( char a, char b ){ return std::tolower( (unsigned char)a ) == std::tolower( (unsigned char)b ); };
	if ( !backwards ) {
		const auto it = std::search( text.begin() + std::min( from, text.size() ), text.end(), what.begin(), what.end(), equal );
		return it == text.end() ? std::string::npos : std::size_t( it - text.begin() );
	}
	const auto end = text.begin() + std::min( from, text.size() );
	const auto it = std::find_end( text.begin(), end, what.begin(), what.end(), equal );
	return it == end ? std::string::npos : std::size_t( it - text.begin() );
}

void search( bool backwards ){
	const std::string what = g_editor.find;
	if ( what.empty() )
		return;
	const int selStart = std::min( g_editor.selectionStart, g_editor.selectionEnd );
	const int selEnd = std::max( g_editor.selectionStart, g_editor.selectionEnd );
	std::size_t at = backwards ? findNoCase( g_editor.text, what, selStart, true )
	                           : findNoCase( g_editor.text, what, selEnd, false );
	if ( at == std::string::npos ) // wrap around
		at = backwards ? findNoCase( g_editor.text, what, g_editor.text.size(), true )
		               : findNoCase( g_editor.text, what, 0, false );
	if ( at != std::string::npos )
		select( int( at ), int( at + what.size() ) );
}

/// position of the line "name" or "name:q3map" (leading spaces allowed, case ignored), or -1
int findShader( const std::string& text, const char* name ){
	const std::size_t length = strlen( name );
	for ( std::size_t line = 0; line < text.size(); ) {
		std::size_t end = text.find( '\n', line );
		if ( end == std::string::npos )
			end = text.size();
		std::size_t start = line;
		while ( start < end && ( text[start] == ' ' || text[start] == '\t' ) )
			++start;
		std::size_t stop = end;
		if ( stop > start && text[stop - 1] == '\r' )
			--stop;
		const std::string_view content( text.data() + start, stop - start );
		const auto equalNoCase = []( std::string_view a, std::string_view b ){
			return a.size() == b.size() && std::equal( a.begin(), a.end(), b.begin(), []( char x, char y ){
				return std::tolower( (unsigned char)x ) == std::tolower( (unsigned char)y ); } );
		};
		if ( content.size() >= length && equalNoCase( content.substr( 0, length ), name )
		  && ( content.size() == length || equalNoCase( content.substr( length ), ":q3map" ) ) )
			return int( start );
		line = end + 1;
	}
	return -1;
}

int textCallback( ImGuiInputTextCallbackData* data ){
	if ( data->EventFlag == ImGuiInputTextFlags_CallbackResize ) {
		g_editor.text.resize( data->BufTextLen );
		data->Buf = g_editor.text.data();
		return 0;
	}
	if ( g_editor.pendingStart >= 0 ) {
		const int length = data->BufTextLen;
		data->SelectionStart = std::clamp( g_editor.pendingStart, 0, length );
		data->SelectionEnd = data->CursorPos = std::clamp( g_editor.pendingEnd, 0, length );
		if ( g_editor.pendingScrollTop ) { // the shader's line at the top, as Qt does
			const int line = int( std::count( data->Buf, data->Buf + data->SelectionStart, '\n' ) );
			ImGui::SetScrollY( std::max( 0, line - 1 ) * ImGui::GetTextLineHeight() );
		}
		g_editor.pendingStart = g_editor.pendingEnd = -1;
	}
	g_editor.cursor = data->CursorPos;
	g_editor.selectionStart = data->SelectionStart;
	g_editor.selectionEnd = data->SelectionEnd;
	return 0;
}

void open( std::string text, const char* shaderName, const char* filename, bool editable ){
	g_editor.text = std::move( text );
	g_editor.filename = filename;
	g_editor.editable = editable;
	g_editor.modified = false;
	g_editor.shown = true;
	g_editor.focusWindow = true;
	g_editor.selectionStart = g_editor.selectionEnd = 0;
	ImGui::ClearActiveID(); // the entry takes the new text
	if ( const int at = findShader( g_editor.text, shaderName ); at >= 0 )
		select( at, at + int( strlen( shaderName ) ), true );
	else
		select( 0, 0, true );
	UI_requestFrame();
}

} // namespace

void DoShaderView( const char *shaderFileName, const char *shaderName, bool external_editor ){
	const char* pathRoot = GlobalFileSystem().findFile( shaderFileName );
	const bool pathEmpty = string_empty( pathRoot );
	const bool pathIsDir = !pathEmpty && file_is_directory( pathRoot );
	const auto pathFull = StringStream( pathRoot, ( pathIsDir ? "" : "::" ), shaderFileName );

	if ( pathEmpty ) {
		globalErrorStream() << "Failed to load shader file " << shaderFileName << '\n';
	}
	else if ( external_editor && pathIsDir ) {
		if ( g_TextEditor_editorCommand.empty() ) {
			globalWarningStream() << "Failed to open " << SingleQuoted( pathFull ) << "\nSet Shader Editor Command in preferences\n";
		}
		else {
			auto command = StringStream( g_TextEditor_editorCommand, ' ', Quoted( pathFull ) );
			globalOutputStream() << "Launching: " << command << '\n';
			if ( !Q_Exec( 0, command.c_str(), 0, true, false ) )
				globalErrorStream() << "Failed to execute " << command << '\n';
		}
	}
	else if ( ArchiveFile* file = GlobalFileSystem().openFile( shaderFileName ) ) {
		std::string text( file->size(), '\0' );
		file->getInputStream().read( reinterpret_cast<InputStream::byte_type*>( text.data() ), text.size() );
		file->release();
		if ( ensureSaved() )
			open( std::move( text ), shaderName, pathFull, pathIsDir );
	}
}

void ShaderEditor_draw(){
	if ( !g_editor.shown )
		return;
	if ( std::exchange( g_editor.focusWindow, false ) )
		ImGui::SetNextWindowFocus();
	ImGui::SetNextWindowSize( ImVec2( 550, 700 ), ImGuiCond_FirstUseEver );
	bool open = true;
	const auto title = StringStream( g_editor.modified ? "*" : "", g_editor.filename, "###ShaderEditor" );
	if ( ImGui::Begin( title, &open, ImGuiWindowFlags_NoDocking ) ) {
		const bool focused = ImGui::IsWindowFocused( ImGuiFocusedFlags_RootAndChildWindows );
		if ( focused ) { // the editor's keys are no shortcuts of the editor while it has the focus
			for ( const ImGuiKey key : { ImGuiKey_S, ImGuiKey_F, ImGuiKey_G, ImGuiKey_F3 } )
				Shortcuts_reserveKey( key );
			const bool cmd = ImGui::GetIO().KeyCtrl;
			const bool shift = ImGui::GetIO().KeyShift;
			if ( cmd && ImGui::IsKeyPressed( ImGuiKey_S, false ) && g_editor.modified && g_editor.editable )
				UI_postCall( [](){ save(); } );
			if ( cmd && ImGui::IsKeyPressed( ImGuiKey_F, false ) ) {
				const int a = std::min( g_editor.selectionStart, g_editor.selectionEnd );
				const int b = std::max( g_editor.selectionStart, g_editor.selectionEnd );
				if ( b > a && b - a < int( sizeof( g_editor.find ) ) && b <= int( g_editor.text.size() ) ) {
					const std::string selected = g_editor.text.substr( a, b - a );
					if ( selected.find( '\n' ) == std::string::npos ) {
						strcpy( g_editor.find, selected.c_str() );
						ImGui::ClearActiveID(); // the find entry shows the new text
					}
				}
				g_editor.focusFind = true;
			}
			if ( ( cmd && ImGui::IsKeyPressed( ImGuiKey_G, false ) ) || ImGui::IsKeyPressed( ImGuiKey_F3, false ) )
				search( shift );
		}

		const float footer = ImGui::GetFrameHeightWithSpacing();
		if ( std::exchange( g_editor.focusText, false ) )
			ImGui::SetKeyboardFocusHere();
		ImGuiInputTextFlags flags = ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackAlways | ImGuiInputTextFlags_AllowTabInput;
		if ( !g_editor.editable )
			flags |= ImGuiInputTextFlags_ReadOnly;
		if ( ImGui::InputTextMultiline( "##text", g_editor.text.data(), g_editor.text.capacity() + 1, ImVec2( -FLT_MIN, -footer ), flags, textCallback ) )
			g_editor.modified = true;

		ImGui::BeginDisabled( !g_editor.modified || !g_editor.editable );
		if ( ImGui::Button( "Save" ) )
			UI_postCall( [](){ save(); } );
		ImGui::EndDisabled();
		if ( !g_editor.editable ) {
			ImGui::SameLine();
			ImGui::TextDisabled( "read only (in an archive)" );
		}
		ImGui::SameLine();
		const float findWidth = ImGui::GetFontSize() * 14;
		ImGui::SetCursorPosX( std::max( ImGui::GetCursorPosX(), ImGui::GetWindowContentRegionMax().x - findWidth ) );
		ImGui::SetNextItemWidth( findWidth );
		if ( std::exchange( g_editor.focusFind, false ) )
			ImGui::SetKeyboardFocusHere();
		if ( ImGui::InputTextWithHint( "##find", "Find (Cmd+F)", g_editor.find, sizeof( g_editor.find ), ImGuiInputTextFlags_EnterReturnsTrue ) )
			search( ImGui::GetIO().KeyShift );
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( "Return or Cmd+G / F3: next match, with Shift: previous" );
	}
	ImGui::End();
	if ( !open ) {
		if ( !g_editor.modified )
			g_editor.shown = false;
		else
			UI_postCall( [](){
				if ( ensureSaved() )
					g_editor.shown = false;
			} );
	}
}
