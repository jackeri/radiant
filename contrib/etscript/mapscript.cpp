/*
   The map script of Wolfenstein: Enemy Territory.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "mapscript.h"

#include <algorithm>

std::string lowercase( std::string_view text ){
	std::string lower( text );
	for ( char& c : lower )
		if ( c >= 'A' && c <= 'Z' )
			c += 'a' - 'A';
	return lower;
}

namespace
{
/// words, "quoted texts" and braces; skips comments
class Tokens
{
	const std::string_view m_text;
	std::size_t m_pos = 0;
	int m_line = 1;

	char at( std::size_t pos ) const {
		return pos < m_text.size() ? m_text[pos] : '\0';
	}
	/// \returns false if a new line was reached and \p newLines is false
	bool skip( bool newLines ){
		while ( m_pos < m_text.size() ) {
			const char c = m_text[m_pos];
			if ( c == '/' && at( m_pos + 1 ) == '/' ) {
				while ( m_pos < m_text.size() && m_text[m_pos] != '\n' )
					++m_pos;
			}
			else if ( c == '/' && at( m_pos + 1 ) == '*' ) {
				m_pos += 2;
				while ( m_pos < m_text.size() && !( m_text[m_pos] == '*' && at( m_pos + 1 ) == '/' ) )
					m_line += m_text[m_pos++] == '\n';
				m_pos = std::min( m_pos + 2, m_text.size() );
			}
			else if ( c == '\n' ) {
				if ( !newLines )
					return false;
				++m_line;
				++m_pos;
			}
			else if ( static_cast<unsigned char>( c ) <= ' ' ) {
				++m_pos;
			}
			else {
				return true;
			}
		}
		return false;
	}
public:
	bool quoted = false; ///< the last token was in quotes: it is no brace
	explicit Tokens( std::string_view text ) : m_text( text ){
	}
	int line() const {
		return m_line;
	}
	/// \returns false at the end of the text or, without \p newLines, of the line
	bool next( std::string& token, bool newLines = true ){
		token.clear();
		quoted = false;
		if ( !skip( newLines ) )
			return false;
		if ( m_text[m_pos] == '"' ) {
			quoted = true;
			for ( ++m_pos; m_pos < m_text.size() && m_text[m_pos] != '"'; ++m_pos ) {
				m_line += m_text[m_pos] == '\n';
				token += m_text[m_pos];
			}
			++m_pos;
			return true;
		}
		while ( m_pos < m_text.size() && static_cast<unsigned char>( m_text[m_pos] ) > ' ' )
			token += m_text[m_pos++];
		return true;
	}
	bool is( const std::string& token, char brace ) const {
		return !quoted && !token.empty() && token[0] == brace;
	}
};
}

void MapScript::parse( std::string_view text ){
	m_blocks.clear();
	m_error.clear();

	Tokens tokens( text );
	std::string token;
	const auto fail = [&]( const char* expected ){
		m_error = "line " + std::to_string( tokens.line() ) + ": " + expected + " expected"
		        + ( token.empty() ? std::string( ", but the file ends" ) : ", but there is \"" + token + '"' );
	};

	while ( tokens.next( token ) ) {
		if ( lowercase( token ) == "entity" ) // may stand before the name
			continue;
		if ( tokens.is( token, '{' ) || tokens.is( token, '}' ) )
			return fail( "a name" );
		const std::string name = lowercase( token );
		if ( !tokens.next( token ) || !tokens.is( token, '{' ) )
			return fail( "{" );

		Block block;
		while ( true ) {
			if ( !tokens.next( token ) )
				return fail( "}" );
			if ( tokens.is( token, '}' ) )
				break;
			Event event;
			event.name = lowercase( token );
			while ( true ) {
				if ( !tokens.next( token ) )
					return fail( "{" );
				if ( tokens.is( token, '{' ) )
					break;
				if ( !event.parameters.empty() )
					event.parameters += ' ';
				event.parameters += lowercase( token );
			}
			while ( true ) {
				if ( !tokens.next( token ) )
					return fail( "}" );
				if ( tokens.is( token, '}' ) )
					break;
				Action action{ lowercase( token ), {}, tokens.line() };
				if ( action.name == "set" || action.name == "create" || action.name == "delete" ) { // { key value ... }
					if ( !tokens.next( token ) || !tokens.is( token, '{' ) )
						return fail( "{" );
					while ( true ) {
						if ( !tokens.next( token ) )
							return fail( "}" );
						if ( tokens.is( token, '}' ) )
							break;
						action.parameters.push_back( token );
					}
				}
				else {
					while ( tokens.next( token, false ) )
						action.parameters.push_back( token );
				}
				event.actions.push_back( std::move( action ) );
			}
			block.push_back( std::move( event ) );
		}
		m_blocks.emplace( name, std::move( block ) ); // the game takes the first of two with the same name
	}
}

const MapScript::Block* MapScript::find( const std::string& name ) const {
	const auto found = m_blocks.find( name );
	return found != m_blocks.end() ? &found->second : nullptr;
}

bool MapScript::usesAtStart( const std::string& name ) const {
	if ( name.empty() )
		return false;
	const std::string wanted = lowercase( name );
	for ( const auto& [blockName, block] : m_blocks )
		for ( const Event& event : block )
			if ( event.name == "spawn" )
				for ( const Action& action : event.actions )
					if ( action.name == "alertentity" && !action.parameters.empty() && lowercase( action.parameters[0] ) == wanted )
						return true;
	return false;
}

const MapScript::Event* MapScript::findEvent( const Block& block, std::string_view name, std::string_view parameters ){
	const auto found = std::ranges::find_if( block, [&]( const Event& event ){
		return event.name == name && event.parameters == parameters;
	} );
	return found != block.end() ? &*found : nullptr;
}
