/*
   Finding and selecting objects of the map for the lists that show them.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "scenenodes.h"

#include "ientity.h"
#include "iselection.h"
#include "select.h"

#include <algorithm>
#include <unordered_map>

std::vector<scene::Instance*> instancesInOrder(){
	class Order : public scene::Traversable::Walker
	{
	public:
		mutable std::unordered_map<const scene::Node*, std::size_t> m_order;
		bool pre( scene::Node& node ) const override {
			m_order.emplace( &node, m_order.size() );
			return Node_getEntity( node ) != nullptr;
		}
	} order;
	class Collect : public scene::Graph::Walker
	{
	public:
		const Order& m_order;
		mutable std::vector<std::pair<std::size_t, scene::Instance*>> m_instances;
		Collect( const Order& order ) : m_order( order ){
		}
		bool pre( const scene::Path& path, scene::Instance& instance ) const override {
			if ( path.size() > 1 )
				if ( const auto i = m_order.m_order.find( path.top().get_pointer() ); i != m_order.m_order.end() )
					m_instances.emplace_back( i->second, &instance );
			return path.size() < 3;
		}
	} collect( order );
	Node_getTraversable( GlobalSceneGraph().root() )->traverse( order );
	GlobalSceneGraph().traverse( collect );
	std::sort( collect.m_instances.begin(), collect.m_instances.end() );
	std::vector<scene::Instance*> instances;
	for ( const auto& [index, instance] : collect.m_instances )
		instances.push_back( instance );
	return instances;
}

static bool Node_hasPrimitives( scene::Node& node ){
	const scene::Traversable* traversable = Node_getTraversable( node );
	return traversable != nullptr && !traversable->empty();
}

void selectNodes( const std::set<const scene::Node*>& nodes ){
	GlobalSelectionSystem().setSelectedAll( false );
	forEachInstance( nodes, []( const scene::Path& path, scene::Instance& instance ){
		if ( Node_getEntity( path.top() ) != nullptr && Node_hasPrimitives( path.top() ) )
			Entity_setSelected( instance, true ); // the brushes of a brush entity
		else
			Instance_setSelected( instance, true );
	} );
}
