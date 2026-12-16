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

#include "shadersyntax.h"

#include "plugin.h"
#include "ifilesystem.h"
#include "iimage.h"
#include "modulesystem.h"
#include "math/vector.h"
#include "stringio.h"
#include "stream/stringstream.h"
#include "os/path.h"

#include <algorithm>
#include <cctype>
#include <regex>

const std::vector<ShaderTemplate> g_shaderTemplates{
	{
		"%map",
R"(
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
}
)"
	},
	{
		"%map-vertex",
R"(
	surfaceparm nolightmap
	{
		map textures/
		rgbGen exactVertex
	}
}
)"
	},
	{
		"%mask",
R"(
	cull none
	{
		map textures/
		alphaFunc GE128
		depthWrite
	}
	{
		map $lightmap
		rgbGen identity
		depthFunc equal
	}
	{
		// same texture once more
		map textures/
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
		depthFunc equal
	}
}
)"
	},
	{
		"%mask-vertex",
R"(
	surfaceparm nolightmap
	cull none
	{
		map textures/
		alphaFunc GE128
		depthWrite
		rgbGen exactVertex
	}
}
)"
	},
	{
		"%blend",
R"(
	cull none
	{
		map textures/
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
	}
	{
		map $lightmap
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
}
)"
	},
	{
		"%remap",
R"(
	// compile time parameter
	surfaceparm slick
	qer_editorimage textures/
	// remap back to original shader
	q3map_remapShader textures/
}
)"
	},
	{
		"%skybox",
R"(
	qer_editorImage env/
	surfaceparm noimpact
	surfaceparm nolightmap
	surfaceparm sky
	q3map_sunExt 1 1 1 85 -43 60 2 16
	q3map_LightMapFilterRadius 0 8
	q3map_skylight 70 4
	nopicmip
	// path without _bk.tga suffix
	skyparms env/
}
)"
	},
};

static const char c_pageGen[] = "01-shader-keywords.html#";
static const char c_pageGlob[] = "02-compiler-keywords.html#";
static const char c_pageSurf[] = "03-surface-parameters.html$";
static const char c_pageQER[] = "01-shader-keywords.html#";
static const char c_pageStage[] = "01-shader-keywords.html#";

static constexpr ShaderColor c_colorKeyLv1 = ShaderColors::keyLv1;
static constexpr ShaderColor c_colorKeyLv1E = ShaderColors::keyLv1E;
static constexpr ShaderColor c_colorKeyLv2 = ShaderColors::keyLv2;

