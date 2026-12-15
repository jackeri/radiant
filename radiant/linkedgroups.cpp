#include "linkedgroups.h"

#include "groups_.h"
#include "brush.h"
#include "brushnode.h"
#include "commands.h"
#include "patch.h"
#include "select.h"

#include "instancelib.h"
#include "iselection.h"
#include "iundo.h"
#include "stream/stringstream.h"
#include "transformlib.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <string>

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

/// the entities and groups directly in \p group
std::size_t countEntities( scene::Node& group ){
	std::size_t count = 0;
	forEachEntity( [&, id = keyValue( group, c_id )]( scene::Node& entity ){ count += string_equal( keyValue( entity, c_parent ), id ); } );
	return count;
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

/// a linked group at the start of the command
struct State
{
	Contents contents;
	std::size_t entities;
	bool edited = false;
	bool moved = false; ///< as a whole
};
std::map<scene::Node*, State> g_states;

/// closed groups whose transforms are about to be applied
std::vector<std::pair<scene::Node*, Placement>> g_moving;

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
std::optional<Placement> transformOfAll( scene::Node& group ){
	std::optional<Placement> result;
	for ( scene::Node* child : children( group ) ) {
		const std::optional<Placement> placement = transformOf( *child );
		if ( !placement || ( result && *result != *placement ) )
			return std::nullopt;
		result = placement;
	}
	return result;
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

/// Makes the contents of \p target those of \p source.
/// What did not change in the source and is right in the target is left alone: rounding errors would add up.
/// \param now of the source
/// \param before of the source at the start of the command, when its parts were in the order of the target's
void update( scene::Node& target, const Placement& targetPlacement, scene::Node& source, const Placement& sourcePlacement, const Contents& now, const Contents& before ){
	const Placement placement = targetPlacement == sourcePlacement ? Placement() : targetPlacement.after( sourcePlacement.inverse() );
	const std::vector<scene::Node*> from = children( source );
	std::vector<scene::Node*> to = children( target );
	Layer* layer = to.empty() ? nullptr : to.front()->m_layer;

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
			if ( layer != nullptr )
				copy->get().m_layer = layer;
			traversable.insert( *copy );
		}
	for ( ; old != to.end(); ++old )
		traversable.erase( **old );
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
	for ( scene::Node* group : selected )
		if ( countEntities( *group ) != 0 ) {
			globalWarningStream() << "Make Linked Copy: the group " << '"' << Group_getName( *group ) << '"'
			                      << " has entities or groups in it, only brushes and patches can be linked\n";
			return;
		}
	UndoableCommand undo( "linkedCopy" );
	GlobalSelectionSystem().setSelectedAll( false ); // other objects are not copied
	for ( scene::Node* group : selected ) {
		if ( string_empty( linkId( *group ) ) ) {
			Node_getEntity( *group )->setKeyValue( c_linkId, newLinkId().c_str() );
			setPlacement( *group, Placement() );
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
	forEachLinked( []( scene::Node& group ){
		g_states.emplace( &group, State{ .contents = hashContents( group ), .entities = countEntities( group ) } );
	} );
}

void LinkedGroups_freezing(){
	g_moving.clear();
	forEachLinked( []( scene::Node& group ){
		if ( &group == Groups_getOpen() ) // moving all that is in it is an edit
			return;
		if ( const std::optional<Placement> placement = transformOfAll( group ) ) {
			g_moving.push_back( { &group, *placement } );
			if ( const auto i = g_states.find( &group ); i != g_states.end() )
				i->second.edited |= i->second.contents != hashContents( group );
		}
	} );
}

void LinkedGroups_frozen(){
	for ( const auto& [group, placement] : g_moving ) {
		setPlacement( *group, placement.after( getPlacement( *group ) ) );
		if ( const auto i = g_states.find( group ); i != g_states.end() ) {
			i->second.contents = hashContents( *group );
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
		Contents contents;
		Contents before; ///< at the start of the command
		bool edited = false;
		bool update = false; ///< needs the contents of another one
	};
	std::map<std::string, std::vector<Member>> sets;
	forEachLinked( [&]( scene::Node& group ){
		Member member{ .group = &group, .placement = getPlacement( group ), .contents = hashContents( group ) };
		const auto i = g_states.find( &group );
		if ( i == g_states.end() ) { // a copy, or pasted: the others can have changed since it was copied
			member.update = true;
		}
		else {
			if ( countEntities( group ) > i->second.entities ) {
				globalWarningStream() << "The group " << '"' << Group_getName( group ) << '"'
				                      << " is no longer linked: entities and groups in a group cannot be copied to the others\n";
				unlink( group );
				return;
			}
			member.before = i->second.contents;
			member.edited = i->second.edited || i->second.contents != member.contents;
			member.update = i->second.moved && !g_brush_texturelock_enabled; // its textures slid
		}
		if ( !member.placement.valid() )
			globalWarningStream() << "Linked group " << '"' << Group_getName( group ) << '"' << ": unusable " << c_linkTransform << '\n';
		else if ( !Node_getTraversable( group )->empty() )
			sets[linkId( group )].push_back( member );
	} );
	g_states.clear();

	for ( auto& [id, members] : sets ) {
		const auto editedOpen = std::ranges::find_if( members, []( const Member& member ){ return member.edited && member.group == Groups_getOpen(); } );
		const auto edited = editedOpen != members.end() ? editedOpen : std::ranges::find_if( members, &Member::edited );
		auto source = edited;
		if ( source == members.end() )
			source = std::ranges::find_if( members, []( const Member& member ){ return !member.update; } );
		if ( source == members.end() )
			source = members.begin();
		for ( const Member& member : members )
			if ( member.group != source->group && ( member.update || edited != members.end() )
			     && !( member.placement == source->placement && member.contents == source->contents ) )
				update( *member.group, member.placement, *source->group, source->placement, source->contents, source->before );
	}
	Groups_completeSelection();
}

void LinkedGroups_construct(){
	GlobalCommands_insert( "GroupLinkedCopy", makeCallbackF( makeLinkedCopy ), Shortcut( "Ctrl+Alt+D" ) );
	GlobalCommands_insert( "GroupSelectLinked", makeCallbackF( selectLinked ) );
	GlobalCommands_insert( "GroupUnlink", makeCallbackF( unlinkSelected ) );
}
