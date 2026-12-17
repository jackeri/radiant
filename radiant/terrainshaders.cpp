/*
   What the compiler needs of painted terrain: a picture with the texture of each point, and a shader for each texture and
   each pair of them that meet. q3map2 makes the names of the shaders from the key "_shader": "name_0" where a triangle has
   one texture, "name_0to1" where it has two, blended by the alpha of the corners. Textures by slope are one "name_0", in which
   "q3map_alphaMod" makes the alpha. The sides of the brushes
   get them too in the .bsp, so steps and the like go by them.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "terrain_.h"

#include "groups_.h"
#include "preferences.h"
#include "qe3.h"

#include "iarchive.h"
#include "ifilesystem.h"
#include "iscriplib.h"
#include "ishaders.h"
#include "commandlib.h"
#include "os/file.h"
#include "os/path.h"
#include "stream/filestream.h"
#include "stream/stringstream.h"
#include "stream/textfilestream.h"
#include "string/string.h"
#include "texturelib.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace groups;

namespace
{
/// also how such a file is recognised: do not change it, not with the name of the editor either
constexpr char c_mark[] = "// Made by Radiant for the painted terrain of this map, and again each time it is saved: changes here are lost.";

std::string readText( const char* name ){
	std::string text;
	if ( ArchiveTextFile* file = GlobalFileSystem().openTextFile( name ) ) {
		char buffer[4096];
		while ( const std::size_t length = file->getInputStream().read( buffer, sizeof( buffer ) ) )
			text.append( buffer, length );
		file->release();
	}
	return text;
}

/// the words of each line, without comments
std::vector<std::vector<std::string>> readLines( const std::string& text ){
	std::vector<std::vector<std::string>> lines( 1 );
	for ( std::size_t i = 0; i < text.size(); ) {
		if ( text[i] == '\n' ) {
			lines.emplace_back();
			++i;
		}
		else if ( text.compare( i, 2, "//" ) == 0 ) {
			i = std::min( text.find( '\n', i ), text.size() );
		}
		else if ( text.compare( i, 2, "/*" ) == 0 ) {
			const std::size_t end = text.find( "*/", i + 2 );
			i = end == std::string::npos ? text.size() : end + 2;
		}
		else if ( static_cast<unsigned char>( text[i] ) <= ' ' ) {
			++i;
		}
		else {
			const std::size_t start = i;
			while ( i < text.size() && static_cast<unsigned char>( text[i] ) > ' ' )
				++i;
			lines.back().push_back( text.substr( start, i - start ) );
		}
	}
	return lines;
}

struct Texture
{
	std::string picture;
	double width, height; ///< units of a repetition
	TerrainGround ground;
};

/// the parts of a shader that count here
struct ShaderText
{
	struct Stage
	{
		std::string map;
		double scale = 1; ///< tcMod
		bool blended = false; ///< by the alpha of the corners
	};
	bool found = false;
	std::string implicit; ///< picture; "-" for the shader's name
	std::vector<Stage> stages; ///< those with a picture
	std::string base;     ///< q3map_baseshader
	double units = 0;     ///< of a repetition, by q3map_tcGen
	TerrainGround ground;
};