const std::vector<ShaderFormat> g_shaderGeneralFormats{
	{
		"surfaceparm %s", c_pageSurf, c_colorKeyLv1, {
			"alphashadow",
			"antiportal",
			"areaportal",
			"botclip",
			"clusterportal",
			"detail",
			"donotenter",
			"dust",
			"flesh",
			"fog",
			"hint",
			"ladder",
			"lava",
			"lightfilter",
			"lightgrid",
			"metalsteps",
			"monsterclip",
			"nodamage",
			"nodraw",
			"nodrop",
			"noimpact",
			"nolightmap",
			"nosteps",
			"nonsolid",
			"origin",
			"playerclip",
			"pointlight",
			"skip",
			"sky",
			"slick",
			"slime",
			"structural",
			"trans",
			"trigger",
			"water",
		}
	},
	{
		"surfaceparm %s", c_pageSurf, c_colorKeyLv1E, { // these take effect w/o bsp rebuild
			"nodlight",
			"nomarks",
		}
	},
	{
		"cull %s", c_pageGen, c_colorKeyLv1E, {
			"none",
			"disable",
			"twosided",
			"backsided",
			"backside",
			"back", //this last, so it doesn't take precendence, while matching longer version
		}
	},
	{
		"noPicMip", c_pageGen, c_colorKeyLv1E
	},
	{
		"noMipMaps", c_pageGen, c_colorKeyLv1E
	},
	{
		"polygonOffset", c_pageGen, c_colorKeyLv1E
	},
	{
		"portal", c_pageGen, c_colorKeyLv1E
	},
	{
		"skyParms %t %i -", c_pageGen, c_colorKeyLv1E
	},
	{
		"skyParms %t - -", c_pageGen, c_colorKeyLv1E
	},
	{
		"skyParms - %i -", c_pageGen, c_colorKeyLv1E
	},
	{
		"skyParms - - -", c_pageGen, c_colorKeyLv1E
	},
	{
		"fogParms ( %c %c %c ) %i", c_pageGen, c_colorKeyLv1E
	},
	{
		"sort %s", c_pageGen, c_colorKeyLv1E, {
			"portal",
			"Sky",
			"Opaque",
			"Decal",
			"SeeThrough",
			"Banner",
			"Underwater",
			"Additive",
			"Nearest",
		}
	},
	{
		"sort %i", c_pageGen, c_colorKeyLv1E
	},
	{
		"deformVertexes wave %f %s %f %f %f %f", c_pageGen, c_colorKeyLv1E, {
			"sin",
			"triangle",
			"square",
			"sawtooth",
			"inversesawtooth",
		}
	},
	{
		"deformVertexes move %f %f %f %s %f %f %f %f", c_pageGen, c_colorKeyLv1E, {
			"sin",
			"triangle",
			"square",
			"sawtooth",
			"inversesawtooth",
		}
	},
	{
		"deformVertexes %s %f %f", c_pageGen, c_colorKeyLv1E, {
			"normal",
		}
	},
	{
		"deformVertexes %s %f %f %f", c_pageGen, c_colorKeyLv1E, {
			"bulge",
		}
	},
	{
		"deformVertexes %s", c_pageGen, c_colorKeyLv1E, {
			"autosprite2",
			"autosprite", //this last, so it doesn't take precendence, while matching longer version
		}
	},
	{
		"qer_editorImage %t", c_pageQER, c_colorKeyLv1
	},
	{
		"qer_trans %f", c_pageQER, c_colorKeyLv1
	},
	{
		"qer_alphaFunc %s %f", c_pageQER, c_colorKeyLv1, {
			"equal",
			"greater",
			"less",
			"gequal",
			"lequal",
		}
	},
	{
		"light %p", c_pageGen, c_colorKeyLv1
	},
	{
		"q3map_alphaGen const %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_colorGen const ( %c %c %c )", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_alphaMod %s ( %f %f %f )", c_pageGlob, c_colorKeyLv1, {
			"dotproduct",
			"dotproduct2",
		}
	},
	{
		"q3map_alphaMod %s ( %f %f %f %f %f )", c_pageGlob, c_colorKeyLv1, {
			"dotproductScale",
			"dotproduct2Scale",
		}
	},
	{
		"q3map_alphaMod %s %f", c_pageGlob, c_colorKeyLv1, {
			"scale",
			"set",
		}
	},
	{
		"q3map_alphaMod %s", c_pageGlob, c_colorKeyLv1, {
			"volume",
		}
	},
	{
		"q3map_colorMod %s ( %f %f %f )", c_pageGlob, c_colorKeyLv1, {
			"dotproduct",
			"dotproduct2",
		}
	},
	{
		"q3map_colorMod %s ( %f %f %f %f %f )", c_pageGlob, c_colorKeyLv1, {
			"dotproductScale",
			"dotproduct2Scale",
		}
	},
	{
		"q3map_colorMod %s ( %c %c %c )", c_pageGlob, c_colorKeyLv1, {
			"scale",
			"set",
		}
	},
	{
		"q3map_colorMod %s", c_pageGlob, c_colorKeyLv1, {
			"volume",
		}
	},
	{
		"q3map_backShader %p", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_backSplash %f %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_baseShader %p", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_bounceScale %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_clipModel", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_cloneShader %p", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_deprecateShader %p", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_flare %p", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_flareShader %p", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_floodLight %c %c %c %f %f %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_fogDir ( %f %f %f )", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_foliage %p %f %f %f %i", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_forceMeta", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_fur %i %f %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_globalTexture", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_indexed", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_invert", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_lightImage %t", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_lightmapAxis %s", c_pageGlob, c_colorKeyLv1, {
			"x",
			"y",
			"z",
		}
	},
	{
		"q3map_lightmapBrightness %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_lightmapFilterRadius %f %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_lightmapMergable", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_lightmapSampleOffset %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_lightmapSampleSize %i", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_lightmapSize %i %i", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_lightRGB %c %c %c", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_lightStyle %i", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_lightSubdivide %i", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_noClip", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_noDirty", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_noFast", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_noFog", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_nonPlanar", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_normalImage %t", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_noTJunc", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_noVertexLight", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_offset %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_remapShader %p", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_shadeAngle %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_skylight %f %i %f %f %i", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_skylight %f %i", c_pageGlob, c_colorKeyLv1 //this last, so it doesn't take precendence, while matching longer version
	},
	{
		"q3map_splotchFix", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_styleMarker2", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_styleMarker", c_pageGlob, c_colorKeyLv1 //this last, so it doesn't take precendence, while matching longer version
	},
	{
		"q3map_sun %c %c %c %f %f %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_sunExt %c %c %c %f %f %f %f %i", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_surfaceLight %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_surfaceModel %p %f %f %f %f %f %f %i", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_tcGen %s ( %f %f %f ) ( %f %f %f )", c_pageGlob, c_colorKeyLv1, {
			"vector",
			"ivector",
		}
	},
	{
		"q3map_tcMod %s %f", c_pageGlob, c_colorKeyLv1, {
			"rotate",
		}
	},
	{
		"q3map_tcMod %s %f %f", c_pageGlob, c_colorKeyLv1, {
			"scale",
			"translate",
			"shift",
			"offset",
		}
	},
	{
		"q3map_terrain", c_pageGlob, c_colorKeyLv1
	},
	{
		"q3map_tessSize %f", c_pageGlob, c_colorKeyLv1
	},
	{
		"tessSize %f", "02-compiler-keywords.html#q3map_tesssize", c_colorKeyLv1
	},
	{
		"q3map_vertexScale %f", c_pageGlob, c_colorKeyLv1
	},
};

