#include "linkedgroups.h"

#include "groups_.h"
#include "brush.h"
#include "brushnode.h"
#include "commands.h"
#include "map.h"
#include "patch.h"
#include "preferences.h"
#include "select.h"

#include "eclasslib.h"
#include "instancelib.h"
#include "iselection.h"
#include "iundo.h"
#include "math/quaternion.h"
#include "stream/stringstream.h"
#include "stringio.h"
#include "transformlib.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace groups;

namespace
{
/// \p value without what rounding left of a multiple of \p step, so that objects on the grid stay on it
double clean( double value, double step, double error ){
	const double whole = std::round( value / step ) * step;
	return std::fabs( value - whole ) < error ? whole : value;
}
constexpr double c_cleanStep = .125, c_cleanError = 2e-4; ///< for positions

/// the upper three rows of a transformation; double, as errors would add up with each move
struct Placement
{
	std::array<std::array<double, 4>, 3> m{ { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 } } };

	Placement() = default;
	explicit Placement( const Matrix4& matrix ){
		for ( int row = 0; row < 3; ++row )
			for ( int col = 0; col < 4; ++col )
				m[row][col] = matrix[col * 4 + row];
	}
	bool operator==( const Placement& ) const = default;

	/// this after \p first
	Placement after( const Placement& first ) const {
		Placement result;
		for ( int row = 0; row < 3; ++row )
			for ( int col = 0; col < 4; ++col )
				result.m[row][col] = m[row][0] * first.m[0][col] + m[row][1] * first.m[1][col] + m[row][2] * first.m[2][col]
				                   + ( col == 3 ? m[row][3] : 0 );
		return result;
	}
	double determinant() const {
		return m[0][0] * ( m[1][1] * m[2][2] - m[1][2] * m[2][1] )
		     - m[0][1] * ( m[1][0] * m[2][2] - m[1][2] * m[2][0] )
		     + m[0][2] * ( m[1][0] * m[2][1] - m[1][1] * m[2][0] );
	}
	bool valid() const {
		const double det = determinant();
		return std::isfinite( det ) && std::fabs( det ) > 1e-9;
	}
	Placement inverse() const {
		Placement result;
		const double det = determinant();
		for ( int row = 0; row < 3; ++row )
			for ( int col = 0; col < 3; ++col ) {
				const int r1 = ( col + 1 ) % 3, r2 = ( col + 2 ) % 3, c1 = ( row + 1 ) % 3, c2 = ( row + 2 ) % 3;
				result.m[row][col] = ( m[r1][c1] * m[r2][c2] - m[r1][c2] * m[r2][c1] ) / det;
			}
		for ( int row = 0; row < 3; ++row )
			result.m[row][3] = -( result.m[row][0] * m[0][3] + result.m[row][1] * m[1][3] + result.m[row][2] * m[2][3] );
		return result;
	}
	DoubleVector3 direction( const DoubleVector3& v ) const {
		return DoubleVector3( m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2],
		                      m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2],
		                      m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2] );
	}
	DoubleVector3 point( const DoubleVector3& v ) const {
		return direction( v ) + DoubleVector3( m[0][3], m[1][3], m[2][3] );
	}
	static Placement translation( const DoubleVector3& v ){
		Placement result;
		for ( int row = 0; row < 3; ++row )
			result.m[row][3] = v[row];
		return result;
	}
	/// equal but for what differs between objects moved together
	bool isClose( const Placement& other ) const {
		for ( int row = 0; row < 3; ++row )
			for ( int col = 0; col < 4; ++col )
				if ( std::fabs( m[row][col] - other.m[row][col] ) > ( col == 3 ? .02 : 1e-5 ) )
					return false;
		return true;
	}
	Matrix4 matrix() const {
		Matrix4 result( g_matrix4_identity );
		for ( int row = 0; row < 3; ++row )
			for ( int col = 0; col < 4; ++col )
				result[col * 4 + row] = col == 3 ? clean( m[row][col], c_cleanStep, c_cleanError ) : clean( m[row][col], 1, 1e-6 );
		return result;
	}
};

Placement getPlacement( scene::Node& group ){
	Placement result;
	const char* text = keyValue( group, c_linkTransform );
	for ( int row = 0; row < 3; ++row )
		for ( int col = 0; col < 4; ++col ) {
			char* end;
			const double value = std::strtod( text, &end );
			if ( end == text )
				return Placement();
			result.m[row][col] = value;
			text = end;
		}
	return result;
}

void setPlacement( scene::Node& group, const Placement& placement ){
	std::string text;
	for ( const auto& row : placement.m )
		for ( const double value : row ) {
			char number[32];
			for ( int digits = 6; digits <= 17; ++digits ) { // the shortest that is exact
				snprintf( number, sizeof( number ), "%.*g", digits, value == 0 ? 0. : value );
				if ( std::strtod( number, nullptr ) == value )
					break;
			}
			text += number;
			text += ' ';
		}
	Node_getEntity( group )->setKeyValue( c_linkTransform, ( text + "0 0 0 1" ).c_str() );
}

const char* linkId( scene::Node& node ){
	const char* id = keyValue( node, c_linkId );
	return !string_empty( id ) && Node_isGroup( node ) ? id : "";
}

std::string newLinkId(){
	std::random_device random;
	std::array<unsigned, 4> parts;
	for ( unsigned& part : parts )
		part = random();
	char text[48];
	snprintf( text, sizeof( text ), "{%08x-%04x-4%03x-%04x-%04x%08x}", parts[0], parts[1] >> 16, parts[1] & 0xfff,
	          ( parts[2] >> 16 & 0x3fff ) | 0x8000, parts[2] & 0xffff, parts[3] );
	return text;
}

void unlink( scene::Node& group ){
	Node_getEntity( group )->setKeyValue( c_linkId, "" );
	Node_getEntity( group )->setKeyValue( c_linkTransform, "" );
}

/// the entities of the map by the group they are in
using Members = std::map<std::string, std::vector<scene::Node*>>;

Members findMembers(){
	Members members;
	forEachEntity( [&]( scene::Node& entity ){
		if ( const char* parent = keyValue( entity, c_parent ); !string_empty( parent ) )
			members[parent].push_back( &entity );
	} );
	return members;
}

