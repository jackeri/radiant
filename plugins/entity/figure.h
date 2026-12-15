#pragma once

#include "ientity.h"
#include "irender.h"
#include "entitylib.h"
#include "generic/static.h"

#include <algorithm>
#include <cfloat>

extern const EntityFigures* g_entityFigures; ///< null: solid boxes only

/// A class's model, fitted into the bounds of the entity: centred, standing on the bottom.
class RenderableFigure : public OpenGLRenderable
{
	const AABB& m_bounds;
	const Vector3& m_angles;
	mutable const EntityFigure* m_figure = nullptr;
	mutable bool m_sought = false;
public:
	typedef Static<Shader*, RenderableFigure> StaticShader;

	RenderableFigure( const AABB& bounds, const Vector3& angles ) : m_bounds( bounds ), m_angles( angles ){
	}
	/// whether to draw it in place of the box
	bool shown( const char* classname ) const {
		if ( g_entityFigures == nullptr || !g_entityFigures->models )
			return false;
		if ( !m_sought ) {
			m_sought = true;
			m_figure = g_entityFigures->find( classname );
		}
		return m_figure != nullptr;
	}
	void render( RenderStateFlags state ) const override {
		const AABB& from = m_figure->bounds;
		float scale = FLT_MAX;
		for ( int i = 0; i < 3; ++i )
			scale = std::min( scale, float( m_bounds.extents[i] / std::max( from.extents[i], .01f ) ) );

		Matrix4 matrix( g_matrix4_identity );
		matrix4_translate_by_vec3( matrix, m_bounds.origin );
		matrix4_multiply_by_matrix4( matrix, matrix4_rotation_for_euler_xyz_degrees( m_angles ) );
		matrix4_translate_by_vec3( matrix, Vector3( 0, 0, from.extents[2] * scale - m_bounds.extents[2] ) );
		matrix4_scale_by_vec3( matrix, Vector3( scale, scale, scale ) );
		matrix4_translate_by_vec3( matrix, -from.origin );

		gl().glPushMatrix();
		gl().glMultMatrixf( reinterpret_cast<const float*>( &matrix ) );
		const EntityFigure::Vertex* vertices = m_figure->vertices.data();
		gl().glVertexPointer( 3, GL_FLOAT, sizeof( EntityFigure::Vertex ), vertices->position );
		gl().glNormalPointer( GL_FLOAT, sizeof( EntityFigure::Vertex ), vertices->normal );
		gl().glColorPointer( 4, GL_UNSIGNED_BYTE, sizeof( EntityFigure::Vertex ), vertices->colour );
		gl().glDrawArrays( GL_TRIANGLES, 0, GLsizei( m_figure->vertices.size() ) );
		gl().glPopMatrix();
	}
};

class RenderableBoxEdges : public OpenGLRenderable
{
	const AABB& m_bounds;
public:
	RenderableBoxEdges( const AABB& bounds ) : m_bounds( bounds ){
	}
	void render( RenderStateFlags state ) const override {
		const std::array<Vector3, 8> points = aabb_corners( m_bounds );
		const unsigned int indices[] = { 0, 1, 1, 2, 2, 3, 3, 0, 4, 5, 5, 6, 6, 7, 7, 4, 0, 4, 1, 5, 2, 6, 3, 7 };
		gl().glVertexPointer( 3, GL_FLOAT, sizeof( Vector3 ), points[0].data() );
		gl().glDrawElements( GL_LINES, std::size( indices ), GL_UNSIGNED_INT, indices );
	}
};

/// \p figure in the state \p fill; if selected, the edges of the box are highlighted rather than every triangle
inline void figure_render( Renderer& renderer, const Matrix4& localToWorld, const RenderableFigure& figure, const RenderableBoxEdges& edges, Shader* fill, Shader* wire, bool selected ){
	renderer.PushState();
	renderer.Highlight( Renderer::ePrimitive, false );
	renderer.SetState( fill, Renderer::eFullMaterials );
	renderer.addRenderable( figure, localToWorld );
	renderer.PopState();
	if ( selected ) {
		renderer.PushState();
		renderer.Highlight( Renderer::eFace, false );
		renderer.SetState( wire, Renderer::eFullMaterials );
		renderer.addRenderable( edges, localToWorld );
		renderer.PopState();
	}
}
