/*
   Terrain: see terrain.h.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "terrain_.h"

#include "groups_.h"
#include "brush.h"
#include "brushnode.h"
#include "select.h"
#include "brushmanip.h"

#include "iselection.h"
#include "iundo.h"
#include "os/file.h"
#include "os/path.h"
#include "stream/stringstream.h"
#include "stream/textfilestream.h"
#include "stringio.h"

#include <algorithm>
#include <cctype>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <string_view>
#include <utility>

using namespace groups;

namespace
{
constexpr char c_fileHeader[] = "radiant-terrain";
constexpr int c_fileVersion = 5; ///< 1 has no paint, 2 no ground of textures, 3 no joined triangles, 4 no slope
const std::string c_byShader = "shader", c_none = "none"; ///< in the place of the word for steps

std::map<std::string, TerrainData> g_data; ///< by key; kept until the editor closes, for undo and the clipboard

// ---- text ----------------------------------------------------------------------------------------------

std::string toText( const TerrainData& data ){
	std::string text;
	const auto number = [&text]( int value ){ ( text += ' ' ) += std::to_string( value ); };
	text += "size";
	number( data.columns );
	number( data.rows );
	text += "\ngrid";
	number( data.grid );
	text += "\nthickness";
	number( data.thickness );
	text += "\nceiling";
	number( data.ceiling );
	text += "\njoin";
	number( data.join );
	text += "\ntextures";
	number( data.textures.size() );
	for ( const TerrainTexture& texture : data.textures ) {
		text += '\n' + texture.shader;
		number( texture.scale );
		text += ' ' + ( !texture.steps ? c_byShader : texture.steps->empty() ? c_none : *texture.steps );
		number( texture.flags.size() );
		for ( const auto& [word, on] : texture.flags ) {
			text += ' ' + word;
			number( on );
		}
	}
	text += "\nslope";
	for ( const int value : { int( data.slope.on ), data.slope.flat, data.slope.steep, data.slope.from, data.slope.to } )
		number( value );
	text += "\nheights\n";
	for ( int y = 0; y <= data.rows; ++y, text += '\n' )
		for ( int x = 0; x <= data.columns; ++x )
			number( data.height( x, y ) );
	text += "squares\n";
	for ( int y = 0; y < data.rows; ++y, text += '\n' )
		for ( int x = 0; x < data.columns; ++x )
			number( data.squares[y * data.columns + x] );
	if ( data.painted() ) {
		text += "paint\n";
		for ( int y = 0; y <= data.rows; ++y, text += '\n' )
			for ( int x = 0; x <= data.columns; ++x )
				number( data.paint[y * ( data.columns + 1 ) + x] );
	}
	return text;
}

class Reader
{
	std::string_view m_text;
public:
	bool failed = false;

	Reader( std::string_view text ) : m_text( text ){
	}
	std::string_view word(){
		constexpr char space[] = " \t\r\n";
		const std::size_t start = m_text.find_first_not_of( space );
		if ( start == std::string_view::npos )
			return {};
		m_text.remove_prefix( start );
		const std::string_view word = m_text.substr( 0, m_text.find_first_of( space ) );
		m_text.remove_prefix( word.size() );
		return word;
	}
	void expect( std::string_view text ){
		failed |= word() != text;
	}
	/// letters, digits and _: it gets into shaders
	std::string name(){
		const std::string_view text = word();
		failed |= text.empty() || !std::ranges::all_of( text, []( unsigned char c ){ return std::isalnum( c ) || c == '_'; } );
		return std::string( text );
	}
	int number( int min, int max ){
		const std::string text( word() );
		char* end;
		const long value = std::strtol( text.c_str(), &end, 10 );
		if ( text.empty() || *end != '\0' || value < min || value > max ) {
			failed = true;
			return min;
		}
		return value;
	}
};

bool fromText( Reader& in, int version, TerrainData& data ){
	in.expect( "size" );
	const int columns = in.number( 1, TerrainData::c_maxSquares );
	const int rows = in.number( 1, TerrainData::c_maxSquares );
	data.create( columns, rows );
	in.expect( "grid" );
	data.grid = in.number( 1, TerrainData::c_maxHeight );
	in.expect( "thickness" );
	data.thickness = in.number( TerrainData::c_minThickness, TerrainData::c_maxThickness );
	in.expect( "ceiling" );
	data.ceiling = in.number( 0, 1 );
	if ( version >= 4 ) {
		in.expect( "join" );
		data.join = in.number( TerrainData::c_joinNone, TerrainData::c_maxJoin );
	}
	if ( version == 1 ) {
		in.expect( "shader" );
		data.textures[0].shader = in.word();
	}
	else {
		in.expect( "textures" );
		data.textures.resize( in.number( 1, TerrainData::c_maxTextures ) );
		for ( TerrainTexture& texture : data.textures ) {
			texture.shader = in.word();
			texture.scale = in.number( TerrainData::c_minScale, TerrainData::c_maxScale );
			if ( version >= 3 ) {
				if ( const std::string steps = in.name(); steps != c_byShader )
					texture.steps = steps == c_none ? std::string() : steps;
				for ( int count = in.number( 0, 64 ); count != 0; --count ) {
					const std::string word = in.name();
					texture.flags[word] = in.number( 0, 1 );
				}
			}
		}
	}
	if ( version >= 5 ) {
		in.expect( "slope" );
		data.slope.on = in.number( 0, data.painted() );
		const int last = std::max<int>( data.textures.size(), 2 ) - 1;
		data.slope.flat = in.number( 0, last );
		data.slope.steep = in.number( 0, last );
		data.slope.from = in.number( 0, 89 );
		data.slope.to = in.number( data.slope.from + 1, 90 );
	}
	in.expect( "heights" );
	for ( int& height : data.heights )
		height = in.number( -TerrainData::c_maxHeight, TerrainData::c_maxHeight );
	in.expect( "squares" );
	for ( std::uint8_t& square : data.squares )
		square = in.number( 0, TerrainData::eOff | TerrainData::eOther );
	if ( data.painted() ) {
		in.expect( "paint" );
		for ( std::uint8_t& texture : data.paint )
			texture = in.number( 0, data.textures.size() - 1 );
	}
	return !in.failed;
}

/// puts \p data into g_data
std::string store( const TerrainData& data ){
	std::uint64_t hash = 14695981039346656037u; // FNV-1a
	for ( const unsigned char c : toText( data ) )
		hash = ( hash ^ c ) * 1099511628211u;
	for ( ;; ++hash ) {
		char key[17];
		snprintf( key, sizeof( key ), "%016llx", static_cast<unsigned long long>( hash ) );
		if ( const auto [i, inserted] = g_data.emplace( key, data ); inserted || i->second == data )
			return key;
	}
}

// ---- brushes -------------------------------------------------------------------------------------------

typedef std::array<int, 3> Corner;

/// a brush: three corners of the surface, counterclockwise from above, and the height of the flat other side
struct Piece
{
	std::array<Corner, 3> corners;
	int back;
	std::size_t slot; ///< as TerrainTriangle::slot
};

Piece makePiece( const TerrainData& data, const TerrainTriangle& triangle ){
	const Corner a = data.position( triangle.points[0] ), b = data.position( triangle.points[1] ), c = data.position( triangle.points[2] );
	const auto [low, high] = std::minmax( { a[2], b[2], c[2] } );
	return { { a, b, c }, data.ceiling ? high + data.thickness : low - data.thickness, triangle.slot };
}

std::vector<Piece> makePieces( const TerrainData& data ){
	std::vector<Piece> pieces;
	for ( const TerrainTriangle& triangle : data.triangles() )
		pieces.push_back( makePiece( data, triangle ) );
	return pieces;
}

void makeBrush( Brush& brush, const Piece& piece, const TerrainData& data, const Vector3& origin, const char* shader = nullptr ){
	if ( shader == nullptr )
		shader = data.surfaceShader();
	const TextureProjection projection = TextureTransform_getDefault();
	const char* caulk = GetCaulkShader();
	const auto surface = [&]( int i ){
		const Corner& corner = piece.corners[i];
		return DoubleVector3( corner[0], corner[1], corner[2] ) + DoubleVector3( origin );
	};
	const auto back = [&]( int i ){
		const Corner& corner = piece.corners[i];
		return DoubleVector3( corner[0], corner[1], piece.back ) + DoubleVector3( origin );
	};
	brush.clear();
	brush.reserve( 5 );
	if ( data.ceiling ) {
		brush.addPlane( surface( 0 ), surface( 1 ), surface( 2 ), shader, projection, BRUSH_DETAIL_MASK );
		brush.addPlane( back( 2 ), back( 1 ), back( 0 ), caulk, projection, BRUSH_DETAIL_MASK );
	}
	else{
		brush.addPlane( surface( 2 ), surface( 1 ), surface( 0 ), shader, projection, BRUSH_DETAIL_MASK );
		brush.addPlane( back( 0 ), back( 1 ), back( 2 ), caulk, projection, BRUSH_DETAIL_MASK );
	}
	for ( int i = 0; i < 3; ++i ) {
		brush.addPlane( back( i ), back( i ) + DoubleVector3( 0, 0, 64 ), back( ( i + 1 ) % 3 ), caulk, projection, BRUSH_DETAIL_MASK );
	}
}

scene::Node& insertBrush( scene::Node& terrain, const Piece& piece, const TerrainData& data, const Vector3& origin, Layer* layer ){
	NodeSmartReference node( GlobalBrushCreator().createBrush() );
	if ( layer != nullptr )
		node.get().m_layer = layer;
	makeBrush( *Node_getBrush( node ), piece, data, origin );
	Node_getTraversable( terrain )->insert( node );
	return node;
}

void insertBrushes( scene::Node& terrain, const TerrainData& data, const Vector3& origin, Layer* layer ){
	for ( const Piece& piece : makePieces( data ) )
		insertBrush( terrain, piece, data, origin, layer );
}

void setKeys( scene::Node& terrain, const TerrainData& data, const Vector3& origin ){
	const std::string key = store( data );
	Node_getEntity( terrain )->setKeyValue( c_originKey, StringStream<64>( origin[0], ' ', origin[1], ' ', origin[2] ) );
	Node_getEntity( terrain )->setKeyValue( c_terrainKey, key.c_str() );
	if ( const std::string link = keyValue( terrain, c_linkId ); !link.empty() ) // the copies get the same brushes
		forEachEntity( [&]( scene::Node& entity ){
			if ( link == keyValue( entity, c_linkId ) )
				Node_getEntity( entity )->setKeyValue( c_terrainKey, key.c_str() );
		} );
}

// ---- comparing -----------------------------------------------------------------------------------------

constexpr int c_parts = 4;

/// what two equal brushes have in common
struct Shape
{
	std::array<Corner, 6> corners{}; ///< in quarters of a unit, in order
	bool valid = true;               ///< six corners
	auto operator<=>( const Shape& ) const = default;

	explicit Shape( const Piece& piece ){
		for ( std::size_t i = 0; const Corner& corner : piece.corners )
			for ( const int z : { corner[2], piece.back } )
				corners[i++] = { corner[0] * c_parts, corner[1] * c_parts, z * c_parts };
		std::ranges::sort( corners );
	}
	Shape( const std::vector<DoubleVector3>& points, const DoubleVector3& origin ){
		std::vector<Corner> found;
		for ( const DoubleVector3& point : points ) {
			const DoubleVector3 v = ( point - origin ) * double( c_parts );
			found.push_back( { int( std::lround( v[0] ) ), int( std::lround( v[1] ) ), int( std::lround( v[2] ) ) } );
		}
		std::ranges::sort( found );
		found.erase( std::ranges::unique( found ).begin(), found.end() );
		if ( ( valid = found.size() == corners.size() ) )
			std::ranges::copy( found, corners.begin() );
	}
};

struct FoundBrush
{
	scene::Node* node;
	std::vector<DoubleVector3> corners;
	std::string shader; ///< of the surface; empty if not found or not detail

	FoundBrush( scene::Node& node, bool ceiling ) : node( &node ){
		const Brush& brush = *Node_getBrush( node );
		brush.evaluateBRep();
		for ( const auto& face : brush ) {
			for ( const WindingVertex& v : face->getWinding() )
				corners.push_back( v.vertex );
			if ( face->isDetail() && ( ceiling ? -1 : 1 ) * face->plane3().normal()[2] > 1e-4 )
				shader = face->GetShader();
		}
	}
};
} // namespace

// ---- data ----------------------------------------------------------------------------------------------

std::pair<double, double> TerrainSlope::limits() const {
	const auto square = []( int degrees ){ const double c = std::cos( degrees_to_radians( double( degrees ) ) ); return c * c; };
	return { square( from ), square( to ) };
}

double TerrainSlope::share( double up ) const {
	const auto [low, high] = limits();
	return std::clamp( ( up * up - low ) / ( high - low ), 0., 1. );
}

void TerrainData::create( int columns, int rows ){
	this->columns = columns;
	this->rows = rows;
	heights.assign( ( columns + 1 ) * ( rows + 1 ), 0 );
	paint.assign( heights.size(), 0 );
	squares.assign( columns * rows, 0 );
	for ( int i = 0; i < columns * rows; ++i )
		squares[i] = ( i % columns + i / columns ) % 2 ? eOther : 0; // else slopes of one direction look better than of the other
}

bool TerrainData::isEmpty() const {
	return std::ranges::all_of( squares, []( std::uint8_t square ){ return square & eOff; } );
}

const char* TerrainData::surfaceShader() const {
	return painted() ? c_paintedShader : textures[0].shader.c_str();
}

std::array<int, 3> TerrainData::triangle( std::size_t slot ) const {
	const int square = slot / 2, width = columns + 1;
	const int a = square / columns * width + square % columns, b = a + 1, c = b + width, d = a + width;
	if ( squares[square] & eOther )
		return slot % 2 == 0 ? std::array{ a, b, d } : std::array{ b, c, d };
	return slot % 2 == 0 ? std::array{ a, b, c } : std::array{ a, c, d };
}

bool TerrainData::isTriple( std::size_t slot ) const {
	if ( squares[slot / 2] & eOff )
		return false;
	const auto points = triangle( slot );
	const int a = paint[points[0]], b = paint[points[1]], c = paint[points[2]];
	return a != b && b != c && a != c;
}

void TerrainData::removeTriples( int keep, bool all ){
	if ( textures.size() < 3 )
		return;
	const auto triplesAt = [&]( int point ){ // around it
		const int x = point % ( columns + 1 ), y = point / ( columns + 1 );
		int count = 0;
		for ( int j = std::max( y - 1, 0 ); j <= std::min( y, rows - 1 ); ++j )
			for ( int i = std::max( x - 1, 0 ); i <= std::min( x, columns - 1 ); ++i )
				for ( const int half : { 0, 1 } ) {
					const std::size_t slot = ( j * columns + i ) * 2 + half;
					count += isTriple( slot ) && std::ranges::count( triangle( slot ), point ) != 0;
				}
		return count;
	};
	// first what leaves fewer of them, so this ends
	for ( bool changed = true; changed; ) {
		changed = false;
		for ( std::size_t slot = 0; slot < squares.size() * 2; ++slot ) {
			if ( !isTriple( slot ) )
				continue;
			const auto points = triangle( slot );
			std::pair<bool, int> best{ true, 0 }; // is of the texture to keep, change of the number
			int bestPoint = -1, bestTexture = 0;
			for ( const int point : points ) {
				const int old = paint[point], before = triplesAt( point );
				for ( const int other : points ) {
					const int texture = paint[other];
					if ( other == point )
						continue;
					paint[point] = texture;
					const std::pair<bool, int> result( old == keep, triplesAt( point ) - before );
					paint[point] = old;
					if ( result.second < 0 && ( bestPoint < 0 || result < best ) ) {
						best = result;
						bestPoint = point;
						bestTexture = texture;
					}
				}
			}
			if ( bestPoint >= 0 ) {
				paint[bestPoint] = bestTexture;
				changed = true;
			}
		}
	}
	// the numbers of the textures only get smaller, so this ends too
	for ( bool changed = all; changed; ) {
		changed = false;
		for ( std::size_t slot = 0; slot < squares.size() * 2; ++slot )
			if ( isTriple( slot ) ) {
				const auto points = triangle( slot );
				const auto [low, high] = std::ranges::minmax( points, {}, [&]( int point ){ return paint[point]; } );
				paint[high] = paint[low];
				changed = true;
			}
	}
}

void TerrainData::removeTexture( int texture ){
	textures.erase( textures.begin() + texture );
	const auto moved = [texture]( int i ){ return i == texture ? 0 : i > texture ? i - 1 : i; };
	for ( std::uint8_t& point : paint )
		point = moved( point );
	slope.flat = moved( slope.flat );
	slope.steep = moved( slope.steep );
	if ( slope.flat == slope.steep )
		( slope.flat != 0 ? slope.flat : slope.steep ) = slope.flat != 0 ? 0 : 1;
	slope.on &= painted();
}

double TerrainData::surfaceAt( double x, double y ) const {
	const double u = std::clamp( x / grid, 0., double( columns ) ), v = std::clamp( y / grid, 0., double( rows ) );
	const int i = std::min( int( u ), columns - 1 ), j = std::min( int( v ), rows - 1 );
	const double s = u - i, t = v - j;
	const double a = height( i, j ), b = height( i + 1, j ), c = height( i + 1, j + 1 ), d = height( i, j + 1 );
	if ( squares[j * columns + i] & eOther )
		return s + t <= 1 ? a + ( b - a ) * s + ( d - a ) * t : c + ( d - c ) * ( 1 - s ) + ( b - c ) * ( 1 - t );
	return s >= t ? a + ( b - a ) * s + ( c - b ) * t : a + ( c - d ) * s + ( d - a ) * t;
}

bool TerrainData::intersect( const DoubleVector3& start, const DoubleVector3& direction, bool holesToo, double& distance ) const {
	bool found = false;
	for ( int y = 0; y < rows; ++y )
		for ( int x = 0; x < columns; ++x ) {
			if ( !holesToo && ( squares[y * columns + x] & eOff ) )
				continue;
			for ( const std::size_t half : { 0, 1 } ) {
				const std::array<int, 3> points = triangle( ( std::size_t( y ) * columns + x ) * 2 + half );
				const auto corner = [&]( int i ){ const auto [x, y, z] = position( points[i] ); return DoubleVector3( x, y, z ); };
				const DoubleVector3 a = corner( 0 ), ab = corner( 1 ) - a, ac = corner( 2 ) - a;
				const DoubleVector3 cross = vector3_cross( direction, ac );
				const double determinant = vector3_dot( ab, cross ); // above 0: seen from above
				if ( ( ceiling ? -determinant : determinant ) < 1e-9 )
					continue;
				const DoubleVector3 from = start - a;
				const double u = vector3_dot( from, cross ) / determinant;
				const DoubleVector3 other = vector3_cross( from, ab );
				const double v = vector3_dot( direction, other ) / determinant, t = vector3_dot( ac, other ) / determinant;
				if ( u < 0 || v < 0 || u + v > 1 || t < 0 || ( found && t >= distance ) )
					continue;
				found = true;
				distance = t;
			}
		}
	return found;
}

int TerrainData::squaresFor( float size, int grid ){
	return std::max( 1, int( std::ceil( size / grid - .001 ) ) );
}

void TerrainData::setGrid( int grid ){
	if ( grid == this->grid )
		return;
	const TerrainData old = *this;
	create( squaresFor( old.columns * old.grid, grid ), squaresFor( old.rows * old.grid, grid ) );
	this->grid = grid;
	for ( int y = 0; y <= rows; ++y )
		for ( int x = 0; x <= columns; ++x ) {
			const double u = std::min( double( x ) * grid / old.grid, double( old.columns ) );
			const double v = std::min( double( y ) * grid / old.grid, double( old.rows ) );
			const int i = std::min( int( u ), old.columns - 1 ), j = std::min( int( v ), old.rows - 1 );
			const double s = u - i, t = v - j;
			height( x, y ) = std::lround( ( old.height( i, j ) * ( 1 - s ) + old.height( i + 1, j ) * s ) * ( 1 - t )
			                            + ( old.height( i, j + 1 ) * ( 1 - s ) + old.height( i + 1, j + 1 ) * s ) * t );
			paint[y * ( columns + 1 ) + x] = old.paint[( j + ( t >= .5 ) ) * ( old.columns + 1 ) + i + ( s >= .5 )];
		}
	for ( int y = 0; y < rows; ++y )
		for ( int x = 0; x < columns; ++x ) {
			const int i = std::min( int( ( x + .5 ) * grid / old.grid ), old.columns - 1 );
			const int j = std::min( int( ( y + .5 ) * grid / old.grid ), old.rows - 1 );
			squares[y * columns + x] |= old.squares[j * old.columns + i] & eOff;
		}
}

// ---- terrains of the map -------------------------------------------------------------------------------

scene::Node* Terrain_selected(){
	std::vector<scene::Node*> groups = Groups_selected();
	if ( groups.empty() && GlobalSelectionSystem().countSelected() == 0 && Groups_getOpen() != nullptr )
		groups.push_back( Groups_getOpen() );
	return groups.size() == 1 && !string_empty( keyValue( *groups[0], c_terrainKey ) ) ? groups[0] : nullptr;
}

ETerrainState Terrain_read( scene::Node& terrain, TerrainData& data, Vector3& origin ){
	const TerrainEdit edit( terrain );
	if ( edit.state() != ETerrainState::Missing ) {
		data = edit.data();
		origin = edit.origin();
	}
	return edit.state();
}

TerrainEdit::TerrainEdit( scene::Node& terrain ) : m_terrain( &terrain ), m_state( ETerrainState::Missing ){
	const TerrainData* data = Terrain_data( terrain );
	if ( data == nullptr )
		return;
	m_data = *data;
	m_brushes.assign( m_data.squares.size() * 2, nullptr );
	m_triangles = m_data.triangles();

	std::vector<std::pair<Shape, std::size_t>> wanted; // with their slots
	Corner low{ 0, 0, 0 };
	for ( bool first = true; const TerrainTriangle& triangle : m_triangles ) {
		const Piece piece = makePiece( m_data, triangle );
		wanted.push_back( { Shape( piece ), piece.slot } );
		for ( const Corner& corner : wanted.back().first.corners ) {
			for ( int i = 0; i < 3; ++i )
				low[i] = first ? corner[i] : std::min( low[i], corner[i] );
			first = false;
		}
	}
	std::ranges::sort( wanted );

	std::vector<FoundBrush> brushes;
	DoubleVector3 mins( 0, 0, 0 );
	bool others = false;
	forEachChild( terrain, [&]( scene::Node& node ){
		m_layer = node.m_layer;
		if ( Node_getBrush( node ) == nullptr ) {
			others = true;
			return;
		}
		bool first = brushes.empty();
		for ( const DoubleVector3& corner : brushes.emplace_back( node, m_data.ceiling ).corners ) {
			for ( int i = 0; i < 3; ++i )
				mins[i] = first ? corner[i] : std::min( mins[i], corner[i] );
			first = false;
		}
	} );

	// no two are equal: each has a place of its own on the grid
	const auto matches = [&]( const DoubleVector3& origin, bool assign ){
		std::size_t count = 0;
		for ( const FoundBrush& brush : brushes ) {
			const Shape shape( brush.corners, origin );
			if ( !shape.valid || brush.shader != m_data.surfaceShader() )
				continue;
			const auto i = std::ranges::lower_bound( wanted, shape, {}, &std::pair<Shape, std::size_t>::first );
			if ( i == wanted.end() || i->first != shape )
				continue;
			++count;
			if ( assign )
				m_brushes[i->second] = brush.node;
		}
		return count;
	};
	// it can have been moved: where the lowest corner is tells the place, unless it was changed there
	DoubleVector3 moved = mins - DoubleVector3( low[0], low[1], low[2] ) / c_parts;
	for ( int i = 0; i < 3; ++i )
		moved[i] = std::round( moved[i] * 8 ) / 8 + 0.; // without the errors of the brushes' corners, and no -0
	const std::size_t count = matches( moved, true );
	m_origin = moved;
	if ( count == wanted.size() && count == brushes.size() && !others && std::size_t( std::ranges::count( m_brushes, nullptr ) ) == m_brushes.size() - count ) {
		m_state = ETerrainState::Good;
		return;
	}
	m_state = ETerrainState::Changed;
	Vector3 stored;
	if ( string_parse_vector3( keyValue( terrain, c_originKey ), stored ) && matches( stored, false ) >= count ) {
		m_origin = stored;
		std::ranges::fill( m_brushes, nullptr );
		matches( stored, true );
	}
}

namespace
{
TerrainEdit* g_current = nullptr;
}

const TerrainEdit* TerrainEdit::current(){
	return g_current;
}

const TerrainData* Terrain_data( scene::Node& node ){
	const auto found = g_data.find( keyValue( node, c_terrainKey ) );
	return found != g_data.end() ? &found->second : nullptr;
}

void TerrainEdit::start(){
	g_current = this;
	const std::vector<scene::Node*> selected = Groups_selected();
	m_selected = std::ranges::find( selected, m_terrain ) != selected.end();
	m_started = m_data;
	GlobalUndoSystem().start();
}

void TerrainEdit::update( const TerrainData& data ){
	const TerrainData old = std::exchange( m_data, data );
	const bool all = !string_equal( old.surfaceShader(), data.surfaceShader() );
	const std::vector<TerrainTriangle> before = std::exchange( m_triangles, data.triangles() );
	std::vector<const TerrainTriangle*> places( m_brushes.size(), nullptr );
	for ( const TerrainTriangle& triangle : before )
		places[triangle.slot] = &triangle;
	const auto same = [&]( const TerrainTriangle& a, const TerrainTriangle& b ){
		return a.points == b.points && std::ranges::all_of( a.points, [&]( int point ){ return old.heights[point] == data.heights[point]; } );
	};
	std::vector<std::uint8_t> there( m_brushes.size(), false );
	for ( const TerrainTriangle& triangle : m_triangles ) {
		there[triangle.slot] = true;
		scene::Node*& node = m_brushes[triangle.slot];
		if ( node == nullptr )
			node = &insertBrush( *m_terrain, makePiece( data, triangle ), data, m_origin, m_layer );
		else if ( all || places[triangle.slot] == nullptr || !same( *places[triangle.slot], triangle ) )
			makeBrush( *Node_getBrush( *node ), makePiece( data, triangle ), data, m_origin );
	}
	for ( std::size_t slot = 0; slot < m_brushes.size(); ++slot )
		if ( !there[slot] && m_brushes[slot] != nullptr )
			Node_getTraversable( *m_terrain )->erase( *std::exchange( m_brushes[slot], nullptr ) );
	SceneChangeNotify();
}

void TerrainEdit::finish( const char* command ){
	g_current = nullptr;
	if ( !( m_data == m_started ) )
		setKeys( *m_terrain, m_data, m_origin );
	if ( m_selected ) // filled holes too
		Groups_select( *m_terrain );
	GlobalUndoSystem().finish( command );
	SceneChangeNotify();
}

std::vector<scene::Node*> Terrains_reachable(){
	std::vector<scene::Node*> terrains;
	GroupIndex index;
	forEachEntity( [&]( scene::Node& entity ){
		if ( string_empty( keyValue( entity, c_terrainKey ) ) || index.locked( entity ) )
			return;
		const std::vector<scene::Node*> brushes = children( entity );
		if ( std::ranges::any_of( brushes, []( const scene::Node* brush ){ return brush->visible(); } ) )
			terrains.push_back( &entity );
	} );
	return terrains;
}

void Terrain_write( scene::Node& terrain, const TerrainData& data, const Vector3& origin ){
	const std::vector<scene::Node*> selected = Groups_selected();
	const bool select = std::ranges::find( selected, &terrain ) != selected.end();
	UndoableCommand undo( "terrain" );
	Layer* layer = nullptr;
	for ( scene::Node* child : children( terrain ) ) {
		layer = child->m_layer;
		Node_getTraversable( terrain )->erase( *child );
	}
	insertBrushes( terrain, data, origin, layer );
	setKeys( terrain, data, origin );
	if ( select )
		Groups_select( terrain );
	SceneChangeNotify();
}

namespace
{
/// the selected brushes with the entities they are in; empty if there is anything else
std::vector<std::pair<scene::Node*, scene::Node*>> replaceable(){
	std::vector<std::pair<scene::Node*, scene::Node*>> brushes;
	if ( !Groups_selected().empty() )
		return brushes;
	class Gather : public SelectionSystem::Visitor
	{
		std::vector<std::pair<scene::Node*, scene::Node*>>& m_brushes;
	public:
		mutable bool m_others = false;
		Gather( std::vector<std::pair<scene::Node*, scene::Node*>>& brushes ) : m_brushes( brushes ){
		}
		void visit( scene::Instance& instance ) const override {
			const scene::Path& path = instance.path();
			if ( path.size() == 3 && Node_getBrush( path.top() ) != nullptr
			  && ( path[1].get_pointer() == Groups_getOpen() || path[1].get_pointer() == Map_FindWorldspawn( g_map ) ) )
				m_brushes.push_back( { path.top().get_pointer(), path[1].get_pointer() } );
			else
				m_others = true;
		}
	} gather( brushes );
	GlobalSelectionSystem().foreachSelected( gather );
	if ( gather.m_others )
		brushes.clear();
	return brushes;
}
} // namespace

bool Terrain_canCreate( Vector3& mins, Vector3& maxs ){
	if ( replaceable().empty() )
		return false;
	Select_GetBounds( mins, maxs );
	return true;
}

std::string Terrain_replacedShader( bool ceiling ){
	const auto replaced = replaceable();
	if ( replaced.empty() )
		return {};
	std::string shader;
	double best = .5;
	for ( const auto& face : *Node_getBrush( *replaced.front().first ) )
		if ( const double up = ( ceiling ? -1 : 1 ) * face->plane3().normal()[2]; up > best ) {
			best = up;
			shader = face->GetShader();
		}
	return shader_equal( shader.c_str(), GetCaulkShader() ) || shader == "textures/" ? std::string() : shader;
}

scene::Node& Terrain_insert( const TerrainData& data, const Vector3& origin, Layer* layer ){
	scene::Node& terrain = Groups_insert( "terrain" );
	insertBrushes( terrain, data, origin, layer );
	setKeys( terrain, data, origin );
	return terrain;
}

void Terrain_create( const TerrainData& data, const Vector3& origin ){
	const auto replaced = replaceable();
	if ( replaced.empty() )
		return;
	UndoableCommand undo( "makeTerrain" );
	Layer* layer = replaced.front().first->m_layer;
	scene::Node& terrain = Terrain_insert( data, origin, layer ); // first: an open group may have only these brushes
	for ( const auto& [brush, parent] : replaced )
		Node_getTraversable( *parent )->erase( *brush );
	GlobalSelectionSystem().setSelectedAll( false );
	Groups_select( terrain );
	SceneChangeNotify();
}

void Terrain_forget( scene::Node& node ){
	if ( const TerrainData* data = Terrain_data( node ); data != nullptr && data->painted() ) {
		const TerrainEdit edit( node );
		for ( const TerrainTriangle& triangle : edit.triangles() )
			if ( scene::Node* brush = edit.brushes()[triangle.slot] ) {
				const auto [a, b, c] = triangle.points;
				int texture = data->paint[b] == data->paint[c] ? data->paint[b] : data->paint[a]; // that of two, if any
				if ( data->slope.on ) {
					const auto corner = [&]( int point ){ const auto [x, y, z] = data->position( point ); return DoubleVector3( x, y, z ); };
					const DoubleVector3 normal = vector3_normalised( vector3_cross( corner( b ) - corner( a ), corner( c ) - corner( a ) ) );
					texture = data->slope.share( normal[2] ) < .5 ? data->slope.flat : data->slope.steep;
				}
				makeBrush( *Node_getBrush( *brush ), makePiece( *data, triangle ), *data, edit.origin(), data->textures[texture].shader.c_str() );
			}
	}
	for ( const char* key : { c_terrainKey, c_originKey, c_shaderKey, c_pictureKey, c_layersKey } )
		if ( !string_empty( keyValue( node, key ) ) )
			Node_getEntity( node )->setKeyValue( key, "" );
}

// ---- files ---------------------------------------------------------------------------------------------

namespace
{
auto terrainFile( const char* map ){
	return StringStream( map, ".terrain" );
}
} // namespace

void Terrain_loadFile( const char* filename ){
	const auto name = terrainFile( filename );
	if ( !file_exists( name ) )
		return;
	std::string text;
	{
		TextFileInputStream file( name );
		if ( file.failed() ) {
			globalErrorStream() << "Terrain: cannot read " << name << '\n';
			return;
		}
		char buffer[4096];
		while ( const std::size_t length = file.read( buffer, sizeof( buffer ) ) )
			text.append( buffer, length );
	}
	Reader in( text );
	in.expect( c_fileHeader );
	const int version = in.number( 1, c_fileVersion );
	while ( !in.failed ) {
		const std::string_view word = in.word();
		if ( word.empty() )
			return;
		in.failed = word != "terrain";
		const std::string key( in.word() );
		if ( TerrainData data; fromText( in, version, data ) )
			g_data.emplace( key, std::move( data ) );
	}
	globalErrorStream() << "Terrain: " << name << " is damaged or from a newer Radiant, its terrains cannot be edited\n";
}

void Terrain_moveFile( const char* from, const char* to ){
	if ( const auto name = terrainFile( from ); file_exists( name ) )
		if ( const auto target = terrainFile( to ); !file_move( name, target ) )
			globalErrorStream() << "Terrain: cannot write " << target << '\n';
}

void Terrain_saveFile( scene::Node& root, GraphTraversalFunc traverse, const char* filename ){
	class Keys : public scene::Traversable::Walker
	{
	public:
		mutable std::set<std::string> m_keys;
		bool pre( scene::Node& node ) const override {
			if ( const char* key = keyValue( node, c_terrainKey ); !string_empty( key ) )
				m_keys.insert( key );
			return true;
		}
	} keys;
	traverse( root, keys );

	std::string text;
	for ( const std::string& key : keys.m_keys ) {
		if ( const auto found = g_data.find( key ); found != g_data.end() )
			text += "\nterrain " + key + '\n' + toText( found->second );
		else
			globalWarningStream() << "Terrain: the data of " << key.c_str() << " is missing, only its brushes are saved\n";
	}
	if ( text.empty() )
		return;
	const auto name = terrainFile( filename );
	TextFileOutputStream file( name );
	text = std::string( c_fileHeader ) + ' ' + std::to_string( c_fileVersion ) + '\n' + text;
	if ( file.failed() || file.write( text.data(), text.size() ) != text.size() )
		globalErrorStream() << "Terrain: cannot write " << name << '\n';
}