const std::vector<scene::Node*>& membersOf( const Members& members, scene::Node& group ){
	static const std::vector<scene::Node*> s_none;
	const auto i = members.find( keyValue( group, c_id ) );
	return i != members.end() ? i->second : s_none;
}

/// Doom 3 places the brushes of its entities in another way
bool canLinkEntities(){
	return g_pGameDescription->mGameType != "doom3";
}

/// what cannot be copied: groups
std::size_t countUnlinkable( const std::vector<scene::Node*>& members ){
	return canLinkEntities() ? std::ranges::count_if( members, []( scene::Node* node ){ return Node_isGroup( *node ); } ) : members.size();
}

class Hash
{
	std::uint64_t m_hash = 14695981039346656037u;
public:
	void add( std::uint64_t value ){
		m_hash = ( m_hash ^ value ) * 1099511628211u;
		m_hash ^= m_hash >> 32;
	}
	void add( double value ){
		std::uint64_t bits;
		std::memcpy( &bits, &value, sizeof( bits ) );
		add( bits );
	}
	void add( const char* text ){
		for ( ; *text != '\0'; ++text )
			add( std::uint64_t( *text ) );
		add( std::uint64_t( 0 ) );
	}
	std::uint64_t get() const {
		return m_hash;
	}
};

/// of all that is copied to the linked groups, for each brush and patch
using Contents = std::vector<std::uint64_t>;

Contents hashContents( scene::Node& group ){
	Contents contents;
	forEachChild( group, [&]( scene::Node& node ){
		Hash hash;
		if ( Brush* brush = Node_getBrush( node ) ) {
			hash.add( std::uint64_t( brush->size() ) );
			for ( const auto& face : *brush ) {
				const FacePlane& plane = face->getPlane();
				if ( FacePlane::isDoom3Plane() ) {
					const Plane3& p = plane.getDoom3Plane();
					for ( const double value : { p.a, p.b, p.c, p.d } )
						hash.add( value );
				}
				else {
					for ( const DoubleVector3& point : plane.planePoints() )
						for ( int i = 0; i < 3; ++i )
							hash.add( point[i] );
				}
				hash.add( face->GetShader() );
				ContentsFlagsValue flags;
				face->GetFlags( flags );
				for ( const int value : { flags.m_surfaceFlags, flags.m_contentFlags, flags.m_value } )
					hash.add( std::uint64_t( value ) );
				TextureProjection projection;
				face->GetTexdef( projection );
				const texdef_t& texdef = projection.m_texdef;
				for ( const float value : { texdef.shift[0], texdef.shift[1], texdef.rotate, texdef.scale[0], texdef.scale[1] } )
					hash.add( double( value ) );
				for ( const auto& row : projection.m_brushprimit_texdef.coords )
					for ( const float value : row )
						hash.add( double( value ) );
				if ( g_bp_globals.m_texdefTypeId == TEXDEFTYPEID_VALVE )
					for ( int i = 0; i < 3; ++i ) {
						hash.add( double( projection.m_basis_s[i] ) );
						hash.add( double( projection.m_basis_t[i] ) );
					}
			}
		}
		else if ( Patch* patch = Node_getPatch( node ) ) {
			for ( const std::size_t value : { patch->getWidth(), patch->getHeight(), std::size_t( patch->m_patchDef3 ), patch->m_subdivisions_x, patch->m_subdivisions_y } )
				hash.add( std::uint64_t( value ) );
			hash.add( patch->GetShader() );
			for ( const PatchControl& control : patch->getControlPoints() ) {
				for ( int i = 0; i < 3; ++i )
					hash.add( double( control.m_vertex[i] ) );
				for ( int i = 0; i < 2; ++i )
					hash.add( double( control.m_texcoord[i] ) );
			}
		}
		contents.push_back( hash.get() );
	} );
	return contents;
}

DoubleVector3 originKey( scene::Node& entity ){
	Vector3 origin;
	return string_parse_vector3( keyValue( entity, "origin" ), origin ) ? DoubleVector3( origin ) : DoubleVector3( 0, 0, 0 );
}

bool isContainer( scene::Node& entity ){
	return Node_getEntity( entity )->isContainer();
}

/// where the brushes of \p entity are: those of an entity with an origin are relative to it
DoubleVector3 childOffset( scene::Node& entity ){
	return isContainer( entity ) ? originKey( entity ) : DoubleVector3( 0, 0, 0 );
}

DoubleVector3 centreOf( scene::Node& entity ){
	if ( !isContainer( entity ) )
		return originKey( entity );
	AABB bounds;
	forEachChild( entity, [&]( scene::Node& node ){
		if ( Brush* brush = Node_getBrush( node ) ) {
			brush->evaluateBRep();
			aabb_extend_by_aabb_safe( bounds, brush->localAABB() );
		}
		else if ( Patch* patch = Node_getPatch( node ) )
			aabb_extend_by_aabb_safe( bounds, patch->localAABB() );
	} );
	return DoubleVector3( bounds.origin ) + originKey( entity );
}

using Keys = std::map<std::string, std::string>;

/// an entity in a linked group
struct Part
{
	scene::Node* node;
	Keys keys;
	Contents contents;
	DoubleVector3 centre;

	bool operator==( const Part& other ) const {
		return node == other.node && keys == other.keys && contents == other.contents;
	}
	const std::string& key( const std::string& name ) const {
		static const std::string s_none;
		const auto i = keys.find( name );
		return i != keys.end() ? i->second : s_none;
	}
};

/// without those of the editor
Keys getKeys( scene::Node& entity ){
	class Get : public Entity::Visitor
	{
	public:
		Keys m_keys;
		void visit( const char* key, const char* value ) override {
			if ( !string_equal_prefix( key, "_tb_" ) )
				m_keys.emplace( key, value );
		}
	} get;
	Node_getEntity( entity )->forEachKeyValue( get );
	get.m_keys["classname"] = keyValue( entity, "classname" );
	return get.m_keys;
}

Part getPart( scene::Node& entity ){
	return Part{ .node = &entity, .keys = getKeys( entity ), .contents = hashContents( entity ), .centre = centreOf( entity ) };
}

