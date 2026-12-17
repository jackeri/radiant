/*
   Terrain from brushes that are there already, such as those EasyGen made for the maps of the game.

   The surface of each brush, its one side that looks up, must lie on the corners of a grid. Where brushes do not agree on
   the height of a point, the most count and the others do not fit. A square of terrain is there or not, so one that
   is not covered as a whole is left out with its brushes. What does not fit stays as it is.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "terrain_.h"

#include "groups_.h"
#include "brush.h"
#include "brushmanip.h"
#include "brushnode.h"
#include "patch.h"
#include "select.h"

#include "iarchive.h"
#include "ifilesystem.h"
#include "iselection.h"
#include "iundo.h"
#include "os/path.h"
#include "stream/filestream.h"
#include "stream/stringstream.h"

#include <algorithm>
#include <cmath>
#include <set>

using namespace groups;

struct TerrainImport::Source
{
	scene::Node* node;
	scene::Node* parent;
	std::vector<DoubleVector3> corners; ///< of the surface; empty if it has not just one
	DoubleVector3 normal;
	std::string shader;
	bool structural = false;
	bool sides = false; ///< has textures besides the surface
};

struct TerrainImport::Picture
{
	int width, height;
	std::vector<std::uint8_t> indices; ///< along X first, from the top, which is north
	DoubleVector3 mins, maxs;          ///< what it is stretched over

	/// as q3map2 does it (GetShaderIndexForPoint)
	int at( double x, double y ) const {
		const float s = ( x - mins[0] ) / ( maxs[0] - mins[0] ), t = ( maxs[1] - y ) / ( maxs[1] - mins[1] );
		return indices[std::clamp( int( t * height ), 0, height - 1 ) * width + std::clamp( int( s * width ), 0, width - 1 )];
	}
};

namespace
{
bool isHidden( const std::string& shader ){
	return shader_equal( shader.c_str(), GetCaulkShader() ) || shader_equal( shader.c_str(), "textures/common/nodraw" );
}

/// the first of \p keys that the entity has
std::string firstValue( scene::Node& entity, std::initializer_list<const char*> keys ){
	for ( const char* key : keys )
		if ( const char* value = keyValue( entity, key ); !string_empty( value ) )
			return value;
	return {};
}

bool hasPicture( scene::Node& entity ){
	return !firstValue( entity, { c_pictureKey, "alphamap" } ).empty();
}

/// of a picture that the compiler reads: from the game's files, or from the folder of the map or the one above
std::string readFile( const std::string& name ){
	std::string bytes;
	const auto read = [&]( InputStream& stream ){
		std::vector<InputStream::byte_type> buffer( 1 << 16 );
		while ( const std::size_t length = stream.read( buffer.data(), buffer.size() ) )
			bytes.append( reinterpret_cast<const char*>( buffer.data() ), length );
	};
	if ( ArchiveFile* file = GlobalFileSystem().openFile( name.c_str() ) ) {
		read( file->getInputStream() );
		file->release();
		return bytes;
	}
	const char* map = Map_Name( g_map );
	const std::string folder( map, path_get_filename_start( map ) );
	for ( const std::string& path : { folder + name, folder + "../" + name } ) {
		FileInputStream file( path.c_str() );
		if ( !file.failed() ) {
			read( file );
			return bytes;
		}
	}
	return bytes;
}

/// the numbers of the colours, which is what counts here
bool readPcx( const std::string& bytes, int& width, int& height, std::vector<std::uint8_t>& values ){
	const auto byte = [&]( std::size_t at ){ return int( std::uint8_t( bytes[at] ) ); };
	const auto word = [&]( std::size_t at ){ return byte( at ) | byte( at + 1 ) << 8; };
	if ( bytes.size() < 128 || byte( 0 ) != 10 || byte( 2 ) != 1 || byte( 3 ) != 8 || byte( 65 ) != 1 )
		return false;
	width = word( 8 ) - word( 4 ) + 1;
	height = word( 10 ) - word( 6 ) + 1;
	const int line = word( 66 );
	if ( width < 2 || height < 2 || width > 4096 || height > 4096 || line < width )
		return false;
	std::size_t at = 128;
	for ( int y = 0; y < height; ++y )
		for ( int x = 0; x < line; ) {
			if ( at >= bytes.size() )
				return false;
			int value = byte( at++ ), count = 1;
			if ( value >= 192 ) {
				count = value - 192;
				if ( at >= bytes.size() )
					return false;
				value = byte( at++ );
			}
			for ( ; count != 0 && x < line; --count, ++x )
				if ( x < width )
					values.push_back( value );
		}
	return true;
}

/// in the plane: above 0 if \p point is left of the line from \p a to \p b
double leftOf( const DoubleVector3& a, const DoubleVector3& b, double x, double y ){
	return ( b[0] - a[0] ) * ( y - a[1] ) - ( b[1] - a[1] ) * ( x - a[0] );
}

/// a surface on the grid
struct Cover
{
	struct Point
	{
		int x, y;
		double z;
	};
	struct Square
	{
		int x, y;
		int missing; ///< corner, counterclockwise from -X -Y; -1: it is whole
	};
	std::vector<Point> points;
	std::vector<Square> squares;
	TerrainImport::EReason reason = TerrainImport::eFits;
};

constexpr double c_offGrid = .26;

int modulo( int value, int by ){
	return ( value % by + by ) % by;
}
} // namespace

const char* TerrainImport::reasonText( EReason reason ){
	static const char* const texts[] = { "", "no single surface that looks the right way", "corners beside the grid", "another height than their neighbours",
	                                     "their square is not covered as a whole" };
	return texts[reason];
}

TerrainImport::~TerrainImport() = default;

std::size_t TerrainImport::brushes() const {
	return m_sources.size();
}

TerrainImport::TerrainImport(){
	class Gather : public SelectionSystem::Visitor
	{
	public:
		mutable std::set<scene::Node*> parents;
		mutable std::vector<std::pair<scene::Node*, scene::Node*>> brushes;
		void visit( scene::Instance& instance ) const override {
			const scene::Path& path = instance.path();
			if ( path.size() == 3 && Node_getBrush( path.top() ) != nullptr
			  && ( path[1].get_pointer() == Map_FindWorldspawn( g_map ) || string_equal_nocase( keyValue( path[1].get(), "classname" ), "func_group" ) ) ) {
				brushes.push_back( { path.top().get_pointer(), path[1].get_pointer() } );
				parents.insert( path[1].get_pointer() );
			}
		}
	} gather;
	GlobalSelectionSystem().foreachSelected( gather );
	if ( gather.brushes.empty() ) {
		m_error = "Select the brushes of the ground, or one of them if they are a func_group.";
		return;
	}
	const auto painted = std::ranges::find_if( gather.parents, []( scene::Node* parent ){ return hasPicture( *parent ); } );
	for ( scene::Node* parent : gather.parents ) {
		if ( !string_empty( keyValue( *parent, c_terrainKey ) ) ) {
			m_error = "This is terrain already.";
			return;
		}
		if ( !string_empty( keyValue( *parent, c_linkId ) ) ) {
			m_error = "These brushes are in a linked group. Separate or ungroup it first.";
			return;
		}
	}
	if ( painted != gather.parents.end() && gather.parents.size() > 1 ) {
		m_error = "Some of the brushes belong to ground that is painted by a picture. Select only that, or only the others.";
		return;
	}
	// all of a painted one: the picture is stretched over it
	if ( scene::Node* parent = *gather.parents.begin(); parent != Map_FindWorldspawn( g_map ) && ( painted != gather.parents.end() || gather.brushes.size() == 1 ) ) {
		gather.brushes.clear();
		for ( scene::Node* child : children( *parent ) )
			if ( Node_getBrush( *child ) != nullptr )
				gather.brushes.push_back( { child, parent } );
	}

	// a ceiling if more brushes have only a lower side that is seen
	const auto seen = []( const Brush& brush, int up ){
		const Face* found = nullptr;
		for ( const auto& face : brush )
			if ( face->contributes() && up * face->plane3().normal()[2] > 1e-3 ) {
				if ( found != nullptr || isHidden( face->GetShader() ) )
					return static_cast<const Face*>( nullptr );
				found = face.get();
			}
		return found;
	};
	std::size_t floors = 0, ceilings = 0;
	for ( const auto& [node, parent] : gather.brushes ) {
		const Brush& brush = *Node_getBrush( *node );
		brush.evaluateBRep();
		floors += seen( brush, 1 ) != nullptr;
		ceilings += seen( brush, -1 ) != nullptr;
	}
	m_ceiling = ceilings > floors;
	for ( const auto& [node, parent] : gather.brushes ) {
		const Brush& brush = *Node_getBrush( *node );
		Source& source = m_sources.emplace_back( Source{ node, parent, {}, DoubleVector3( 0, 0, 0 ), {} } );
		const Face* surface = seen( brush, m_ceiling ? -1 : 1 );
		for ( const auto& face : brush )
			if ( face->contributes() ) {
				source.structural |= !face->isDetail();
				source.sides |= face.get() != surface && !isHidden( face->GetShader() );
			}
		if ( surface == nullptr )
			continue;
		source.normal = surface->plane3().normal();
		source.shader = surface->GetShader();
		for ( const WindingVertex& vertex : surface->getWinding() )
			source.corners.push_back( vertex.vertex );
		double area = 0; // counterclockwise from above
		for ( std::size_t i = 2; i < source.corners.size(); ++i )
			area += leftOf( source.corners[0], source.corners[i - 1], source.corners[i][0], source.corners[i][1] );
		if ( area < 0 )
			std::ranges::reverse( source.corners );
	}
	findGrid();
	if ( m_error.empty() && painted != gather.parents.end() )
		readPicture( **painted );
}

void TerrainImport::findGrid(){
	std::map<int, int> sizes;
	for ( const Source& source : m_sources )
		for ( int i = 0; i < 2 && !source.corners.empty(); ++i ) {
			const auto [low, high] = std::ranges::minmax( source.corners, {}, [i]( const DoubleVector3& corner ){ return corner[i]; } );
			const double size = high[i] - low[i];
			if ( size > 7.5 && size < 4096 && std::fabs( size - std::round( size ) ) < c_offGrid )
				++sizes[std::lround( size )];
		}
	std::vector<std::pair<int, int>> most; // count, size
	for ( const auto& [size, count] : sizes )
		most.push_back( { count, size } );
	std::ranges::sort( most, std::greater() );
	if ( most.size() > 12 )
		most.resize( 12 );

	struct Grid
	{
		int size, x, y;
		std::size_t count;
	};
	std::vector<Grid> grids;
	std::size_t best = 0;
	for ( const auto& [_, size] : most ) {
		std::map<int, int> places[2];
		for ( const Source& source : m_sources )
			for ( const DoubleVector3& corner : source.corners )
				for ( int i = 0; i < 2; ++i )
					++places[i][modulo( std::lround( corner[i] ), size )];
		const auto usual = []( const std::map<int, int>& places ){ return std::ranges::max_element( places, {}, &std::pair<const int, int>::second )->first; };
		Grid grid{ size, usual( places[0] ), usual( places[1] ), 0 };
		for ( const Source& source : m_sources )
			grid.count += !source.corners.empty() && std::ranges::all_of( source.corners, [&]( const DoubleVector3& corner ){
				const auto on = [size]( double value ){ return std::fabs( value / size - std::round( value / size ) ) * size < c_offGrid; };
				return on( corner[0] - grid.x ) && on( corner[1] - grid.y );
			} );
		best = std::max( best, grid.count );
		grids.push_back( grid );
	}
	// half of a grid fits too, with squares that are cut for nothing: the largest that is about as good
	const Grid* found = nullptr;
	for ( const Grid& grid : grids )
		if ( grid.count > 0 && grid.count >= best * .95 && ( found == nullptr || grid.size > found->size ) )
			found = &grid;
	if ( found == nullptr ) {
		m_error = "No ground was found in these brushes: each must have one side that looks up, with its corners on a grid of squares.";
		return;
	}
	m_grid = found->size;
	m_x = found->x;
	m_y = found->y;
}

void TerrainImport::readPicture( scene::Node& entity ){
	m_entity = &entity;
	const std::string name = firstValue( entity, { c_pictureKey, "alphamap" } ), shader = firstValue( entity, { c_shaderKey, "shader" } );
	const int count = std::atoi( firstValue( entity, { c_layersKey, "layers" } ).c_str() );
	const auto failed = [&]( const std::string& reason ){
		m_notes.push_back( "The ground gets only the first texture: " + reason );
		if ( m_textures.empty() )
			m_textures.push_back( { .shader = c_paintedShader } );
	};
	if ( shader.empty() || count < 1 || count > TerrainData::c_maxTextures )
		return failed( "its func_group has no key with the name of the shaders, or not 1 to 16 layers." );
	for ( int i = 0; i < count; ++i ) {
		bool more = false;
		if ( const auto texture = Terrain_readLayer( shader, i, count, more ) ) {
			m_textures.push_back( *texture );
			m_moreStages |= more;
		}
		else {
			m_textures.push_back( { .shader = c_paintedShader } );
			m_notes.push_back( "The shader of texture " + std::to_string( i + 1 ) + " was not found (textures/" + shader + '_' + std::to_string( i ) + "): replace it in the Sculpt window." );
		}
	}
	const std::string bytes = readFile( name );
	if ( bytes.empty() ) {
		return failed( "its picture " + name + " was not found, neither in the game's files nor beside the map." );
	}
	auto picture = std::make_unique<Picture>();
	if ( extension_equal( path_get_extension( name.c_str() ), "pcx" ) ) {
		if ( !readPcx( bytes, picture->width, picture->height, picture->indices ) ) {
			return failed( "its picture " + name + " cannot be read." );
		}
		for ( std::uint8_t& index : picture->indices )
			index = std::min<int>( index, count - 1 );
	}
	else if ( !extension_equal( path_get_extension( name.c_str() ), "tga" ) ) { // the original compiler reads .bmp and .lbm too, not done here
		return failed( "its picture " + name + " is neither .tga nor .pcx." );
	}
	else {
		TerrainPicture image;
		if ( const std::string error = image.read( bytes, name.c_str() ); !error.empty() ) {
			return failed( name + ": " + error );
		}
		picture->width = image.width;
		picture->height = image.height;
		for ( const std::uint16_t value : image.values )
			picture->indices.push_back( ( value >> 8 ) * count / 256 );
	}
	bool first = true;
	for ( scene::Node* child : children( entity ) ) {
		const Brush* brush = Node_getBrush( *child );
		const Patch* patch = Node_getPatch( *child );
		if ( brush == nullptr && patch == nullptr )
			continue;
		const AABB& bounds = brush != nullptr ? brush->localAABB() : patch->localAABB();
		for ( int i = 0; i < 3; ++i ) {
			const double low = bounds.origin[i] - bounds.extents[i], high = bounds.origin[i] + bounds.extents[i];
			picture->mins[i] = first ? low : std::min( picture->mins[i], low );
			picture->maxs[i] = first ? high : std::max( picture->maxs[i], high );
		}
		first = false;
	}
	m_picture = std::move( picture );
}

TerrainImport::Found TerrainImport::find( int tolerance ) const {
	Found found;
	std::vector<Cover> covers;
	for ( const Source& source : m_sources ) {
		Cover& cover = covers.emplace_back();
		if ( source.corners.empty() ) {
			cover.reason = eNoSurface;
			continue;
		}
		std::vector<DoubleVector3> corners; // in squares
		double area = 0;
		int left = 0, right = 0, front = 0, behind = 0;
		for ( const DoubleVector3& corner : source.corners ) {
			const double x = ( corner[0] - m_x ) / m_grid, y = ( corner[1] - m_y ) / m_grid;
			const int i = std::lround( x ), j = std::lround( y );
			if ( std::fabs( x - i ) * m_grid > c_offGrid || std::fabs( y - j ) * m_grid > c_offGrid )
				cover.reason = eOffGrid;
			const bool first = corners.empty();
			left = first ? i : std::min( left, i );
			right = first ? i : std::max( right, i );
			front = first ? j : std::min( front, j );
			behind = first ? j : std::max( behind, j );
			corners.push_back( DoubleVector3( i, j, 0 ) );
		}
		for ( std::size_t i = 2; i < corners.size(); ++i )
			area += leftOf( corners[0], corners[i - 1], corners[i][0], corners[i][1] );
		if ( cover.reason != eFits )
			continue;
		const auto inside = [&]( int x, int y ){
			for ( std::size_t i = 0; i < corners.size(); ++i )
				if ( leftOf( corners[i], corners[( i + 1 ) % corners.size()], x, y ) < -1e-6 )
					return false;
			return true;
		};
		for ( int y = front; y < behind; ++y )
			for ( int x = left; x < right; ++x ) {
				const bool in[] = { inside( x, y ), inside( x + 1, y ), inside( x + 1, y + 1 ), inside( x, y + 1 ) };
				const auto count = std::ranges::count( in, true );
				if ( count < 3 )
					continue;
				cover.squares.push_back( { x, y, count == 4 ? -1 : int( std::ranges::find( in, false ) - in ) } );
				area -= count == 4 ? 2 : 1;
			}
		if ( std::fabs( area ) > 1e-6 ) { // a slanted edge through a square
			cover.reason = eOffGrid;
			continue;
		}
		for ( int y = front; y <= behind; ++y )
			for ( int x = left; x <= right; ++x )
				if ( inside( x, y ) ) {
					const DoubleVector3& at = source.corners[0];
					const double z = at[2] - ( source.normal[0] * ( x * m_grid + m_x - at[0] ) + source.normal[1] * ( y * m_grid + m_y - at[1] ) ) / source.normal[2];
					cover.points.push_back( { x, y, z } );
				}
	}

	// the height of a point: the one that most of the brushes there agree with
	const double limit = std::max( double( tolerance ), .5 ) + .01;
	std::map<std::pair<int, int>, std::vector<double>> places;
	for ( const Cover& cover : covers )
		if ( cover.reason == eFits )
			for ( const Cover::Point& point : cover.points )
				places[{ point.x, point.y }].push_back( point.z );
	std::map<std::pair<int, int>, int> heights;
	for ( auto& [place, values] : places ) {
		std::ranges::sort( values );
		std::ptrdiff_t most = 0;
		double least = 0;
		for ( const double value : values ) {
			const double height = std::round( value );
			const auto agree = std::ranges::count_if( values, [&]( double other ){ return std::fabs( other - height ) <= limit; } );
			double error = 0;
			for ( const double other : values )
				if ( std::fabs( other - height ) <= limit )
					error += std::fabs( other - height );
			if ( agree > most || ( agree == most && error < least ) ) {
				most = agree;
				least = error;
				heights[place] = height;
			}
		}
	}
	for ( Cover& cover : covers )
		if ( cover.reason == eFits && std::ranges::any_of( cover.points, [&]( const Cover::Point& point ){
			return std::fabs( heights[{ point.x, point.y }] - point.z ) > limit;
		} ) )
			cover.reason = eHeight;

	// squares that are covered as a whole; what is left out can break others
	std::map<std::pair<int, int>, int> squares; // the corner that is missing in one of the two halves, or -1
	for ( bool again = true; again; ) {
		again = false;
		squares.clear();
		std::map<std::pair<int, int>, std::vector<std::pair<std::size_t, int>>> halves;
		for ( std::size_t i = 0; i < covers.size(); ++i )
			if ( covers[i].reason == eFits )
				for ( const Cover::Square& square : covers[i].squares )
					halves[{ square.x, square.y }].push_back( { i, square.missing } );
		for ( const auto& [place, parts] : halves ) {
			std::vector<std::size_t> used;
			for ( const auto& [i, missing] : parts ) {
				if ( missing == -1 ) {
					used = { i };
					squares[place] = -1;
					break;
				}
				const auto other = std::ranges::find( parts, ( missing + 2 ) % 4, &std::pair<std::size_t, int>::second );
				if ( other != parts.end() ) {
					used = { i, other->first };
					squares[place] = missing;
					break;
				}
			}
			for ( const auto& [i, _] : parts )
				if ( std::ranges::find( used, i ) == used.end() ) {
					covers[i].reason = eHalf;
					again = true;
				}
		}
	}

	for ( std::size_t i = 0; i < covers.size(); ++i ) {
		++found.counts[covers[i].reason];
		( covers[i].reason == eFits ? found.fitting : found.others ).push_back( m_sources[i].node );
		if ( covers[i].reason == eFits ) {
			found.structural += m_sources[i].structural;
			found.sides += m_sources[i].sides;
		}
	}
	if ( squares.empty() )
		return found;

	int left = squares.begin()->first.first, right = left, front = squares.begin()->first.second, behind = front;
	for ( const auto& [place, _] : squares ) {
		left = std::min( left, place.first );
		right = std::max( right, place.first );
		front = std::min( front, place.second );
		behind = std::max( behind, place.second );
	}
	TerrainData& data = found.data;
	data.grid = m_grid;
	data.ceiling = m_ceiling;
	data.join = 0; // only where nothing changes
	found.columns = right - left + 1;
	found.rows = behind - front + 1;
	if ( found.columns > TerrainData::c_maxSquares || found.rows > TerrainData::c_maxSquares )
		return found;
	data.create( found.columns, found.rows );

	// the places that are used
	std::map<std::pair<int, int>, int> points;
	for ( const auto& [place, _] : squares )
		for ( const int x : { 0, 1 } )
			for ( const int y : { 0, 1 } )
				points[{ place.first + x, place.second + y }] = heights[{ place.first + x, place.second + y }];
	const int base = std::ranges::min_element( points, {}, &std::pair<const std::pair<int, int>, int>::second )->second;
	found.origin = Vector3( left * m_grid + m_x, front * m_grid + m_y, base );
	const auto point = [&]( const std::pair<int, int>& place ){ return ( place.second - front ) * ( data.columns + 1 ) + place.first - left; };
	for ( const auto& [place, height] : points )
		data.heights[point( place )] = std::min( height - base, TerrainData::c_maxHeight );
	for ( const Cover& cover : covers )
		if ( cover.reason == eFits )
			for ( const Cover::Point& p : cover.points )
				found.moved = std::max( found.moved, std::fabs( heights[{ p.x, p.y }] - p.z ) );

	if ( m_picture != nullptr ) {
		data.textures = m_textures;
		for ( int y = 0; y <= data.rows; ++y )
			for ( int x = 0; x <= data.columns; ++x )
				data.paint[y * ( data.columns + 1 ) + x] = m_picture->at( found.origin[0] + x * m_grid, found.origin[1] + y * m_grid );
	}
	else if ( !m_textures.empty() ) {
		data.textures = m_textures;
	}
	else { // each point gets the texture that most brushes have there
		std::map<std::string, std::size_t> uses;
		for ( std::size_t i = 0; i < covers.size(); ++i )
			if ( covers[i].reason == eFits )
				++uses[m_sources[i].shader];
		std::vector<std::pair<std::size_t, std::string>> order;
		for ( const auto& [shader, count] : uses )
			order.push_back( { count, shader } );
		std::ranges::sort( order, std::greater() );
		found.lostTextures = order.size() - std::min<std::size_t>( order.size(), TerrainData::c_maxTextures );
		order.resize( order.size() - found.lostTextures );
		data.textures.clear();
		for ( const auto& [_, shader] : order )
			data.textures.push_back( { .shader = shader } );
		found.fades = data.painted();
		std::vector<std::array<int, TerrainData::c_maxTextures>> votes( data.heights.size() );
		for ( std::size_t i = 0; i < covers.size(); ++i )
			if ( covers[i].reason == eFits )
				if ( const auto texture = std::ranges::find( order, m_sources[i].shader, &std::pair<std::size_t, std::string>::second ); texture != order.end() )
					for ( const Cover::Point& p : covers[i].points )
						++votes[point( { p.x, p.y } )][texture - order.begin()];
		for ( std::size_t i = 0; i < votes.size(); ++i )
			data.paint[i] = std::ranges::max_element( votes[i] ) - votes[i].begin();
	}

	for ( int y = 0; y < data.rows; ++y )
		for ( int x = 0; x < data.columns; ++x ) {
			std::uint8_t& square = data.squares[y * data.columns + x];
			const auto i = squares.find( { left + x, front + y } );
			if ( i == squares.end() ) {
				square |= TerrainData::eOff;
				continue;
			}
			const int a = y * ( data.columns + 1 ) + x, b = a + 1, c = b + data.columns + 1, d = c - 1;
			const bool flat = data.heights[a] + data.heights[c] == data.heights[b] + data.heights[d]
			               && data.paint[a] == data.paint[b] && data.paint[a] == data.paint[c] && data.paint[a] == data.paint[d];
			if ( i->second != -1 && !flat ) // else either way is the same: as usual, so that it can be joined
				square = i->second % 2 ? 0 : TerrainData::eOther;
		}
	return found;
}

void TerrainImport::make( const Found& found ) const {
	UndoableCommand undo( "terrainFromBrushes" );
	const std::set<scene::Node*> fitting( found.fitting.begin(), found.fitting.end() );
	std::set<scene::Node*> parents;
	Layer* layer = found.fitting.front()->m_layer;
	for ( const Source& source : m_sources ) {
		if ( fitting.contains( source.node ) ) {
			parents.insert( source.parent );
		}
		else if ( m_entity != nullptr && !source.corners.empty() && found.data.columns != 0 ) { // the picture is not stretched over it any more
			DoubleVector3 middle( 0, 0, 0 );
			for ( const DoubleVector3& corner : source.corners )
				middle += corner / double( source.corners.size() );
			const int texture = m_picture != nullptr ? m_picture->at( middle[0], middle[1] ) : 0;
			for ( const auto& face : *Node_getBrush( *source.node ) )
				if ( face->GetShader() == source.shader )
					face->SetShader( m_textures[texture].shader.c_str() );
		}
	}
	scene::Node& terrain = Terrain_insert( found.data, found.origin, layer );
	for ( const Source& source : m_sources )
		if ( fitting.contains( source.node ) )
			Node_getTraversable( *source.parent )->erase( *source.node );
	scene::Node* const parent = parents.size() == 1 ? *parents.begin() : nullptr;
	if ( parent != nullptr && parent != Map_FindWorldspawn( g_map ) && parent != Groups_getOpen() ) { // light and shadow settings and the like
		class Copy : public Entity::Visitor
		{
			Entity& m_to;
		public:
			Copy( Entity& to ) : m_to( to ){
			}
			void visit( const char* key, const char* value ) override {
				for ( const char* other : { "classname", "shader", "alphamap", "layers", "terrain", "angle", "offsets", "_offsets", c_shaderKey, c_pictureKey, c_layersKey } )
					if ( string_equal( key, other ) )
						return;
				if ( !string_equal_prefix( key, "_tb_" ) )
					m_to.setKeyValue( key, value );
			}
		} copy( *Node_getEntity( terrain ) );
		Node_getEntity( *parent )->forEachKeyValue( copy );
	}
	if ( m_entity != nullptr )
		for ( const char* key : { "shader", "alphamap", "layers", "terrain", "offsets", "_offsets", c_shaderKey, c_pictureKey, c_layersKey } )
			if ( !string_empty( keyValue( *m_entity, key ) ) )
				Node_getEntity( *m_entity )->setKeyValue( key, "" );
	for ( scene::Node* old : parents )
		if ( old != Map_FindWorldspawn( g_map ) && old != Groups_getOpen() && Node_getTraversable( *old )->empty() )
			Node_getTraversable( GlobalSceneGraph().root() )->erase( *old );
	GlobalSelectionSystem().setSelectedAll( false );
	Groups_select( terrain );
	SceneChangeNotify();
}

void TerrainImport::select( const std::vector<scene::Node*>& brushes ) const {
	GlobalSelectionSystem().setSelectedAll( false );
	class Select : public scene::Instantiable::Visitor
	{
	public:
		void visit( scene::Instance& instance ) const override {
			Instance_setSelected( instance, true );
		}
	};
	for ( scene::Node* brush : brushes )
		Node_getInstantiable( *brush )->forEachInstance( Select() );
}