const std::vector<ShaderFormat> g_shaderStageFormats{
	{
		"map %s", c_pageStage, c_colorKeyLv2, {
			"$lightmap", // these do not work for highlighting, $ is special
			"$whiteimage", // next rule highlights and this works for completion - acceptable
		}
	},
	{
		"map %t", c_pageStage, c_colorKeyLv2
	},
	{
		"clampMap %t", c_pageStage, c_colorKeyLv2
	},
	{
		"videoMap %p", c_pageStage, c_colorKeyLv2
	},
	{
		"animMap %f %t %t %t %t %t %t %t %t", c_pageStage, c_colorKeyLv2
	},
	{
		"blendFunc %s", c_pageStage, c_colorKeyLv2, {
			"add",
			"filter",
			"blend",
		}
	},
	{
		"blendFunc %s %s", c_pageStage, c_colorKeyLv2, {
			"GL_DST_COLOR", //fixme this only in src blend
			"GL_SRC_COLOR", //fixme this only in dst blend
			"GL_ONE_MINUS_DST_COLOR", //fixme this only in src blend
			"GL_ONE_MINUS_SRC_COLOR", //fixme this only in dst blend
			"GL_SRC_ALPHA",
			"GL_ONE_MINUS_SRC_ALPHA",
			"GL_ONE", //this last, so it doesn't take precendence, while matching longer version
			"GL_ZERO", //this last, so it doesn't take precendence, while matching longer version
		}
	},
	{
		"rgbGen %s", c_pageStage, c_colorKeyLv2, {
			"identityLighting",
			"identity", //this last, so it doesn't take precendence, while matching longer version
			"vertex",
			"oneMinusVertex",
			"exactVertex",
			"entity",
			"oneMinusEntity",
			"lightingDiffuse",
		}
	},
	{
		"rgbGen wave %s %f %f %f %f", c_pageStage, c_colorKeyLv2, {
			"sin",
			"triangle",
			"square",
			"sawtooth",
			"inversesawtooth",
			"noise",
		}
	},
	{
		"rgbGen const ( %c %c %c )", c_pageStage, c_colorKeyLv2
	},
	{
		"alphaGen %s", c_pageStage, c_colorKeyLv2, {
			"lightingSpecular",
			"entity",
			"oneMinusEntity",
			"vertex",
			"oneMinusVertex",
		}
	},
	{
		"alphaGen wave %s %f %f %f %f", c_pageStage, c_colorKeyLv2, {
			"sin",
			"triangle",
			"square",
			"sawtooth",
			"inversesawtooth",
		}
	},
	{
		"alphaGen %s %f", c_pageStage, c_colorKeyLv2, {
			"const",
			"portal",
		}
	},
	{
		"tcGen %s", c_pageStage, c_colorKeyLv2, {
			"base",
			"lightmap",
			"environment",
		}
	},
	{
		"tcGen vector ( %f %f %f ) ( %f %f %f )", c_pageStage, c_colorKeyLv2
	},
	{
		"tcMod rotate %f", c_pageStage, c_colorKeyLv2
	},
	{
		"tcMod %s %f %f", c_pageStage, c_colorKeyLv2, {
			"scale",
			"scroll",
		}
	},
	{
		"tcMod stretch %s %f %f %f %f", c_pageStage, c_colorKeyLv2, {
			"sin",
			"triangle",
			"square",
			"sawtooth",
			"inversesawtooth",
			"noise",
		}
	},
	{
		"tcMod transform %f %f %f %f %f %f", c_pageStage, c_colorKeyLv2
	},
	{
		"tcMod turb %f %f %f %f", c_pageStage, c_colorKeyLv2
	},
	{
		"depthFunc %s", c_pageStage, c_colorKeyLv2, {
			"equal",
			"lequal",
		}
	},
	{
		"depthWrite", c_pageStage, c_colorKeyLv2
	},
	{
		"detail", c_pageStage, c_colorKeyLv2
	},
	{
		"alphaFunc %s", c_pageStage, c_colorKeyLv2, {
			"GT0",
			"LT128",
			"GE128",
		}
	},
};