/// all that is copied to the linked groups
struct Snapshot
{
	Contents contents; ///< its own brushes and patches
	std::vector<Part> entities;
	bool operator==( const Snapshot& ) const = default;
	bool empty() const {
		return contents.empty() && entities.empty();
	}
};

Snapshot getSnapshot( scene::Node& group, const std::vector<scene::Node*>& members ){
	Snapshot snapshot{ .contents = hashContents( group ) };
	if ( canLinkEntities() )
		for ( scene::Node* member : members )
			if ( !Node_isGroup( *member ) )
				snapshot.entities.push_back( getPart( *member ) );
	return snapshot;
}

/// a linked group at the start of the command
struct State
{
	Snapshot snapshot;
	std::size_t unlinkable;
	bool edited = false;
	bool editedBeforeMove = false; ///< so the snapshot is not from before the edit
	bool moved = false; ///< as a whole
};
std::map<scene::Node*, State> g_states;

State getState( scene::Node& group, const std::vector<scene::Node*>& members ){
	return State{ .snapshot = getSnapshot( group, members ), .unlinkable = countUnlinkable( members ) };
}

/// closed groups whose transforms are about to be applied
struct Moving
{
	scene::Node* group;
	Placement placement;
	std::vector<std::pair<scene::Node*, std::string>> angles; ///< the "angle" of its entities
};
std::vector<Moving> g_moving;

template<typename Functor>
void forEachLinked( const Functor& functor ){
	std::vector<scene::Node*> linked; // the functor can change the map
	forEachEntity( [&]( scene::Node& entity ){
		if ( !string_empty( linkId( entity ) ) )
			linked.push_back( &entity );
	} );
	for ( scene::Node* group : linked )
		functor( *group );
}

/// how \p node is being moved as an object; nothing if it is not, or if it is being reshaped
std::optional<Placement> transformOf( scene::Node& node ){
	class Get : public scene::Instantiable::Visitor
	{
	public:
		mutable std::optional<Placement> m_placement;
		void visit( scene::Instance& instance ) const override {
			if ( Transformable* transformable = Instance_getTransformable( instance ) ) { // of brushes and patches:
				const TransformModifier& modifier = static_cast<const TransformModifier&>( *transformable );
				if ( modifier.getType() == TRANSFORM_PRIMITIVE && !modifier.isIdentity() )
					m_placement.emplace( modifier.calculateTransform() );
			}
		}
	} get;
	if ( scene::Instantiable* instantiable = Node_getInstantiable( node ) )
		instantiable->forEachInstance( get );
	return get.m_placement;
}

/// the transformation that all of \p group gets; nothing if its parts get different ones
std::optional<Placement> transformOfAll( scene::Node& group, const std::vector<scene::Node*>& members ){
	std::optional<Placement> result;
	const auto add = [&result]( const std::optional<Placement>& placement ){
		if ( placement && !result )
			result = placement;
		return placement && result->isClose( *placement );
	};
	const auto addChildren = [&]( scene::Node& entity ){
		const DoubleVector3 offset = childOffset( entity );
		for ( scene::Node* child : children( entity ) ) {
			std::optional<Placement> placement = transformOf( *child );
			if ( placement && offset != DoubleVector3( 0, 0, 0 ) )
				placement = Placement::translation( offset ).after( placement->after( Placement::translation( -offset ) ) );
			if ( !add( placement ) )
				return false;
		}
		return true;
	};
	if ( !addChildren( group ) )
		return std::nullopt;
	for ( scene::Node* member : members )
		if ( isContainer( *member ) && !addChildren( *member ) )
			return std::nullopt;
	for ( scene::Node* member : members )
		if ( !isContainer( *member ) ) {
			std::optional<Placement> placement = transformOf( *member );
			if ( placement ) { // its translation is that of its origin
				const DoubleVector3 origin = originKey( *member ), turned = placement->direction( origin );
				for ( int i = 0; i < 3; ++i )
					placement->m[i][3] += origin[i] - turned[i];
			}
			if ( !add( placement ) )
				return std::nullopt;
		}
	return result;
}

/// Turns the direction that "angle" holds. Moving an entity does not do this for those made of brushes (the way a door
/// opens) nor, if it is mirrored, for the others.
void turnAngle( Entity& entity, const char* angle, const Placement& placement ){
	if ( entity.hasKeyValue( "angles" ) )
		return;
	double degrees = std::atof( angle );
	const bool vertical = entity.isContainer() && ( degrees == -1 || degrees == -2 );
	const DoubleVector3 direction = placement.direction( vertical
	                                ? DoubleVector3( 0, 0, degrees == -1 ? 1 : -1 )
	                                : DoubleVector3( std::cos( degrees_to_radians( degrees ) ), std::sin( degrees_to_radians( degrees ) ), 0 ) );
	const double length = vector3_length( direction );
	if ( length == 0 )
		return;
	if ( entity.isContainer() && std::fabs( direction[2] ) > .999 * length )
		degrees = direction[2] > 0 ? -1 : -2;
	else {
		degrees = clean( radians_to_degrees( std::atan2( direction[1], direction[0] ) ), .125, .005 );
		if ( degrees < 0 )
			degrees += 360;
	}
	if ( std::fabs( degrees - std::atof( angle ) ) < .001 ) // as it was
		entity.setKeyValue( "angle", angle );
	else if ( degrees == 0 )
		entity.setKeyValue( "angle", "" );
	else {
		char text[32];
		snprintf( text, sizeof( text ), "%g", degrees );
		entity.setKeyValue( "angle", text );
	}
}

/// whether turnAngle() is needed after \p entity was transformed
bool needsTurnedAngle( const Entity& entity, const char* angle, const Placement& placement ){
	const bool hasAngle = !string_empty( angle );
	if ( entity.isContainer() ) // without the key these two move to the east
		return hasAngle || string_equal( entity.getClassName(), "func_door" ) || string_equal( entity.getClassName(), "func_button" );
	return hasAngle && placement.determinant() < 0 && !entity.getEntityClass().miscmodel_is; // models get a negative scale
}

