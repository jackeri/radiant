#pragma once

/// Terrain: ground of heights on a grid, that stays editable. ImGui editor only (Terrain_construct); both editors keep it.
///
/// A terrain is a group (groups.h) with the key "_terrain". Its brushes are made from a TerrainData, one for each triangle
/// (terrainmesh.cpp joins them where the ground is flat); the key has a hash of that, "_terrain_origin" the place. The data
/// is not changed: an edit makes a new one and changes the key. So undo, copies and linked copies need nothing else.
/// The data is kept beside each map file, in "<name>.map.terrain".
///
/// With more than one texture the brushes have the shader c_paintedShader, which makes the compiler take the textures from a
/// picture. The picture and the shaders it needs are written when the map is saved (terrainshaders.cpp); the camera draws
/// the paint itself (terrainview.cpp). With TerrainSlope::on they go by the slope of the ground instead: then the picture is
/// the same everywhere, and its only shader has both textures.

#include "generic/vector.h"
#include "imap.h" // GraphTraversalFunc

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace scene
{
class Node;
}
class Layer;
class Renderer;
class GroupIndex;

/// \brief What the game takes from a shader besides its picture, in the words that follow "surfaceparm".
struct TerrainGround
{
	std::string steps;           ///< a word that ends in "steps"; empty: the usual sound
	std::set<std::string> flags; ///< the other words that are known
};

struct TerrainTexture
{
	std::string shader; ///< "textures/..."
	// only painted terrain has these
	int scale = 50;     ///< percent: units of a pixel
	// what is missing here is as in the texture's own shader
	std::optional<std::string> steps;  ///< as TerrainGround::steps
	std::map<std::string, bool> flags;
	bool operator==( const TerrainTexture& ) const = default;
};

/// \brief Two of the textures instead of the paint: one where the ground is flat, one where it is steep.
struct TerrainSlope
{
	bool on = false; ///< only with more than one texture
	int flat = 0, steep = 1; ///< places in TerrainData::textures
	int from = 25, to = 45;  ///< degrees: up to the first only the flat one is seen, from the second only the steep one
	bool operator==( const TerrainSlope& ) const = default;

	/// \brief How much of the steep one is seen, 0 to 1; \p up is the Z of the normal.
	double share( double up ) const;
	/// \brief What the compiler needs to get the same: the squares of the cosines of both angles.
	std::pair<double, double> limits() const;
};

/// A triangle of the surface, counterclockwise from above: places in TerrainData::heights.
struct TerrainTriangle
{
	std::array<int, 3> points;
	std::size_t slot; ///< its number: that of the first of the smallest triangles in it, see TerrainData::triangle()
};

/// \brief A picture of heights: the lighter, the higher.
struct TerrainPicture
{
	int width = 0, height = 0;
	bool deep = false; ///< 16 bits in the file, not 8
	std::vector<std::uint16_t> values; ///< along X first, from the top, which is north
	int darkest = 0, lightest = 0;     ///< of the values
	std::optional<std::pair<int, int>> heights; ///< in the map, of black and white: only in those that save() wrote

	/// \brief The reason if it fails, else empty.
	std::string load( const char* filename );
	/// \brief The same with what is in the file.
	std::string read( const std::string& bytes, const char* filename );
	/// \brief As PNG.
	bool save( const char* filename ) const;
};

struct TerrainData
{
	enum ESquare : std::uint8_t
	{
		eOff = 1,   ///< a hole
		eOther = 2, ///< divided from +X -Y to -X +Y, not from -X -Y to +X +Y
	};
	int columns = 0, rows = 0; ///< squares along X and Y
	int grid = 128;            ///< units of a square
	int thickness = 16;        ///< of the brushes, at their thinnest
	bool ceiling = false;      ///< the surface looks down
	int join = c_joinNone;     ///< triangles are joined where the ground stays within so many units; 0: where it is exactly flat
	std::vector<TerrainTexture> textures{ 1 }; ///< at least one
	TerrainSlope slope;
	std::vector<int> heights;          ///< ( columns + 1 ) * ( rows + 1 ), along X first
	std::vector<std::uint8_t> paint;   ///< the texture of each point, as heights
	std::vector<std::uint8_t> squares; ///< columns * rows

	bool operator==( const TerrainData& ) const = default;

	static constexpr int c_maxSquares = 256; ///< along a side
	static constexpr int c_maxHeight = 1 << 16; ///< and lowest, below 0
	static constexpr int c_maxTextures = 16;
	static constexpr int c_joinNone = -1, c_maxJoin = 64;
	static constexpr int c_minScale = 5, c_maxScale = 1000;
	static constexpr int c_minThickness = 4, c_maxThickness = 4096;