void TexTree_construct( TexTree& texTree ){
	class LoadTexturesByTypeVisitor : public ImageModules::Visitor
	{
		const char* m_dirstring;
		TexTree& m_texTree;
		mutable StringOutputStream m_stringStream;
	public:
		void insert( const char *name ) const {
			m_texTree.insert( m_stringStream( m_dirstring, PathExtensionless( name ) ) );
		}
		typedef ConstMemberCaller<LoadTexturesByTypeVisitor, void(const char*), &LoadTexturesByTypeVisitor::insert> InsertCaller;
		LoadTexturesByTypeVisitor( const char* dirstring, TexTree& texTree ) :
			m_dirstring( dirstring ), m_texTree( texTree ), m_stringStream( 64 )
		{}
		void visit( const char* minor, const _QERPlugImageTable& table ) const override {
			GlobalFileSystem().forEachFile( m_dirstring, minor, InsertCaller( *this ), 99 );
		}
	};

	Radiant_getImageModules().foreachModule( LoadTexturesByTypeVisitor( "textures/", texTree ) );
	Radiant_getImageModules().foreachModule( LoadTexturesByTypeVisitor( "models/", texTree ) );
	Radiant_getImageModules().foreachModule( LoadTexturesByTypeVisitor( "env/", texTree ) );
}


// ---- colouring ------------------------------------------------------------------------------------------
// As the Qt editor's ShaderHighlighter, with std::regex in place of QRegularExpression.