/// a transformed copy of \p node that is in no map
NodeSmartReference copyTransformed( scene::Node& node, const Placement& placement ){
	NodeSmartReference copy( Node_Clone( node ) );
	if ( placement == Placement() )
		return copy;
	const Matrix4 matrix = placement.matrix();
	if ( Brush* brush = Node_getBrush( copy ) ) {
		brush->evaluateBRep();
		for ( const auto& face : *brush )
			face->cacheCentroid();
		const bool lock = g_brush_texturelock_enabled;
		g_brush_texturelock_enabled = true;
		brush->transform( matrix );
		g_brush_texturelock_enabled = lock;
		brush->freezeTransform();
		if ( !FacePlane::isDoom3Plane() )
			for ( const auto& face : *brush ) {
				for ( DoubleVector3& point : face->getPlane().planePoints() )
					for ( int i = 0; i < 3; ++i )
						point[i] = clean( point[i], c_cleanStep, c_cleanError );
				face->getPlane().MakePlane();
				face->planeChanged();
			}
	}
	else if ( Patch* patch = Node_getPatch( copy ) ) {
		patch->revertTransform();
		patch->transform( matrix );
		std::ranges::copy( patch->getControlPointsTransformed(), patch->getControlPoints().begin() );
		for ( PatchControl& control : patch->getControlPoints() )
			for ( int i = 0; i < 3; ++i )
				control.m_vertex[i] = clean( control.m_vertex[i], c_cleanStep, c_cleanError );
		patch->controlPointsChanged();
	}
	return copy;
}

/// the same but for rounding
bool isSame( scene::Node& node, scene::Node& other ){
	const auto close = []( double a, double b, double error ){ return std::fabs( a - b ) < error; };
	if ( Brush *a = Node_getBrush( node ), *b = Node_getBrush( other ); a != nullptr && b != nullptr ) {
		return !FacePlane::isDoom3Plane() && std::equal( a->begin(), a->end(), b->begin(), b->end(), [&]( const auto& face, const auto& otherFace ){
			for ( std::size_t point = 0; point < 3; ++point )
				for ( int i = 0; i < 3; ++i )
					if ( !close( face->getPlane().planePoints()[point][i], otherFace->getPlane().planePoints()[point][i], .002 ) )
						return false;
			ContentsFlagsValue flags, otherFlags;
			face->GetFlags( flags );
			otherFace->GetFlags( otherFlags );
			TextureProjection projection, otherProjection;
			face->GetTexdef( projection );
			otherFace->GetTexdef( otherProjection );
			const texdef_t &texdef = projection.m_texdef, &otherTexdef = otherProjection.m_texdef;
			for ( int i = 0; i < 2; ++i ) {
				if ( !close( texdef.shift[i], otherTexdef.shift[i], .002 ) || !close( texdef.scale[i], otherTexdef.scale[i], 1e-5 ) )
					return false;
				for ( int j = 0; j < 3; ++j )
					if ( !close( projection.m_brushprimit_texdef.coords[i][j], otherProjection.m_brushprimit_texdef.coords[i][j], j == 2 ? .002 : 1e-5 ) )
						return false;
			}
			if ( g_bp_globals.m_texdefTypeId == TEXDEFTYPEID_VALVE )
				for ( int i = 0; i < 3; ++i )
					if ( !close( projection.m_basis_s[i], otherProjection.m_basis_s[i], 1e-5 ) || !close( projection.m_basis_t[i], otherProjection.m_basis_t[i], 1e-5 ) )
						return false;
			return close( texdef.rotate, otherTexdef.rotate, .001 )
			    && string_equal( face->GetShader(), otherFace->GetShader() )
			    && flags.m_surfaceFlags == otherFlags.m_surfaceFlags
			    && flags.m_contentFlags == otherFlags.m_contentFlags
			    && flags.m_value == otherFlags.m_value;
		} );
	}
	if ( Patch *a = Node_getPatch( node ), *b = Node_getPatch( other ); a != nullptr && b != nullptr ) {
		return a->getWidth() == b->getWidth() && a->getHeight() == b->getHeight()
		    && a->m_patchDef3 == b->m_patchDef3 && a->m_subdivisions_x == b->m_subdivisions_x && a->m_subdivisions_y == b->m_subdivisions_y
		    && string_equal( a->GetShader(), b->GetShader() )
		    && std::equal( a->getControlPoints().begin(), a->getControlPoints().end(), b->getControlPoints().begin(), b->getControlPoints().end(), [&]( const PatchControl& c, const PatchControl& d ){
			return close( c.m_vertex[0], d.m_vertex[0], .002 ) && close( c.m_vertex[1], d.m_vertex[1], .002 ) && close( c.m_vertex[2], d.m_vertex[2], .002 )
			    && close( c.m_texcoord[0], d.m_texcoord[0], 1e-4 ) && close( c.m_texcoord[1], d.m_texcoord[1], 1e-4 );
		} );
	}
	return false;
}

/// makes \p node what \p other is, which keeps its layer, selection and so on; false if they are of different kinds
bool assign( scene::Node& node, scene::Node& other ){
	if ( Brush *brush = Node_getBrush( node ), *otherBrush = Node_getBrush( other ); brush != nullptr && otherBrush != nullptr ) {
		brush->clear();
		brush->copy( *otherBrush );
		return true;
	}
	if ( Patch *patch = Node_getPatch( node ), *otherPatch = Node_getPatch( other ); patch != nullptr && otherPatch != nullptr ) {
		UndoMemento* state = otherPatch->exportState();
		patch->importState( state );
		state->release();
		return true;
	}
	return false;
}