	/// \brief A flat one.
	void create( int columns, int rows );
	int& height( int x, int y ){
		return heights[y * ( columns + 1 ) + x];
	}
	int height( int x, int y ) const {
		return heights[y * ( columns + 1 ) + x];
	}
	bool isEmpty() const; ///< all holes
	/// \brief Whether the textures are not on the brushes: by the paint, or by the slope.
	bool painted() const {
		return textures.size() > 1;
	}
	/// \brief The shader of the surfaces of the brushes.
	const char* surfaceShader() const;
	/// \brief The points of the triangle \p slot, square * 2 or + 1: places in heights, counterclockwise from above.
	std::array<int, 3> triangle( std::size_t slot ) const;
	/// \brief All that get a brush, joined as \a join says.
	std::vector<TerrainTriangle> triangles() const;
	std::array<int, 3> position( int point ) const {
		return { point % ( columns + 1 ) * grid, point / ( columns + 1 ) * grid, heights[point] };
	}
	/// \brief The height of the surface at a place; of the nearest edge outside of it.
	double surfaceAt( double x, double y ) const;
	/// \brief Where a ray meets the side of the surface that is seen; \p distance is in lengths of \p direction.
	bool intersect( const DoubleVector3& start, const DoubleVector3& direction, bool holesToo, double& distance ) const;
	/// \brief Whether the corners of the triangle have three textures: the compiler leaves the middle one out.
	bool isTriple( std::size_t slot ) const;
	/// \brief Paints single points again, so that there are fewer triples. Points with the texture \p keep are the last to change.
	/// One is left wherever three textures meet: only a band of one between the others removes it, which \p all makes.
	void removeTriples( int keep, bool all );
	/// \brief The first one left takes its place.
	void removeTexture( int texture );
	/// \brief The number of squares of size \p grid that cover \p size.
	static int squaresFor( float size, int grid );
	/// \brief The same ground with other squares; it can get up to one of them larger.
	void setGrid( int grid );
	/// \brief The heights as a picture, a value for each point; \p base is the height of the terrain in the map.
	TerrainPicture picture( int base ) const;
	/// \brief Whether the picture has the proportions of the ground.
	bool fits( const TerrainPicture& picture ) const;
	/// \brief Takes the heights from the picture: \p low for its darkest value, \p high for its lightest. It is stretched over
	/// the ground or, with \p cut, loses what is too much at two sides.
	void setHeights( const TerrainPicture& picture, int low, int high, bool cut );
};

/// \brief A road to be made: only for that, the terrain does not remember it. Places are from the terrain's lowest corner.
struct TerrainRoad
{
	struct Point
	{
		double x, y;
		int raise = 0; ///< above the ground that was there
		bool operator==( const Point& ) const = default;
	};
	std::vector<Point> points;
	int width = 256;
	int shoulder = 256; ///< on each side, where the ground goes back to what it was
	int texture = -1;   ///< to paint with; -1 for none

	/// \brief The middle of it; \p starts gets the place of each point in it.
	std::vector<DoubleVector3> curve( const TerrainData& ground, std::vector<std::size_t>* starts = nullptr ) const;
	/// \brief Half of the width, as the squares allow.
	double halfWidth( int grid ) const;
	void make( TerrainData& data ) const;
};

inline constexpr char c_paintedShader[] = "textures/common/terrain";

enum class ETerrainState
{
	Good,
	Changed, ///< its brushes are not those that were made: changed by hand, or turned
	Missing, ///< its data was not found
};

/// \brief The selected terrain or, if nothing is selected, the open one; null if there is not exactly one.
scene::Node* Terrain_selected();
/// \brief \p data and \p origin are set unless it is Missing.
ETerrainState Terrain_read( scene::Node& terrain, TerrainData& data, Vector3& origin );
/// \brief Makes the brushes again.
void Terrain_write( scene::Node& terrain, const TerrainData& data, const Vector3& origin );

/// \brief Changes a terrain step by step as one command, making only those brushes again that change.
class TerrainEdit
{
	scene::Node* m_terrain;
	ETerrainState m_state;
	TerrainData m_data;
	TerrainData m_started;
	Vector3 m_origin{ 0, 0, 0 };
	std::vector<TerrainTriangle> m_triangles;
	std::vector<scene::Node*> m_brushes; ///< by TerrainTriangle::slot; null where none begins
	Layer* m_layer = nullptr;
	bool m_selected = false;
public:
	/// \brief Valid until the scene changes, but for the changes made through it.
	explicit TerrainEdit( scene::Node& terrain );
	scene::Node& terrain() const {
		return *m_terrain;
	}
	/// \brief Only a Good one can be changed.
	ETerrainState state() const {
		return m_state;
	}
	const TerrainData& data() const {
		return m_data;
	}
	const Vector3& origin() const {
		return m_origin;
	}
	const std::vector<TerrainTriangle>& triangles() const {
		return m_triangles;
	}
	const std::vector<scene::Node*>& brushes() const {
		return m_brushes;
	}
	void start();
	/// \brief \p data has the same size, grid, thickness and side.
	void update( const TerrainData& data );
	void finish( const char* command );
	/// \brief The one between start() and finish(), or null.
	static const TerrainEdit* current();
};

