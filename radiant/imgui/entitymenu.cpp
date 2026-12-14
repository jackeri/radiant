/*
   The entity menu of the ImGui editor's views (Qt: xywidget.cpp): a right click in a 2D view (or the 3D
   view's entity menu command) opens the entity classes at the mouse. Classes sharing a "prefix_" with
   the next one go into a submenu, as in Qt. A click creates the entity; Cmd+click creates one and keeps
   the menu open; a right click gives the selected entities that class (Cmd held: the menu stays).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "xywindow.h"
#include "entity.h"
#include "ieclass.h"
#include "eclasslib.h"
#include "moduleobserver.h"
#include "string/string.h"

#include "imgui.h"

#include <vector>

namespace
{

struct MenuEntry
{
	CopiedString name;
	std::vector<CopiedString> children; ///< a submenu if not empty
};

std::vector<MenuEntry> g_menu;
bool g_built = false;
bool g_openRequested = false;

/// the menu as the Qt EntityClassMenuInserter builds it
class Inserter : public EntityClassVisitor
{
	CopiedString m_previous;
	int m_submenu = -1; ///< index of the open submenu in g_menu
public:
	~Inserter(){
		if ( !m_previous.empty() )
			addItem( m_previous.c_str(), "" );
	}
	void visit( EntityClass* e ) override {
		if ( !m_previous.empty() )
			addItem( m_previous.c_str(), e->name() );
		m_previous = e->name();
	}
	void addItem( const char* name, const char* next ){
		const char* underscore = strchr( name, '_' );
		if ( underscore != nullptr && underscore != name ) {
			const bool nextEqual = string_equal_n( name, next, ( underscore + 1 ) - name );
			const char* parent = m_submenu >= 0 ? g_menu[m_submenu].name.c_str() : "";
			if ( !string_empty( parent )
			  && string_length( parent ) == std::size_t( underscore - name )
			  && string_equal_n( name, parent, underscore - name ) ) { // a child of the open submenu
			}
			else if ( nextEqual ) {
				g_menu.push_back( { CopiedString( StringRange( name, underscore ) ), {} } );
				m_submenu = int( g_menu.size() ) - 1;
			}
			else {
				m_submenu = -1;
			}
		}
		else {
			m_submenu = -1;
		}
		if ( m_submenu >= 0 )
			g_menu[m_submenu].children.emplace_back( name );
		else
			g_menu.push_back( { name, {} } );
	}
};

void build(){
	g_menu.clear();
	{
		Inserter inserter;
		GlobalEntityClassManager().forEach( inserter );
	}
	g_built = true;
}

class EntityClassObserver : public ModuleObserver
{
	std::size_t m_unrealised = 1;
public:
	void realise() override {
		--m_unrealised;
	}
	void unrealise() override {
		if ( ++m_unrealised == 1 ) {
			g_menu.clear();
			g_built = false;
		}
	}
} g_observer;

void classItem( const CopiedString& name ){
	const bool keepOpen = ImGui::GetIO().KeyCtrl;
	ImGui::PushItemFlag( ImGuiItemFlags_AutoClosePopups, !keepOpen );
	if ( ImGui::MenuItem( name.c_str() ) )
		UI_postCall( [name](){ EntityMenu_create( name.c_str() ); } );
	ImGui::PopItemFlag();
	if ( ImGui::IsItemClicked( ImGuiMouseButton_Right ) ) { // convert the selected entities
		UI_postCall( [name](){ Scene_EntitySetClassname_Selected( name.c_str() ); } );
		if ( !keepOpen )
			ImGui::CloseCurrentPopup();
	}
}

} // namespace

void XYWindow_constructUI(){
	GlobalEntityClassManager().attach( g_observer );
}

void XYWindow_destroyUI(){
	GlobalEntityClassManager().detach( g_observer );
}

void XYWnd::OnContextMenu(){
	EntityMenu_opened();
	g_openRequested = true;
	UI_requestFrame();
}

void EntityMenu_draw(){
	if ( std::exchange( g_openRequested, false ) ) {
		if ( !g_built )
			build();
		ImGui::OpenPopup( "##entitymenu" );
	}
	if ( ImGui::BeginPopup( "##entitymenu" ) ) {
		for ( const MenuEntry& entry : g_menu ) {
			if ( entry.children.empty() ) {
				classItem( entry.name );
			}
			else if ( ImGui::BeginMenu( entry.name.c_str() ) ) {
				for ( const CopiedString& child : entry.children )
					classItem( child );
				ImGui::EndMenu();
			}
		}
		ImGui::EndPopup();
	}
}