/// Makes the brushes and patches of \p target those of \p source.
/// What did not change in the source and is right in the target is left alone: rounding errors would add up.
/// \param now of the source
/// \param before of the source at the start of the command, when its parts were in the order of the target's
/// \param placement from the source to the target
void updateChildren( scene::Node& target, scene::Node& source, const Placement& placement, const Contents& now, const Contents& before ){
	const std::vector<scene::Node*> from = children( source );
	std::vector<scene::Node*> to = children( target );
	Layer* layer = to.empty() ? target.m_layer : to.front()->m_layer;

	std::vector<std::optional<NodeSmartReference>> copies;
	for ( std::size_t i = 0; i < from.size(); ++i ) {
		copies.emplace_back( copyTransformed( *from[i], placement ) );
		const auto was = std::ranges::find( before, now[i] );
		const std::size_t index = was - before.begin();
		if ( was != before.end() && index < to.size() && to[index] != nullptr && isSame( *to[index], *copies.back() ) ) {
			copies.back().reset();
			to[index] = nullptr;
		}
	}
	std::erase( to, nullptr );

	scene::Traversable& traversable = *Node_getTraversable( target );
	auto old = to.begin();
	for ( const auto& copy : copies )
		if ( copy ) {
			if ( old != to.end() && assign( **old, *copy ) ) {
				++old;
				continue;
			}
			copy->get().m_layer = layer;
			traversable.insert( *copy );
		}
	for ( ; old != to.end(); ++old )
		traversable.erase( **old );
}

constexpr char c_nameKey[] = "targetname";

/// whether the value of \p key is the name of an entity
bool isNameKey( const std::string& key ){ // as keyIsNameQuake3() of the entity module
	return key == c_nameKey || key == "killtarget"
	    || ( key.starts_with( "target" ) && std::ranges::all_of( key.substr( 6 ), []( char c ){ return c >= '0' && c <= '9'; } ) );
}

constexpr char c_teamKey[] = "team"; ///< entities with the same value work together, such as the halves of a door

bool isTeamKey( const std::string& key ){
	return key == c_teamKey;
}

/// finds names that nothing in the map has or targets
class UnusedNames
{
	bool ( *const m_isKey )( const std::string& );
	std::set<std::string> m_used;
	bool m_gathered = false;
public:
	explicit UnusedNames( bool ( *isKey )( const std::string& ) ) : m_isKey( isKey ){
	}
	std::string get( const std::string& name ){
		if ( !std::exchange( m_gathered, true ) )
			forEachEntity( [&]( scene::Node& entity ){
				for ( const auto& [key, value] : getKeys( entity ) )
					if ( m_isKey( key ) )
						m_used.insert( value );
			} );
		std::string base = name;
		while ( !base.empty() && base.back() >= '0' && base.back() <= '9' )
			base.pop_back();
		for ( int i = 1; ; ++i )
			if ( std::string unused = base + std::to_string( i ); m_used.insert( unused ).second )
				return unused;
	}
};

/// the teams of the map and the groups their entities are in, by id
class Teams
{
	std::map<std::string, std::set<std::string>> m_groups;
	bool m_gathered = false;

	const std::set<std::string>& groups( const std::string& team ){
		if ( !std::exchange( m_gathered, true ) )
			forEachEntity( [&]( scene::Node& entity ){
				if ( const char* value = keyValue( entity, c_teamKey ); !string_empty( value ) )
					m_groups[value].insert( keyValue( entity, c_parent ) );
			} );
		return m_groups[team];
	}
public:
	UnusedNames m_unused{ isTeamKey };

	void add( const std::string& team, const std::string& group ){
		groups( team );
		m_groups[team].insert( group );
	}
	bool isOnlyIn( const std::string& team, const std::set<std::string>& ids ){
		return std::ranges::includes( ids, groups( team ) );
	}
};

/// Gives the entities of a new copy names of their own, and has those in it that target them follow.
void makeNamesOwn( const std::vector<scene::Node*>& members, UnusedNames& unused ){
	std::map<std::string, std::string> names;
	for ( scene::Node* member : members )
		if ( const char* name = keyValue( *member, c_nameKey ); !string_empty( name ) )
			names.emplace( name, "" );
	if ( names.empty() )
		return;
	const std::set<scene::Node*> own( members.begin(), members.end() );
	std::set<std::string> taken;
	forEachEntity( [&]( scene::Node& entity ){
		if ( !own.contains( &entity ) )
			if ( const char* name = keyValue( entity, c_nameKey ); names.contains( name ) )
				taken.insert( name );
	} );
	for ( const std::string& name : taken )
		names[name] = unused.get( name );
	for ( scene::Node* member : members )
		for ( const auto& [key, value] : getKeys( *member ) )
			if ( isNameKey( key ) )
				if ( const auto i = names.find( value ); i != names.end() && !i->second.empty() )
					Node_getEntity( *member )->setKeyValue( key.c_str(), i->second.c_str() );
}

/// Moves a point entity as the selection system does.
void transformEntity( scene::Node& node, const Placement& placement ){
	if ( placement == Placement() )
		return;
	Entity& entity = *Node_getEntity( node );
	const std::string angle = entity.getKeyValue( "angle" );

	DoubleVector3 axes[3], scale;
	for ( int i = 0; i < 3; ++i ) {
		axes[i] = DoubleVector3( placement.m[0][i], placement.m[1][i], placement.m[2][i] );
		scale[i] = vector3_length( axes[i] );
		axes[i] /= scale[i];
	}
	if ( placement.determinant() < 0 ) { // mirrored in the axis that leaves the least to turn
		int axis = 0;
		for ( int i = 1; i < 3; ++i )
			if ( axes[i][i] < axes[axis][axis] )
				axis = i;
		axes[axis] = -axes[axis];
		scale[axis] = -scale[axis];
	}
	Matrix4 turn( g_matrix4_identity );
	for ( int col = 0; col < 3; ++col )
		for ( int row = 0; row < 3; ++row )
			turn[col * 4 + row] = clean( axes[col][row], 1, 1e-6 );
	for ( int i = 0; i < 3; ++i )
		scale[i] = clean( scale[i], .125, 1e-5 );

	const DoubleVector3 origin = originKey( node );
	class Apply : public scene::Instantiable::Visitor
	{
	public:
		Vector3 m_translation, m_scale;
		Quaternion m_rotation = c_quaternion_identity;
		void visit( scene::Instance& instance ) const override {
			if ( Transformable* transformable = Instance_getTransformable( instance ) ) {
				transformable->setType( TRANSFORM_PRIMITIVE );
				transformable->setScale( m_scale );
				transformable->setRotation( m_rotation );
				transformable->setTranslation( m_translation );
				transformable->freezeTransform();
			}
		}
	} apply;
	apply.m_translation = placement.point( origin ) - origin;
	apply.m_scale = scale;
	if ( turn != g_matrix4_identity )
		apply.m_rotation = quaternion_for_matrix4_rotation( turn );
	if ( scene::Instantiable* instantiable = Node_getInstantiable( node ) )
		instantiable->forEachInstance( apply );

	const double largest = std::max( { std::fabs( origin[0] ), std::fabs( origin[1] ), std::fabs( origin[2] ), 1. } );
	const double originError = std::clamp( 1.5 * std::pow( 10, std::floor( std::log10( largest ) ) - 5 ), c_cleanError, .03 ); // it has six digits
	for ( const char* key : { "origin", "angles", "angle" } ) { // rounding errors would add up
		float values[3];
		const std::string text = entity.getKeyValue( key );
		const int count = std::sscanf( text.c_str(), "%f %f %f", values, values + 1, values + 2 );
		std::string cleaned;
		for ( int i = 0; i < count; ++i ) {
			char number[32];
			snprintf( number, sizeof( number ), "%g", clean( values[i], c_cleanStep, key[0] == 'o' ? originError : .005 ) );
			cleaned += ( i == 0 ? "" : " " ) + std::string( number );
		}
		if ( count > 0 && cleaned != text )
			entity.setKeyValue( key, cleaned.c_str() );
	}
	if ( needsTurnedAngle( entity, angle.c_str(), placement ) )
		turnAngle( entity, angle.c_str(), placement );
}

