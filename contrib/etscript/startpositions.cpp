/*
   Where the map script puts things when the map starts.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "startpositions.h"
#include "splinepath.h"

#include "ibrush.h"
#include "ientity.h"

#include "os/path.h"
#include "scenelib.h"
#include "stream/stringstream.h"
#include "string/string.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>

namespace
{
constexpr float c_longDrive = 2; ///< seconds: what takes longer is no placing but a drive, and starts at its beginning
constexpr int c_maxActions = 1000;
constexpr int c_maxDepth = 8;

/// less is not worth a copy: it would only flicker in the original
bool isElsewhere( const Matrix4& place, const Matrix4& other ){
	if ( vector3_length( place.t().vec3() - other.t().vec3() ) >= 1 )
		return true;
	for ( int i = 0; i < 12; ++i )
		if ( std::abs( place[i] - other[i] ) > 0.01f )
			return true;
	return false;
}

struct Thing
{
	scene::Instance* instance;
	const Entity* entity;
	std::string targetname, scriptname;
	const MapScript::Block* block = nullptr;

	Matrix4 placeInMap; ///< position and rotation
	Vector3 origin;
	Matrix4 rotation;   ///< relative to the tag if it is attached
	std::string parentName, tag;
	int line = 0;       ///< of "attachtotag"
	bool visible = true;

	enum class Placed { No, Busy, Yes } placed = Placed::No;
	Matrix4 placeAtStart;
};

Matrix4 placeFor( const Vector3& origin, const Matrix4& rotation ){
	Matrix4 place( rotation );
	place.t().vec3() = origin;
	return place;
}

float numberFrom( const std::string& text ){
	return static_cast<float>( std::atof( text.c_str() ) );
}

std::string key( const Entity& entity, const char* name ){
	return lowercase( entity.getKeyValue( name ) );
}

/// \returns the angles that script_mover has at the start; the editor does not turn its brushes
Vector3 anglesKey( const Entity& entity ){
	Vector3 angles( 0, 0, 0 );
	const char* value = entity.getKeyValue( "angles" );
	if ( !string_empty( value ) ) {
		float pitch, yaw, roll;
		if ( std::sscanf( value, "%f %f %f", &pitch, &yaw, &roll ) == 3 )
			angles = Vector3( pitch, yaw, roll );
	}
	else {
		angles[1] = numberFrom( entity.getKeyValue( "angle" ) );
	}
	return angles;
}

/// \returns the scale of the model, which also moves its tags
Vector3 scaleOf( const Entity& entity ){
	float x, y, z;
	if ( std::sscanf( entity.getKeyValue( "modelscale_vec" ), "%f %f %f", &x, &y, &z ) == 3 )
		return Vector3( x, y, z );
	const char* scale = entity.getKeyValue( "modelscale" );
	x = string_empty( scale ) ? 1 : numberFrom( scale );
	return Vector3( x, x, x );
}

bool isOriginBrush( scene::Node& node ){
	struct IsOrigin
	{
		bool is = false;
		void operator()( const _QERFaceData& face ){
			is |= string_equal_suffix_nocase( face.m_shader, "/origin" );
		}
	} origin;
	if ( Node_isBrush( node ) )
		GlobalBrushCreator().Brush_forEachFace( node, makeCallback( origin ) );
	return origin.is;
}

/// the point that the game moves: the centre of the common/origin brush
class OriginBrushWalker : public scene::Graph::Walker
{
	std::optional<Vector3>& m_origin;
	mutable std::size_t m_depth = 0;
public:
	OriginBrushWalker( std::optional<Vector3>& origin ) : m_origin( origin ){
	}
	bool pre( const scene::Path& path, scene::Instance& instance ) const override {
		if ( m_depth == 1 && isOriginBrush( path.top() ) )
			m_origin = instance.worldAABB().origin;
		return ++m_depth != 2;
	}
	void post( const scene::Path&, scene::Instance& ) const override {
		--m_depth;
	}
};

class EntityWalker : public scene::Graph::Walker
{
	std::vector<Thing>& m_things;
public:
	EntityWalker( std::vector<Thing>& things ) : m_things( things ){
	}
	bool pre( const scene::Path& path, scene::Instance& instance ) const override {
		if ( path.size() < 2 )
			return true;
		if ( const Entity* entity = Node_getEntity( path.top() ) ) {
			Thing thing;
			thing.instance = &instance;
			thing.entity = entity;
			thing.targetname = key( *entity, "targetname" );
			thing.scriptname = key( *entity, "scriptname" );
			if ( !thing.targetname.empty() || !thing.scriptname.empty() )
				m_things.push_back( std::move( thing ) );
		}
		return false;
	}
};

class Evaluation
{
	const MapScript& m_script;
	ModelTags& m_tags;
	std::set<std::string>& m_messages;
	std::vector<Thing> m_things;
	SplinePaths m_paths;
	int m_actions = 0;

	void message( int line, const std::string& text ){
		m_messages.insert( "line " + std::to_string( line ) + ": " + text );
	}

	Thing* byTargetname( const std::string& name ){
		for ( Thing& thing : m_things )
			if ( !thing.targetname.empty() && thing.targetname == name )
				return &thing;
		return nullptr;
	}

	static void readPlaceInMap( Thing& thing ){
		const Matrix4& transform = thing.instance->localToWorld();
		thing.origin = transform.t().vec3();
		thing.rotation = g_matrix4_identity;
		if ( thing.entity->isContainer() ) {
			std::optional<Vector3> origin;
			GlobalSceneGraph().traverse_subgraph( OriginBrushWalker( origin ), thing.instance->path() );
			thing.origin = origin.value_or( thing.origin );
			thing.placeInMap = placeFor( thing.origin, thing.rotation );
			if ( string_equal( thing.entity->getClassName(), "script_mover" ) )
				thing.rotation = rotationForAngles( anglesKey( *thing.entity ) );
		}
		else {
			const auto axis = [&]( int n ){
				const Vector3 vector( transform[n * 4], transform[n * 4 + 1], transform[n * 4 + 2] );
				const float length = vector3_length( vector );
				for ( int i = 0; i < 3; ++i )
					thing.rotation[n * 4 + i] = length > 0 ? vector[i] / length : n == i;
			};
			axis( 0 );
			axis( 1 );
			axis( 2 );
			thing.placeInMap = placeFor( thing.origin, thing.rotation );
		}
	}

	void readPaths(){
		for ( const Thing& thing : m_things ) {
			if ( !string_equal_nocase( thing.entity->getClassName(), "info_train_spline_main" ) )
				continue;
			std::vector<Vector3> controls;
			for ( int i = 1; i <= 4; ++i ) { // as many as the game knows
				const std::string name = key( *thing.entity, i == 1 ? "control" : ( "control" + std::to_string( i ) ).c_str() );
				if ( name.empty() )
					break;
				if ( const Thing* control = byTargetname( name ) )
					controls.push_back( control->instance->localToWorld().t().vec3() );
				else
					m_messages.insert( "the control point \"" + name + "\" of \"" + thing.targetname + "\" is not in the map" );
			}
			m_paths.add( thing.targetname, key( *thing.entity, "target" ), thing.instance->localToWorld().t().vec3(), controls );
		}
		m_paths.connect();
	}

	/// \returns false if what comes after it happens much later
	bool followSpline( Thing& thing, const MapScript::Action& action ){
		const auto& parameters = action.parameters;
		std::size_t i = 0;
		bool backward = false;
		if ( i < parameters.size() && ( lowercase( parameters[i] ) == "accum" || lowercase( parameters[i] ) == "globalaccum" ) )
			i += 2; // a number of the script: 0 at the start
		else if ( i < parameters.size() )
			backward = std::atoi( parameters[i++].c_str() ) != 0;
		if ( i + 2 > parameters.size() ) {
			message( action.line, "followspline needs a direction, the name of a point and a speed" );
			return true;
		}
		const std::string name = lowercase( parameters[i++] );
		const float speed = numberFrom( parameters[i++] );
		float ahead = 0, rollStart = 0, rollChange = 0;
		for ( ; i < parameters.size(); ++i ) {
			const std::string option = lowercase( parameters[i] );
			if ( option == "length" && i + 1 < parameters.size() ) {
				ahead = std::atoi( parameters[++i].c_str() );
			}
			else if ( option == "roll" && i + 2 < parameters.size() ) {
				rollStart = std::atoi( parameters[++i].c_str() );
				rollChange = std::atoi( parameters[++i].c_str() );
			}
		}
		const SplinePaths::Piece* piece = m_paths.find( name );
		if ( piece == nullptr ) {
			message( action.line, "followspline: there is no info_train_spline_main \"" + name + "\" with a next point" );
			return true;
		}
		const bool arrives = speed > 0 && piece->length / speed <= c_longDrive;
		const SplinePaths::Place place = SplinePaths::place( *piece, arrives != backward ? 1 : 0, ahead );
		thing.origin = place.origin;
		thing.rotation = rotationForAngles( place.angles + Vector3( 0, 0, rollStart + ( arrives != backward ? rollChange : 0 ) ) );
		return arrives;
	}

	bool gotoMarker( Thing& thing, const MapScript::Action& action ){
		if ( action.parameters.size() < 2 ) {
			message( action.line, "gotomarker needs the name of an entity and a speed" );
			return true;
		}
		const Thing* target = byTargetname( lowercase( action.parameters[0] ) );
		if ( target == nullptr ) {
			message( action.line, "gotomarker: there is no entity \"" + action.parameters[0] + '"' );
			return true;
		}
		Vector3 goal = target->instance->localToWorld().t().vec3();
		bool turn = false;
		for ( std::size_t i = 2; i < action.parameters.size(); ++i ) {
			const std::string option = lowercase( action.parameters[i] );
			turn |= option == "turntotarget";
			if ( option == "relative" && i + 1 < action.parameters.size() )
				if ( const Thing* other = byTargetname( lowercase( action.parameters[++i] ) ) )
					goal = thing.origin + goal - other->instance->localToWorld().t().vec3();
		}
		const float speed = numberFrom( action.parameters[1] );
		if ( speed <= 0 || vector3_length( goal - thing.origin ) / speed > c_longDrive )
			return false; // it leaves from where it is
		thing.origin = goal;
		if ( turn )
			thing.rotation = rotationForAngles( anglesKey( *target->entity ) );
		return true;
	}

	/// \returns false if what comes after it happens much later
	bool run( Thing& thing, const MapScript::Event& event, int depth ){
		for ( const MapScript::Action& action : event.actions ) {
			if ( ++m_actions > c_maxActions )
				return false;
			const auto& parameters = action.parameters;
			if ( action.name == "faceangles" ) {
				if ( parameters.size() < 4 ) {
					message( action.line, "faceangles needs pitch, yaw, roll and a duration" );
				}
				else if ( lowercase( parameters[3] ) != "gototime" && std::atoi( parameters[3].c_str() ) == 0 ) {
					message( action.line, "faceangles with the duration 0 does nothing in the game: give it 50" );
				}
				else {
					thing.rotation = rotationForAngles( Vector3( std::atoi( parameters[0].c_str() ), std::atoi( parameters[1].c_str() ),
					                                             std::atoi( parameters[2].c_str() ) ) );
				}
			}
			else if ( action.name == "attachtotag" ) {
				if ( parameters.size() < 2 ) {
					message( action.line, "attachtotag needs the name of an entity and of a tag" );
				}
				else {
					thing.parentName = lowercase( parameters[0] );
					thing.tag = parameters[1];
					thing.line = action.line;
					thing.rotation = g_matrix4_identity;
				}
			}
			else if ( action.name == "followspline" ) {
				if ( !followSpline( thing, action ) )
					return false;
			}
			else if ( action.name == "gotomarker" ) {
				if ( !gotoMarker( thing, action ) )
					return false;
			}
			else if ( action.name == "setposition" ) {
				const Thing* target = parameters.empty() ? nullptr : byTargetname( lowercase( parameters[0] ) );
				if ( target != nullptr )
					thing.origin = target->instance->localToWorld().t().vec3();
				else
					message( action.line, "setposition: there is no entity \"" + ( parameters.empty() ? "" : parameters[0] ) + '"' );
			}
			else if ( action.name == "setstate" ) {
				if ( parameters.size() >= 2 ) {
					const std::string name = lowercase( parameters[0] );
					for ( Thing& other : m_things )
						if ( other.targetname == name )
							other.visible = lowercase( parameters[1] ) != "invisible";
				}
			}
			else if ( action.name == "trigger" ) {
				if ( parameters.size() >= 2 && depth < c_maxDepth ) { // of another entity: not followed
					const std::string name = lowercase( parameters[0] );
					const MapScript::Event* called = name == "self" || name == thing.scriptname
					                               ? MapScript::findEvent( *thing.block, "trigger", lowercase( parameters[1] ) )
					                               : nullptr;
					if ( called != nullptr && !run( thing, *called, depth + 1 ) )
						return false;
				}
			}
			else if ( action.name == "followpath" || action.name == "changemodel" || action.name == "create" ) {
				message( action.line, action.name + " is not shown" );
			}
		}
		return true;
	}

	const Matrix4& placeAtStart( Thing& thing ){
		if ( thing.placed == Thing::Placed::Yes )
			return thing.placeAtStart;
		if ( thing.placed == Thing::Placed::Busy ) {
			message( thing.line, "attachtotag: \"" + thing.scriptname + "\" hangs on itself" );
			return thing.placeInMap;
		}
		thing.placed = Thing::Placed::Busy;
		thing.placeAtStart = placeFor( thing.origin, thing.rotation );
		if ( !thing.parentName.empty() ) {
			Thing* parent = byTargetname( thing.parentName );
			if ( parent == nullptr )
				for ( Thing& other : m_things )
					if ( parent == nullptr && other.scriptname == thing.parentName )
						parent = &other;
			if ( parent == nullptr ) {
				message( thing.line, "attachtotag: there is no entity \"" + thing.parentName + '"' );
				thing.placeAtStart = thing.placeInMap;
			}
			else {
				const Matrix4 place = placeAtStart( *parent );
				const std::string model = modelOf( *parent->entity );
				const Matrix4* found = model.empty() ? nullptr : m_tags.find( model, thing.tag );
				if ( found == nullptr ) // the game takes the origin then
					message( thing.line, "attachtotag: " + ( model.empty() ? '"' + thing.parentName + "\" has no model" : model + " has no " + thing.tag ) );
				Matrix4 tag( found != nullptr ? *found : g_matrix4_identity );
				const Vector3 scale = scaleOf( *parent->entity );
				for ( int i = 0; i < 3; ++i )
					tag[12 + i] *= scale[i];
				thing.placeAtStart = matrix4_multiplied_by_matrix4( matrix4_multiplied_by_matrix4( place, tag ), thing.rotation );
			}
		}
		thing.placed = Thing::Placed::Yes;
		return thing.placeAtStart;
	}

	static std::string modelOf( const Entity& entity ){
		const char* model = entity.getKeyValue( "model2" );
		if ( string_empty( model ) )
			model = entity.getKeyValue( "model" );
		return lowercase( StringStream( PathCleaned( model ) ).c_str() );
	}
public:
	Evaluation( const MapScript& script, ModelTags& tags, std::set<std::string>& messages ) :
		m_script( script ), m_tags( tags ), m_messages( messages ){
	}

	std::vector<StartPosition> operator()(){
		GlobalSceneGraph().traverse( EntityWalker( m_things ) );
		for ( Thing& thing : m_things ) {
			if ( !thing.scriptname.empty() )
				thing.block = m_script.find( thing.scriptname );
			readPlaceInMap( thing );
		}
		readPaths();
		for ( Thing& thing : m_things ) {
			m_actions = 0;
			if ( thing.block != nullptr )
				if ( const MapScript::Event* spawn = MapScript::findEvent( *thing.block, "spawn", "" ) )
					run( thing, *spawn, 0 );
		}
		std::vector<StartPosition> moved;
		for ( Thing& thing : m_things ) {
			if ( thing.block == nullptr )
				continue;
			const Matrix4& place = placeAtStart( thing );
			if ( thing.visible && isElsewhere( place, thing.placeInMap ) )
				moved.push_back( { thing.instance, place.t().vec3(), matrix4_multiplied_by_matrix4( place, matrix4_affine_inverse( thing.placeInMap ) ) } );
		}
		return moved;
	}
};
}

std::vector<StartPosition> StartPositions_find( const MapScript& script, ModelTags& tags, std::set<std::string>& messages ){
	return Evaluation( script, tags, messages )();
}