namespace
{

struct Rule{
	std::regex pattern;
	std::vector<ShaderColor> colors;
	const ShaderFormat& shaderFormat;
	Rule( const ShaderFormat& shaderFormat ) : shaderFormat( shaderFormat ){}
};

std::vector<Rule> construct_rules( const std::vector<ShaderFormat>& formats ){
	std::vector<Rule> rules;
	for( const auto& format : formats ){
		Rule& rule = rules.emplace_back( format );
		std::string pattern( "(\\s*" );
		rule.colors.push_back( format.color );
		for( const char *c = format.key; *c; ++c ){
			if( *c == ' ' ){
				pattern += "\\s+";
			}
			else if( string_equal_prefix( c, "%s" ) ){ // string
				++c;
				pattern += ")((?:"; // extra inner non capturing group, as space may be added
				for( const auto *value : format.values ){
					pattern += value;
					pattern += '|';
				}
				if( format.values.empty() ){  // no predefined list = generic string
					pattern += "\\S+|";
				}
				pattern.back() = ')'; // replace trailing | by non capturing group end
				rule.colors.push_back( format.valuesColor );
			}
			else if( string_equal_prefix( c, "%t" ) ){ // texture path
				++c;
				pattern += ")(";
				pattern += "\\S{1,63}";
				rule.colors.push_back( ShaderColors::path );
				if( string_equal_prefix_nocase( format.key, "animMap" ) ){ // special case... variable num of paths
					pattern += "(?:\\s+\\S{1,63})+";
					break;
				}
			}
			else if( string_equal_prefix( c, "%p" ) ){ // generic path
				++c;
				pattern += ")(";
				pattern += "\\S{1,63}";
				rule.colors.push_back( ShaderColors::path );
			}
			else if( string_equal_prefix( c, "%f" ) ){ // float
				++c;
				pattern += ")(";
				pattern += c_float_regex;
				rule.colors.push_back( ShaderColors::numbers );
			}
			else if( string_equal_prefix( c, "%c %c %c" ) ){ // color3f
				c += strlen( "%c %c %c" ) - 1;
				pattern += ")(";
				pattern.append( c_float_regex ).append( "\\s+" ).append( c_float_regex ).append( "\\s+" ).append( c_float_regex );
				rule.colors.push_back( ShaderColors::color3f );
			}
			else if( string_equal_prefix( c, "%i" ) ){ // int
				++c;
				pattern += ")(";
				pattern += c_int_regex;
				rule.colors.push_back( ShaderColors::numbers );
			}
			else if( *c == '(' ){
				pattern += ")(";
				pattern += "\\(";
				rule.colors.push_back( ShaderColors::brace );
			}
			else if( *c == ')' ){
				pattern += ")(";
				pattern += "\\)";
				rule.colors.push_back( ShaderColors::brace );
			}
			else{
				pattern += *c;
			}
		}
		pattern += ')';
		// "$lightmap" in a value list is an anchor here, as in Qt: those values are coloured by the next rule
		rule.pattern = std::regex( pattern, std::regex::ECMAScript | std::regex::icase | std::regex::optimize );
	}
	return rules;
}

const std::vector<Rule>& rulesGeneral(){
	static const std::vector<Rule> rules = construct_rules( g_shaderGeneralFormats );
	return rules;
}
const std::vector<Rule>& rulesStage(){
	static const std::vector<Rule> rules = construct_rules( g_shaderStageFormats );
	return rules;
}

void addSpan( std::vector<ShaderSpan>& spans, int start, int length, ShaderColor color ){
	if( length > 0 )
		spans.push_back( ShaderSpan{ start, length, color, { 0, 0, 0 } } );
}

} // namespace