/// an entity of the source and the one that it is in the target
struct Pair
{
	const Part* now;
	const Part* before = nullptr; ///< at the start of the command
	const Part* target = nullptr;
};

/// \param placement from the source to the target
std::vector<Pair> findPairs( const std::vector<Part>& source, const std::vector<Part>& before, const std::vector<Part>& target, const Placement& placement ){
	std::vector<Pair> pairs;
	std::set<const Part*> used;
	for ( const Part& part : source ) {
		const auto i = std::ranges::find( before, part.node, &Part::node );
		pairs.push_back( { .now = &part, .before = i != before.end() ? &*i : nullptr } );
		used.insert( pairs.back().before );
	}
	for ( Pair& pair : pairs ) // changing the class makes another entity
		if ( pair.before == nullptr )
			for ( const Part& part : before )
				if ( !used.contains( &part ) && part.key( c_nameKey ) == pair.now->key( c_nameKey )
				     && vector3_length( part.centre - pair.now->centre ) < .1 ) {
					pair.before = &part;
					used.insert( &part );
					break;
				}

	// the entities of a map are in no particular order: by class and place. A deleted one takes its counterpart too
	std::vector<std::pair<const Part*, Pair*>> wanted;
	for ( Pair& pair : pairs )
		wanted.push_back( { pair.before != nullptr ? pair.before : pair.now, &pair } );
	for ( const Part& part : before )
		if ( !used.contains( &part ) )
			wanted.push_back( { &part, nullptr } );
	struct Candidate
	{
		double cost;
		std::size_t wanted, target;
		auto operator<=>( const Candidate& ) const = default;
	};
	std::vector<Candidate> candidates;
	for ( std::size_t i = 0; i < wanted.size(); ++i ) {
		const Part& part = *wanted[i].first;
		const DoubleVector3 centre = placement.point( part.centre );
		for ( std::size_t j = 0; j < target.size(); ++j )
			if ( part.key( "classname" ) == target[j].key( "classname" ) ) {
				const double distance = vector3_length( centre - target[j].centre );
				double cost = distance < .1 ? 0 : distance;
				for ( const auto& [key, value] : part.keys )
					if ( !isNameKey( key ) && key != "origin" && target[j].key( key ) != value )
						cost += .01;
				candidates.push_back( { cost, i, j } );
			}
	}
	std::ranges::sort( candidates );
	std::vector<bool> wantedDone( wanted.size() ), targetDone( target.size() );
	for ( const Candidate& candidate : candidates )
		if ( !wantedDone[candidate.wanted] && !targetDone[candidate.target] ) {
			wantedDone[candidate.wanted] = targetDone[candidate.target] = true;
			if ( Pair* pair = wanted[candidate.wanted].second )
				pair->target = &target[candidate.target];
		}
	return pairs;
}

