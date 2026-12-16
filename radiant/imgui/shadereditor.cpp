/*
   The shader file viewer and editor of the ImGui editor (Qt: TextEditor in qtdialogs.cpp), opened from
   the texture browser: the shader file, scrolled to the shader. Files in a folder can be edited and
   saved (Save, Cmd+S); files in archives are read only. Cmd+F goes to the find entry (with the selected
   text), Return there finds the next match, Cmd+G / F3 the next, with Shift the previous one; searches
   ignore case and wrap around. Closing it or opening another file with unsaved changes asks to save.
   With "external editor" and a Shader Editor Command set, the command opens the file instead.
   The text is drawn by the TextEditor widget (texteditor.cpp) with the shader language of the Qt editor
   (shadersyntax.cpp): colours, completion of directives, values, texture paths and templates, line
   numbers; the footer links the current directive's place in the manual (docs/reference).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "texteditor.h"

#include "uidialogs.h"
#include "ifilesystem.h"
#include "iarchive.h"
#include "idatastream.h"
#include "commandlib.h"
#include "mainframe.h"
#include "shadersyntax.h"
#include "url.h"
#include "os/file.h"
#include "string/string.h"
#include "stream/stringstream.h"

#include "imgui.h"
#include "imgui_internal.h" // ClearActiveID

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>

CopiedString g_TextEditor_editorCommand;

namespace
{

struct
{
	bool shown = false;
	bool focusWindow = false;
	TextEditor text;
	CopiedString filename;
	bool editable = false;
	bool focusFind = false;
	char find[256] = "";
	TexTree texTree; ///< texture paths for completion, read on first use
} g_editor;

// the colouring state of a line as the widget keeps it: bits 0-15 the depth (from eShaderDepth0), bit 16 comment
std::uint32_t encode( const ShaderLineState& state ){
	return std::uint16_t( state.depth - eShaderDepth0 ) | ( state.comment ? 1u << 16 : 0u );
}
ShaderLineState decode( std::uint32_t state ){
	return { short( std::int16_t( state & 0xFFFF ) + eShaderDepth0 ), ( state & ( 1u << 16 ) ) != 0 };
}
ImU32 colour( const ShaderColor& c ){
	return IM_COL32( c.r, c.g, c.b, 255 );
}

std::uint32_t colourLine( std::string_view line, std::uint32_t state, std::vector<TextSpan>& spans ){
	static std::vector<ShaderSpan> s_spans;
	const ShaderLineState end = ShaderSyntax_highlight( line, decode( state ), s_spans, nullptr );
	for ( const ShaderSpan& span : s_spans ) {
		if ( span.color.valid() ) {
			spans.push_back( { span.start, span.length, colour( span.color ) } );
		}
		else { // a colour argument: on its colour, in the opposite one
			const float* c = span.background;
			spans.push_back( { span.start, span.length, ImGui::ColorConvertFloat4ToU32( ImVec4( 1 - c[0], 1 - c[1], 1 - c[2], 1 ) ),
			                   ImGui::ColorConvertFloat4ToU32( ImVec4( c[0], c[1], c[2], 1 ) ) } );
		}
	}
	return encode( end );
}

/// the directive on the cursor's line, or null
const ShaderFormat* currentFormat(){
	const int line = g_editor.text.cursor().line;
	static std::vector<ShaderSpan> s_spans;
	const ShaderFormat* format = nullptr;
	ShaderSyntax_highlight( g_editor.text.lines()[line], decode( g_editor.text.lineState( line ) ), s_spans, &format );
	return format;
}

void initEditor(){
	static bool s_done = false;
	if ( std::exchange( s_done, true ) )
		return;
	TextEditor& editor = g_editor.text;
	editor.foreground = colour( ShaderColors::foreground );
	editor.background = colour( ShaderColors::background );
	editor.colouring = colourLine;
	editor.completion = []( const TextEditor& text, TextPos pos ){
		const std::string& line = text.lines()[pos.line];
		// the block depth at the end of the line, as Qt
		static std::vector<ShaderSpan> s_spans;
		const ShaderLineState end = ShaderSyntax_highlight( line, decode( g_editor.text.lineState( pos.line ) ), s_spans, nullptr );
		return ShaderSyntax_complete( std::string_view( line ).substr( 0, pos.col ), end.depth, g_editor.texTree );
	};
	editor.completionText = []( const std::string& completion ){
		return std::string( ShaderSyntax_completionText( completion.c_str() ) );
	};
}

bool save(){
	FILE* f = fopen( g_editor.filename.c_str(), "wt" );
	if ( f == nullptr ) {
		globalErrorStream() << "Error saving file" << Quoted( g_editor.filename ) << '\n';
		return false;
	}
	const std::string text = g_editor.text.text();
	fwrite( text.data(), 1, text.size(), f );
	fclose( f );
	g_editor.text.setModified( false );
	return true;
}

/// true if the changes were saved or may be dropped
bool ensureSaved(){
	if ( !g_editor.text.modified() )
		return true;
	const EMessageBoxReturn ret = ui_messageBox( "Document has been modified.\nSave it?", "Save", EMessageBoxType::Question, eIDYES | eIDNO | eIDCANCEL );
	if ( ret == eIDYES )
		return save();
	if ( ret == eIDNO ) {
		g_editor.text.setModified( false );
		return true;
	}
	return false;
}

/// selects text offsets \p start to \p end and gives the text the keyboard
void select( int start, int end, bool scrollTop = false ){
	TextEditor& text = g_editor.text;
	text.select( text.position( start ), text.position( end ), scrollTop );
	text.focus();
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
	const std::string text = g_editor.text.text();
	const int selStart = g_editor.text.offset( g_editor.text.selectionStart() );
	const int selEnd = g_editor.text.offset( g_editor.text.selectionEnd() );
	std::size_t at = backwards ? findNoCase( text, what, selStart, true )
	                           : findNoCase( text, what, selEnd, false );
	if ( at == std::string::npos ) // wrap around
		at = backwards ? findNoCase( text, what, text.size(), true )
		               : findNoCase( text, what, 0, false );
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

void open( const std::string& text, const char* shaderName, const char* filename, bool editable ){
	initEditor();
	g_editor.text.setText( text );
	g_editor.text.setReadOnly( !editable );
	g_editor.filename = filename;
	g_editor.editable = editable;
	g_editor.shown = true;
	g_editor.focusWindow = true;
	if ( const int at = findShader( g_editor.text.text(), shaderName ); at >= 0 )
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
			open( text, shaderName, pathFull, pathIsDir );
	}
}

void ShaderEditor_draw(){
	if ( !g_editor.shown )
		return;
	if ( std::exchange( g_editor.focusWindow, false ) )
		ImGui::SetNextWindowFocus();
	ImGui::SetNextWindowSize( ImVec2( 550, 700 ), ImGuiCond_FirstUseEver );
	bool open = true;
	const auto title = StringStream( g_editor.text.modified() ? "*" : "", g_editor.filename, "###ShaderEditor" );
	if ( ImGui::Begin( title, &open, ImGuiWindowFlags_NoDocking ) ) {
		const bool focused = ImGui::IsWindowFocused( ImGuiFocusedFlags_RootAndChildWindows );
		if ( focused ) { // the editor's keys are no shortcuts of the editor while it has the focus
			for ( const ImGuiKey key : { ImGuiKey_S, ImGuiKey_F, ImGuiKey_G, ImGuiKey_F3 } )
				Shortcuts_reserveKey( key );
			const bool cmd = ImGui::GetIO().KeyCtrl;
			const bool shift = ImGui::GetIO().KeyShift;
			if ( cmd && ImGui::IsKeyPressed( ImGuiKey_S, false ) && g_editor.text.modified() && g_editor.editable )
				UI_postCall( [](){ save(); } );
			if ( cmd && ImGui::IsKeyPressed( ImGuiKey_F, false ) ) {
				const std::string selected = g_editor.text.selectedText();
				if ( !selected.empty() && selected.size() < sizeof( g_editor.find ) && selected.find( '\n' ) == std::string::npos ) {
					strcpy( g_editor.find, selected.c_str() );
					ImGui::ClearActiveID(); // the find entry shows the new text
				}
				g_editor.focusFind = true;
			}
			if ( ( cmd && ImGui::IsKeyPressed( ImGuiKey_G, false ) ) || ImGui::IsKeyPressed( ImGuiKey_F3, false ) )
				search( shift );
		}

		const float footer = ImGui::GetFrameHeightWithSpacing();
		g_editor.text.draw( "##text", ImVec2( -FLT_MIN, -footer ) );

		ImGui::BeginDisabled( !g_editor.text.modified() || !g_editor.editable );
		if ( ImGui::Button( "Save" ) )
			UI_postCall( [](){ save(); } );
		ImGui::EndDisabled();
		if ( !g_editor.editable ) {
			ImGui::SameLine();
			ImGui::TextDisabled( "read only (in an archive)" );
		}
		if ( const ShaderFormat* format = currentFormat() ) { // the directive's place in the manual
			const std::string page = ShaderSyntax_manualPage( *format, g_editor.text.lines()[g_editor.text.cursor().line] );
			ImGui::SameLine();
			ImGui::AlignTextToFramePadding();
			if ( ImGui::TextLink( ( "Manual: " + page.substr( page.find( '#' ) + 1 ) ).c_str() ) )
				OpenURL( StringStream( "file://", AppPath_get(), "docs/reference/", page.c_str() ) );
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
		if ( !g_editor.text.modified() )
			g_editor.shown = false;
		else
			UI_postCall( [](){
				if ( ensureSaved() )
					g_editor.shown = false;
			} );
	}
}
