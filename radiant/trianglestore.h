/*
   Vertices of faces kept in graphics memory: a large map has far more of them than can be sent for every frame,
   and they change rarely.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "irender.h"

#include <cstddef>

/// \brief The place of one convex polygon in the store. Filled when drawn first and after invalidate().
class StoredPolygon
{
	unsigned int m_first = 0;
	unsigned int m_count = 0;
	bool m_valid = false;
public:
	StoredPolygon() = default;
	StoredPolygon( const StoredPolygon& ) = delete;
	StoredPolygon& operator=( const StoredPolygon& ) = delete;
	~StoredPolygon();

	/// to be called when the vertices changed
	void invalidate(){
		m_valid = false;
	}
	bool valid() const {
		return m_valid;
	}
	/// \brief Makes room for \p count vertices, to be written by the caller at once.
	RenderBatch::Vertex* write( std::size_t count );
	/// appends the polygon's edges as indices of the store
	void appendEdges( std::vector<unsigned int>& indices ) const {
		const std::size_t size = indices.size();
		indices.resize( size + m_count * 2 );
		unsigned int* index = indices.data() + size;
		for ( unsigned int i = 0; i < m_count; ++i ) {
			*index++ = m_first + i;
			*index++ = m_first + ( i + 1 == m_count ? 0 : i + 1 );
		}
	}
	/// appends the edge from vertex \p i to the next one as indices of the store
	void appendEdge( unsigned int i, std::vector<unsigned int>& indices ) const {
		indices.push_back( m_first + i );
		indices.push_back( m_first + ( i + 1 == m_count ? 0 : i + 1 ) );
	}
	/// appends the polygon's triangles as indices of the store
	void append( std::vector<unsigned int>& indices ) const {
		const std::size_t size = indices.size();
		if ( m_count > 2 ) {
			indices.resize( size + ( m_count - 2 ) * 3 );
			unsigned int* index = indices.data() + size;
			for ( unsigned int i = m_first + 2; i < m_first + m_count; ++i ) {
				*index++ = m_first;
				*index++ = i - 1;
				*index++ = i;
			}
		}
	}
};

/// \brief Binds the store's buffer, with all changes, for drawing with glVertexPointer() etc. and offsets.
void TriangleStore_bind();
void TriangleStore_unbind();
/// the OpenGL context is gone: the buffer is created again when needed
void TriangleStore_contextDestroyed();
