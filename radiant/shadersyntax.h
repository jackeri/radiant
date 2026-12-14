/*
   Copyright (C) 2001-2006, William Joseph.
   All Rights Reserved.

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

/// \file
/// The shader language of the shader editor, without UI (moved from the Qt editor's qtdialogs.cpp): the
/// directives with their arguments, colours and manual pages, shader templates, the texture path tree,
/// and line colouring, completion and manual links built on them.

#pragma once

#include "string/string.h"

#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// RGB 0-255; invalid (negative): the argument is a colour (%c %c %c), shown in its own colour
struct ShaderColor
{
	int r = -1, g = -1, b = -1;
	constexpr bool valid() const {
		return r >= 0;
	}
};

namespace ShaderColors
{
inline constexpr ShaderColor foreground{ 255, 255, 255 };
inline constexpr ShaderColor background{ 46, 52, 54 };
inline constexpr ShaderColor comment{ 128, 128, 128 };
inline constexpr ShaderColor shaderName{ 249, 174, 88 };
inline constexpr ShaderColor brace{ 248, 228, 0 };
inline constexpr ShaderColor braceLv1{ 248, 228, 0 };
inline constexpr ShaderColor braceLv2{ 236, 44, 215 };
inline constexpr ShaderColor numbers{ 172, 214, 167 };
inline constexpr ShaderColor color3f{}; // invalid color to pass info that it's color3f
inline constexpr ShaderColor keyLv1{ 95, 141, 187 };  // build time keys
inline constexpr ShaderColor keyLv1E{ 85, 111, 214 }; // engine runtime keys
inline constexpr ShaderColor keyLv2{ 77, 172, 179 };  // stages
inline constexpr ShaderColor value{ 196, 146, 188 };
inline constexpr ShaderColor path{ 178, 168, 96 };
}

inline constexpr char c_float_regex[] = "[+-]?(?:[0-9]*[.])?[0-9]+"; // (?:) - non capturing group
inline constexpr char c_int_regex[] = "[+-]?\\d+";

struct ShaderFormat{
	const char * const key;
	const char * const page;
	const ShaderColor color{};
	std::vector<const char *> values{};
	const ShaderColor valuesColor = ShaderColors::value;
};
/* Legend:
%s = one of $values, generic string, if $values is empty //latter possibly not supported in completer
%t = texture path
%p = generic path
%f = float
%с = float of color3f
%i = int
*/
extern const std::vector<ShaderFormat> g_shaderGeneralFormats; ///< directives inside a shader
extern const std::vector<ShaderFormat> g_shaderStageFormats;   ///< directives inside a stage

struct ShaderTemplate
{
	const char* name;
	const char* text;
};
/// offered after a shader's opening brace
extern const std::vector<ShaderTemplate> g_shaderTemplates;

enum EShaderDepth
{
	eShaderDepth0 = 512, //shader names
	eShaderDepth1 = 513, //general directives
	eShaderDepth2 = 514, //stages
};

/// texture paths of the file system, for completion
class TexTree
{
public:
	struct Prefix{ const char *prefix; };
	struct Compare{
		using is_transparent = void;

		bool operator()( const TexTree& texTree, const TexTree& texTree2 ) const {
			return string_less_nocase( texTree.m_name.c_str(), texTree2.m_name.c_str() );
		}
		bool operator()( const TexTree& texTree, const char *name ) const {
			return string_less_nocase( texTree.m_name.c_str(), name );
		}
		bool operator()( const char *name, const TexTree& texTree ) const {
			return string_less_nocase( name, texTree.m_name.c_str() );
		}
		bool operator()( const TexTree& texTree, const Prefix prefix ) const {
			return string_compare_nocase_n( texTree.m_name.c_str(), prefix.prefix, strlen( prefix.prefix ) ) < 0;
		}
		bool operator()( const Prefix prefix, const TexTree& texTree ) const {
			return string_compare_nocase_n( texTree.m_name.c_str(), prefix.prefix, strlen( prefix.prefix ) ) > 0;
		}
		bool operator()( const TexTree& texTree, const StringRange range ) const {
			return string_compare_nocase_n( texTree.m_name.c_str(), range.data(), range.size() ) < 0;
		}
		bool operator()( const StringRange range, const TexTree& texTree ) const {
			return string_compare_nocase_n( texTree.m_name.c_str(), range.data(), range.size() ) > 0;
		}
	};

	const CopiedString m_name;
	TexTree() = default;
	TexTree( const StringRange range ) : m_name( range ){
	}
	TexTree( const char *name ) : m_name( name ){
	}
	mutable std::set<TexTree, Compare> m_children;
	void insert( const char* filepath ) const {
		if( const char* slash = strchr( filepath, '/' ) ){
			m_children.emplace( StringRange( filepath, slash ) ).first->insert( slash + 1 );
		}
		else{
			m_children.emplace( filepath );
		}
	}

	std::pair<decltype( m_children )::const_iterator, decltype( m_children )::const_iterator>
	find( const char *filepath ) const {
		if( const char* slash = strchr( filepath, '/' ) ){
			if( const auto it = m_children.find( StringRange( filepath, slash ) ); it != m_children.cend() ){
				return it->find( ++slash );
			}
			else{
				return { m_children.cend(), m_children.cend() };
			}
		}
		else{
			return m_children.equal_range( Prefix{ filepath } );
		}
	}

	bool isLeaf() const {
		return m_children.empty();
	}
};

/// fills \p texTree with the images of textures/, models/ and env/ (paths without extension)
void TexTree_construct( TexTree& texTree );


// ---- without Qt: colouring, completion and manual links (the ImGui editor) -------------------------------

/// the colouring state at the end of a line, the start of the next
struct ShaderLineState
{
	short depth = eShaderDepth0;
	bool comment = false; ///< in an unclosed /* comment
	bool operator==( const ShaderLineState& ) const = default;
};

struct ShaderSpan
{
	int start, length;
	ShaderColor color;     ///< invalid: a colour argument, shown on \p background
	float background[3];   ///< the argument's colour, normalised
};

/// Colours \p line, which starts in state \p state; returns the state at its end. Later spans cover earlier
/// ones. \p format: the directive the line matched, or null.
ShaderLineState ShaderSyntax_highlight( std::string_view line, ShaderLineState state, std::vector<ShaderSpan>& spans, const ShaderFormat** format );

/// The completions offered for \p lineToCursor (the line up to the cursor) at block depth \p depth (the
/// line's state); \p texTree is filled on first use. A shared prefix of more than three is offered alone.
std::vector<std::string> ShaderSyntax_complete( std::string_view lineToCursor, int depth, TexTree& texTree );

/// The text inserted for \p completion: a template's text, else the completion.
const char* ShaderSyntax_completionText( const char* completion );

/// the shader manual page (with its #anchor) describing \p format, as used on \p line
std::string ShaderSyntax_manualPage( const ShaderFormat& format, std::string_view line );
