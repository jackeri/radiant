#pragma once

/// For lists of objects in the map (problem list, search): their results are only data, with nodes to compare.

#include "iscenegraph.h"
#include "scenelib.h"

#include <set>
#include <vector>

/// the instances of the entities and primitives, in the order of the map file
std::vector<scene::Instance*> instancesInOrder();

template<typename Functor>
void forEachInstance( const std::set<const scene::Node*>& nodes, const Functor& functor ){
	class Walker : public scene::Graph::Walker
	{
		const std::set<const scene::Node*>& m_nodes;
		const Functor& m_functor;
	public:
		Walker( const std::set<const scene::Node*>& nodes, const Functor& functor ) : m_nodes( nodes ), m_functor( functor ){
		}
		bool pre( const scene::Path& path, scene::Instance& instance ) const override {
			if ( m_nodes.count( path.top().get_pointer() ) != 0 )
				m_functor( path, instance );
			return path.size() < 3;
		}
	};
	GlobalSceneGraph().traverse( Walker( nodes, functor ) );
}

/// selects these nodes alone; of a brush entity its brushes
void selectNodes( const std::set<const scene::Node*>& nodes );
