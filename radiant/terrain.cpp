/*
   Terrain: see terrain.h.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "terrain.h"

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
constexpr char c_terrainKey[] = "_terrain";
constexpr char c_originKey[] = "_terrain_origin";
constexpr char c_fileHeader[] = "radiant-terrain";
constexpr int c_fileVersion = 1;
constexpr int c_maxHeight = 1 << 16;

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
	text += "\nshader " + data.shader + "\nheights\n";
	for ( int y = 0; y <= data.rows; ++y, text += '\n' )
		for ( int x = 0; x <= data.columns; ++x )
			number( data.height( x, y ) );
	text += "squares\n";
	for ( int y = 0; y < data.rows; ++y, text += '\n' )
		for ( int x = 0; x < data.columns; ++x )
			number( data.squares[y * data.columns + x] );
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

bool fromText( Reader& in, TerrainData& data ){
	in.expect( "size" );
	const int columns = in.number( 1, TerrainData::c_maxSquares );
	const int rows = in.number( 1, TerrainData::c_maxSquares );
	data.create( columns, rows );
	in.expect( "grid" );
	data.grid = in.number( 1, c_maxHeight );
	in.expect( "thickness" );
	data.thickness = in.number( TerrainData::c_minThickness, TerrainData::c_maxThickness );
	in.expect( "ceiling" );
	data.ceiling = in.number( 0, 1 );
	in.expect( "shader" );
	data.shader = in.word();
	in.expect( "heights" );
	for ( int& height : data.heights )
		height = in.number( -c_maxHeight, c_maxHeight );
	in.expect( "squares" );
	for ( std::uint8_t& square : data.squares )
		square = in.number( 0, TerrainData::eOff | TerrainData::eOther );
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
};

std::vector<Piece> makePieces( const TerrainData& data ){
	std::vector<Piece> pieces;
	pieces.reserve( data.brushCount() );
	const auto add = [&]( const Corner& a, const Corner& b, const Corner& c ){
		const auto [low, high] = std::minmax( { a[2], b[2], c[2] } );
		pieces.push_back( { { a, b, c }, data.ceiling ? high + data.thickness : low - data.thickness } );
	};
	for ( int y = 0; y < data.rows; ++y )
		for ( int x = 0; x < data.columns; ++x ) {
			const std::uint8_t square = data.squares[y * data.columns + x];
			if ( square & TerrainData::eOff )
				continue;
			const auto corner = [&]( int right, int up ) -> Corner {
				return { ( x + right ) * data.grid, ( y + up ) * data.grid, data.height( x + right, y + up ) };
			};
			const Corner a = corner( 0, 0 ), b = corner( 1, 0 ), c = corner( 1, 1 ), d = corner( 0, 1 );
			if ( square & TerrainData::eOther ) {
				add( a, b, d );
				add( b, c, d );
			}
			else{
				add( a, b, c );
				add( a, c, d );
			}
		}
	return pieces;
}

void makeBrush( Brush& brush, const Piece& piece, const TerrainData& data, const Vector3& origin ){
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
	brush.reserve( 5 );
	if ( data.ceiling ) {
		brush.addPlane( surface( 0 ), surface( 1 ), surface( 2 ), data.shader.c_str(), projection, BRUSH_DETAIL_MASK );
		brush.addPlane( back( 2 ), back( 1 ), back( 0 ), caulk, projection, BRUSH_DETAIL_MASK );
	}
	else{
		brush.addPlane( surface( 2 ), surface( 1 ), surface( 0 ), data.shader.c_str(), projection, BRUSH_DETAIL_MASK );
		brush.addPlane( back( 0 ), back( 1 ), back( 2 ), caulk, projection, BRUSH_DETAIL_MASK );
	}
	for ( int i = 0; i < 3; ++i ) {
		brush.addPlane( back( i ), back( i ) + DoubleVector3( 0, 0, 64 ), back( ( i + 1 ) % 3 ), caulk, projection, BRUSH_DETAIL_MASK );
	}
}

void insertBrushes( scene::Node& terrain, const TerrainData& data, const Vector3& origin, Layer* layer ){
	scene::Traversable& brushes = *Node_getTraversable( terrain );
	for ( const Piece& piece : makePieces( data ) ) {
		NodeSmartReference node( GlobalBrushCreator().createBrush() );
		if ( layer != nullptr )
			node.get().m_layer = layer;
		makeBrush( *Node_getBrush( node ), piece, data, origin );
		brushes.insert( node );
	}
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

/// what two equal brushes have in common
struct Shape
{
	std::set<Corner> corners; ///< in quarters of a unit
	std::string shader;       ///< of the surface; empty if not found or not detail
	auto operator<=>( const Shape& ) const = default;
};
constexpr int c_parts = 4;

struct FoundBrush
{
	std::vector<DoubleVector3> corners;
	std::string shader;

	FoundBrush( const Brush& brush, bool ceiling ){
		brush.evaluateBRep();
		for ( const auto& face : brush ) {
			for ( const WindingVertex& v : face->getWinding() )
				corners.push_back( v.vertex );
			if ( face->isDetail() && ( ceiling ? -1 : 1 ) * face->plane3().normal()[2] > 1e-4 )
				shader = face->GetShader();
		}
	}
	Shape shape( const DoubleVector3& origin ) const {
		Shape shape{ {}, shader };
		for ( const DoubleVector3& corner : corners ) {
			const DoubleVector3 v = ( corner - origin ) * double( c_parts );
			shape.corners.insert( { int( std::lround( v[0] ) ), int( std::lround( v[1] ) ), int( std::lround( v[2] ) ) } );
		}
		return shape;
	}
};
} // namespace

// ---- data ----------------------------------------------------------------------------------------------

void TerrainData::create( int columns, int rows ){
	this->columns = columns;
	this->rows = rows;
	heights.assign( ( columns + 1 ) * ( rows + 1 ), 0 );
	squares.assign( columns * rows, 0 );
	for ( int i = 0; i < columns * rows; ++i )
		squares[i] = ( i % columns + i / columns ) % 2 ? eOther : 0; // else slopes of one direction look better than of the other
}

std::size_t TerrainData::brushCount() const {
	return std::ranges::count_if( squares, []( std::uint8_t square ){ return !( square & eOff ); } ) * 2;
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
	const auto found = g_data.find( keyValue( terrain, c_terrainKey ) );
	if ( found == g_data.end() )
		return ETerrainState::Missing;
	data = found->second;

	std::multiset<Shape> wanted;
	Corner low{ 0, 0, 0 };
	for ( bool first = true; const Piece& piece : makePieces( data ) ) {
		Shape shape{ {}, data.shader };
		for ( const Corner& corner : piece.corners )
			for ( const int z : { corner[2], piece.back } ) {
				const Corner point{ corner[0], corner[1], z };
				for ( int i = 0; i < 3; ++i )
					low[i] = first ? point[i] : std::min( low[i], point[i] );
				first = false;
				shape.corners.insert( { point[0] * c_parts, point[1] * c_parts, point[2] * c_parts } );
			}
		wanted.insert( std::move( shape ) );
	}

	std::vector<FoundBrush> brushes;
	DoubleVector3 mins( 0, 0, 0 );
	bool others = false;
	forEachChild( terrain, [&]( scene::Node& node ){
		const Brush* brush = Node_getBrush( node );
		if ( brush == nullptr ) {
			others = true;
			return;
		}
		bool first = brushes.empty();
		for ( const DoubleVector3& corner : brushes.emplace_back( *brush, data.ceiling ).corners ) {
			for ( int i = 0; i < 3; ++i )
				mins[i] = first ? corner[i] : std::min( mins[i], corner[i] );
			first = false;
		}
	} );

	const auto matches = [&]( const DoubleVector3& origin ){
		std::multiset<Shape> left = wanted;
		std::size_t count = 0;
		for ( const FoundBrush& brush : brushes )
			if ( const auto i = left.find( brush.shape( origin ) ); i != left.end() ) {
				left.erase( i );
				++count;
			}
		return count;
	};
	// it can have been moved: where the lowest corner is tells the place, unless it was changed there
	DoubleVector3 moved = mins - DoubleVector3( low[0], low[1], low[2] );
	for ( int i = 0; i < 3; ++i )
		moved[i] = std::round( moved[i] * 8 ) / 8 + 0.; // without the errors of the brushes' corners, and no -0
	const std::size_t count = matches( moved );
	origin = moved;
	if ( count == wanted.size() && count == brushes.size() && !others )
		return ETerrainState::Good;
	Vector3 stored;
	if ( string_parse_vector3( keyValue( terrain, c_originKey ), stored ) && matches( stored ) >= count )
		origin = stored;
	return ETerrainState::Changed;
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

void Terrain_create( const TerrainData& data, const Vector3& origin ){
	const auto replaced = replaceable();
	if ( replaced.empty() )
		return;
	UndoableCommand undo( "makeTerrain" );
	Layer* layer = replaced.front().first->m_layer;
	scene::Node& terrain = Groups_insert( "terrain" ); // first: an open group may have only these brushes
	for ( const auto& [brush, parent] : replaced )
		Node_getTraversable( *parent )->erase( *brush );
	insertBrushes( terrain, data, origin, layer );
	setKeys( terrain, data, origin );
	GlobalSelectionSystem().setSelectedAll( false );
	Groups_select( terrain );
	SceneChangeNotify();
}

void Terrain_forget( scene::Node& node ){
	for ( const char* key : { c_terrainKey, c_originKey } )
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
	in.number( 1, c_fileVersion );
	while ( !in.failed ) {
		const std::string_view word = in.word();
		if ( word.empty() )
			return;
		in.failed = word != "terrain";
		const std::string key( in.word() );
		if ( TerrainData data; fromText( in, data ) )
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