/// \brief The data of \p node; null if it is not a terrain or its data is missing.
const TerrainData* Terrain_data( scene::Node& node );

/// \brief All terrains that can be seen and changed with the group that is open.
std::vector<scene::Node*> Terrains_reachable();

/// \brief The bounds of the selection; false if it is not made of brushes of the world or of the open group.
bool Terrain_canCreate( Vector3& mins, Vector3& maxs );
/// \brief The texture on the top, or with \p ceiling the bottom, of the first selected brush; empty if it is caulk.
std::string Terrain_replacedShader( bool ceiling );
/// \brief Replaces the selected brushes.
void Terrain_create( const TerrainData& data, const Vector3& origin );

/// \brief Makes terrain of brushes that are ground already: the selected ones, or all of the func_group that is painted by a picture.
class TerrainImport
{
public:
	enum EReason
	{
		eFits,
		eNoSurface,
		eOffGrid,
		eHeight,
		eHalf,
		eReasons
	};
	struct Found
	{
		TerrainData data;
		Vector3 origin{ 0, 0, 0 };
		int columns = 0, rows = 0;         ///< it cannot be made if they are more than TerrainData::c_maxSquares
		std::vector<scene::Node*> fitting; ///< the brushes it replaces
		std::vector<scene::Node*> others;
		std::array<int, eReasons> counts{}; ///< of brushes
		double moved = 0;                  ///< how far the ground moves at most
		int structural = 0, sides = 0;     ///< fitting brushes that close the map, that have textures at other sides
		int lostTextures = 0;
		bool fades = false;                ///< it had edges between textures
	};
	/// \brief Valid until the scene changes.
	TerrainImport();
	~TerrainImport();
	/// \brief Why there is nothing to make; empty if there is.
	const std::string& error() const {
		return m_error;
	}
	int grid() const {
		return m_grid;
	}
	std::size_t brushes() const;
	const std::vector<std::string>& notes() const {
		return m_notes;
	}
	/// \brief Whether the shaders have pictures that are left out.
	bool moreStages() const {
		return m_moreStages;
	}
	/// \brief Brushes fit if their corners are within \p tolerance units of the ground.
	Found find( int tolerance ) const;
	void make( const Found& found ) const;
	void select( const std::vector<scene::Node*>& brushes ) const;
	static const char* reasonText( EReason reason );
private:
	struct Source;
	struct Picture;
	void findGrid();
	void readPicture( scene::Node& entity );

	std::string m_error;
	std::vector<std::string> m_notes;
	std::vector<Source> m_sources;
	scene::Node* m_entity = nullptr; ///< the painted func_group
	std::vector<TerrainTexture> m_textures;
	std::unique_ptr<Picture> m_picture;
	bool m_ceiling = false;
	bool m_moreStages = false;
	int m_grid = 0, m_x = 0, m_y = 0; ///< the squares and where they start
};

/// \brief Leaves ordinary brushes with one texture each, if \p node is a terrain; inside an undoable command.
void Terrain_forget( scene::Node& node );

/// \brief For the map file \p filename: reads the data beside it, and moves it with the file.
void Terrain_loadFile( const char* filename );
void Terrain_moveFile( const char* from, const char* to );
/// \brief Writes the data of the terrains in \p root beside the map file \p filename, which \p traverse was used to write.
void Terrain_saveFile( scene::Node& root, GraphTraversalFunc traverse, const char* filename );

/// \brief The words for ground that the .game file lists: terrain_steps="..." or terrain_flags="...".
std::vector<std::string> Terrain_gameWords( const char* key );
/// \brief The ground of the texture's own shader. Reads its file.
TerrainGround Terrain_shaderGround( const char* shader );

/// \brief Before the map is saved as \p filename: writes the pictures and shaders of the painted terrains for the compiler,
/// and sets the keys that name them. \return true if these keys changed, so that the map has to be saved
bool Terrain_writeShaders( const char* filename );

/// \brief Draws the paint over the brushes of the painted terrains, in the textured modes of the camera.
/// \param groups if not null, only of the terrains that the open group locks or, with \p locked false, of the others
void Terrain_render( Renderer& renderer, GroupIndex* groups = nullptr, bool locked = false );
void Terrain_releaseStates();
