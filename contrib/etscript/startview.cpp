/*
   Draws things where the map script puts them at the start: tinted copies that cannot be selected.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "startview.h"

#include "ibrush.h"
#include "ientity.h"
#include "igl.h"
#include "iglrender.h"

#include "cullable.h"
#include "math/frustum.h"
#include "math/plane.h"
#include "scenelib.h"
#include "stream/textstream.h"
#include "string/string.h"

#include <cmath>

namespace
{
const char* const c_text = "$TEXT";
const char* const c_tint = "$plugins/etscript/tint";
const char* const c_edges = "$plugins/etscript/edges";
const char* const c_wire = "$plugins/etscript/wire";

typedef std::vector<DoubleVector3> Polygon;

/// \returns the part of \p polygon behind \p plane
Polygon clipped( const Polygon& polygon, const Plane3& plane ){
	Polygon behind;
	constexpr double epsilon = 0.01;
	for ( std::size_t i = 0; i < polygon.size(); ++i ) {
		const DoubleVector3& a = polygon[i];
		const DoubleVector3& b = polygon[( i + 1 ) % polygon.size()];
		const double da = plane3_distance_to_point( plane, a );
		const double db = plane3_distance_to_point( plane, b );
		if ( da <= epsilon )
			behind.push_back( a );
		if ( ( da > epsilon && db < -epsilon ) || ( da < -epsilon && db > epsilon ) )
			behind.push_back( a + ( b - a ) * ( da / ( da - db ) ) );
	}
	return behind;
}

/// a square on \p plane that is larger than any map
Polygon squareOn( const Plane3& plane ){
	const DoubleVector3 normal( plane.normal() );
	const DoubleVector3 axis = std::abs( normal[2] ) < 0.7 ? DoubleVector3( 0, 0, 1 ) : DoubleVector3( 1, 0, 0 );
	const DoubleVector3 x = vector3_normalised( vector3_cross( axis, normal ) ) * 262144.0;
	const DoubleVector3 y = vector3_cross( normal, x );
	const DoubleVector3 centre = normal * plane.dist();
	return { centre - x - y, centre + x - y, centre + x + y, centre - x + y };
}

class BrushEdgesWalker : public scene::Graph::Walker
{
	std::vector<Vector3>& m_lines;
	mutable std::size_t m_depth = 0;

	struct Faces
	{
		std::vector<Plane3> planes;
		bool origin = false;
		void operator()( const _QERFaceData& face ){
			planes.push_back( plane3_for_points( face.m_p0, face.m_p1, face.m_p2 ) );
			origin |= string_equal_suffix_nocase( face.m_shader, "/origin" );
		}
	};
public:
	BrushEdgesWalker( std::vector<Vector3>& lines ) : m_lines( lines ){
	}
	bool pre( const scene::Path& path, scene::Instance& instance ) const override {
		if ( m_depth == 1 && path.top().get().visible() && Node_isBrush( path.top() ) ) {
			Faces faces;
			GlobalBrushCreator().Brush_forEachFace( path.top(), makeCallback( faces ) );
			for ( std::size_t i = 0; i < faces.planes.size() && !faces.origin; ++i ) {
				Polygon polygon = squareOn( faces.planes[i] );
				for ( std::size_t other = 0; other < faces.planes.size() && !polygon.empty(); ++other )
					if ( other != i )
						polygon = clipped( polygon, faces.planes[other] );
				if ( polygon.size() < 3 )
					continue;
				for ( std::size_t point = 0; point < polygon.size(); ++point ) {
					m_lines.push_back( matrix4_transformed_point( instance.localToWorld(), Vector3( polygon[point] ) ) );
					m_lines.push_back( matrix4_transformed_point( instance.localToWorld(), Vector3( polygon[( point + 1 ) % polygon.size()] ) ) );
				}
			}
		}
		return ++m_depth != 2;
	}
	void post( const scene::Path&, scene::Instance& ) const override {
		--m_depth;
	}
};

/// everything is in view: the things are asked about their place in the map, but drawn elsewhere
class Everywhere final : public VolumeTest
{
	const VolumeTest& m_volume;
public:
	explicit Everywhere( const VolumeTest& volume ) : m_volume( volume ){
	}
	bool TestPoint( const Vector3& ) const override {
		return true;
	}
	bool TestLine( const Segment& ) const override {
		return true;
	}
	bool TestPlane( const Plane3& ) const override {
		return true;
	}
	bool TestPlane( const Plane3&, const Matrix4& ) const override {
		return true;
	}
	VolumeIntersectionValue TestAABB( const AABB& ) const override {
		return c_volumeInside;
	}
	VolumeIntersectionValue TestAABB( const AABB&, const Matrix4& ) const override {
		return c_volumeInside;
	}
	bool fill() const override {
		return m_volume.fill();
	}
	const Matrix4& GetViewport() const override {
		return m_volume.GetViewport();
	}
	const Matrix4& GetProjection() const override {
		return m_volume.GetProjection();
	}
	const Matrix4& GetModelview() const override {
		return m_volume.GetModelview();
	}
	const Matrix4& GetViewMatrix() const override {
		return m_volume.GetViewMatrix();
	}
	const Vector3& getViewer() const override {
		return m_volume.getViewer();
	}
	const Vector3& getViewDir() const override {
		return m_volume.getViewDir();
	}
};

/// passes on what a thing draws of itself, moved to another place and tinted
class MovingRenderer final : public Renderer
{
	Renderer& m_renderer;
	const Matrix4& m_change;
	std::deque<Matrix4>& m_transforms;
	const Shader* const m_text;
	Shader* const m_tint;
	Shader* const m_wire;
	std::vector<Shader*> m_states{ nullptr };
public:
	MovingRenderer( Renderer& renderer, const Matrix4& change, std::deque<Matrix4>& transforms, const Shader* text, Shader* tint, Shader* wire ) :
		m_renderer( renderer ), m_change( change ), m_transforms( transforms ), m_text( text ), m_tint( tint ), m_wire( wire ){
	}
	void PushState() override {
		m_states.push_back( m_states.back() );
	}
	void PopState() override {
		m_states.pop_back();
	}
	void SetState( Shader* state, EStyle mode ) override {
		if ( mode == getStyle() )
			m_states.back() = state;
	}
	EStyle getStyle() const override {
		return m_renderer.getStyle();
	}
	void Highlight( EHighlightMode, bool ) override {
	}
	void setLights( const LightList& lights ) override {
		m_renderer.setLights( lights );
	}
	void addRenderable( const OpenGLRenderable& renderable, const Matrix4& world ) override {
		Shader* state = m_states.back();
		if ( state == m_text || ( state == nullptr && getStyle() == eFullMaterials ) ) // the name belongs to the thing itself
			return;
		const Matrix4& transform = m_transforms.emplace_back( matrix4_multiplied_by_matrix4( m_change, world ) );
		if ( getStyle() == eFullMaterials ) {
			m_renderer.SetState( state, eFullMaterials );
			m_renderer.addRenderable( renderable, transform );
			m_renderer.SetState( m_tint, eFullMaterials );
		}
		else {
			m_renderer.SetState( m_wire, eWireframeOnly );
		}
		m_renderer.addRenderable( renderable, transform );
	}
};

/// the models of a thing: those below it, or its "model2"
class ModelWalker : public scene::Graph::Walker
{
	Renderer& m_renderer;
	const VolumeTest& m_volume;
	const bool m_itself;
	mutable std::size_t m_depth = 0;
public:
	ModelWalker( Renderer& renderer, const VolumeTest& volume, bool itself ) : m_renderer( renderer ), m_volume( volume ), m_itself( itself ){
	}
	bool pre( const scene::Path& path, scene::Instance& instance ) const override {
		const bool itself = m_depth++ == 0;
		if ( !path.top().get().visible() )
			return false;
		if ( itself == m_itself ) {
			if ( const Renderable* renderable = InstanceTypeCast<Renderable>::cast( instance ) ) {
				m_renderer.PushState();
				if ( m_renderer.getStyle() == Renderer::eFullMaterials )
					renderable->renderSolid( m_renderer, m_volume );
				else
					renderable->renderWireframe( m_renderer, m_volume );
				m_renderer.PopState();
			}
		}
		return !m_itself;
	}
	void post( const scene::Path&, scene::Instance& ) const override {
		--m_depth;
	}
};

void insertState( const char* name, RenderStateFlags flags, OpenGLState::ESort sort, float alpha ){
	OpenGLState state;
	GlobalOpenGLStateLibrary().getDefaultState( state );
	state.m_state = flags;
	state.m_sort = sort;
	state.m_depthfunc = GL_LEQUAL;
	state.m_linewidth = 1;
	state.m_colour[0] = 0;
	state.m_colour[1] = 0.95f;
	state.m_colour[2] = 0.8f;
	state.m_colour[3] = alpha;
	GlobalOpenGLStateLibrary().insert( name, state );
}
}

BrushEdges::BrushEdges( scene::Instance& entity ){
	GlobalSceneGraph().traverse_subgraph( BrushEdgesWalker( m_lines ), entity.path() );
}

void BrushEdges::render( RenderStateFlags ) const {
	gl().glBegin( GL_LINES );
	for ( const Vector3& point : m_lines )
		gl().glVertex3fv( vector3_to_array( point ) );
	gl().glEnd();
}

StartView::StartView(){
	insertState( c_tint, RENDER_FILL | RENDER_CULLFACE | RENDER_DEPTHTEST | RENDER_COLOURWRITE | RENDER_BLEND, OpenGLState::eSortTranslucent, 0.2f );
	insertState( c_edges, RENDER_DEPTHTEST | RENDER_COLOURWRITE | RENDER_DEPTHWRITE, OpenGLState::eSortOverlayFirst, 1 );
	insertState( c_wire, RENDER_COLOURWRITE | RENDER_DEPTHWRITE, OpenGLState::eSortOverlayFirst, 1 );
	m_text = GlobalShaderCache().capture( c_text );
	m_tint = GlobalShaderCache().capture( c_tint );
	m_edges = GlobalShaderCache().capture( c_edges );
	m_wire = GlobalShaderCache().capture( c_wire );
	GlobalShaderCache().attachRenderable( *this );
}

StartView::~StartView(){
	GlobalShaderCache().detachRenderable( *this );
	GlobalShaderCache().release( c_text );
	for ( const char* name : { c_tint, c_edges, c_wire } ) {
		GlobalShaderCache().release( name );
		GlobalOpenGLStateLibrary().erase( name );
	}
}

void StartView::set( std::vector<StartPosition> positions ){
	m_copies.clear();
	for ( StartPosition& position : positions ) {
		Copy copy{ std::move( position ), nullptr };
		const Entity& entity = *Node_getEntity( copy.position.entity->path().top() );
		if ( entity.isContainer() && string_empty( entity.getKeyValue( "model2" ) ) ) {
			copy.edges = std::make_unique<BrushEdges>( *copy.position.entity );
			if ( copy.edges->empty() )
				continue;
		}
		m_copies.push_back( std::move( copy ) );
	}
}

void StartView::print() const {
	for ( const Copy& copy : m_copies ) {
		const Vector3& origin = copy.position.origin;
		globalOutputStream() << "  " << Node_getEntity( copy.position.entity->path().top() )->getKeyValue( "scriptname" ) << " starts at "
		                     << static_cast<int>( std::lround( origin[0] ) ) << ' ' << static_cast<int>( std::lround( origin[1] ) ) << ' ' << static_cast<int>( std::lround( origin[2] ) ) << '\n';
	}
	globalOutputStream() << "ET script: " << m_copies.size() << " things start elsewhere than in the map\n";
}

void StartView::render( Renderer& renderer, const VolumeTest& volume ) const {
	if ( update != nullptr )
		update();
	m_transforms.clear();
	const Everywhere everywhere( volume );
	const bool solid = renderer.getStyle() == Renderer::eFullMaterials;
	for ( const Copy& copy : m_copies ) {
		const scene::Path& path = copy.position.entity->path();
		if ( !path.top().get().visible() )
			continue;
		renderer.PushState();
		if ( copy.edges != nullptr ) {
			renderer.SetState( solid ? m_edges : m_wire, renderer.getStyle() );
			renderer.addRenderable( *copy.edges, copy.position.change );
		}
		else {
			MovingRenderer moving( renderer, copy.position.change, m_transforms, m_text, m_tint, m_wire );
			const bool brushes = Node_getEntity( path.top() )->isContainer();
			GlobalSceneGraph().traverse_subgraph( ModelWalker( moving, everywhere, brushes ), path );
		}
		renderer.PopState();
	}
}

void StartView::renderSolid( Renderer& renderer, const VolumeTest& volume ) const {
	render( renderer, volume );
}

void StartView::renderWireframe( Renderer& renderer, const VolumeTest& volume ) const {
	render( renderer, volume );
}
