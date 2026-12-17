/*
   Draws things where the map script puts them at the start: tinted copies that cannot be selected.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "startpositions.h"

#include "irender.h"
#include "renderable.h"

#include <deque>
#include <memory>

/// the edges of the brushes of an entity, for those without a model
class BrushEdges final : public OpenGLRenderable
{
	std::vector<Vector3> m_lines; ///< two points each
public:
	explicit BrushEdges( scene::Instance& entity );
	bool empty() const {
		return m_lines.empty();
	}
	void render( RenderStateFlags state ) const override;
};

class StartView final : public Renderable
{
	struct Copy
	{
		StartPosition position;
		std::unique_ptr<BrushEdges> edges;
	};
	std::vector<Copy> m_copies;
	mutable std::deque<Matrix4> m_transforms; ///< of the view being drawn: the renderer keeps references

	Shader *m_text, *m_tint, *m_edges, *m_wire;

	void render( Renderer& renderer, const VolumeTest& volume ) const;
public:
	StartView();
	~StartView();
	StartView( const StartView& ) = delete;
	StartView& operator=( const StartView& ) = delete;

	void set( std::vector<StartPosition> positions );
	/// prints what is shown and where
	void print() const;
	/// is called before anything is drawn: the positions may be out of date
	void ( *update )() = nullptr;

	void renderSolid( Renderer& renderer, const VolumeTest& volume ) const override;
	void renderWireframe( Renderer& renderer, const VolumeTest& volume ) const override;
};