ShaderLineState ShaderSyntax_highlight( std::string_view text, ShaderLineState state, std::vector<ShaderSpan>& spans, const ShaderFormat** format ){
	spans.clear();
	if( format != nullptr )
		*format = nullptr;
	const int length = int( text.size() );
	int start = 0;
	const bool previousComment = state.comment;
	state.comment = false;

	const auto highlight_normal = [&]( const std::vector<Rule>& rules, std::string_view str ){
		for( const auto& rule : rules ){
			std::match_results<std::string_view::const_iterator> match;
			if( std::regex_search( str.begin() + start, str.end(), match, rule.pattern, std::regex_constants::match_continuous ) ){
				for( std::size_t i = 1; i < match.size(); ++i ){
					if( !match[i].matched )
						continue;
					const int at = start + int( match.position( i ) );
					const int len = int( match.length( i ) );
					if( !rule.colors[i - 1].valid() ){ // color3f
						Vector3 clr( 0 );
						string_parse_vector3( std::string( match[i].first, match[i].second ).c_str(), clr );
						if( const auto max = vector3_max_component( clr ); max > 0 ) // normalise color
							clr /= max;
						ShaderSpan span{ at, len, ShaderColors::color3f, { clr[0], clr[1], clr[2] } };
						spans.push_back( span );
					}
					else
						addSpan( spans, at, len, rule.colors[i - 1] );
				}
				if( format != nullptr )
					*format = &rule.shaderFormat;
				break;
			}
		}
	};

	const auto parse_normal = [&]( std::string_view str ){
		if( start < int( str.size() ) ){
			switch ( state.depth )
			{
			case eShaderDepth0:
				addSpan( spans, start, int( str.size() ), ShaderColors::shaderName );
				break;
			case eShaderDepth1:
				highlight_normal( rulesGeneral(), str );
				break;
			case eShaderDepth2:
				highlight_normal( rulesStage(), str );
				break;
			default:
				break;
			}
		}
	};

	const auto parse_blocks = [&]( std::string_view str ){
		while( start < int( str.size() ) ){
			const auto open = str.find( '{', start );
			const auto close = str.find( '}', start );
			const int matchOpen = open == std::string_view::npos ? -1 : int( open );
			const int matchClose = close == std::string_view::npos ? -1 : int( close );
			if( matchOpen >= 0 && ( matchClose < 0 || matchOpen < matchClose ) ){
				parse_normal( str.substr( 0, matchOpen ) );
				++state.depth;
				if( state.depth == eShaderDepth1 )
					addSpan( spans, matchOpen, 1, ShaderColors::braceLv1 );
				else if( state.depth == eShaderDepth2 )
					addSpan( spans, matchOpen, 1, ShaderColors::braceLv2 );
				start = matchOpen + 1;
			}
			else if( matchClose >= 0 && ( matchOpen < 0 || matchClose < matchOpen ) ){
				parse_normal( str.substr( 0, matchClose ) );
				--state.depth;
				if( state.depth == eShaderDepth0 )
					addSpan( spans, matchClose, 1, ShaderColors::braceLv1 );
				else if( state.depth == eShaderDepth1 )
					addSpan( spans, matchClose, 1, ShaderColors::braceLv2 );
				start = matchClose + 1;
			}
			else{
				parse_normal( str );
				start = int( str.size() );
			}
		}
	};

	const auto parse_block_comment = [&](){
		const auto end = text.find( "*/", start );
		if( end == std::string_view::npos ){ // unclosed comment
			state.comment = true;
			addSpan( spans, start, length - start, ShaderColors::comment );
			start = length;
		}
		else{ // closed
			state.comment = false;
			addSpan( spans, start, int( end ) + 2 - start, ShaderColors::comment );
			start = int( end ) + 2;
		}
	};

	if( previousComment ){ // prev line is unclosed multiline comment
		parse_block_comment();
	}

	while( start < length ){
		const auto block = text.find( "/*", start );
		const auto inl = text.find( "//", start );
		const int matchBlock = block == std::string_view::npos ? -1 : int( block );
		const int matchInline = inl == std::string_view::npos ? -1 : int( inl );
		if( matchBlock >= 0 && ( matchInline < 0 || matchBlock < matchInline ) ){
			parse_blocks( text.substr( 0, matchBlock ) );
			start = matchBlock;
			parse_block_comment();
		}
		else if( matchInline >= 0 && ( matchBlock < 0 || matchInline < matchBlock ) ){
			parse_blocks( text.substr( 0, matchInline ) );
			addSpan( spans, matchInline, length - matchInline, ShaderColors::comment );
			start = length;
		}
		else{
			parse_blocks( text );
			start = length;
		}
	}
	return state;
}


// ---- completion -----------------------------------------------------------------------------------------
// As the Qt editor's QPlainTextEdit_Shader::autoComplete().