/// Makes the entities of \p target those of \p source, with names of their own.
/// \param all false: only the keys that the command changed
/// \param copies the ids of all the groups linked to them: a team that is only in these is another one in each copy
void updateEntities( scene::Node& target, const std::vector<Part>& targetParts, const Snapshot& source, const Snapshot& before, const Placement& placement, bool all,
                     UnusedNames& unused, Teams& teams, const std::set<std::string>& copies ){
	const std::vector<Pair> pairs = findPairs( source.entities, before.entities, targetParts, placement );
	const auto changed = [all]( const Pair& pair, const std::string& key ){
		return all || pair.before == nullptr || pair.target == nullptr || pair.now->key( key ) != pair.before->key( key );
	};

	std::map<std::string, std::string> names; // of the source: in the target
	for ( const Pair& pair : pairs )
		if ( const std::string& name = pair.now->key( c_nameKey ); !name.empty() && pair.target != nullptr && !pair.target->key( c_nameKey ).empty()
		     && ( pair.before == nullptr || pair.before->key( c_nameKey ) == name ) )
			names.emplace( name, pair.target->key( c_nameKey ) );
	for ( const Pair& pair : pairs )
		if ( const std::string& name = pair.now->key( c_nameKey ); !name.empty() && !names.contains( name ) && changed( pair, c_nameKey ) )
			names.emplace( name, unused.get( name ) );

	const std::string targetId = keyValue( target, c_id );
	std::map<std::string, std::string> ownTeams; // of the source: in the target
	for ( const Pair& pair : pairs )
		if ( const std::string& team = pair.now->key( c_teamKey ); !team.empty() && !ownTeams.contains( team ) && pair.target != nullptr
		     && ( pair.before == nullptr || pair.before->key( c_teamKey ) == team ) && teams.isOnlyIn( team, copies ) )
			if ( const std::string& own = pair.target->key( c_teamKey ); !own.empty() && teams.isOnlyIn( own, { targetId } ) )
				ownTeams.emplace( team, own );
	for ( const Pair& pair : pairs )
		if ( const std::string& team = pair.now->key( c_teamKey ); !team.empty() && !ownTeams.contains( team ) && teams.isOnlyIn( team, copies ) ) {
			const std::string own = teams.m_unused.get( team );
			teams.add( own, targetId );
			ownTeams.emplace( team, own );
		}

	const auto valueFor = [&]( const std::string& key, const std::string& value ){
		const auto& own = isTeamKey( key ) ? ownTeams : names;
		const auto i = isTeamKey( key ) || isNameKey( key ) ? own.find( value ) : own.end();
		return i != own.end() ? i->second : value;
	};

	scene::Traversable& root = *Node_getTraversable( GlobalSceneGraph().root() );
	Layer* layer = !targetParts.empty() ? targetParts.front().node->m_layer : target.m_layer;
	std::set<scene::Node*> kept;
	for ( const Pair& pair : pairs ) {
		const bool container = isContainer( *pair.now->node );
		const bool isNew = pair.target == nullptr || pair.target->key( "classname" ) != pair.now->key( "classname" );
		NodeSmartReference node( isNew ? Node_Clone( *pair.now->node ) : *pair.target->node );
		Entity& entity = *Node_getEntity( node );
		kept.insert( node.get_pointer() );

		// the keys that depend on the placement go together
		std::set<std::string> placed{ "angle" };
		if ( !container )
			placed.insert( { "origin", "angles", "modelscale", "modelscale_vec" } );
		const bool place = isNew || std::ranges::any_of( placed, [&]( const std::string& key ){ return changed( pair, key ); } );

		Keys keys = getKeys( node );
		if ( !isNew )
			for ( const auto& [key, value] : pair.now->keys ) // missing ones too
				keys.emplace( key, "" );
		if ( pair.before != nullptr )
			keys.insert( pair.before->keys.begin(), pair.before->keys.end() );
		for ( const auto& [key, value] : keys ) {
			if ( key == "classname" || key.starts_with( "_tb_" ) )
				continue;
			const bool ownTeam = isTeamKey( key ) && ownTeams.contains( pair.now->key( key ) ); // also if the copies shared it so far
			if ( !( isNew || ownTeam || ( placed.contains( key ) ? place : changed( pair, key ) ) ) )
				continue;
			if ( const std::string wanted = valueFor( key, pair.now->key( key ) ); wanted != entity.getKeyValue( key.c_str() ) )
				entity.setKeyValue( key.c_str(), wanted.c_str() );
		}
		entity.setKeyValue( c_parent, keyValue( target, c_id ) );

		if ( isNew ) {
			node.get().m_layer = layer;
			forEachChild( node, [layer]( scene::Node& child ){ child.m_layer = layer; } );
			root.insert( node );
			Map_gatherNamespaced( node );
			Map_mergeClonedNames( false );
		}
		if ( container ) {
			const Placement local = Placement::translation( -childOffset( node ) ).after( placement.after( Placement::translation( childOffset( *pair.now->node ) ) ) );
			updateChildren( node, *pair.now->node, local, pair.now->contents, pair.before != nullptr ? pair.before->contents : Contents() );
			const std::string angle = pair.now->key( "angle" );
			if ( place && placement != Placement() && needsTurnedAngle( entity, angle.c_str(), placement ) )
				turnAngle( entity, angle.c_str(), placement );
		}
		else if ( place ) {
			transformEntity( node, placement );
		}
	}
	for ( const Part& part : targetParts )
		if ( !kept.contains( part.node ) )
			root.erase( *part.node );
}

/// the closed groups of the selection, or the open one
std::vector<scene::Node*> currentGroups(){
	std::vector<scene::Node*> groups = Groups_selected();
	if ( groups.empty() && Groups_getOpen() != nullptr )
		groups.push_back( Groups_getOpen() );
	return groups;
}

void makeLinkedCopy(){
	const std::vector<scene::Node*> selected = Groups_selected();
	if ( selected.empty() ) {
		globalWarningStream() << "Make Linked Copy: no group is selected\n";
		return;
	}
	const Members members = findMembers();
	for ( scene::Node* group : selected )
		if ( countUnlinkable( membersOf( members, *group ) ) != 0 ) {
			globalWarningStream() << "Make Linked Copy: the group " << '"' << Group_getName( *group ) << '"'
			                      << " has " << ( canLinkEntities() ? "groups" : "entities" ) << " in it, which cannot be linked\n";
			return;
		}
	UndoableCommand undo( "linkedCopy" );
	GlobalSelectionSystem().setSelectedAll( false ); // other objects are not copied
	for ( scene::Node* group : selected ) {
		if ( string_empty( linkId( *group ) ) ) {
			Node_getEntity( *group )->setKeyValue( c_linkId, newLinkId().c_str() );
			setPlacement( *group, Placement() );
			g_states.emplace( group, getState( *group, membersOf( members, *group ) ) ); // not a new copy: it keeps its names
		}
		Groups_select( *group );
	}
	Selection_cloneAndNudge( false );
}

void selectLinked(){
	std::set<std::string> ids;
	for ( scene::Node* group : currentGroups() )
		if ( const char* id = linkId( *group ); !string_empty( id ) )
			ids.insert( id );
	if ( ids.empty() ) {
		globalWarningStream() << "Select Linked Copies: no linked group is selected or open\n";
		return;
	}
	while ( Groups_close() ) // the copies can be anywhere
		;
	GlobalSelectionSystem().setSelectedAll( false );
	forEachLinked( [&]( scene::Node& group ){
		if ( ids.contains( linkId( group ) ) )
			Groups_select( group );
	} );
}

void unlinkSelected(){
	std::vector<scene::Node*> groups = currentGroups();
	std::erase_if( groups, []( scene::Node* group ){ return string_empty( linkId( *group ) ); } );
	if ( groups.empty() ) {
		globalWarningStream() << "Unlink: no linked group is selected or open\n";
		return;
	}
	UndoableCommand undo( "unlinkGroup" );
	for ( scene::Node* group : groups )
		unlink( *group );
	SceneChangeNotify();
}
} // namespace

