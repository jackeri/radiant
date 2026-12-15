#pragma once

/// Shared by groups.cpp and linkedgroups.cpp.

#include "groups.h"
#include "map.h"
#include "ientity.h"

#include <vector>

namespace groups
{
inline constexpr const char c_type[] = "_tb_type";
inline constexpr const char c_typeGroup[] = "_tb_group";
inline constexpr const char c_id[] = "_tb_id";
inline constexpr const char c_name[] = "_tb_name";
inline constexpr const char c_parent[] = "_tb_group"; ///< the key of what is in a group

inline constexpr const char c_linkId[] = "_tb_linked_group_id";
inline constexpr const char c_linkTransform[] = "_tb_transformation"; ///< 4x4 numbers, row by row

inline const char* keyValue( scene::Node& node, const char* key ){
	const Entity* entity = Node_getEntity( node );
	return entity != nullptr ? entity->getKeyValue( key ) : "";
}

template<typename Functor>
void forEachChild( scene::Node& parent, const Functor& functor ){
	class Children : public scene::Traversable::Walker
	{
		const Functor& m_functor;
	public:
		Children( const Functor& functor ) : m_functor( functor ){
		}
		bool pre( scene::Node& node ) const override {
			m_functor( node );
			return false;
		}
	};
	if ( scene::Traversable* traversable = Node_getTraversable( parent ) )
		traversable->traverse( Children( functor ) );
}

template<typename Functor>
void forEachEntity( const Functor& functor ){
	if ( Map_Valid( g_map ) )
		forEachChild( GlobalSceneGraph().root(), functor );
}

inline std::vector<scene::Node*> children( scene::Node& node ){
	std::vector<scene::Node*> nodes;
	forEachChild( node, [&]( scene::Node& child ){ nodes.push_back( &child ); } );
	return nodes;
}
} // namespace groups
