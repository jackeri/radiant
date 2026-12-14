/*
   Keyboard shortcut: one key plus modifiers, independent of the UI toolkit.

   Text form is Qt's portable QKeySequence text ("Ctrl+Shift+A", "Num+7", "Num++", "Esc", "PgUp"), so
   shortcut strings in code and in shortcuts.ini keep working. "Ctrl" is the primary modifier: Command on
   macOS, as with Qt.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include <compare> // defaulted operator<=>
#include <cstring>
#include <string>

class Shortcut
{
public:
	enum Modifier : unsigned int
	{
		Ctrl = 1,
		Alt = 2,
		Shift = 4,
		Meta = 8,
		Keypad = 16,
	};

	/// Keys: printable ASCII keys use their (uppercase) character code; named keys use the values below.
	enum Key : unsigned int
	{
		None = 0,
		Escape = 0x100, Tab, Backspace, Return, Enter, Insert, Delete, Pause, Print,
		Home, End, Left, Up, Right, Down, PageUp, PageDown, Space,
		F1 = 0x200, // F1 .. F35 are consecutive
	};

	constexpr Shortcut() = default;
	constexpr Shortcut( unsigned int key, unsigned int modifiers ) : m_key( key ), m_modifiers( modifiers ){
	}
	/// Parses the text form; an unknown key gives an invalid shortcut.
	explicit Shortcut( const char* text ){
		parse( text );
	}

	unsigned int key() const {
		return m_key;
	}
	unsigned int modifiers() const {
		return m_modifiers;
	}
	bool isValid() const {
		return m_key != None;
	}

	/// Text form, empty if invalid.
	std::string toString() const {
		if ( !isValid() ) {
			return {};
		}
		std::string text;
		if ( m_modifiers & Ctrl ) text += "Ctrl+";
		if ( m_modifiers & Alt ) text += "Alt+";
		if ( m_modifiers & Shift ) text += "Shift+";
		if ( m_modifiers & Meta ) text += "Meta+";
		if ( m_modifiers & Keypad ) text += "Num+";
		text += keyName( m_key );
		return text;
	}

	friend bool operator==( const Shortcut&, const Shortcut& ) = default;
	friend auto operator<=>( const Shortcut&, const Shortcut& ) = default;

private:
	unsigned int m_key = None;
	unsigned int m_modifiers = 0;

	struct NamedKey { const char* name; unsigned int key; };
	// The first name of a key is the one written by toString() (Qt's portable name).
	static constexpr NamedKey c_namedKeys[] = {
		{ "Esc", Escape }, { "Escape", Escape },
		{ "Tab", Tab },
		{ "Backspace", Backspace },
		{ "Return", Return },
		{ "Enter", Enter },
		{ "Ins", Insert }, { "Insert", Insert },
		{ "Del", Delete }, { "Delete", Delete },
		{ "Pause", Pause },
		{ "Print", Print },
		{ "Home", Home },
		{ "End", End },
		{ "Left", Left },
		{ "Up", Up },
		{ "Right", Right },
		{ "Down", Down },
		{ "PgUp", PageUp }, { "PageUp", PageUp },
		{ "PgDown", PageDown }, { "PageDown", PageDown },
		{ "Space", Space },
	};

	static bool equalNoCase( const char* a, std::size_t length, const char* b ){
		if ( std::strlen( b ) != length ) {
			return false;
		}
		for ( std::size_t i = 0; i < length; ++i ) {
			char x = a[i], y = b[i];
			if ( x >= 'a' && x <= 'z' ) x -= 'a' - 'A';
			if ( y >= 'a' && y <= 'z' ) y -= 'a' - 'A';
			if ( x != y ) {
				return false;
			}
		}
		return true;
	}

	static std::string keyName( unsigned int key ){
		if ( key >= F1 && key < F1 + 35 ) {
			return "F" + std::to_string( key - F1 + 1 );
		}
		for ( const NamedKey& named : c_namedKeys ) {
			if ( named.key == key ) {
				return named.name;
			}
		}
		return std::string( 1, char( key ) );
	}

	static unsigned int parseKey( const char* name, std::size_t length ){
		if ( length == 1 ) {
			const char c = name[0];
			if ( c >= 'a' && c <= 'z' ) {
				return c - ( 'a' - 'A' );
			}
			return ( c > ' ' && c < 127 ) ? static_cast<unsigned char>( c ) : static_cast<unsigned int>( None );
		}
		if ( ( name[0] == 'F' || name[0] == 'f' ) && length <= 3 ) {
			int number = 0;
			for ( std::size_t i = 1; i < length; ++i ) {
				if ( name[i] < '0' || name[i] > '9' ) {
					number = 0;
					break;
				}
				number = number * 10 + ( name[i] - '0' );
			}
			if ( number >= 1 && number <= 35 ) {
				return F1 + number - 1;
			}
		}
		for ( const NamedKey& named : c_namedKeys ) {
			if ( equalNoCase( name, length, named.name ) ) {
				return named.key;
			}
		}
		return None;
	}

	void parse( const char* text ){
		m_key = None;
		m_modifiers = 0;
		if ( text == nullptr || *text == '\0' ) {
			return;
		}
		// tokens separated by '+'; the key is the last token, and may itself be "+" ("Num++")
		const char* tokenStart = text;
		const char* end = text + std::strlen( text );
		while ( true ) {
			const char* plus = std::strchr( tokenStart, '+' );
			if ( plus == nullptr || plus == tokenStart || plus + 1 == end ) {
				// last token: up to the end ("+" when the text ends in "++" or is "+")
				const std::size_t length = ( plus == tokenStart && plus + 1 == end ) ? 1 : end - tokenStart;
				m_key = parseKey( tokenStart, length );
				if ( m_key == None ) {
					m_modifiers = 0;
				}
				return;
			}
			const std::size_t length = plus - tokenStart;
			if ( equalNoCase( tokenStart, length, "Ctrl" ) ) m_modifiers |= Ctrl;
			else if ( equalNoCase( tokenStart, length, "Alt" ) ) m_modifiers |= Alt;
			else if ( equalNoCase( tokenStart, length, "Shift" ) ) m_modifiers |= Shift;
			else if ( equalNoCase( tokenStart, length, "Meta" ) ) m_modifiers |= Meta;
			else if ( equalNoCase( tokenStart, length, "Num" ) ) m_modifiers |= Keypad;
			else {
				m_modifiers = 0; // unknown modifier: invalid
				return;
			}
			tokenStart = plus + 1;
		}
	}
};

/// Writes the text form to a radiant text stream.
template<typename TextOutputStreamType>
TextOutputStreamType& ostream_write( TextOutputStreamType& ostream, const Shortcut& shortcut ){
	return ostream << shortcut.toString().c_str();
}
