/*
   This file is part of NetRadiant-custom.

   GtkRadiant is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.

   GtkRadiant is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.
 */

#pragma once

///\file
///\brief The model that the games draw at the origin of an entity made of brushes: its "model2" key.
///
/// It is only drawn. It is not in the scene graph, so it is neither saved nor selected and does not count for bounds.

#include "ibrush.h"
#include "ireference.h"

#include "math/frustum.h"

#include "entitylib.h"
#include "instancelib.h"
#include "moduleobserver.h"
#include "os/path.h"
#include "renderable.h"
#include "scenelib.h"
#include "stream/stringstream.h"
#include "string/string.h"
#include "transformlib.h"

#include "scale.h"

#include <memory>
#include <optional>

class AttachedModel final : public ModuleObserver
{
	/// the model at \p transform, as an instance of its own. The path is [ place, model ]
	class PlacedModel
	{
		class Place final : public scene::Node::Symbiot
		{
			class TypeCasts
			{
				NodeTypeCastTable m_casts;
			public:
				TypeCasts(){
					NodeContainedCast<Place, TransformNode>::install( m_casts );
				}
				NodeTypeCastTable& get(){
					return m_casts;
				}
			};
			scene::Node m_node;
			MatrixTransform m_transform;
		public:
			typedef LazyStatic<TypeCasts> StaticTypeCasts;

			Place( const Matrix4& transform ) : m_node( this, this, StaticTypeCasts::instance().get(), nullptr ){
				m_transform.localToParent() = transform;
			}
			TransformNode& get( NullType<TransformNode> ){
				return m_transform;
			}
			void release() override {
				delete this;
			}
			scene::Node& node(){
				return m_node;
			}
		};

		static scene::Path makePath( scene::Node& node ){
			scene::Path path;
			path.push( makeReference( node ) );
			return path;
		}
		static scene::Path makePath( const scene::Path& parent, scene::Node& node ){
			scene::Path path( parent );
			path.push( makeReference( node ) );
			return path;
		}
		static InstanceTypeCastTable& noCasts(){
			static InstanceTypeCastTable s_casts;
			return s_casts;
		}

		NodeSmartReference m_placeNode;
		scene::Instance m_place;
		std::unique_ptr<scene::Instance> m_model;
	public:
		const Matrix4 m_transform;

		PlacedModel( scene::Node& model, const Matrix4& transform ) :
			m_placeNode( ( new Place( transform ) )->node() ),
			m_place( makePath( m_placeNode ), nullptr, nullptr, noCasts() ),
			m_transform( transform ){
			if ( scene::Instantiable* instantiable = Node_getInstantiable( model ) )
				m_model.reset( instantiable->create( makePath( m_place.path(), model ), &m_place ) );
		}
		const Renderable* renderable() const {
			return m_model != nullptr ? InstanceTypeCast<Renderable>::cast( *m_model ) : nullptr;
		}
		AABB bounds() const {
			const Bounded* bounded = m_model != nullptr ? Instance_getBounded( *m_model ) : nullptr;
			return bounded != nullptr ? aabb_for_oriented_aabb_safe( bounded->localAABB(), m_transform ) : AABB();
		}
	};

	std::unique_ptr<ResourceReference> m_resource;
	scene::Node* m_node = nullptr;
	mutable std::unique_ptr<PlacedModel> m_placed;

	/// the centre of the brush that sets the origin of the entity: the compiler removes it
	class OriginBrushWalker : public scene::Graph::Walker
	{
		std::optional<Vector3>& m_origin;
		mutable std::size_t m_depth = 0;

		struct IsOrigin
		{
			bool is = false;
			void operator()( const _QERFaceData& face ){
				is |= string_equal_suffix_nocase( face.m_shader, "/origin" );
			}
		};
	public:
		OriginBrushWalker( std::optional<Vector3>& origin ) : m_origin( origin ){
		}
		bool pre( const scene::Path& path, scene::Instance& instance ) const override {
			if ( m_depth == 1 && Node_isBrush( path.top() ) ) {
				IsOrigin origin;
				GlobalBrushCreator().Brush_forEachFace( path.top(), makeCallback( origin ) );
				if ( origin.is )
					m_origin = instance.worldAABB().origin;
			}
			return ++m_depth != 2;
		}
		void post( const scene::Path& path, scene::Instance& instance ) const override {
			--m_depth;
		}
	};

	const PlacedModel* placed( const scene::Instance& entity ) const {
		if ( m_node == nullptr )
			return nullptr;

		std::optional<Vector3> origin;
		GlobalSceneGraph().traverse_subgraph( OriginBrushWalker( origin ), entity.path() );

		Matrix4 transform( g_matrix4_identity );
		matrix4_translate_by_vec3( transform, origin.value_or( entity.localToWorld().t().vec3() ) );
		const Entity& keys = *Node_getEntity( entity.path().top() );
		if ( string_equal( keys.getClassName(), "script_mover" ) ) { // the only one with a scale
			Vector3 scale;
			if ( keys.hasKeyValue( "modelscale_vec" ) )
				read_scalevec( scale, keys.getKeyValue( "modelscale_vec" ) );
			else
				read_scale( scale, keys.getKeyValue( "modelscale" ) );
			matrix4_scale_by_vec3( transform, scale );
		}

		if ( m_placed == nullptr || !matrix4_equal_epsilon( m_placed->m_transform, transform, .001f ) ) {
			m_placed.reset(); // before the new one: they share the callbacks of the model
			m_placed = std::make_unique<PlacedModel>( *m_node, transform );
		}
		return m_placed.get();
	}
public:
	AttachedModel() = default;
	AttachedModel( const AttachedModel& ) = delete;
	AttachedModel& operator=( const AttachedModel& ) = delete;
	~AttachedModel(){
		clear();
	}

	void clear(){
		if ( m_resource != nullptr ) {
			m_resource->detach( *this );
			m_resource.reset();
		}
	}
	void modelChanged( const char* value ){
		clear();
		if ( !string_empty( value ) && value[0] != '*' ) { // * is a brush model of the compiled map
			m_resource = std::make_unique<ResourceReference>( StringStream<64>( PathCleaned( value ) ) );
			m_resource->attach( *this );
		}
		SceneChangeNotify();
	}
	typedef MemberCaller<AttachedModel, void(const char*), &AttachedModel::modelChanged> ModelChangedCaller;

	void realise() override {
		m_resource->get()->load();
		m_node = m_resource->get()->getNode();
	}
	void unrealise() override {
		m_placed.reset();
		m_node = nullptr;
	}

	/// after the state for wireframes is set
	void render( Renderer& renderer, const VolumeTest& volume, const scene::Instance& entity, bool selected ) const {
		const PlacedModel* model = placed( entity );
		const Renderable* renderable = model != nullptr ? model->renderable() : nullptr;
		if ( renderable == nullptr )
			return;
		renderer.PushState();
		if ( selected )
			renderer.Highlight( Renderer::ePrimitive );
		if ( renderer.getStyle() == Renderer::eFullMaterials )
			renderable->renderSolid( renderer, volume );
		else
			renderable->renderWireframe( renderer, volume );
		renderer.PopState();
	}
	bool visible( const VolumeTest& volume, const scene::Instance& entity ) const {
		const PlacedModel* model = placed( entity );
		return model != nullptr && volume.TestAABB( model->bounds() ) != c_volumeOutside;
	}
};
