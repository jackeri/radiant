/*
   A text editor widget for ImGui (Qt: QPlainTextEdit), for the shader editor: monospace text with
   coloured spans, line numbers, the current line framed, selection, undo, clipboard, a completion list
   at the cursor, and the line commands of the Qt shader editor.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "imgui.h"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

struct TextPos
{
	int line = 0, col = 0; ///< col: byte in the line
	auto operator<=>( const TextPos& ) const = default;
};

struct TextSpan
{
	int start, length;
	ImU32 color;
	ImU32 background = 0; ///< 0: none
};

class TextEditor
{
public:
	/// Colours \p line, which starts in \p state; returns the state at its end (the next line's start).
	using Colouring = std::function<std::uint32_t( std::string_view line, std::uint32_t state, std::vector<TextSpan>& spans )>;
	/// The completions offered with the cursor at \p pos (after typing); empty: none.
	using Completion = std::function<std::vector<std::string>( const TextEditor& editor, TextPos pos )>;
	/// The text inserted for a chosen completion (a template's text, else the completion itself).
	using CompletionText = std::function<std::string( const std::string& completion )>;

	Colouring colouring;
	Completion completion;
	CompletionText completionText;
	ImU32 foreground = IM_COL32( 255, 255, 255, 255 );
	ImU32 background = IM_COL32( 46, 52, 54, 255 );

	void setText( std::string_view text ); ///< "\r\n" becomes "\n"; clears undo and the modified flag
	std::string text() const;
	const std::vector<std::string>& lines() const {
		return m_lines;
	}
	bool modified() const {
		return m_modified;
	}
	void setModified( bool modified ){
		m_modified = modified;
	}
	void setReadOnly( bool readOnly ){
		m_readOnly = readOnly;
	}

	TextPos cursor() const {
		return m_cursor;
	}
	bool hasSelection() const {
		return m_anchor != m_cursor;
	}
	TextPos selectionStart() const {
		return std::min( m_anchor, m_cursor );
	}
	TextPos selectionEnd() const {
		return std::max( m_anchor, m_cursor );
	}
	std::string selectedText() const;
	/// Selects from \p anchor to \p cursor and scrolls to it; \p atTop: the cursor's line near the top.
	void select( TextPos anchor, TextPos cursor, bool atTop = false );
	/// takes the keyboard in the next frame
	void focus(){
		m_focusRequested = true;
	}

	int offset( TextPos pos ) const;     ///< in text()
	TextPos position( int offset ) const; ///< of an offset in text()
	/// the colouring state at the start of \p line (lines before it are coloured if needed)
	std::uint32_t lineState( int line );

	/// draws it in a child window of \p size; returns true if the text changed in this frame
	bool draw( const char* id, const ImVec2& size );

private:
	std::vector<std::string> m_lines{ std::string() };
	TextPos m_cursor, m_anchor;
	int m_preferredX = -1; ///< column (in characters) kept when moving up and down
	bool m_modified = false;
	bool m_readOnly = false;
	bool m_focusRequested = false;
	bool m_scrollToCursor = false;
	bool m_scrollTop = false;
	bool m_dragging = false;
	float m_zoom = 1.f;

	struct Edit
	{
		TextPos start;
		std::string removed, inserted;
		TextPos cursorBefore, anchorBefore, cursorAfter;
		bool typing; ///< typed characters: merged into one step
	};
	std::vector<Edit> m_undo, m_redo;

	struct LineColours
	{
		std::uint32_t state = 0; ///< at the start of the line
		std::vector<TextSpan> spans;
	};
	std::vector<LineColours> m_colours; ///< valid before m_colouredLines
	int m_colouredLines = 0;

	std::vector<std::string> m_completions;
	int m_completionSelected = 0;
	bool m_completionScroll = false;

	TextPos clamp( TextPos pos ) const;
	TextPos replace( TextPos from, TextPos to, std::string_view text );
	void edit( TextPos from, TextPos to, std::string_view text, bool typing = false );
	void insert( std::string_view text, bool typing = false );
	void deleteSelection();
	void undo();
	void redo();
	void colourLines( int last );

	TextPos left( TextPos pos, bool word ) const;
	TextPos right( TextPos pos, bool word ) const;
	int visualColumn( int line, int col ) const;
	int columnAt( int line, int visual ) const;
	void moveTo( TextPos pos, bool extend );
	void moveLines( bool down );
	void duplicate();
	void cutOrCopyLine( bool cut );

	void updateCompletion();
	void acceptCompletion();
	void handleKeyboard( bool& changed, int pageLines );
};
