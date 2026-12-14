/*
   The text editor widget (see texteditor.h).

   Keys while it has the keyboard (Cmd is Ctrl on other systems): arrows (Option / Ctrl: by words, Cmd on
   macOS: line and document ends), Home / End, Page Up / Down, Shift to select; Backspace / Delete
   (Option: a word); Return, Tab; Cmd+A, C, X, V (C and X without a selection: the whole line, as Qt's
   shader editor), Cmd+Z, Cmd+Shift+Z or Cmd+Y; Cmd+D duplicates the selection or the line, Option+Up /
   Down move the selected lines (as Qt's shader editor). While completions are listed: Up / Down choose,
   Return or Tab or a click takes one, Escape closes the list. Cmd+wheel zooms. Mouse: click, drag, double
   click selects a word, Shift+click extends.

   It takes the keyboard as an active ImGui item that owns all keys (no navigation, no shortcuts while it
   is active), and tells ImGui it wants text input (io.WantTextInput: the editor's shortcuts stay off).
   The text is bytes (Latin-1 as the Qt editor saves it), drawn in ImGui's monospace font with tab
   stops every four characters. The cursor does not blink: frames are drawn only on events.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "texteditor.h"
#include "ui.h"

#include "imgui_internal.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace
{
constexpr int c_tabWidth = 4;
constexpr int c_completionRows = 10;

bool isWordChar( char c ){
	return std::isalnum( (unsigned char)c ) || c == '_' || c == '$';
}

std::vector<std::string_view> splitLines( std::string_view text ){
	std::vector<std::string_view> pieces;
	std::size_t start = 0;
	for ( std::size_t i = 0; i <= text.size(); ++i )
		if ( i == text.size() || text[i] == '\n' ) {
			pieces.push_back( text.substr( start, i - start ) );
			start = i + 1;
		}
	return pieces;
}

/// the position after \p text inserted at \p start
TextPos endOf( TextPos start, std::string_view text ){
	const auto pieces = splitLines( text );
	if ( pieces.size() == 1 )
		return { start.line, start.col + int( text.size() ) };
	return { start.line + int( pieces.size() ) - 1, int( pieces.back().size() ) };
}

/// Latin-1 bytes as UTF-8, for drawing
std::string utf8( std::string_view bytes ){
	std::string s;
	s.reserve( bytes.size() );
	for ( const char c : bytes ) {
		const unsigned char u = c;
		if ( u < 0x80 ) {
			s += c;
		}
		else {
			s += char( 0xC0 | ( u >> 6 ) );
			s += char( 0x80 | ( u & 0x3F ) );
		}
	}
	return s;
}

ImU32 lighter( ImU32 colour, float factor ){
	ImVec4 c = ImGui::ColorConvertU32ToFloat4( colour );
	c.x = std::min( 1.f, c.x * factor );
	c.y = std::min( 1.f, c.y * factor );
	c.z = std::min( 1.f, c.z * factor );
	return ImGui::ColorConvertFloat4ToU32( c );
}
} // namespace

// ---- text ----------------------------------------------------------------------------------------------

void TextEditor::setText( std::string_view text ){
	m_lines.clear();
	for ( std::string_view line : splitLines( text ) ) {
		if ( !line.empty() && line.back() == '\r' )
			line.remove_suffix( 1 );
		m_lines.emplace_back( line );
	}
	m_cursor = m_anchor = {};
	m_undo.clear();
	m_redo.clear();
	m_modified = false;
	m_colouredLines = 0;
	m_completions.clear();
}

std::string TextEditor::text() const {
	std::string text;
	for ( std::size_t i = 0; i < m_lines.size(); ++i ) {
		if ( i != 0 )
			text += '\n';
		text += m_lines[i];
	}
	return text;
}

std::string TextEditor::selectedText() const {
	const TextPos a = selectionStart(), b = selectionEnd();
	if ( a.line == b.line )
		return m_lines[a.line].substr( a.col, b.col - a.col );
	std::string text = m_lines[a.line].substr( a.col );
	for ( int line = a.line + 1; line < b.line; ++line )
		text.append( 1, '\n' ).append( m_lines[line] );
	return text.append( 1, '\n' ).append( m_lines[b.line].substr( 0, b.col ) );
}

void TextEditor::select( TextPos anchor, TextPos cursor, bool atTop ){
	m_anchor = clamp( anchor );
	m_cursor = clamp( cursor );
	m_preferredX = -1;
	m_scrollToCursor = true;
	m_scrollTop = atTop;
	m_completions.clear();
}

int TextEditor::offset( TextPos pos ) const {
	pos = clamp( pos );
	int offset = 0;
	for ( int line = 0; line < pos.line; ++line )
		offset += int( m_lines[line].size() ) + 1;
	return offset + pos.col;
}

TextPos TextEditor::position( int offset ) const {
	for ( int line = 0; line < int( m_lines.size() ); ++line ) {
		if ( offset <= int( m_lines[line].size() ) )
			return { line, std::max( offset, 0 ) };
		offset -= int( m_lines[line].size() ) + 1;
	}
	return { int( m_lines.size() ) - 1, int( m_lines.back().size() ) };
}

TextPos TextEditor::clamp( TextPos pos ) const {
	pos.line = std::clamp( pos.line, 0, int( m_lines.size() ) - 1 );
	pos.col = std::clamp( pos.col, 0, int( m_lines[pos.line].size() ) );
	return pos;
}

// ---- editing -------------------------------------------------------------------------------------------

TextPos TextEditor::replace( TextPos from, TextPos to, std::string_view text ){
	from = clamp( from );
	to = clamp( to );
	if ( to < from )
		std::swap( from, to );
	const std::string head = m_lines[from.line].substr( 0, from.col );
	const std::string tail = m_lines[to.line].substr( to.col );
	m_lines.erase( m_lines.begin() + from.line + 1, m_lines.begin() + to.line + 1 );
	const auto pieces = splitLines( text );
	m_lines[from.line] = head + std::string( pieces[0] );
	for ( std::size_t i = 1; i < pieces.size(); ++i )
		m_lines.insert( m_lines.begin() + from.line + i, std::string( pieces[i] ) );
	const int last = from.line + int( pieces.size() ) - 1;
	const TextPos end{ last, int( m_lines[last].size() ) };
	m_lines[last] += tail;
	m_colouredLines = std::min( m_colouredLines, from.line );
	return end;
}

void TextEditor::edit( TextPos from, TextPos to, std::string_view text, bool typing ){
	if ( m_readOnly )
		return;
	from = clamp( from );
	to = clamp( to );
	if ( to < from )
		std::swap( from, to );
	if ( from == to && text.empty() )
		return;
	Edit e;
	e.start = from;
	{
		const TextPos cursor = m_cursor, anchor = m_anchor;
		m_anchor = from;
		m_cursor = to;
		e.removed = selectedText();
		m_cursor = cursor;
		m_anchor = anchor;
	}
	e.inserted = text;
	e.cursorBefore = m_cursor;
	e.anchorBefore = m_anchor;
	const TextPos end = replace( from, to, text );
	e.cursorAfter = end;
	e.typing = typing;
	if ( typing && !m_undo.empty() && m_undo.back().typing && m_undo.back().removed.empty() && e.removed.empty()
	  && m_undo.back().cursorAfter == e.start && text != " " ) { // a word typed: one undo step
		m_undo.back().inserted += e.inserted;
		m_undo.back().cursorAfter = end;
	}
	else {
		m_undo.push_back( std::move( e ) );
	}
	m_redo.clear();
	m_cursor = m_anchor = end;
	m_modified = true;
	m_scrollToCursor = true;
	m_preferredX = -1;
}

void TextEditor::insert( std::string_view text, bool typing ){
	edit( selectionStart(), selectionEnd(), text, typing && !hasSelection() );
}

void TextEditor::deleteSelection(){
	edit( selectionStart(), selectionEnd(), "" );
}

void TextEditor::undo(){
	if ( m_undo.empty() || m_readOnly )
		return;
	Edit e = std::move( m_undo.back() );
	m_undo.pop_back();
	replace( e.start, endOf( e.start, e.inserted ), e.removed );
	m_cursor = clamp( e.cursorBefore );
	m_anchor = clamp( e.anchorBefore );
	m_redo.push_back( std::move( e ) );
	m_modified = true;
	m_scrollToCursor = true;
}

void TextEditor::redo(){
	if ( m_redo.empty() || m_readOnly )
		return;
	Edit e = std::move( m_redo.back() );
	m_redo.pop_back();
	replace( e.start, endOf( e.start, e.removed ), e.inserted );
	m_cursor = m_anchor = clamp( e.cursorAfter );
	e.typing = false;
	m_undo.push_back( std::move( e ) );
	m_modified = true;
	m_scrollToCursor = true;
}

void TextEditor::moveLines( bool down ){
	if ( m_readOnly )
		return;
	const TextPos a = selectionStart(), b = selectionEnd();
	const int first = a.line;
	const int last = ( hasSelection() && b.col == 0 && b.line > a.line ) ? b.line - 1 : b.line;
	if ( down ? last + 1 >= int( m_lines.size() ) : first == 0 )
		return;
	const int from = down ? first : first - 1;
	const int to = down ? last + 1 : last;
	std::vector<std::string> block( m_lines.begin() + from, m_lines.begin() + to + 1 );
	if ( down )
		std::rotate( block.begin(), block.end() - 1, block.end() );
	else
		std::rotate( block.begin(), block.begin() + 1, block.end() );
	std::string text;
	for ( std::size_t i = 0; i < block.size(); ++i )
		text.append( i == 0 ? "" : "\n" ).append( block[i] );
	const TextPos cursor = m_cursor, anchor = m_anchor;
	edit( { from, 0 }, { to, int( m_lines[to].size() ) }, text );
	const int shift = down ? 1 : -1;
	m_cursor = clamp( { cursor.line + shift, cursor.col } );
	m_anchor = clamp( { anchor.line + shift, anchor.col } );
}

void TextEditor::duplicate(){
	if ( m_readOnly )
		return;
	if ( hasSelection() ) { // the copy goes before: the selection stays on the second one
		const std::string text = selectedText();
		const TextPos a = selectionStart(), b = selectionEnd();
		const bool cursorFirst = m_cursor < m_anchor;
		edit( a, a, text );
		const TextPos newA = endOf( a, text );
		const TextPos newB = b.line == a.line ? TextPos{ newA.line, newA.col + ( b.col - a.col ) } : TextPos{ b.line + ( newA.line - a.line ), b.col };
		m_anchor = cursorFirst ? newB : newA;
		m_cursor = cursorFirst ? newA : newB;
	}
	else {
		const TextPos cursor = m_cursor;
		edit( { cursor.line, 0 }, { cursor.line, 0 }, m_lines[cursor.line] + '\n' );
		m_cursor = m_anchor = { cursor.line + 1, cursor.col };
	}
}

void TextEditor::cutOrCopyLine( bool cut ){
	const int line = m_cursor.line;
	const bool hasNext = line + 1 < int( m_lines.size() );
	ImGui::SetClipboardText( ( m_lines[line] + ( hasNext ? "\n" : "" ) ).c_str() );
	if ( !cut || m_readOnly )
		return;
	if ( hasNext )
		edit( { line, 0 }, { line + 1, 0 }, "" );
	else if ( line > 0 )
		edit( { line - 1, int( m_lines[line - 1].size() ) }, { line, int( m_lines[line].size() ) }, "" );
	else
		edit( { line, 0 }, { line, int( m_lines[line].size() ) }, "" );
}

// ---- cursor --------------------------------------------------------------------------------------------

TextPos TextEditor::left( TextPos pos, bool word ) const {
	if ( pos.col == 0 )
		return pos.line > 0 ? TextPos{ pos.line - 1, int( m_lines[pos.line - 1].size() ) } : pos;
	const std::string& line = m_lines[pos.line];
	if ( !word )
		return { pos.line, pos.col - 1 };
	int col = pos.col;
	while ( col > 0 && std::isspace( (unsigned char)line[col - 1] ) )
		--col;
	if ( col > 0 && isWordChar( line[col - 1] ) )
		while ( col > 0 && isWordChar( line[col - 1] ) )
			--col;
	else if ( col > 0 )
		--col;
	return { pos.line, col };
}

TextPos TextEditor::right( TextPos pos, bool word ) const {
	const std::string& line = m_lines[pos.line];
	if ( pos.col == int( line.size() ) )
		return pos.line + 1 < int( m_lines.size() ) ? TextPos{ pos.line + 1, 0 } : pos;
	if ( !word )
		return { pos.line, pos.col + 1 };
	int col = pos.col;
	if ( isWordChar( line[col] ) )
		while ( col < int( line.size() ) && isWordChar( line[col] ) )
			++col;
	else
		++col;
	while ( col < int( line.size() ) && std::isspace( (unsigned char)line[col] ) )
		++col;
	return { pos.line, col };
}

int TextEditor::visualColumn( int line, int col ) const {
	int v = 0;
	const std::string& text = m_lines[line];
	for ( int i = 0; i < col && i < int( text.size() ); ++i )
		v = text[i] == '\t' ? ( v / c_tabWidth + 1 ) * c_tabWidth : v + 1;
	return v;
}

int TextEditor::columnAt( int line, int visual ) const {
	int v = 0;
	const std::string& text = m_lines[line];
	for ( int i = 0; i < int( text.size() ); ++i ) {
		const int next = text[i] == '\t' ? ( v / c_tabWidth + 1 ) * c_tabWidth : v + 1;
		if ( visual < next )
			return visual - v <= next - visual ? i : i + 1; // the nearer side
		v = next;
	}
	return int( text.size() );
}

void TextEditor::moveTo( TextPos pos, bool extend ){
	m_cursor = clamp( pos );
	if ( !extend )
		m_anchor = m_cursor;
	m_scrollToCursor = true;
}

// ---- colouring -----------------------------------------------------------------------------------------

void TextEditor::colourLines( int last ){
	last = std::min( last, int( m_lines.size() ) - 1 );
	m_colours.resize( m_lines.size() );
	for ( int line = m_colouredLines; line <= last; ++line ) { // a line's state is set by the line before it
		LineColours& colours = m_colours[line];
		if ( line == 0 )
			colours.state = 0;
		colours.spans.clear();
		const std::uint32_t end = colouring ? colouring( m_lines[line], colours.state, colours.spans ) : 0;
		if ( line + 1 < int( m_colours.size() ) )
			m_colours[line + 1].state = end;
	}
	m_colouredLines = std::max( m_colouredLines, last + 1 );
}

std::uint32_t TextEditor::lineState( int line ){
	line = std::clamp( line, 0, int( m_lines.size() ) - 1 );
	if ( line >= m_colouredLines )
		colourLines( line );
	return m_colours[line].state;
}

// ---- completion ----------------------------------------------------------------------------------------

void TextEditor::updateCompletion(){
	m_completions = completion && !m_readOnly && !hasSelection() ? completion( *this, m_cursor ) : std::vector<std::string>();
	m_completionSelected = 0;
	m_completionScroll = true;
}

void TextEditor::acceptCompletion(){
	if ( m_completionSelected < 0 || m_completionSelected >= int( m_completions.size() ) )
		return;
	const std::string completion = m_completions[m_completionSelected];
	const std::string text = completionText ? completionText( completion ) : completion;
	TextPos from = m_cursor;
	const std::string& line = m_lines[m_cursor.line];
	// completing the current word: it is replaced (not for templates, nor completions of the next word)
	if ( text == completion && !completion.empty() && completion[0] != ' ' && from.col > 0 && !std::isspace( (unsigned char)line[from.col - 1] ) )
		while ( from.col > 0 && isWordChar( line[from.col - 1] ) )
			--from.col;
	edit( from, m_cursor, text );
	updateCompletion(); // the next word's completions, as Qt
}

// ---- keyboard ------------------------------------------------------------------------------------------

void TextEditor::handleKeyboard( bool& changed, int pageLines ){
	const ImGuiIO& io = ImGui::GetIO();
	const bool mac = io.ConfigMacOSXBehaviors;
	const bool cmd = io.KeyCtrl; // Cmd on macOS
	const bool alt = io.KeyAlt;
	const bool shift = io.KeyShift;
	const bool wordMod = mac ? alt : cmd;
	const auto pressed = []( ImGuiKey key ){ return ImGui::IsKeyPressed( key, true ); };
	const std::size_t undoSize = m_undo.size(), redoSize = m_redo.size();
	const bool modifiedBefore = m_modified;

	if ( !m_completions.empty() ) {
		const int count = int( m_completions.size() );
		if ( pressed( ImGuiKey_DownArrow ) && !alt ) {
			m_completionSelected = ( m_completionSelected + 1 ) % count;
			m_completionScroll = true;
			return;
		}
		if ( pressed( ImGuiKey_UpArrow ) && !alt ) {
			m_completionSelected = ( m_completionSelected + count - 1 ) % count;
			m_completionScroll = true;
			return;
		}
		if ( pressed( ImGuiKey_Enter ) || pressed( ImGuiKey_KeypadEnter ) || pressed( ImGuiKey_Tab ) ) {
			acceptCompletion();
			changed = true;
			return;
		}
		if ( pressed( ImGuiKey_Escape ) ) {
			m_completions.clear();
			return;
		}
	}

	bool moved = true;
	if ( pressed( ImGuiKey_LeftArrow ) ) {
		if ( mac && cmd )
			moveTo( { m_cursor.line, 0 }, shift );
		else if ( hasSelection() && !shift && !wordMod )
			moveTo( selectionStart(), false );
		else
			moveTo( left( m_cursor, wordMod ), shift );
		m_preferredX = -1;
	}
	else if ( pressed( ImGuiKey_RightArrow ) ) {
		if ( mac && cmd )
			moveTo( { m_cursor.line, int( m_lines[m_cursor.line].size() ) }, shift );
		else if ( hasSelection() && !shift && !wordMod )
			moveTo( selectionEnd(), false );
		else
			moveTo( right( m_cursor, wordMod ), shift );
		m_preferredX = -1;
	}
	else if ( ( pressed( ImGuiKey_UpArrow ) || pressed( ImGuiKey_DownArrow ) ) && alt && !cmd ) {
		moveLines( ImGui::IsKeyPressed( ImGuiKey_DownArrow, true ) );
	}
	else if ( pressed( ImGuiKey_UpArrow ) || pressed( ImGuiKey_DownArrow ) || pressed( ImGuiKey_PageUp ) || pressed( ImGuiKey_PageDown ) ) {
		const bool down = ImGui::IsKeyPressed( ImGuiKey_DownArrow, true ) || ImGui::IsKeyPressed( ImGuiKey_PageDown, true );
		const bool page = ImGui::IsKeyPressed( ImGuiKey_PageUp, true ) || ImGui::IsKeyPressed( ImGuiKey_PageDown, true );
		if ( mac && cmd && !page ) {
			moveTo( down ? TextPos{ int( m_lines.size() ) - 1, int( m_lines.back().size() ) } : TextPos{}, shift );
		}
		else {
			if ( m_preferredX < 0 )
				m_preferredX = visualColumn( m_cursor.line, m_cursor.col );
			const int line = std::clamp( m_cursor.line + ( down ? 1 : -1 ) * ( page ? pageLines : 1 ), 0, int( m_lines.size() ) - 1 );
			const int preferred = m_preferredX;
			if ( line == m_cursor.line ) // first or last line: to its end
				moveTo( { line, down ? int( m_lines[line].size() ) : 0 }, shift );
			else
				moveTo( { line, columnAt( line, preferred ) }, shift );
			m_preferredX = preferred;
		}
	}
	else if ( pressed( ImGuiKey_Home ) ) {
		moveTo( cmd && !mac ? TextPos{} : TextPos{ m_cursor.line, 0 }, shift );
		m_preferredX = -1;
	}
	else if ( pressed( ImGuiKey_End ) ) {
		moveTo( cmd && !mac ? TextPos{ int( m_lines.size() ) - 1, int( m_lines.back().size() ) } : TextPos{ m_cursor.line, int( m_lines[m_cursor.line].size() ) }, shift );
		m_preferredX = -1;
	}
	else {
		moved = false;
	}
	if ( moved ) {
		m_completions.clear();
		changed |= m_undo.size() != undoSize; // moved lines
		return;
	}

	bool typed = false;
	if ( pressed( ImGuiKey_Backspace ) ) {
		if ( hasSelection() )
			deleteSelection();
		else
			edit( mac && cmd ? TextPos{ m_cursor.line, 0 } : left( m_cursor, wordMod ), m_cursor, "" );
		typed = true;
	}
	else if ( pressed( ImGuiKey_Delete ) ) {
		if ( hasSelection() )
			deleteSelection();
		else
			edit( m_cursor, mac && cmd ? TextPos{ m_cursor.line, int( m_lines[m_cursor.line].size() ) } : right( m_cursor, wordMod ), "" );
	}
	else if ( pressed( ImGuiKey_Enter ) || pressed( ImGuiKey_KeypadEnter ) ) {
		insert( "\n" );
		m_completions.clear();
	}
	else if ( pressed( ImGuiKey_Tab ) && !cmd && !alt ) {
		insert( "\t", true );
	}
	else if ( pressed( ImGuiKey_Escape ) ) {
		m_completions.clear();
	}
	else if ( cmd && !alt ) {
		if ( ImGui::IsKeyPressed( ImGuiKey_A, false ) ) {
			select( {}, { int( m_lines.size() ) - 1, int( m_lines.back().size() ) } );
			m_scrollToCursor = false;
		}
		else if ( ImGui::IsKeyPressed( ImGuiKey_C, false ) || ImGui::IsKeyPressed( ImGuiKey_Insert, false ) ) {
			if ( hasSelection() )
				ImGui::SetClipboardText( selectedText().c_str() );
			else
				cutOrCopyLine( false );
		}
		else if ( ImGui::IsKeyPressed( ImGuiKey_X, false ) ) {
			if ( hasSelection() ) {
				ImGui::SetClipboardText( selectedText().c_str() );
				deleteSelection();
			}
			else {
				cutOrCopyLine( true );
			}
		}
		else if ( ImGui::IsKeyPressed( ImGuiKey_V, true ) ) {
			if ( const char* clipboard = ImGui::GetClipboardText() ) {
				std::string text;
				for ( const char* c = clipboard; *c != '\0'; ++c )
					if ( *c != '\r' )
						text += *c;
				insert( text );
			}
			m_completions.clear();
		}
		else if ( ImGui::IsKeyPressed( ImGuiKey_Z, true ) ) {
			shift ? redo() : undo();
			m_completions.clear();
		}
		else if ( ImGui::IsKeyPressed( ImGuiKey_Y, true ) && !mac ) {
			redo();
			m_completions.clear();
		}
		else if ( ImGui::IsKeyPressed( ImGuiKey_D, true ) ) {
			duplicate();
			m_completions.clear();
		}
	}

	if ( !cmd ) {
		for ( const ImWchar c : io.InputQueueCharacters ) {
			if ( c >= 32 && c < 256 && c != 127 ) { // Latin-1
				insert( std::string( 1, char( c ) ), true );
				typed = true;
			}
		}
	}
	if ( typed )
		updateCompletion();
	changed |= m_undo.size() != undoSize || m_redo.size() != redoSize || m_modified != modifiedBefore;
}

// ---- drawing -------------------------------------------------------------------------------------------

bool TextEditor::draw( const char* id, const ImVec2& size ){
	ImGuiContext& g = *ImGui::GetCurrentContext();
	const ImGuiIO& io = ImGui::GetIO();
	const float fontSize = std::round( ImGui::GetFontSize() * m_zoom );
	ImFont* font = UI_monospaceFont();

	ImGui::PushStyleColor( ImGuiCol_ChildBg, background );
	ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( 0, 0 ) );
	const bool zooming = io.KeyCtrl && ImGui::IsMouseHoveringRect( ImGui::GetCursorScreenPos(),
	                         ImVec2( ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x, ImGui::GetCursorScreenPos().y + ImGui::GetContentRegionAvail().y ) );
	ImGui::BeginChild( id, size, ImGuiChildFlags_Borders,
	                   ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoNavInputs | ( zooming ? ImGuiWindowFlags_NoScrollWithMouse : 0 ) );
	ImGui::PopStyleVar();
	ImGuiWindow* window = ImGui::GetCurrentWindow();
	ImGui::PushFont( font, fontSize );

	const float charWidth = font->CalcTextSizeA( fontSize, FLT_MAX, 0, "M" ).x;
	const float lineHeight = std::round( fontSize * 1.25f );
	const int lineCount = int( m_lines.size() );
	const int digits = 1 + int( std::log10( std::max( 1, lineCount ) ) );
	const float gutter = charWidth * ( digits + 2 );
	const float padding = charWidth * 0.5f;

	// the scrolled area
	int widest = 0;
	for ( int line = 0; line < lineCount; ++line )
		widest = std::max( widest, visualColumn( line, int( m_lines[line].size() ) ) );
	ImGui::SetCursorPos( ImVec2( 0, 0 ) );
	ImGui::Dummy( ImVec2( gutter + padding + ( widest + 2 ) * charWidth, lineCount * lineHeight + lineHeight ) );

	const ImRect inner = window->InnerRect;
	const ImVec2 origin( window->Pos.x + gutter + padding - window->Scroll.x, window->Pos.y - window->Scroll.y );
	const ImGuiID itemId = window->GetID( "##text" );
	ImGui::KeepAliveID( itemId );
	const bool hovered = ImGui::IsWindowHovered() && inner.Contains( io.MousePos ) && io.MousePos.x >= window->Pos.x + gutter;
	if ( hovered )
		ImGui::SetMouseCursor( ImGuiMouseCursor_TextInput );

	const auto positionAt = [&]( const ImVec2& mouse ){
		const int line = std::clamp( int( std::floor( ( mouse.y - origin.y ) / lineHeight ) ), 0, lineCount - 1 );
		const int visual = std::max( 0, int( std::round( ( mouse.x - origin.x ) / charWidth ) ) );
		return TextPos{ line, columnAt( line, visual ) };
	};

	// the completion list drawn last frame: clicks on it
	static ImRect s_completionRect;
	static int s_completionHovered = -1;
	bool changed = false;

	const bool activate = std::exchange( m_focusRequested, false ) || ( hovered && ImGui::IsMouseClicked( ImGuiMouseButton_Left ) );
	if ( activate ) {
		ImGui::SetActiveID( itemId, window );
		ImGui::SetFocusID( itemId, window );
		ImGui::FocusWindow( window );
	}
	const bool active = g.ActiveId == itemId;
	if ( active ) {
		ImGui::SetActiveIdUsingAllKeyboardKeys();
		if ( ImGui::IsMouseClicked( ImGuiMouseButton_Left ) && !m_completions.empty() && s_completionRect.Contains( io.MousePos ) ) {
			if ( s_completionHovered >= 0 ) {
				m_completionSelected = s_completionHovered;
				acceptCompletion();
				changed = true;
			}
		}
		else if ( hovered && ImGui::IsMouseClicked( ImGuiMouseButton_Left ) ) {
			const TextPos pos = positionAt( io.MousePos );
			if ( ImGui::IsMouseDoubleClicked( ImGuiMouseButton_Left ) ) { // the word
				const std::string& line = m_lines[pos.line];
				int a = pos.col, b = pos.col;
				if ( b < int( line.size() ) && isWordChar( line[b] ) ) {
					while ( a > 0 && isWordChar( line[a - 1] ) )
						--a;
					while ( b < int( line.size() ) && isWordChar( line[b] ) )
						++b;
				}
				else if ( b < int( line.size() ) ) {
					++b;
				}
				m_anchor = { pos.line, a };
				m_cursor = { pos.line, b };
			}
			else {
				moveTo( pos, io.KeyShift );
				m_dragging = true;
			}
			m_preferredX = -1;
			m_completions.clear();
		}
		else if ( ImGui::IsMouseClicked( ImGuiMouseButton_Left ) && !hovered && !ImGui::IsWindowHovered() ) {
			ImGui::ClearActiveID(); // a click elsewhere
		}
		if ( m_dragging ) {
			if ( ImGui::IsMouseDown( ImGuiMouseButton_Left ) ) {
				moveTo( positionAt( io.MousePos ), true );
				m_scrollToCursor = false;
				if ( io.MousePos.y < inner.Min.y )
					ImGui::SetScrollY( window->Scroll.y - lineHeight );
				else if ( io.MousePos.y > inner.Max.y )
					ImGui::SetScrollY( window->Scroll.y + lineHeight );
			}
			else {
				m_dragging = false;
			}
		}
		const int pageLines = std::max( 1, int( inner.GetHeight() / lineHeight ) - 1 );
		if ( g.ActiveId == itemId )
			handleKeyboard( changed, pageLines );
	}
	else {
		m_dragging = false;
	}

	if ( zooming && io.MouseWheel != 0 ) {
		m_zoom = std::clamp( m_zoom * ( io.MouseWheel > 0 ? 1.1f : 1 / 1.1f ), 0.5f, 4.f );
	}

	// scroll to the cursor
	const float cursorY = m_cursor.line * lineHeight;
	const float cursorX = gutter + padding + visualColumn( m_cursor.line, m_cursor.col ) * charWidth;
	if ( std::exchange( m_scrollToCursor, false ) ) {
		const float height = inner.GetHeight(), width = inner.GetWidth();
		if ( std::exchange( m_scrollTop, false ) )
			ImGui::SetScrollY( std::max( 0.f, cursorY - lineHeight ) );
		else if ( cursorY < window->Scroll.y )
			ImGui::SetScrollY( cursorY );
		else if ( cursorY + lineHeight > window->Scroll.y + height )
			ImGui::SetScrollY( cursorY + lineHeight - height );
		if ( cursorX - gutter - padding < window->Scroll.x )
			ImGui::SetScrollX( std::max( 0.f, cursorX - gutter - padding - charWidth * 4 ) );
		else if ( cursorX + charWidth > window->Scroll.x + width )
			ImGui::SetScrollX( cursorX + charWidth * 4 - width );
	}

	// the lines in view
	const int first = std::clamp( int( window->Scroll.y / lineHeight ), 0, lineCount - 1 );
	const int last = std::clamp( int( ( window->Scroll.y + inner.GetHeight() ) / lineHeight ) + 1, 0, lineCount - 1 );
	colourLines( last );
	ImDrawList* draw = window->DrawList;
	const TextPos selA = selectionStart(), selB = selectionEnd();
	const ImU32 selectionColour = ImGui::GetColorU32( ImGuiCol_TextSelectedBg );
	std::vector<ImU32> colours;
	for ( int line = first; line <= last; ++line ) {
		const std::string& text = m_lines[line];
		const float y = origin.y + line * lineHeight;
		const auto xOf = [&]( int col ){ return origin.x + visualColumn( line, col ) * charWidth; };
		if ( line == m_cursor.line ) // the current line, framed as Qt
			draw->AddRect( ImVec2( window->Pos.x, y ), ImVec2( inner.Max.x, y + lineHeight ), lighter( background, 1.5f ) );
		if ( hasSelection() && line >= selA.line && line <= selB.line ) {
			const float x0 = xOf( line == selA.line ? selA.col : 0 );
			const float x1 = line == selB.line ? xOf( selB.col ) : xOf( int( text.size() ) ) + charWidth; // the line end too
			draw->AddRectFilled( ImVec2( x0, y ), ImVec2( x1, y + lineHeight ), selectionColour );
		}
		colours.assign( text.size(), foreground );
		for ( const TextSpan& span : m_colours[line].spans ) {
			const int end = std::min( int( text.size() ), span.start + span.length );
			for ( int i = std::max( 0, span.start ); i < end; ++i )
				colours[i] = span.color;
			if ( span.background != 0 && end > span.start )
				draw->AddRectFilled( ImVec2( xOf( span.start ), y ), ImVec2( xOf( end ), y + lineHeight ), span.background );
		}
		const float textY = y + ( lineHeight - fontSize ) / 2;
		for ( int i = 0; i < int( text.size() ); ) { // runs of one colour, without tabs
			if ( text[i] == '\t' ) {
				++i;
				continue;
			}
			int j = i + 1;
			while ( j < int( text.size() ) && text[j] != '\t' && colours[j] == colours[i] )
				++j;
			const std::string run = utf8( std::string_view( text ).substr( i, j - i ) );
			draw->AddText( font, fontSize, ImVec2( xOf( i ), textY ), colours[i], run.c_str(), run.c_str() + run.size() );
			i = j;
		}
	}
	if ( active ) {
		const ImVec2 at( origin.x + visualColumn( m_cursor.line, m_cursor.col ) * charWidth, origin.y + cursorY );
		draw->AddLine( at, ImVec2( at.x, at.y + lineHeight ), foreground, 1.5f );
		ImGuiPlatformImeData* ime = &g.PlatformImeData; // the editor's shortcuts stay off while typing
		ime->WantVisible = true;
		ime->WantTextInput = true;
		ime->InputPos = ImVec2( at.x - 1, at.y );
		ime->InputLineHeight = lineHeight;
		ime->ViewportId = window->Viewport->ID;
	}

	// line numbers, over the text scrolled sideways
	draw->AddRectFilled( window->Pos, ImVec2( window->Pos.x + gutter, inner.Max.y ), lighter( background, 1.28f ) );
	for ( int line = first; line <= last; ++line ) {
		char number[16];
		const int length = snprintf( number, sizeof( number ), "%d", line + 1 );
		const float y = origin.y + line * lineHeight + ( lineHeight - fontSize ) / 2;
		draw->AddText( font, fontSize, ImVec2( window->Pos.x + gutter - charWidth * ( length + 1 ), y ), IM_COL32( 128, 128, 128, 255 ), number, number + length );
	}

	// the completion list, under the cursor
	s_completionRect = ImRect();
	s_completionHovered = -1;
	if ( active && !m_completions.empty() ) {
		float width = 0;
		for ( const std::string& c : m_completions )
			width = std::max( width, font->CalcTextSizeA( fontSize, FLT_MAX, 0, c.c_str() ).x );
		const int rows = std::min( c_completionRows, int( m_completions.size() ) );
		const ImGuiStyle& style = ImGui::GetStyle();
		const ImVec2 listSize( width + style.WindowPadding.x * 2 + style.ScrollbarSize, rows * lineHeight + style.WindowPadding.y * 2 );
		ImVec2 pos( origin.x + visualColumn( m_cursor.line, m_cursor.col ) * charWidth, origin.y + cursorY + lineHeight );
		const ImGuiViewport* viewport = window->Viewport;
		if ( pos.y + listSize.y > viewport->WorkPos.y + viewport->WorkSize.y )
			pos.y -= listSize.y + lineHeight;
		ImGui::SetNextWindowPos( pos );
		ImGui::SetNextWindowSize( listSize );
		ImGui::SetNextWindowViewport( viewport->ID );
		ImGui::Begin( "##texteditor completion", nullptr,
		              ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings
		            | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoMouseInputs );
		ImGui::BringWindowToDisplayFront( ImGui::GetCurrentWindow() );
		s_completionRect = ImGui::GetCurrentWindow()->Rect();
		for ( int i = 0; i < int( m_completions.size() ); ++i ) {
			const ImVec2 rowMin = ImGui::GetCursorScreenPos();
			ImGui::Selectable( m_completions[i].c_str(), i == m_completionSelected, 0, ImVec2( 0, lineHeight - style.ItemSpacing.y ) );
			if ( ImRect( rowMin, ImVec2( rowMin.x + listSize.x, rowMin.y + lineHeight ) ).Contains( io.MousePos ) && s_completionRect.Contains( io.MousePos ) )
				s_completionHovered = i;
			if ( i == m_completionSelected && m_completionScroll )
				ImGui::SetScrollHereY();
		}
		m_completionScroll = false;
		ImGui::End();
	}

	ImGui::PopFont();
	ImGui::EndChild();
	ImGui::PopStyleColor();
	return changed;
}