ShaderText readShaderText( const IShader& shader, const std::string& name ){
	ShaderText text;
	std::vector<std::string> flags = Terrain_gameWords( "terrain_flags" );
	flags.insert( flags.end(), { "nomarks", "slick" } ); // every game has these
	ShaderText::Stage stage;
	int depth = 0;
	for ( const std::vector<std::string>& line : readLines( readText( shader.getShaderFileName() ) ) ) {
		const auto is = [&]( const char* word, std::size_t arguments = 1 ){ return line.size() > arguments && string_equal_nocase( line[0].c_str(), word ); };
		if ( line.empty() )
			continue;
		if ( depth == 0 && line[0] != "{" )
			text.found = string_equal_nocase( line[0].c_str(), name.c_str() );
		if ( text.found && depth == 1 ) {
			if ( is( "implicitMap" ) || is( "implicitBlend" ) || is( "implicitMask" ) )
				text.implicit = line[1];
			if ( is( "q3map_baseshader" ) )
				text.base = line[1];
			if ( is( "q3map_tcGen", 5 ) ) { // ivector ( x y z ) ( x y z ): units of a repetition; vector: repetitions of a unit
				const double length = std::hypot( std::atof( line[3].c_str() ), std::atof( line[4].c_str() ), std::atof( line[5].c_str() ) );
				if ( length > 0 )
					text.units = string_equal_nocase( line[1].c_str(), "ivector" ) ? length : 1 / length;
			}
			if ( is( "surfaceparm" ) ) {
				std::string word = line[1];
				std::ranges::transform( word, word.begin(), []( unsigned char c ){ return std::tolower( c ); } );
				if ( word.ends_with( "steps" ) )
					text.ground.steps = word;
				else if ( std::ranges::find( flags, word ) != flags.end() )
					text.ground.flags.insert( word );
			}
		}
		if ( text.found && depth == 2 ) {
			if ( stage.map.empty() && ( is( "map" ) || is( "clampMap" ) ) && line[1][0] != '$' )
				stage.map = line[1];
			if ( is( "tcMod", 2 ) && string_equal_nocase( line[1].c_str(), "scale" ) && std::atof( line[2].c_str() ) != 0 )
				stage.scale = std::fabs( std::atof( line[2].c_str() ) );
			if ( is( "alphaGen" ) && string_equal_nocase( line[1].c_str(), "vertex" ) )
				stage.blended = true;
		}
		const int before = depth;
		for ( const std::string& word : line )
			depth += ( word == "{" ) - ( word == "}" );
		if ( before == 2 && depth < 2 ) {
			if ( text.found && !stage.map.empty() )
				text.stages.push_back( stage );
			stage = {};
		}
		if ( text.found && depth == 0 && line.back() == "}" )
			break;
	}
	return text;
}

/// takes the picture and the ground from the shader's text, as far as it has them: the picture of the editor can be another
void readShader( const IShader& shader, const std::string& name, Texture& texture ){
	const ShaderText text = readShaderText( shader, name );
	texture.ground = text.ground;
	if ( !text.implicit.empty() )
		texture.picture = text.implicit == "-" ? name : text.implicit;
	else if ( !text.stages.empty() )
		texture.picture = text.stages.front().map;
}

Texture readTexture( const TerrainTexture& wanted ){
	IShader* shader = QERApp_Shader_ForName( wanted.shader.c_str() );
	const qtexture_t& image = *shader->getTexture();
	Texture texture{ shader->IsDefault() ? wanted.shader : std::string( image.name ),
	                 std::max<std::size_t>( image.width, 1 ) * wanted.scale / 100., std::max<std::size_t>( image.height, 1 ) * wanted.scale / 100., {} };
	if ( !shader->IsDefault() )
		readShader( *shader, wanted.shader, texture );
	shader->DecRef();
	if ( wanted.steps )
		texture.ground.steps = *wanted.steps;
	for ( const auto& [word, on] : wanted.flags ) {
		if ( on )
			texture.ground.flags.insert( word );
		else
			texture.ground.flags.erase( word );
	}
	if ( string_empty( path_get_extension( texture.picture.c_str() ) ) )
		texture.picture += ".tga"; // the game finds a .jpg too
	return texture;
}

constexpr int c_unit = 256; ///< a repetition before tcMod: the shaders of a terrain have to have the same for the lightmap

void writeStage( std::string& out, const Texture& texture, bool blended ){
	char scale[64];
	snprintf( scale, sizeof( scale ), "%.6g %.6g", c_unit / texture.width, c_unit / texture.height );
	out += "\t{\n\t\tmap " + texture.picture + '\n';
	if ( blended )
		out += "\t\tblendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA\n\t\talphaGen vertex\n";
	out += std::string( "\t\ttcMod scale " ) + scale + "\n\t}\n";
}