namespace
{

bool equalNoCase( std::string_view a, std::string_view b ){
	return a.size() == b.size() && string_equal_nocase_n( a.data(), b.data(), a.size() );
}
bool startsWithNoCase( std::string_view text, std::string_view prefix ){
	return text.size() >= prefix.size() && string_equal_nocase_n( text.data(), prefix.data(), prefix.size() );
}
bool fullMatch( std::string_view word, const char* regex ){
	static std::regex s_float( c_float_regex ), s_int( c_int_regex );
	return std::regex_match( word.begin(), word.end(), regex == c_float_regex ? s_float : s_int );
}
std::vector<std::string> splitWords( std::string_view text ){
	std::vector<std::string> words;
	for( std::size_t i = 0; i < text.size(); ){
		while( i < text.size() && std::isspace( (unsigned char)text[i] ) )
			++i;
		const std::size_t start = i;
		while( i < text.size() && !std::isspace( (unsigned char)text[i] ) )
			++i;
		if( i > start )
			words.emplace_back( text.substr( start, i - start ) );
	}
	return words;
}

} // namespace

std::vector<std::string> ShaderSyntax_complete( std::string_view selectedText, int depth, TexTree& texTree ){
	const std::vector<std::string> line = splitWords( selectedText );

	std::vector<std::string> list;
	const auto list_push = [&list]( const std::string& string ){
		if( std::ranges::none_of( list, [&string]( const std::string& s ){ return equalNoCase( s, string ); } ) )
			list.push_back( string );
	};
	const bool endsWithSpace = !selectedText.empty() && std::isspace( (unsigned char)selectedText.back() );

	if( !line.empty() && depth == eShaderDepth1 && line.back() == "{" ){
		for( const auto& shader : g_shaderTemplates )
			list.push_back( shader.name );
	}
	else if( !line.empty() && ( depth == eShaderDepth1 || depth == eShaderDepth2 ) ){
		const auto& shaderFormats = ( depth == eShaderDepth1 )? g_shaderGeneralFormats : g_shaderStageFormats;
		for( const auto& format : shaderFormats ){
			const auto tokens = splitWords( format.key );
			if( line.size() > tokens.size() ) // line too long, nothing to match
				continue;
			for( std::size_t i = 0; i < line.size(); ++i ){
				const auto& word = line[i];
				const auto& token = tokens[i];

				const auto complete_tex_path = [&]( const char *path ){
					if( texTree.m_children.empty() )
						TexTree_construct( texTree );
					const auto range = texTree.find( path );
					for( auto it = range.first; it != range.second; ++it ){
						std::string str( it->m_name.c_str() );
						if( it->isLeaf() ){
							str += ".tga";
							if( i + 1 < tokens.size() ) // there is next token, add space
								str += ' ';
						}
						else{
							str += '/';
						}
						list_push( str );
					}
				};

				const auto push_next_token = [&](){
					++i; // advance to the next token
					const auto push_token = [&]( std::string token ){
						if( i + 1 < tokens.size() ) // there is next token, add space
							token += ' ';
						if( !endsWithSpace ) // no space after matched word, add one
							token.insert( 0, 1, ' ' );
						list_push( token );
					};
					if( i < tokens.size() ){ // token is available
						if( tokens[i] == "%s" ){
							for( const auto *value : format.values ){
								push_token( value );
							}
						}
						else if( tokens[i] == "%f" || tokens[i] == "%c" ){
							push_token( ".0" );
						}
						else if( tokens[i] == "%i" ){
							push_token( "1" );
						}
						else if( tokens[i] == "%t" ){
							complete_tex_path( "" );
						}
						else if( tokens[i] == "%p" ){
							push_token( "textures/" ); // isn't textures/ every time, but mostly
						}
						else{
							push_token( tokens[i] );
						}
					}
				};

				const auto values_contain = []( const std::vector<const char*>& values, const std::string& string ){
					return std::ranges::any_of( values, [&string]( const char *value ){
						return equalNoCase( string, value );
					} );
				};

				if( i == line.size() - 1 ){ // last word, partial match is okay
					if( token == "%s" ){
						if( values_contain( format.values, word ) ){ // exact match, grab next token
							push_next_token();
						}
						else{ // partial match
							if( !endsWithSpace ){
								for( const auto *v : format.values ){
									std::string value( v );
									if( startsWithNoCase( value, word ) ){
										if( i + 1 < tokens.size() ) // there is next token, add space
											value += ' ';
										list_push( value );
									}
								}
							}
						}
					}
					else if( token == "%f" || token == "%c" ){
						if( fullMatch( word, c_float_regex ) )
							push_next_token();
					}
					else if( token == "%i" ){
						if( fullMatch( word, c_int_regex ) )
							push_next_token();
					}
					else if( token == "%t" ){ //any string is fine
						if( endsWithSpace )
							push_next_token();
						else
							complete_tex_path( word.c_str() );
					}
					else if( token == "%p" ){ //any string is fine
						push_next_token();
					}
					else if( equalNoCase( token, word ) ){ // exact match, grab next token
						push_next_token();
					}
					else if( startsWithNoCase( token, word ) ){ // partial match
						if( !endsWithSpace ){
							if( i + 1 < tokens.size() ) // there is next token, add space
								list_push( token + ' ' );
							else
								list_push( token );
						}
					}
				}
				else{ // midway, want exact match
					if( token == "%s" ){
						if( values_contain( format.values, word ) )
							continue;
					}
					else if( token == "%f" || token == "%c" ){
						if( fullMatch( word, c_float_regex ) )
							continue;
					}
					else if( token == "%i" ){
						if( fullMatch( word, c_int_regex ) )
							continue;
					}
					else if( token == "%t" || token == "%p" ){
						continue; //any string is fine
					}
					else if( equalNoCase( token, word ) ){
						continue;
					}
					break; // no match
				}
			}
		}
	}
	if( list.size() > 3 ){ // try to find long enough common prefix to reduce typing
		std::size_t len = list[0].size();
		for( std::size_t i = 0; i < list.size() && len > 0; ++i ){
			len = std::min( len, list[i].size() );
			for( std::size_t j = 0; j < len; ++j ){
				if( std::tolower( (unsigned char)list[0][j] ) != std::tolower( (unsigned char)list[i][j] ) ){
					len = j;
					break;
				}
			}
		}
		const std::string& last = line.back();
		const std::size_t slash = last.rfind( '/' );
		const std::size_t postSlashId = slash == std::string::npos ? 0 : slash + 1;
		if( len >= last.size() - postSlashId + 2 ){ // two or more chars may be completed, cool
			std::string prefix( list[0].substr( 0, len ) );
			list.clear();
			list.push_back( prefix );
		}
	}
	return list;
}

const char* ShaderSyntax_completionText( const char* completion ){
	for( const auto& shader : g_shaderTemplates )
		if( string_equal( shader.name, completion ) )
			return shader.text;
	return completion;
}


// ---- manual -------------------------------------------------------------------------------------------

std::string ShaderSyntax_manualPage( const ShaderFormat& format, std::string_view line ){
	std::string page( format.page );
	if( page.back() == '#' ){ // no explicit id, id = 1st word
		const char* end = format.key;
		for( ; std::isalnum( (unsigned char)*end ) || *end == '_'; ++end )
			page += std::tolower( (unsigned char)*end ); // ids are in small letters
	}
	else if( page.back() == '$' ){ // no explicit id, id = one of values
		page.back() = '#';
		const auto isWordChar = []( char c ){ return std::isalnum( (unsigned char)c ) || c == '_'; };
		for( const auto *value : format.values ){
			const std::size_t length = strlen( value );
			for( std::size_t at = line.find( value ); at != std::string_view::npos; at = line.find( value, at + 1 ) ){
				if( ( at == 0 || !isWordChar( line[at - 1] ) ) && ( at + length == line.size() || !isWordChar( line[at + length] ) ) ){
					page += value;
					return page;
				}
			}
		}
	}
	return page;
}
