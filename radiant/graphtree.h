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

// The scene graph as a tree of named nodes sorted by name, for the entity list of both UIs
// (from treemodel.cpp).

#pragma once

#include "debugging/debugging.h"
#include "iscenegraph.h"
#include "iselection.h"
#include "nameable.h"
#include "generic/callback.h"
#include "generic/reference.h"
#include "scenelib.h"
#include "string/string.h"

#include <algorithm>
#include <vector>

inline Nameable* Node_getNameable( scene::Node& node ){
	return NodeTypeCast<Nameable>::cast( node );
}

inline const char* node_get_name( scene::Node& node ){
	Nameable* nameable = Node_getNameable( node );
	return ( nameable != 0 )
	       ? nameable->name()
	       : "node";
}

inline const char* node_get_name_safe( scene::Node& node ){
	// https://github.com/TTimo/GtkRadiant/issues/289
	// Reference cannot be bound to dereferenced null pointer in well-defined
	// C++ code, and Clang will assume that comparison below always evaluates
	// to true, resulting in a segmentation fault.  Use a dirty hack to force
	// Clang to check those "bad" references for null nonetheless.
	// At least here check is vital , 0 is g_null_node
	volatile intptr_t n = (intptr_t)&node;  // see the comment on line 54
	if ( n == 0 ) {
		return "";
	}
	return node_get_name( node );
}

inline void node_attach_name_changed_callback( scene::Node& node, const NameCallback& callback ){
	volatile intptr_t n = (intptr_t)&node;  // see the comment on line 54
	if ( n != 0 ) {
		Nameable* nameable = Node_getNameable( node );
		if ( nameable != 0 ) {
			nameable->attach( callback );
		}
	}
}
inline void node_detach_name_changed_callback( scene::Node& node, const NameCallback& callback ){
	volatile intptr_t n = (intptr_t)&node;  // see the comment on line 54
	if ( n != 0 ) {
		Nameable* nameable = Node_getNameable( node );
		if ( nameable != 0 ) {
			nameable->detach( callback );
		}
	}
}



#include "iselection.h"

inline scene::Node* g_null_node = 0;

class NullInstance : public scene::Instance
{
public:
	NullInstance() : scene::Instance( scene::Path( makeReference( *g_null_node ) ), 0, 0, Static<InstanceTypeCastTable>::instance() ){
	}
};

/// the instance of the tree's root node
inline NullInstance g_null_instance;


class GraphTreeNode
{
private:
	struct Compare{
		bool operator()( const GraphTreeNode *one, const GraphTreeNode *other ) const {
			const int n = string_compare( one->m_name.c_str(), other->m_name.c_str() );
			return n != 0? n < 0 : one->m_node < other->m_node;
		}
	};
	typedef std::vector<GraphTreeNode*> ChildNodes;
	ChildNodes m_childnodes;
public:
	Reference<scene::Instance> m_instance;
	GraphTreeNode* m_parent;
	CopiedString m_name;
	scene::Node* m_node;

	typedef ChildNodes::iterator iterator;

	GraphTreeNode( scene::Instance& instance, const char *name, scene::Node* node ) :
		m_instance( instance ), m_parent( 0 ), m_name( name ), m_node( node ){
	}
	~GraphTreeNode(){
		ASSERT_MESSAGE( empty(), "GraphTreeNode::~GraphTreeNode: memory leak" );
	}
	GraphTreeNode( GraphTreeNode&& ) noexcept = delete;

	iterator begin(){
		return m_childnodes.begin();
	}
	iterator end(){
		return m_childnodes.end();
	}

	std::size_t size() const {
		return m_childnodes.size();
	}
	bool empty() const {
		return m_childnodes.empty();
	}
	// may not be called on the root node!
	int getIndex() const {
		return getIndex( m_parent->find( m_name.c_str(), m_node ) );
	}
	// iterator in parent's children list!
	int getIndex( iterator it ) const {
		return std::distance( m_parent->begin(), it );
	}
	GraphTreeNode *child( int row ) const {
		if( row < 0 || size_t( row ) >= m_childnodes.size() )
			return nullptr;
		return m_childnodes[row];
	}

	iterator insert( GraphTreeNode* value ){
		value->m_parent = this;
		return m_childnodes.insert( std::lower_bound( begin(), end(), value, Compare() ), value );
//.		ASSERT_MESSAGE( inserted, "GraphTreeNode::insert: already added" );
	}
	void erase( iterator i ){
		m_childnodes.erase( i );
	}
	iterator find( const char *name, const scene::Node* node ){
		return std::lower_bound( begin(), end(), name, [node]( const GraphTreeNode *other, const char *name ){
			const int n = string_compare( other->m_name.c_str(), name );
			return n != 0? n < 0 : other->m_node < node;
		} );
	}
	// find index of future insertion
	int lower_bound( const char *name, const scene::Node* node ){
		return std::distance( begin(), find( name, node ) );
	}
};