std::size_t LinkedGroups_count( scene::Node& group ){
	std::size_t count = 0;
	if ( const std::string id = linkId( group ); !id.empty() )
		forEachEntity( [&]( scene::Node& entity ){ count += id == linkId( entity ); } );
	return std::max( count, std::size_t( 1 ) );
}

void LinkedGroups_undoStart(){
	g_states.clear();
	const Members members = findMembers();
	forEachLinked( [&]( scene::Node& group ){
		g_states.emplace( &group, getState( group, membersOf( members, group ) ) );
	} );
}

void LinkedGroups_freezing(){
	g_moving.clear();
	std::optional<Members> members;
	forEachLinked( [&]( scene::Node& group ){
		if ( &group == Groups_getOpen() ) // moving all that is in it is an edit
			return;
		if ( !members )
			members = findMembers();
		const std::vector<scene::Node*>& entities = membersOf( *members, group );
		if ( countUnlinkable( entities ) != 0 )
			return;
		if ( const std::optional<Placement> placement = transformOfAll( group, entities ) ) {
			g_moving.push_back( { &group, *placement, {} } );
			for ( scene::Node* entity : entities )
				g_moving.back().angles.push_back( { entity, keyValue( *entity, "angle" ) } );
			if ( const auto i = g_states.find( &group ); i != g_states.end() && i->second.snapshot != getSnapshot( group, entities ) )
				i->second.edited = i->second.editedBeforeMove = true;
		}
	} );
}

void LinkedGroups_frozen(){
	if ( g_moving.empty() )
		return;
	const Members members = findMembers();
	for ( const auto& [group, placement, angles] : g_moving ) {
		for ( const auto& [entity, angle] : angles )
			if ( needsTurnedAngle( *Node_getEntity( *entity ), angle.c_str(), placement ) )
				turnAngle( *Node_getEntity( *entity ), angle.c_str(), placement );
		setPlacement( *group, placement.after( getPlacement( *group ) ) );
		if ( const auto i = g_states.find( group ); i != g_states.end() ) {
			i->second.snapshot = getSnapshot( *group, membersOf( members, *group ) );
			i->second.moved = true;
		}
	}
	g_moving.clear();
}

void LinkedGroups_undoFinish(){
	struct Member
	{
		scene::Node* group;
		Placement placement;
		Snapshot snapshot;
		Snapshot before; ///< at the start of the command
		bool edited = false;
		bool editedBeforeMove = false;
		bool isNew = false; ///< a copy, or pasted: the others can have changed since it was copied
		bool update = false; ///< needs the contents of another one
	};
	std::map<std::string, std::vector<Member>> sets;
	UnusedNames unused( isNameKey );
	Teams teams;
	const Members members = findMembers();
	forEachLinked( [&]( scene::Node& group ){
		const std::vector<scene::Node*>& entities = membersOf( members, group );
		const auto i = g_states.find( &group );
		if ( i == g_states.end() && canLinkEntities() )
			makeNamesOwn( entities, unused );
		Member member{ .group = &group, .placement = getPlacement( group ), .snapshot = getSnapshot( group, entities ) };
		if ( i == g_states.end() ) {
			member.isNew = member.update = true;
		}
		else {
			if ( countUnlinkable( entities ) > i->second.unlinkable ) {
				globalWarningStream() << "The group " << '"' << Group_getName( group ) << '"' << " is no longer linked: "
				                      << ( canLinkEntities() ? "groups" : "entities" ) << " in a group cannot be copied to the others\n";
				unlink( group );
				return;
			}
			member.before = i->second.snapshot;
			member.edited = i->second.edited || i->second.snapshot != member.snapshot;
			member.editedBeforeMove = i->second.editedBeforeMove;
			member.update = i->second.moved && !g_brush_texturelock_enabled; // its textures slid
		}
		if ( !member.placement.valid() )
			globalWarningStream() << "Linked group " << '"' << Group_getName( group ) << '"' << ": unusable " << c_linkTransform << '\n';
		else if ( !member.snapshot.empty() )
			sets[linkId( group )].push_back( std::move( member ) );
	} );
	g_states.clear();

	for ( auto& [id, copies] : sets ) {
		std::set<std::string> ids;
		for ( const Member& member : copies )
			ids.insert( keyValue( *member.group, c_id ) );
		const auto editedOpen = std::ranges::find_if( copies, []( const Member& member ){ return member.edited && member.group == Groups_getOpen(); } );
		const auto edited = editedOpen != copies.end() ? editedOpen : std::ranges::find_if( copies, &Member::edited );
		auto source = edited;
		if ( source == copies.end() )
			source = std::ranges::find_if( copies, []( const Member& member ){ return !member.update; } );
		if ( source == copies.end() )
			source = copies.begin();
		for ( Member& member : copies ) {
			if ( member.group == source->group || !( member.update || edited != copies.end() ) )
				continue;
			const bool inPlace = member.placement == source->placement;
			const bool entities = !member.snapshot.entities.empty() || !source->snapshot.entities.empty();
			if ( inPlace && !entities && member.snapshot == source->snapshot )
				continue;
			const Placement placement = inPlace ? Placement() : member.placement.after( source->placement.inverse() );
			updateChildren( *member.group, *source->group, placement, source->snapshot.contents, source->before.contents );
			if ( entities ) {
				if ( member.edited ) { // the same change in several copies gave them the same names
					makeNamesOwn( membersOf( members, *member.group ), unused );
					for ( Part& part : member.snapshot.entities )
						part = getPart( *part.node );
				}
				updateEntities( *member.group, member.snapshot.entities, source->snapshot, source->isNew ? source->snapshot : source->before,
				                placement, member.isNew || member.edited || source->editedBeforeMove, unused, teams, ids );
			}
		}
	}
	Groups_completeSelection();
}

void LinkedGroups_construct(){
	GlobalCommands_insert( "GroupLinkedCopy", makeCallbackF( makeLinkedCopy ), Shortcut( "Ctrl+Alt+D" ) );
	GlobalCommands_insert( "GroupSelectLinked", makeCallbackF( selectLinked ) );
	GlobalCommands_insert( "GroupUnlink", makeCallbackF( unlinkSelected ) );
}