/// \param slope if not null, \p high is blended by it, not by the paint
void writeShader( std::string& out, const std::string& name, const std::string& suffix, const Texture& low, const Texture* high, const TerrainSlope* slope = nullptr ){
	out += "\ntextures/" + name + '_' + suffix + "\n{\n\tq3map_baseshader textures/" + name + "_base\n";
	if ( slope != nullptr ) { // the alpha of a corner: ( dot * dot - min ) / ( max - min )
		const auto [min, max] = slope->limits();
		char mod[96];
		snprintf( mod, sizeof( mod ), "\tq3map_alphaMod dotProduct2scale ( 0 0 1 %.6f %.6f )\n", min, max );
		out += mod;
	}
	// where two meet: the steps of the upper one, the rest only if both have it, as in the maps of the game.
	// By slope it is one shader for all: that of the flat one, where players walk
	const TerrainGround& a = low.ground;
	const TerrainGround& b = high != nullptr && slope == nullptr ? high->ground : a;
	if ( !b.steps.empty() )
		out += "\tsurfaceparm " + b.steps + '\n';
	for ( const std::string& word : a.flags )
		if ( b.flags.contains( word ) )
			out += "\tsurfaceparm " + word + '\n';
	writeStage( out, low, false );
	if ( high != nullptr )
		writeStage( out, *high, true );
	out += "\t{\n\t\tmap $lightmap\n\t\tblendFunc GL_DST_COLOR GL_ZERO\n\t\trgbGen identity\n\t}\n}\n";
}

void writeShaders( std::string& out, const TerrainData& data, const std::string& name ){
	std::set<std::pair<int, int>> used;
	for ( const TerrainTriangle& triangle : data.triangles() ) {
		const auto [a, b, c] = triangle.points;
		const auto [low, high] = std::minmax( { data.paint[a], data.paint[b], data.paint[c] } );
		used.insert( { low, high } );
	}
	std::vector<Texture> textures;
	for ( const TerrainTexture& texture : data.textures )
		textures.push_back( readTexture( texture ) );
	// the parts of the base shader are what the compiler reads; T is down, as on brushes
	out += "\ntextures/" + name + "_base\n{\n\tq3map_lightmapAxis z\n\tq3map_lightmapMergable\n\tq3map_tcGen ivector ( "
	     + std::to_string( c_unit ) + " 0 0 ) ( 0 -" + std::to_string( c_unit ) + " 0 )\n}\n";
	if ( data.slope.on ) {
		writeShader( out, name, "0", textures[data.slope.flat], &textures[data.slope.steep], &data.slope );
		return;
	}
	for ( const auto& [low, high] : used )
		writeShader( out, name, low == high ? std::to_string( low ) : std::to_string( low ) + "to" + std::to_string( high ),
		             textures[low], low == high ? nullptr : &textures[high] );
}

/// The compiler stretches it over the bounds of the brushes, so it leaves out squares at the sides where all are holes.
bool writePicture( const TerrainData& data, const char* filename ){
	int left = data.columns, right = -1, bottom = data.rows, top = -1;
	for ( int y = 0; y < data.rows; ++y )
		for ( int x = 0; x < data.columns; ++x )
			if ( !( data.squares[y * data.columns + x] & TerrainData::eOff ) ) {
				left = std::min( left, x );
				right = std::max( right, x );
				bottom = std::min( bottom, y );
				top = std::max( top, y );
			}
	if ( right < 0 )
		return true;
	const int width = right - left + 2, height = top - bottom + 2; // points
	std::vector<unsigned char> bytes{ 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, // .tga, true colour, from the bottom up
		(unsigned char)( width & 255 ), (unsigned char)( width >> 8 ), (unsigned char)( height & 255 ), (unsigned char)( height >> 8 ), 24, 0 };
	const int count = data.textures.size();
	for ( int y = bottom; y <= top + 1; ++y )
		for ( int x = left; x <= right + 1; ++x ) {
			const int texture = data.slope.on ? 0 : data.paint[y * ( data.columns + 1 ) + x];
			bytes.insert( bytes.end(), 3, (unsigned char)( ( texture * 256 + 128 ) / count ) ); // the compiler: value * count / 256
		}
	FileOutputStream file( filename );
	return !file.failed() && file.write( bytes.data(), bytes.size() ) == bytes.size();
}

