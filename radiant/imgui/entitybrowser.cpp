/*
   Entity browser: the point entities of the game as pictures, to drag into the views. A picture is a simple
   model (entityfigures.cpp) or, if chosen or there is none, the box the views draw for the class, in its
   colour and proportions (lights: their diamond), see-through.
   In the 3D view the entity stands on the surface under the pointer, its box touching it; in a 2D view it
   goes to the grid point under the pointer, in the middle of the work zone. A double click puts it on the
   surface in the middle of the 3D view. Entities made of brushes are not listed: they need a selection.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "entitybrowser.h"
#include "entityfigures.h"
#include "ui.h"
#include "viewwindow.h"

#include "camwindow.h"
#include "commands.h"
#include "eclasslib.h"
#include "entity.h"
#include "grid.h"
#include "igl.h"
#include "ieclass.h"
#include "importexport.h"
#include "iselection.h"
#include "mainframe.h"
#include "moduleobserver.h"
#include "preferencesystem.h"
#include "selection.h"
#include "stringio.h"
#include "view.h"

#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{

const char c_payload[] = "ENTITYCLASS";

bool g_shown = false;
bool g_models = true; ///< pictures: models, or boxes
char g_filter[128];
const EntityClass* g_selected = nullptr;

struct Group
{
	std::string name; ///< the part before "_" of the names
	std::vector<const EntityClass*> classes;
};
std::vector<Group> g_groups;

std::string prefix( const EntityClass& eclass ){
	const std::string name = eclass.name();
	const std::size_t underscore = name.find( '_' );
	return underscore == std::string::npos || underscore == 0 ? std::string() : name.substr( 0, underscore );
}

/// the classes are loaded and unloaded with the game's definitions
class EntityClassObserver : public ModuleObserver
{
	std::size_t m_unrealised = 1;

public:
	void realise() override {
		if ( --m_unrealised != 0 )
			return;
		class Collect : public EntityClassVisitor
		{
		public:
			std::vector<const EntityClass*> m_classes;
			void visit( EntityClass* e ) override {
				if ( !e->unknown && ( e->fixedsize || e->miscmodel_is ) )
					m_classes.push_back( e );
			}
		} collect;
		GlobalEntityClassManager().forEach( collect );
		std::ranges::sort( collect.m_classes, []( const EntityClass* a, const EntityClass* b ){ return string_less_nocase( a->name(), b->name() ); } );
		Group other{ "other", {} };
		for ( const EntityClass* e : collect.m_classes ) {
			const std::string name = prefix( *e );
			if ( std::ranges::count_if( collect.m_classes, [&name]( const EntityClass* c ){ return prefix( *c ) == name; } ) < 2 || name.empty() ) {
				other.classes.push_back( e );
				continue;
			}
			if ( g_groups.empty() || g_groups.back().name != name )
				g_groups.push_back( { name, {} } );
			g_groups.back().classes.push_back( e );
		}
		if ( !other.classes.empty() )
			g_groups.push_back( std::move( other ) );
	}
	void unrealise() override {
		if ( ++m_unrealised == 1 ) {
			g_groups.clear();
			g_selected = nullptr;
		}
	}
} g_observer;

AABB boundsOf( const EntityClass& eclass ){
	const AABB bounds = aabb_for_minmax( eclass.mins, eclass.maxs );
	return eclass.fixedsize && aabb_valid( bounds ) && vector3_length( bounds.extents ) > 0 ? bounds : AABB( Vector3( 0, 0, 0 ), Vector3( 8, 8, 8 ) );
}

bool isLight( const EntityClass& eclass ){ // as the entity module
	return classname_equal( eclass.name(), "light" ) || classname_equal( eclass.name(), "lightJunior" );
}

/// textures of the models' pictures, by class name
class Pictures
{
	std::unordered_map<std::string, GLuint> m_textures;
	int m_size = 0;
public:
	void clear(){
		for ( const auto& [name, texture] : m_textures )
			gl().glDeleteTextures( 1, &texture );
		m_textures.clear();
	}
	GLuint get( const char* classname, int size ){
		if ( std::exchange( m_size, size ) != size )
			clear();
		GLuint& texture = m_textures[classname];
		if ( texture == 0 ) {
			const std::vector<std::uint8_t> picture = EntityFigure_draw( classname, size );
			GLint bound;
			gl().glGetIntegerv( GL_TEXTURE_BINDING_2D, &bound );
			gl().glGenTextures( 1, &texture );
			gl().glBindTexture( GL_TEXTURE_2D, texture );
			gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
			gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
			gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
			gl().glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
			gl().glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, picture.data() );
			gl().glBindTexture( GL_TEXTURE_2D, bound );
		}
		return texture;
	}
} g_pictures;

ImU32 shaded( const Colour3& colour, float brightness, float alpha = .5f ){
	return ImGui::GetColorU32( ImVec4( std::min( colour[0] * brightness, 1.f ), std::min( colour[1] * brightness, 1.f ), std::min( colour[2] * brightness, 1.f ), alpha ) );
}

/// the class's box seen from above a corner, see-through, in the square at \p min
void drawBoxPicture( ImDrawList& drawList, const EntityClass& eclass, const ImVec2& min, float size ){
	const Vector3 extents = boundsOf( eclass ).extents;
	const float width = ( extents[0] + extents[1] ) * 1.732f, height = extents[2] * 2 + extents[0] + extents[1];
	// large boxes larger, but small ones still visible
	const float part = std::clamp( std::sqrt( vector3_max_component( extents ) / 40.f ), 0.5f, 0.95f );
	const float scale = size * part / std::max( { width, height, 1.f } );
	const ImVec2 centre( min.x + size / 2, min.y + size / 2 );
	const auto point = [&]( int x, int y, int z ){ // corners: -1, 1
		const float dx = extents[0] * x, dy = extents[1] * y, dz = extents[2] * z;
		return ImVec2( centre.x + ( dx - dy ) * 0.866f * scale, centre.y + ( ( dx + dy ) * 0.5f - dz ) * scale );
	};
	const Colour3& c = eclass.color;
	if ( isLight( eclass ) ) {
		const ImVec2 top( centre.x, centre.y - size * .3f ), bottom( centre.x, centre.y + size * .3f );
		const ImVec2 left( centre.x - size * .3f, centre.y ), right( centre.x + size * .3f, centre.y ), front( centre.x - size * .06f, centre.y + size * .08f );
		const ImVec2 back( centre.x * 2 - front.x, centre.y * 2 - front.y );
		const ImU32 line = shaded( c, 1.f, .9f ), hidden = shaded( c, .8f, .4f );
		for ( const ImVec2& corner : { top, bottom, left, right } )
			drawList.AddLine( back, corner, hidden );
		drawList.AddTriangleFilled( top, front, left, shaded( c, 1.f ) );
		drawList.AddTriangleFilled( top, right, front, shaded( c, .8f ) );
		drawList.AddTriangleFilled( bottom, left, front, shaded( c, .6f ) );
		drawList.AddTriangleFilled( bottom, front, right, shaded( c, .45f ) );
		for ( const ImVec2& corner : { top, bottom, left, right } )
			drawList.AddLine( front, corner, line );
		drawList.AddQuad( top, right, bottom, left, line );
		return;
	}
	const ImU32 line = shaded( c, 1.f, .9f ), hidden = shaded( c, .8f, .4f );
	const ImVec2 back = point( -1, -1, -1 ), front = point( 1, 1, 1 );
	for ( const ImVec2& corner : { point( 1, -1, -1 ), point( -1, 1, -1 ), point( -1, -1, 1 ) } )
		drawList.AddLine( back, corner, hidden );
	drawList.AddQuadFilled( point( -1, -1, 1 ), point( 1, -1, 1 ), point( 1, 1, 1 ), point( -1, 1, 1 ), shaded( c, 1.f ) );
	drawList.AddQuadFilled( point( -1, 1, 1 ), point( 1, 1, 1 ), point( 1, 1, -1 ), point( -1, 1, -1 ), shaded( c, .7f ) );
	drawList.AddQuadFilled( point( 1, 1, 1 ), point( 1, -1, 1 ), point( 1, -1, -1 ), point( 1, 1, -1 ), shaded( c, .5f ) );
	for ( const ImVec2& corner : { point( -1, 1, 1 ), point( 1, -1, 1 ), point( 1, 1, -1 ) } )
		drawList.AddLine( front, corner, line );
	const ImVec2 outline[] = { point( -1, -1, 1 ), point( 1, -1, 1 ), point( 1, -1, -1 ), point( 1, 1, -1 ), point( -1, 1, -1 ), point( -1, 1, 1 ) };
	drawList.AddPolyline( outline, 6, line, 1.f, ImDrawFlags_Closed );
}

void drawPicture( ImDrawList& drawList, const EntityClass& eclass, const ImVec2& min, float size ){
	if ( !g_models || !EntityFigure_exists( eclass.name() ) )
		return drawBoxPicture( drawList, eclass, min, size );
	const int pixels = int( size * ImGui::GetWindowViewport()->FramebufferScale.x );
	drawList.AddImage( ImTextureRef( ImTextureID( g_pictures.get( eclass.name(), pixels ) ) ), min, ImVec2( min.x + size, min.y + size ) );
}

void create( const EntityClass& eclass, const Vector3& origin ){
	UI_postCall( [name = CopiedString( eclass.name() ), origin](){
		GlobalSelectionSystem().setSelectedAll( false ); // selected brushes would go into some classes
		Entity_createFromSelection( name.c_str(), origin );
	} );
}

void createInView( const EntityClass& eclass ){
	CamWnd& cam = *g_pParentWnd->GetCamWnd();
	create( eclass, EntityBrowser_originOnSurface( CamWnd_getView( cam ), .5f, .5f, boundsOf( eclass ) ) );
}

void tooltip( const EntityClass& eclass ){
	if ( !ImGui::BeginItemTooltip() )
		return;
	const Vector3 size = boundsOf( eclass ).extents * 2.f;
	ImGui::Text( "%s   %g x %g x %g", eclass.name(), size[0], size[1], size[2] );
	ImGui::TextDisabled( "Drag into a view, or double click" );
	ImGui::Separator();
	ImGui::PushTextWrapPos( ImGui::GetFontSize() * 32 );
	const std::string text = eclass.comments();
	const std::size_t limit = 900;
	ImGui::TextUnformatted( text.size() > limit ? ( text.substr( 0, text.rfind( ' ', limit ) ) + "..." ).c_str() : text.c_str() );
	ImGui::PopTextWrapPos();
	ImGui::EndTooltip();
}

/// \p name centred below the picture, on two lines if it is long
void drawName( ImDrawList& drawList, const std::string& name, const ImVec2& pos, float size ){
	std::string lines[2] = { name, {} };
	if ( ImGui::CalcTextSize( name.c_str() ).x > size ) {
		std::size_t split = std::string::npos; // the "_" nearest the middle
		for ( std::size_t i = 1; i + 1 < name.size(); ++i )
			if ( name[i] == '_' && ( split == std::string::npos || std::labs( long( i * 2 ) - long( name.size() ) ) < std::labs( long( split * 2 ) - long( name.size() ) ) ) )
				split = i;
		if ( split == std::string::npos )
			split = name.size() / 2;
		lines[0] = name.substr( 0, split + 1 );
		lines[1] = name.substr( split + 1 );
	}
	const ImVec4 clip( pos.x, pos.y, pos.x + size, pos.y + ImGui::GetTextLineHeight() * 2 );
	for ( int i = 0; i < 2; ++i ) {
		const float width = ImGui::CalcTextSize( lines[i].c_str() ).x;
		drawList.AddText( nullptr, 0, ImVec2( pos.x + std::max( 0.f, ( size - width ) / 2 ), pos.y + ImGui::GetTextLineHeight() * i ),
		                  ImGui::GetColorU32( ImGuiCol_Text ), lines[i].c_str(), nullptr, 0, &clip );
	}
}

/// \p skip: characters of the name the group's title has
void drawCell( const EntityClass& eclass, float size, std::size_t skip ){
	ImGui::PushID( eclass.name() );
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	if ( ImGui::Selectable( "##cell", &eclass == g_selected, ImGuiSelectableFlags_AllowDoubleClick, ImVec2( size, size + ImGui::GetTextLineHeight() * 2 ) ) ) {
		g_selected = &eclass;
		if ( ImGui::IsMouseDoubleClicked( ImGuiMouseButton_Left ) )
			createInView( eclass );
	}
	if ( ImGui::BeginDragDropSource( ImGuiDragDropFlags_SourceNoPreviewTooltip ) ) {
		const EntityClass* payload = &eclass;
		ImGui::SetDragDropPayload( c_payload, &payload, sizeof( payload ) );
		ImGui::EndDragDropSource();
	}
	else {
		tooltip( eclass );
	}
	ImDrawList& drawList = *ImGui::GetWindowDrawList();
	drawPicture( drawList, eclass, pos, size );
	drawName( drawList, eclass.name() + skip, ImVec2( pos.x, pos.y + size ), size );
	ImGui::PopID();
}

void drawGroup( const Group& group, float size ){
	std::vector<const EntityClass*> classes;
	for ( const EntityClass* eclass : group.classes )
		if ( g_filter[0] == '\0' || string_in_string_nocase( eclass->name(), g_filter ) )
			classes.push_back( eclass );
	if ( classes.empty() )
		return;
	if ( !ImGui::CollapsingHeader( group.name.c_str(), ImGuiTreeNodeFlags_DefaultOpen ) )
		return;
	const std::size_t skip = group.name == prefix( *classes.front() ) ? group.name.size() + 1 : 0;
	const float spacing = ImGui::GetStyle().ItemSpacing.x;
	const int columns = std::max( 1, int( ( ImGui::GetContentRegionAvail().x + spacing ) / ( size + spacing ) ) );
	for ( std::size_t i = 0; i < classes.size(); ++i ) {
		if ( i % columns != 0 )
			ImGui::SameLine();
		drawCell( *classes[i], size, skip );
	}
}

void toggleShown(){
	g_shown = !g_shown;
	UI_requestFrame();
}

/// the box at its place in the view
void drawBox( ImDrawList& drawList, const ImGuiViewWindow& window, const AABB& bounds, ImU32 colour ){
	const Matrix4& world2device = window.m_view.view().GetViewMatrix();
	const float width = window.m_width / window.m_scale, height = window.m_height / window.m_scale;
	ImVec2 points[8];
	bool visible[8];
	for ( int i = 0; i < 8; ++i ) {
		Vector3 corner;
		for ( int axis = 0; axis < 3; ++axis )
			corner[axis] = bounds.origin[axis] + ( i & ( 1 << axis ) ? bounds.extents[axis] : -bounds.extents[axis] );
		const Vector4 device = matrix4_transformed_vector4( world2device, Vector4( corner, 1 ) );
		visible[i] = device[3] > 0.001f;
		if ( visible[i] )
			points[i] = ImVec2( window.m_screenX + ( device[0] / device[3] + 1 ) / 2 * width, window.m_screenY + ( 1 - device[1] / device[3] ) / 2 * height );
	}
	for ( int i = 0; i < 8; ++i )
		for ( int axis = 0; axis < 3; ++axis )
			if ( const int j = i | ( 1 << axis ); j != i && visible[i] && visible[j] )
				drawList.AddLine( points[i], points[j], colour, 2 );
}

} // namespace

Vector3 EntityBrowser_originOnSurface( const View& view, float x, float y, const AABB& bounds ){
	const Vector2 device( x * 2 - 1, 1 - y * 2 );
	const Vector2 epsilon( 8.f / view.GetViewport()[0] * .5f, 8.f / view.GetViewport()[5] * .5f );
	Vector3 point, normal;
	if ( !Scene_surfaceAt( view, device, epsilon, point, normal ) ) {
		Scene_Intersect( view, device, epsilon, point );
		return vector3_snapped( point, GetSnapGridSize() );
	}
	const Vector3 away = view.getViewer() - point;
	if ( vector3_length( normal ) == 0 ) { // no face: stands on it, or hangs on it seen from below
		normal = away[2] >= 0 ? Vector3( 0, 0, 1 ) : Vector3( 0, 0, -1 );
		point[2] = float_snapped( point[2], .125f );
	}
	const std::size_t axis = vector3_max_abs_component_index( normal );
	// on the grid along the surface, then out until the box only touches it
	Vector3 origin = vector3_snapped( point, GetSnapGridSize() );
	const float reach = std::fabs( normal[0] ) * bounds.extents[0] + std::fabs( normal[1] ) * bounds.extents[1] + std::fabs( normal[2] ) * bounds.extents[2]
	                    - vector3_dot( normal, bounds.origin );
	const float distance = vector3_dot( normal, point ) + reach;
	origin[axis] = ( distance - normal[( axis + 1 ) % 3] * origin[( axis + 1 ) % 3] - normal[( axis + 2 ) % 3] * origin[( axis + 2 ) % 3] ) / normal[axis];
	return origin;
}

void EntityBrowser_dropTarget( const ImGuiViewWindow& window, ImDrawList& drawList ){
	if ( !ImGui::BeginDragDropTarget() )
		return;
	if ( const ImGuiPayload* payload = ImGui::AcceptDragDropPayload( c_payload, ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect ) ) {
		const EntityClass& eclass = **static_cast<const EntityClass* const*>( payload->Data );
		const ImVec2 mouse = ImGui::GetMousePos();
		const AABB bounds = boundsOf( eclass );
		const Vector3 origin = window.m_view.dropOrigin( ( mouse.x - window.m_screenX ) * window.m_scale, ( mouse.y - window.m_screenY ) * window.m_scale, bounds );
		drawList.PushClipRect( ImVec2( window.m_screenX, window.m_screenY ),
		                       ImVec2( window.m_screenX + window.m_width / window.m_scale, window.m_screenY + window.m_height / window.m_scale ), true );
		drawBox( drawList, window, AABB( bounds.origin + origin, bounds.extents ), ImGui::GetColorU32( ImGuiCol_DragDropTarget ) );
		drawList.AddText( ImVec2( mouse.x + 16, mouse.y + 4 ), ImGui::GetColorU32( ImGuiCol_Text ), eclass.name() );
		drawList.PopClipRect();
		if ( payload->IsDelivery() )
			create( eclass, origin );
	}
	ImGui::EndDragDropTarget();
}

void EntityBrowser_attachClasses(){
	GlobalEntityClassManager().attach( g_observer );
}

void EntityBrowser_detachClasses(){
	GlobalEntityClassManager().detach( g_observer );
}

void EntityBrowser_construct(){
	GlobalCommands_insert( "ToggleEntityBrowser", makeCallbackF( toggleShown ) );
	GlobalPreferenceSystem().registerPreference( "ImGuiEntityBrowserShown", BoolImportStringCaller( g_shown ), BoolExportStringCaller( g_shown ) );
	GlobalPreferenceSystem().registerPreference( "ImGuiEntityBrowserModels", BoolImportStringCaller( g_models ), BoolExportStringCaller( g_models ) );
}

void EntityBrowser_destroy(){
	g_pictures.clear();
}

void EntityBrowser_draw(){
	if ( !g_shown )
		return;
	ImGui::SetNextWindowSize( ImVec2( 420, 520 ), ImGuiCond_FirstUseEver );
	if ( ImGui::Begin( "Entity Browser", &g_shown ) ) {
		if ( ImGui::RadioButton( "Models", g_models ) )
			g_models = true;
		ImGui::SameLine();
		if ( ImGui::RadioButton( "Boxes", !g_models ) )
			g_models = false;
		ImGui::SetItemTooltip( "The boxes the views draw, in the same proportions" );
		ImGui::SameLine();
		ImGui::SetNextItemWidth( -FLT_MIN );
		ImGui::InputTextWithHint( "##filter", "Filter", g_filter, sizeof( g_filter ), ImGuiInputTextFlags_EscapeClearsAll );
		ImGui::BeginChild( "##entities" );
		for ( const Group& group : g_groups )
			drawGroup( group, ImGui::GetFontSize() * 6.5f );
		ImGui::EndChild();
	}
	ImGui::End();
}
