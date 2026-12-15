/*
   Vertices of faces kept in graphics memory. See trianglestore.h.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "trianglestore.h"

#include "igl.h"

#include <algorithm>
#include <vector>

namespace
{
struct Store
{
	std::vector<RenderBatch::Vertex> vertices; // a copy of what is in graphics memory
	std::vector<std::vector<unsigned int>> unused; // places by number of vertices
	struct Range { unsigned int first, count; };
	std::vector<Range> changed;
	GLuint buffer = 0;
	std::size_t capacity = 0; // of the buffer, in vertices
};

Store& store(){
	static Store* s_store = new Store; // never destroyed: faces may be freed later than static objects
	return *s_store;
}
}

StoredPolygon::~StoredPolygon(){
	if ( m_count != 0 )
		store().unused[m_count].push_back( m_first );
}

RenderBatch::Vertex* StoredPolygon::write( std::size_t count ){
	Store& s = store();
	if ( count != m_count ) {
		if ( s.unused.size() <= count )
			s.unused.resize( count + 1 );
		if ( m_count != 0 )
			s.unused[m_count].push_back( m_first );
		m_count = count;
		if ( count != 0 ) {
			std::vector<unsigned int>& unused = s.unused[count];
			if ( !unused.empty() ) {
				m_first = unused.back();
				unused.pop_back();
			}
			else {
				m_first = s.vertices.size();
				s.vertices.resize( s.vertices.size() + count );
			}
		}
	}
	m_valid = true;
	if ( count != 0 ) {
		if ( !s.changed.empty() && s.changed.back().first + s.changed.back().count == m_first )
			s.changed.back().count += count;
		else
			s.changed.push_back( { m_first, m_count } );
	}
	return s.vertices.data() + m_first;
}

void TriangleStore_bind(){
	Store& s = store();
	GLFunctions& f = gl();
	constexpr std::size_t size = sizeof( RenderBatch::Vertex );
	if ( s.buffer == 0 )
		f.glGenBuffers( 1, &s.buffer );
	f.glBindBuffer( GL_ARRAY_BUFFER, s.buffer );

	if ( s.changed.size() > 100 ) { // one piece, with what is between them
		unsigned int begin = s.changed[0].first, end = 0;
		for ( const Store::Range& range : s.changed ) {
			begin = std::min( begin, range.first );
			end = std::max( end, range.first + range.count );
		}
		s.changed.assign( 1, { begin, end - begin } );
	}
	if ( s.vertices.size() > s.capacity ) { // everything, with room to grow
		s.capacity = s.vertices.size() + s.vertices.size() / 4;
		f.glBufferData( GL_ARRAY_BUFFER, s.capacity * size, nullptr, GL_DYNAMIC_DRAW );
		f.glBufferSubData( GL_ARRAY_BUFFER, 0, s.vertices.size() * size, s.vertices.data() );
	}
	else {
		for ( const Store::Range& range : s.changed )
			f.glBufferSubData( GL_ARRAY_BUFFER, range.first * size, range.count * size, s.vertices.data() + range.first );
	}
	s.changed.clear();
}

void TriangleStore_unbind(){
	gl().glBindBuffer( GL_ARRAY_BUFFER, 0 );
}

void TriangleStore_contextDestroyed(){
	store().buffer = 0;
	store().capacity = 0;
}