/// The compiler reads only the shader files in this list, if there is one.
void addToList( const std::string& folder, const std::string& name ){
	constexpr char list[] = "scripts/shaderlist.txt";
	const std::string path = folder + list; // others, in archives too, are read besides this
	std::string text;
	if ( file_exists( path.c_str() ) ) {
		TextFileInputStream file( path.c_str() );
		char buffer[4096];
		while ( const std::size_t length = file.read( buffer, sizeof( buffer ) ) )
			text.append( buffer, length );
		if ( !text.empty() && text.back() != '\n' )
			text += '\n';
	}
	const std::string known = readText( list );
	if ( known.empty() && text.empty() )
		return;
	for ( const std::vector<std::string>& line : readLines( known + '\n' + text ) )
		if ( !line.empty() && ( string_equal_nocase( line[0].c_str(), name.c_str() ) || string_equal_nocase( line[0].c_str(), ( name + ".shader" ).c_str() ) ) )
			return;
	text += name + '\n';
	TextFileOutputStream file( path.c_str() );
	if ( file.failed() || file.write( text.data(), text.size() ) != text.size() )
		globalErrorStream() << "Terrain: cannot write " << path.c_str() << ", add " << name.c_str() << " to it for the compiler\n";
	else
		globalOutputStream() << "Terrain: added " << name.c_str() << " to " << path.c_str() << '\n';
}

bool isOurs( const char* filename ){
	TextFileInputStream file( filename );
	char buffer[sizeof( c_mark ) - 1];
	return !file.failed() && file.read( buffer, sizeof( buffer ) ) == sizeof( buffer ) && std::equal( buffer, buffer + sizeof( buffer ), c_mark );
}

/// \return true if it was another one
bool setKey( scene::Node& node, const char* key, const std::string& value ){
	if ( value == keyValue( node, key ) )
		return false;
	Node_getEntity( node )->setKeyValue( key, value.c_str() );
	return true;
}
} // namespace

std::vector<std::string> Terrain_gameWords( const char* key ){
	std::vector<std::string> words;
	for ( const std::vector<std::string>& line : readLines( g_pGameDescription->getKeyValue( key ) ) )
		words.insert( words.end(), line.begin(), line.end() );
	return words;
}

TerrainGround Terrain_shaderGround( const char* shader ){
	return readTexture( { .shader = shader } ).ground;
}

std::optional<TerrainTexture> Terrain_readLayer( const std::string& name, int index, int count, bool& more ){
	const auto read = []( const std::string& shaderName ){
		IShader* shader = QERApp_Shader_ForName( shaderName.c_str() );
		const ShaderText text = shader->IsDefault() ? ShaderText() : readShaderText( *shader, shaderName );
		shader->DecRef();
		return text;
	};
	const std::string start = "textures/" + name + '_', number = std::to_string( index );
	ShaderText text = read( start + number );
	const bool own = text.found && !text.stages.empty();
	const ShaderText::Stage* stage = own ? &text.stages.front() : nullptr;
	for ( int other = 0; other < count && stage == nullptr; ++other ) { // it can be used only beside others
		if ( other == index )
			continue;
		const std::string number2 = std::to_string( other );
		text = read( start + ( index < other ? number + "to" + number2 : number2 + "to" + number ) );
		const auto found = std::ranges::find( text.stages, index > other, &ShaderText::Stage::blended );
		if ( found != text.stages.end() )
			stage = &*found;
	}
	if ( stage == nullptr )
		return {};
	more = own && text.stages.size() > 1;

	TerrainTexture texture;
	texture.shader = stage->map.substr( 0, path_get_filename_base_end( stage->map.c_str() ) - stage->map.c_str() );
	double units = text.units;
	if ( units == 0 && !text.base.empty() )
		units = read( text.base ).units;
	IShader* shader = QERApp_Shader_ForName( texture.shader.c_str() );
	if ( const double width = shader->getTexture()->width; units != 0 && width > 0 )
		texture.scale = std::clamp<int>( std::lround( units / stage->scale / width * 100 ), TerrainData::c_minScale, TerrainData::c_maxScale );
	shader->DecRef();
	if ( own ) {
		const TerrainGround usual = Terrain_shaderGround( texture.shader.c_str() );
		if ( text.ground.steps != usual.steps )
			texture.steps = text.ground.steps;
		for ( const std::string& word : Terrain_gameWords( "terrain_flags" ) )
			if ( text.ground.flags.contains( word ) != usual.flags.contains( word ) )
				texture.flags[word] = text.ground.flags.contains( word );
	}
	return texture;
}

