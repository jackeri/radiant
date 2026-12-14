/*
   Copyright (C) 2001-2006, William Joseph.
   All Rights Reserved.

   This file is part of GtkRadiant.

   GtkRadiant is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.

   GtkRadiant is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with GtkRadiant; if not, write to the Free Software
   Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 */

#include "layerops.h"

#include "layers.h"
#include "ientity.h"
#include "iselection.h"
#include "map.h"
#include "scenelib.h"

#include <algorithm>

namespace
{
class LayerAssignVisitor : public SelectionSystem::Visitor
{
	Layer *m_layer;
public:
	LayerAssignVisitor( Layer *layer ) : m_layer( layer ){
	}
	void visit( scene::Instance& instance ) const override {
		scene::Node& node = instance.path().top().get();
		if( Entity *entity = Node_getEntity( node ); entity == nullptr || !entity->isContainer() )
			node.m_layer = m_layer;
	}
};

class LayerCollectVisitor : public SelectionSystem::Visitor
{
	std::vector<Layer*>& m_layers;
public:
	LayerCollectVisitor( std::vector<Layer*>& layers ) : m_layers( layers ){
	}
	void visit( scene::Instance& instance ) const override {
		Layer *layer = instance.path().top().get().m_layer;
		if( layer != nullptr && std::ranges::find( m_layers, layer ) == m_layers.cend() )
			m_layers.push_back( layer );
	}
};

class LayerHideWalker : public scene::Graph::Walker
{
	const std::vector<Layer*>& m_layers;
public:
	LayerHideWalker( const std::vector<Layer*>& layers ) : m_layers( layers ){
	}
	bool pre( const scene::Path& path, scene::Instance& instance ) const override {
		scene::Node& node = path.top().get();
		if( std::ranges::find( m_layers, node.m_layer ) != m_layers.cend() ){
			node.enable( scene::Node::eLayerHidden );
			if( Selectable* selectable = Instance_getSelectable( instance ) )
				selectable->setSelected( false );
		}
		return true;
	}
	void post( const scene::Path& path, scene::Instance& instance ) const override {
		scene::Node& node = path.top().get();
		if( Node_isEntity( node ) ) // hide group entity labels, when their content is entirely hidden
			if( scene::Traversable* traversable = Node_getTraversable( node ) )
				if( Traversable_all_of_children( traversable, []( const scene::Node& node ){ return node.excluded( scene::Node::eLayerHidden ); } ) )
					node.enable( scene::Node::eLayerHidden );
	}
};
class LayerShowWalker : public scene::Graph::Walker
{
	const std::vector<Layer*>& m_layers;
public:
	LayerShowWalker( const std::vector<Layer*>& layers ) : m_layers( layers ){
	}
	bool pre( const scene::Path& path, scene::Instance& instance ) const override {
		scene::Node& node = path.top().get();
		if( std::ranges::find( m_layers, node.m_layer ) != m_layers.cend() ){
			node.disable( scene::Node::eLayerHidden );
		}
		return true;
	}
	void post( const scene::Path& path, scene::Instance& instance ) const override {
		scene::Node& node = path.top().get();
		if( Node_isEntity( node ) ) // unhide group entity labels, when their content is partially visible
			if( scene::Traversable* traversable = Node_getTraversable( node ) )
				if( Traversable_any_of_children( traversable, []( const scene::Node& node ){
				return !node.excluded( scene::Node::eLayerHidden ) && !node.isRoot(); } ) ) // also not misc_model content node
					node.disable( scene::Node::eLayerHidden );
	}
};

class LayerSelectWalker : public scene::Graph::Walker
{
	const std::vector<Layer*>& m_layers;
	const bool m_select;
public:
	LayerSelectWalker( const std::vector<Layer*>& layers, bool select ) : m_layers( layers ), m_select( select ){
	}
	bool pre( const scene::Path& path, scene::Instance& instance ) const override {
		scene::Node& node = path.top().get();
		if( node.visible() && std::ranges::find( m_layers, node.m_layer ) != m_layers.cend() ){
			Instance_setSelected( instance, m_select );
		}
		return true;
	}
};

class LayerDeletetWalker : public scene::Graph::Walker
{
	const std::vector<Layer*>& m_layers;
	Layer *m_currentLayer;
public:
	LayerDeletetWalker( const std::vector<Layer*>& layers, Layer *currentLayer ) : m_layers( layers ), m_currentLayer( currentLayer ){
	}
	bool pre( const scene::Path& path, scene::Instance& instance ) const override {
		scene::Node& node = path.top().get();
		if( std::ranges::find( m_layers, node.m_layer ) != m_layers.cend() ){
			node.m_layer = m_currentLayer;
		}
		return true;
	}
};
}

void Layers_assignSelection( Layer* layer ){
	GlobalSelectionSystem().foreachSelected( LayerAssignVisitor( layer ) );
}

void Layers_select( const std::vector<Layer*>& layers, bool select ){
	GlobalSceneGraph().traverse( LayerSelectWalker( layers, select ) );
}

void Layers_setVisible( const std::vector<Layer*>& layers, bool visible ){
	if( visible ){
		GlobalSceneGraph().traverse( LayerShowWalker( layers ) );
	}
	else{
		GlobalSceneGraph().traverse( LayerHideWalker( layers ) );
		/* not hiding worldspawn node so that newly created brushes are visible */
		if( scene::Node* w = Map_FindWorldspawn( g_map ) )
			w->disable( scene::Node::eLayerHidden );
		if( GlobalSelectionSystem().countSelectedComponents() != 0 )
			GlobalSelectionSystem().setSelectedAllComponents( false );
	}
	SceneChangeNotify();
}

void Layers_reassignNodes( const std::vector<Layer*>& layers, Layer* destination ){
	GlobalSceneGraph().traverse( LayerDeletetWalker( layers, destination ) );
}

std::vector<Layer*> Layer_withChildren( Layer& layer ){
	std::vector<Layer*> layers{ &layer };
	layer.forEach( [&layers]( Layer& child ){ layers.push_back( &child ); } );
	return layers;
}

void Scene_ExpandSelectionToLayers(){
	std::vector<Layer*> layers;
	GlobalSelectionSystem().foreachSelected( LayerCollectVisitor( layers ) );
	for( size_t i = 0, end = layers.size(); i < end; ++i ){ // vector may be changed during loop
		layers[ i ]->forEach( [&]( Layer& layer ){
			if( std::ranges::find( layers, &layer ) == layers.cend() )
				layers.push_back( &layer );
		} );
	}
	GlobalSceneGraph().traverse( LayerSelectWalker( layers, true ) );
}