bool Terrain_writeShaders( const char* filename ){
	bool changed = false;
	std::vector<scene::Node*> painted;
	forEachEntity( [&]( scene::Node& node ){
		const TerrainData* data = Terrain_data( node );
		if ( data == nullptr )
			return;
		if ( data->painted() )
			painted.push_back( &node );
		else
			for ( const char* key : { c_shaderKey, c_pictureKey, c_layersKey } )
				changed |= setKey( node, key, "" );
	} );
	if ( painted.empty() )
		return changed;

	// in the folder of the game's files that the map is in
	std::string folder = GlobalFileSystem().findRoot( filename ), maps;
	std::string map( path_get_filename_start( filename ), path_get_filename_base_end( filename ) );
	for ( char& c : map )
		if ( !( ( c >= 'a' && c <= 'z' ) || ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' ) || c == '-' ) )
			c = '_';
	if ( folder.empty() ) {
		folder = g_qeglobals.m_userGamePath.c_str();
		maps = "maps/";
		globalWarningStream() << "Terrain: the map is not in a folder of the game, the files for its painted terrain are in " << folder.c_str() << '\n';
	}
	else {
		maps = std::string( filename + folder.size(), path_get_filename_start( filename ) );
	}

	std::string shaders = std::string( c_mark ) + '\n';
	std::map<std::string, std::string> names; // by key of the data: copies share them
	for ( scene::Node* node : painted ) {
		const TerrainData& data = *Terrain_data( *node );
		const auto [i, isNew] = names.emplace( keyValue( *node, c_terrainKey ), "terrain" + std::to_string( names.size() + 1 ) );
		const std::string picture = maps + map + '_' + i->second + ".tga";
		if ( isNew ) {
			writeShaders( shaders, data, map + '/' + i->second );
			Q_mkdir( ( folder + maps ).c_str() );
			if ( !writePicture( data, ( folder + picture ).c_str() ) )
				globalErrorStream() << "Terrain: cannot write " << ( folder + picture ).c_str() << '\n';
		}
		changed |= setKey( *node, c_shaderKey, map + '/' + i->second );
		changed |= setKey( *node, c_pictureKey, picture );
		changed |= setKey( *node, c_layersKey, std::to_string( data.textures.size() ) );
	}

	const std::string name = map + "_terrain", file = folder + "scripts/" + name + ".shader";
	if ( file_exists( file.c_str() ) && !isOurs( file.c_str() ) ) {
		globalErrorStream() << "Terrain: " << file.c_str() << " was not made by Radiant, so it is not replaced: rename it\n";
		return changed;
	}
	Q_mkdir( ( folder + "scripts" ).c_str() );
	{
		TextFileOutputStream out( file.c_str() );
		if ( out.failed() || out.write( shaders.data(), shaders.size() ) != shaders.size() ) {
			globalErrorStream() << "Terrain: cannot write " << file.c_str() << '\n';
			return changed;
		}
	}
	addToList( folder, name );

	IShader* shader = QERApp_Shader_ForName( c_paintedShader );
	if ( shader->IsDefault() )
		globalWarningStream() << "Terrain: this game has no shader " << c_paintedShader << ", the compiler needs it for painted terrain\n";
	shader->DecRef();
	return changed;
}
