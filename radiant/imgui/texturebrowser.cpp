/*
   Texture browser window of the ImGui editor (Qt: texwidget.cpp). Left pane: View menu, refresh, filter,
   and the texture directory tree and the tags list as tabs; right: the textures (a view, texwindow.cpp)
   and their scroll bar.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "menutree.h"
#include "viewwindow.h"
#include "texturepictures.h"
#include "texturequickbar.h"

#include "texwindow.h"
#include "texturebrowser.h"
#include "texturelib.h"
#include "ishaders.h"
#include "igl.h"
#include "mainframe.h"
#include "select.h"
#include "uidialogs.h"
#include "commands.h"
#include "stream/stringstream.h"
#include "string/string.h"

#include "imgui.h"
#include "imgui_internal.h" // ScrollbarEx, ActivateItemByID

#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

// commands of the tags list, below
void TextureBrowser_searchTags();

namespace
{

ImGuiViewWindow g_texWindow( "Textures" );

/// a directory of the tree; a group root (the part of directory names before '_') has no path
struct DirectoryNode
{
	std::string label;
	CopiedString path;
	std::vector<DirectoryNode> children;
};
std::vector<DirectoryNode> g_directories;

struct
{
	int max = 0;
	int value = 0;
	int page = 1;
	bool shown = true;
} g_scroll;

bool g_tagsTab = false;                 ///< the tags list is the current tab
std::set<CopiedString> g_assignedTags;  ///< tags of the current shader (check boxes of the tags list)
std::set<CopiedString> g_selectedTags;
CopiedString g_renamedTag;              ///< tag being renamed in the list
char g_renameBuffer[256];
bool g_renameStarted = false;           ///< focus the rename field
char g_filter[256];

bool g_contextMenuRequested = false;
IShader* g_contextShader = nullptr;     ///< shader of the open context menu (referenced)

MenuTree g_viewMenu;
MenuTree g_tagsMenu;

void showDirectory( const char* directory ){
	ScopeDisableScreenUpdates disableScreenUpdates( directory, "Loading Textures" );
	TextureBrowser_ShowDirectory( directory );
	g_TexBro.queueDraw();
}

// ---- directory tree ------------------------------------------------------------------------------------

void constructDirectories(){
	TextureGroups groups;
	TextureGroups_constructTreeView( groups );
	g_directories.clear();

	if ( TextureBrowser::wads ) {
		// wad files: named without path and extension
		for ( const CopiedString& group : groups ) {
			const char* dirName = group.c_str();
			const char* pakName = strrchr( dirName, '/' );
			const char* pakNameEnd = strrchr( dirName, '.' );
			ASSERT_MESSAGE( pakName != 0 && pakNameEnd != 0 && pakNameEnd > pakName, "interesting wad path" );
			g_directories.push_back( { std::string( pakName + 1, pakNameEnd ), dirName, {} } );
		}
		return;
	}

	// directories sharing the part before the first '_' are grouped under it
	for ( auto i = groups.begin(); i != groups.end(); ) {
		const char* dirName = i->c_str();
		const char* firstUnderscore = strchr( dirName, '_' );
		const StringRange dirRoot( dirName, ( firstUnderscore == 0 ) ? dirName : firstUnderscore + 1 );
		const auto next = std::next( i );
		if ( firstUnderscore != 0 && next != groups.end() && string_equal_start( next->c_str(), dirRoot ) ) {
			DirectoryNode root{ std::string( dirName, firstUnderscore ), "", {} };
			// a directory with the group's name ("chat" and "chat_...") goes into the group (Qt: two equal entries)
			const auto same = std::ranges::find_if( g_directories, [&root]( const DirectoryNode& node ){ return node.children.empty() && node.label == root.label; } );
			if ( same != g_directories.end() ) {
				root.children.push_back( *same );
				g_directories.erase( same );
			}
			for ( ; i != groups.end() && string_equal_start( i->c_str(), dirRoot ); ++i )
				root.children.push_back( { i->c_str(), i->c_str(), {} } );
			g_directories.push_back( std::move( root ) );
		}
		else {
			g_directories.push_back( { dirName, dirName, {} } );
			++i;
		}
	}
}

void drawDirectory( const DirectoryNode& node ){
	if ( node.children.empty() ) {
		const auto directory = StringStream( node.path, TextureBrowser::wads ? "" : "/" );
		ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth;
		if ( !g_TexBro.m_searchedTags && string_equal( g_TextureBrowser_currentDirectory.c_str(), directory ) )
			flags |= ImGuiTreeNodeFlags_Selected;
		ImGui::TreeNodeEx( node.path.c_str(), flags, "%s", node.label.c_str() ); // wads of different folders can have the same name
		if ( ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen() ) {
			UI_postCall( [directory = CopiedString( directory )](){
				g_TexBro.m_searchedTags = false;
				showDirectory( directory.c_str() );
			} );
		}
		if ( TextureBrowser::wads && ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( "%s", node.path.c_str() );
	}
	else if ( ImGui::TreeNodeEx( node.label.c_str(), ImGuiTreeNodeFlags_SpanAvailWidth ) ) {
		for ( const DirectoryNode& child : node.children )
			drawDirectory( child );
		ImGui::TreePop();
	}
}

// ---- tags ----------------------------------------------------------------------------------------------

void updateAssignedTags( const char* shader ){
	std::vector<CopiedString> tags;
	TagBuilder.GetShaderTags( shader, tags );
	g_assignedTags = std::set<CopiedString>( tags.begin(), tags.end() );
}

void setTagAssigned( const CopiedString& tag, bool assigned ){
	const char* shader = g_TexBro.m_shader.c_str();
	if ( assigned ) {
		if ( !TagBuilder.CheckShaderTag( shader ) ) {
			// create a custom shader/texture entry
			IShader* ishader = QERApp_Shader_ForName( shader );
			TagBuilder.AddShaderNode( shader, TextureType::CUSTOM, ishader->IsDefault() ? NodeShaderType::TEXTURE : NodeShaderType::SHADER );
			ishader->DecRef();
		}
		TagBuilder.AddShaderTag( shader, tag.c_str(), NodeTagType::TAG );
	}
	else {
		TagBuilder.DeleteShaderTag( shader, tag.c_str() );
	}
	updateAssignedTags( shader );
}

void renameTag( const CopiedString& oldName, const CopiedString& newName ){
	if ( newName.empty() ) {
		ui_messageBox( "New tag name is empty :0", ":o", EMessageBoxType::Error );
	}
	else if ( oldName != newName ) {
		if ( g_TexBro.m_all_tags.contains( newName ) ) {
			ui_messageBox( "New tag name is already taken :0", newName.c_str(), EMessageBoxType::Error );
		}
		else {
			TagBuilder.RenameShaderTag( oldName.c_str(), newName );
			g_TexBro.m_all_tags.erase( oldName );
			g_TexBro.m_all_tags.insert( newName );
			if ( g_selectedTags.erase( oldName ) != 0 )
				g_selectedTags.insert( newName );
			updateAssignedTags( g_TexBro.m_shader.c_str() );
		}
	}
}

void startRename( const CopiedString& tag ){
	g_renamedTag = tag;
	strncpy( g_renameBuffer, tag.c_str(), sizeof( g_renameBuffer ) - 1 );
	g_renameBuffer[sizeof( g_renameBuffer ) - 1] = '\0';
	g_renameStarted = true;
}

void drawTags(){
	for ( const CopiedString& tag : g_TexBro.m_all_tags ) {
		ImGui::PushID( tag.c_str() );
		bool assigned = g_assignedTags.contains( tag );
		if ( ImGui::Checkbox( "##assigned", &assigned ) )
			UI_postCall( [tag, assigned](){ setTagAssigned( tag, assigned ); } );
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( "Tag of the selected texture" );
		ImGui::SameLine();
		if ( g_renamedTag == tag ) {
			if ( g_renameStarted ) {
				ImGui::SetKeyboardFocusHere();
				g_renameStarted = false;
			}
			ImGui::SetNextItemWidth( -FLT_MIN );
			const bool entered = ImGui::InputText( "##rename", g_renameBuffer, sizeof( g_renameBuffer ),
			                                       ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll );
			if ( entered || ImGui::IsItemDeactivated() ) {
				if ( !ImGui::IsKeyPressed( ImGuiKey_Escape ) ) // Escape cancels
					UI_postCall( [oldName = tag, newName = CopiedString( g_renameBuffer )](){ renameTag( oldName, newName ); } );
				g_renamedTag = "";
			}
		}
		else {
			const bool selected = g_selectedTags.contains( tag );
			if ( ImGui::Selectable( tag.c_str(), selected, ImGuiSelectableFlags_AllowDoubleClick ) ) {
				if ( ImGui::GetIO().KeyCtrl ) {
					if ( selected )
						g_selectedTags.erase( tag );
					else
						g_selectedTags.insert( tag );
				}
				else {
					g_selectedTags = { tag };
				}
				if ( ImGui::IsMouseDoubleClicked( ImGuiMouseButton_Left ) )
					UI_postCall( TextureBrowser_searchTags );
			}
			if ( ImGui::IsItemClicked( ImGuiMouseButton_Right ) && !selected )
				g_selectedTags = { tag };
		}
		ImGui::PopID();
	}
	if ( ImGui::BeginPopupContextWindow( "##tags menu" ) ) {
		g_tagsMenu.draw();
		ImGui::EndPopup();
	}
}

// ---- texture context menu ------------------------------------------------------------------------------

void drawContextMenu(){
	TextureBrowser& tb = g_TexBro;
	if ( g_contextMenuRequested ) {
		g_contextMenuRequested = false;
		// the clicked shader, else the selected one
		const ImVec2 mouse = ImGui::GetIO().MousePos;
		IShader* shader = Texture_At( tb, int( ( mouse.x - g_texWindow.m_screenX ) * g_texWindow.m_scale ),
		                                  int( ( mouse.y - g_texWindow.m_screenY ) * g_texWindow.m_scale ) );
		if ( shader != nullptr )
			shader->IncRef();
		else
			shader = QERApp_Shader_ForName( tb.m_shader.c_str() );
		if ( g_contextShader != nullptr )
			g_contextShader->DecRef();
		g_contextShader = shader;
		ImGui::OpenPopup( "##texture menu" );
	}
	if ( !ImGui::BeginPopup( "##texture menu" ) ) {
		if ( g_contextShader != nullptr ) {
			g_contextShader->DecRef();
			g_contextShader = nullptr;
		}
		return;
	}
	const CopiedString name = g_contextShader->getName();
	const CopiedString file = g_contextShader->getShaderFileName();
	const bool isDefault = g_contextShader->IsDefault();

	if ( ImGui::MenuItem( name.c_str() ) )
		ImGui::SetClipboardText( name.c_str() );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Copy the name" );
	if ( const bool favourite = TextureQuickBar_isFavourite( name.c_str() ); ImGui::MenuItem( "Favourite", nullptr, favourite ) )
		UI_postCall( [name, favourite](){ TextureQuickBar_setFavourite( name.c_str(), !favourite ); } );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Favourites are first in the bar over the textures" );
	ImGui::Separator();
	if ( ImGui::MenuItem( "Open Shader", nullptr, false, !isDefault ) )
		UI_postCall( [name, file](){ DoShaderView( file.c_str(), name.c_str(), false ); } );
	if ( ImGui::MenuItem( "Open Shader Externally", nullptr, false, !isDefault ) )
		UI_postCall( [name, file](){ DoShaderView( file.c_str(), name.c_str(), true ); } );
	if ( ImGui::MenuItem( "Shader Info", nullptr, false, !isDefault ) )
		UI_postCall( [name, file](){ DoShaderInfoDlg( name.c_str(), file.c_str(), "Shader Info" ); } );
	ImGui::Separator();
	if ( ImGui::MenuItem( "Select Textured Objects" ) )
		UI_postCall( [name](){ Scene_BrushPatchSelectByShader( name.c_str() ); } );
	if ( ImGui::MenuItem( "Select Textured Surfaces" ) )
		UI_postCall( [name](){ Select_FacesAndPatchesByShader( name.c_str() ); } );
	ImGui::Separator();
	if ( ImGui::BeginMenu( "-> Recent", !tb.m_recent_folders.empty() ) ) {
		for ( const CopiedString& folder : tb.m_recent_folders )
			if ( ImGui::MenuItem( folder.c_str() ) )
				UI_postCall( [folder](){ showDirectory( folder.c_str() ); } );
		ImGui::EndMenu();
	}
	if ( ImGui::MenuItem( "-> Shader's Folder", nullptr, false, !TextureBrowser::wads ) )
		UI_postCall( [name](){ TextureBrowser_ShowDirectoryOfShader( g_TexBro, name.c_str() ); } );
	if ( ImGui::MenuItem( StringStream( "-> ", TextureBrowser_getCommonShadersDir() ) ) )
		UI_postCall( [](){ showDirectory( TextureBrowser_getCommonShadersDir() ); } );
	ImGui::EndPopup();
}

// ---- left pane -----------------------------------------------------------------------------------------

void drawLeftPane(){
	if ( ImGui::Button( "View" ) )
		ImGui::OpenPopup( "##view menu" );
	if ( ImGui::BeginPopup( "##view menu" ) ) {
		g_viewMenu.draw();
		ImGui::Separator();
		TextureQuickBar_menuItem();
		ImGui::EndPopup();
	}
	ImGui::SameLine();
	if ( ImGui::Button( "Refresh" ) )
		MenuTree_runAfterFrame( GlobalCommands_find( "RefreshShaders" ).m_callback );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Flush & Reload Shaders" );
	ImGui::SameLine();
	if ( ImGui::Button( "Find" ) )
		MenuTree_runAfterFrame( GlobalCommands_find( "FindReplaceTextures" ).m_callback );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Find / Replace..." );

	// filter: the match mode button, then the entry
	if ( ImGui::Button( g_TextureBrowser_filter_searchFromStart ? "^" : "*" ) )
		MenuTree_runAfterFrame( GlobalToggles_find( "SearchFromStart" ).m_command.m_callback );
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( g_TextureBrowser_filter_searchFromStart ? "Matching names that start with the filter (click: anywhere)"
		                                                           : "Matching names containing the filter (click: at the start)" );
	ImGui::SameLine();
	ImGui::SetNextItemWidth( -FLT_MIN );
	// as Qt's: the entry takes the keyboard while the pointer is over it, and gives it back when it leaves
	static bool s_hoverActivated = false; // the cursor goes to the end (not all selected, as ImGui would)
	const auto toEnd = []( ImGuiInputTextCallbackData* data ){
		if ( std::exchange( s_hoverActivated, false ) )
			data->SelectionStart = data->SelectionEnd = data->CursorPos = data->BufTextLen;
		return 0;
	};
	if ( ImGui::InputTextWithHint( "##filter", "Filter", g_filter, sizeof( g_filter ), ImGuiInputTextFlags_EscapeClearsAll | ImGuiInputTextFlags_CallbackAlways, toEnd ) ) {
		g_TexBro.m_filter_string = g_filter;
		g_TexBro.heightChanged();
		g_TexBro.m_originInvalid = true;
		g_TexBro.queueDraw();
	}
	{
		const ImGuiID id = ImGui::GetItemID();
		const bool hovered = ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenBlockedByActiveItem );
		if ( hovered && ImGui::GetActiveID() == 0 && !ImGui::IsAnyMouseDown() && !ImGui::IsPopupOpen( "", ImGuiPopupFlags_AnyPopup ) ) {
			ImGui::ActivateItemByID( id );
			s_hoverActivated = true;
		}
		else if ( !hovered && ImGui::GetActiveID() == id && !ImGui::IsAnyMouseDown() ) {
			ImGui::ClearActiveID();
		}
	}

	if ( ImGui::BeginTabBar( "##tabs", ImGuiTabBarFlags_AutoSelectNewTabs ) ) {
		const bool tagsRequested = g_renameStarted; // a new or renamed tag shows the tags tab
		if ( ImGui::BeginTabItem( "Textures", nullptr, ImGuiTabItemFlags_NoReorder ) ) {
			g_tagsTab = false;
			ImGui::BeginChild( "##directories" );
			for ( const DirectoryNode& node : g_directories )
				drawDirectory( node );
			ImGui::EndChild();
			ImGui::EndTabItem();
		}
		if ( g_TexBro.m_tags
		  && ImGui::BeginTabItem( "Tags", nullptr, ImGuiTabItemFlags_NoReorder | ( tagsRequested ? ImGuiTabItemFlags_SetSelected : 0 ) ) ) {
			if ( !g_tagsTab ) {
				g_tagsTab = true;
				updateAssignedTags( g_TexBro.m_shader.c_str() );
			}
			ImGui::BeginChild( "##tags" );
			drawTags();
			ImGui::EndChild();
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}
}

// ---- view ----------------------------------------------------------------------------------------------

void drawTextures(){
	const ImVec2 avail = ImGui::GetContentRegionAvail();
	const float scrollWidth = g_scroll.shown ? ImGui::GetStyle().ScrollbarSize : 0;
	g_texWindow.drawView( std::max( avail.x - scrollWidth, 1.f ), std::max( avail.y, 1.f ) );
	// the texture under the pointer, at rest: its name, size and shader file (beyond Qt)
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) && !g_texWindow.m_frozen && !ImGui::IsAnyMouseDown() ) {
		const ImVec2 mouse = ImGui::GetIO().MousePos;
		if ( IShader* shader = Texture_At( g_TexBro, int( ( mouse.x - g_texWindow.m_screenX ) * g_texWindow.m_scale ),
		                                             int( ( mouse.y - g_texWindow.m_screenY ) * g_texWindow.m_scale ) ) ) {
			ImGui::BeginTooltip();
			ImGui::TextUnformatted( shader->getName() );
			if ( const qtexture_t* q = shader->getTexture() )
				ImGui::TextDisabled( "%zu x %zu", q->width, q->height );
			if ( !shader->IsDefault() )
				ImGui::TextDisabled( "shader: %s", shader->getShaderFileName() );
			if ( TextureQuickBar_isFavourite( shader->getName() ) )
				ImGui::TextDisabled( "favourite" );
			ImGui::EndTooltip();
		}
	}
	if ( g_scroll.shown ) {
		ImGui::SameLine( 0, 0 );
		const ImVec2 pos = ImGui::GetCursorScreenPos();
		const ImRect bb( pos, ImVec2( pos.x + scrollWidth, pos.y + avail.y ) );
		const ImGuiID id = ImGui::GetID( "##scroll" );
		ImGui::ItemSize( bb );
		if ( ImGui::ItemAdd( bb, id ) ) {
			ImS64 value = g_scroll.value;
			if ( ImGui::ScrollbarEx( bb, id, ImGuiAxis_Y, &value, std::max( g_scroll.page, 1 ), g_scroll.max + std::max( g_scroll.page, 1 ) ) )
				g_TexBro.setOriginY( -int( value ) );
		}
	}
}

} // namespace

// ---- UI hooks of the core ------------------------------------------------------------------------------

void TextureBrowser_updateScrollbar( int max, int value, int page ){
	g_scroll.max = std::max( max, 0 );
	g_scroll.value = value;
	g_scroll.page = page;
	UI_requestFrame();
}
void TextureBrowser_showScrollbar( bool show ){
	g_scroll.shown = show;
}
bool TextureBrowser_tagsShown(){
	return g_tagsTab;
}
void TextureBrowser_tagsSetCheckboxesForShader( const char *shader ){
	updateAssignedTags( shader );
}
void TextureBrowser_tagsEnableGui( bool enable ){
	// the tags tab follows g_TexBro.m_tags
	if ( !enable )
		g_tagsTab = false;
}
void TextureBrowser_constructTreeStore(){
	constructDirectories();
}
void TextureBrowser_updateTitle(){
	UI_requestFrame(); // the title is read every frame
}
void TextureBrowser_filterModeChanged(){
	UI_requestFrame();
}
void TextureBrowser_toggleShow(){
	g_texWindow.setFocus();
}
void TextureBrowser_show(){
	g_texWindow.setFocus();
}

void TextureBrowser_searchTags(){
	if ( g_selectedTags.empty() )
		return;
	auto buffer = StringStream( "/root/*/*[tag='" );
	auto tags_searched = StringStream( "[TAGS] " );
	for ( auto it = g_selectedTags.begin(); it != g_selectedTags.end(); ++it ) {
		if ( it != g_selectedTags.begin() ) {
			buffer << "' and tag='";
			tags_searched << ", ";
		}
		buffer << it->c_str();
		tags_searched << it->c_str();
	}
	buffer << "']";

	g_TexBro.m_found_shaders.clear(); // delete old list
	TagBuilder.TagSearch( buffer, g_TexBro.m_found_shaders );

	if ( !g_TexBro.m_found_shaders.empty() ) { // found something
		globalOutputStream() << "Found " << g_TexBro.m_found_shaders.size() << " textures and shaders with " << tags_searched << '\n';
		ScopeDisableScreenUpdates disableScreenUpdates( "Searching...", "Loading Textures" );
		for ( const CopiedString& shader : g_TexBro.m_found_shaders )
			TexturePath_loadTexture( shader.c_str() );
	}
	TextureBrowser_SetHideUnused( g_TexBro, false );
	g_TexBro.m_searchedTags = true;
	g_TextureBrowser_currentDirectory = tags_searched;

	g_TexBro.heightChanged();
	g_TexBro.m_originInvalid = true;
	g_TexBro.queueDraw();
}

void TextureBrowser_addTag(){
	auto tag = StringStream<64>( "NewTag" );
	int index = 0;
	while ( g_TexBro.m_all_tags.contains( tag.c_str() ) )
		tag( "NewTag", ++index );
	g_TexBro.m_all_tags.insert( tag.c_str() );
	g_selectedTags = { tag.c_str() };
	startRename( tag.c_str() );
	UI_requestFrame();
}

void TextureBrowser_renameTag(){
	if ( !g_selectedTags.empty() ) {
		startRename( *g_selectedTags.begin() );
		UI_requestFrame();
	}
}

void TextureBrowser_deleteTag(){
	if ( !g_selectedTags.empty()
	  && ui_messageBox( "Are you sure you want to delete the selected tags?", "Delete Tag", EMessageBoxType::Question ) == eIDYES ) {
		for ( const CopiedString& tag : std::exchange( g_selectedTags, {} ) ) {
			TagBuilder.DeleteTag( tag.c_str() );
			g_TexBro.m_all_tags.erase( tag );
		}
		updateAssignedTags( g_TexBro.m_shader.c_str() );
	}
}

void TextureBrowser_constructUI(){
	GlobalCommands_insert( "TagSearch", makeCallbackF( TextureBrowser_searchTags ) );
	GlobalCommands_insert( "TagAdd", makeCallbackF( TextureBrowser_addTag ) );
	GlobalCommands_insert( "TagRename", makeCallbackF( TextureBrowser_renameTag ) );
	GlobalCommands_insert( "TagDelete", makeCallbackF( TextureBrowser_deleteTag ) );
}

// ---- the window ----------------------------------------------------------------------------------------

void TextureWindow_construct(){
	ViewCallbacks& v = g_texWindow.m_view;
	v.sizeChanged = []( int w, int h ){
		g_TexBro.m_width = w;
		g_TexBro.m_height = h;
		g_TexBro.heightChanged();
		g_TexBro.m_originInvalid = true;
	};
	v.msaa = [](){ return 0; };
	v.hasDepth = false;
	v.drawScene = [](){ g_TexBro.draw(); };
	v.mousePress = []( const ViewMouseEvent& e ){
		if ( e.button == c_buttonRight )
			TextureBrowser_Tracking_MouseDown( g_TexBro );
		else if ( !e.modifier( c_modifierShift ) )
			SelectTexture( g_TexBro, e.x, e.y, e.button == c_buttonMiddle );
	};
	v.mouseRelease = []( const ViewMouseEvent& e ){
		if ( e.button == c_buttonRight ) {
			TextureBrowser_Tracking_MouseUp( g_TexBro );
			if ( g_TexBro.m_move_amount < 16 ) {
				g_contextMenuRequested = true; // opened in the next frame, at the restored pointer
				UI_requestFrame();
			}
		}
		else if ( e.button == c_buttonLeft && e.modifier( c_modifierShift ) ) {
			TextureBrowser_ViewShader( g_TexBro, e.modifier( c_modifierControl ), e.x, e.y );
		}
	};
	v.doubleClick = []( const ViewMouseEvent& e ){
		/* load directory, containing active shader + focus on it */
		if ( e.button == c_buttonLeft && !TextureBrowser::wads )
			TextureBrowser_ShowDirectoryOfShader( g_TexBro, g_TexBro.m_shader.c_str() );
	};
	v.wheel = []( const ViewWheelEvent& e ){
		g_TexBro.setOriginY( g_TexBro.getOriginY() + std::copysign( g_TexBro.m_mouseWheelScrollIncrement, e.angleDeltaY ) );
	};

	TextureBrowser_constructViewMenu( &g_viewMenu );
	g_viewMenu.connectShortcuts();
	TextureBrowser_constructTagsMenu( &g_tagsMenu );
	g_tagsMenu.connectShortcuts();
	constructDirectories();
	g_scroll.shown = g_TexBro.m_showTextureScrollbar;

	TextureBrowser_attachWindow( &g_texWindow ); // opens the tag file
	TagBuilder.GetAllTags( g_TexBro.m_all_tags );
	TexturePictures_construct();
	TextureQuickBar_construct();
}

void TextureWindow_destroy(){
	TexturePictures_destroy();
	if ( g_contextShader != nullptr ) {
		g_contextShader->DecRef();
		g_contextShader = nullptr;
	}
	TextureBrowser_detachWindow();
	g_texWindow.unfreezePointer( false );
	g_texWindow.m_fbo.release();
	g_texWindow.m_view = ViewCallbacks();
}

void TextureWindow_focusLost(){
	g_texWindow.focusLost();
}

namespace
{
bool g_maximized = false; ///< drawn over the whole work area (View > Maximize view)
bool g_hovered = false;   ///< the pointer is over the window

/// the left pane and the textures
void drawContents(){
	ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImGui::GetStyle().FramePadding );
	ImGui::BeginChild( "##left", ImVec2( 220, 0 ), ImGuiChildFlags_ResizeX | ImGuiChildFlags_AlwaysUseWindowPadding );
	ImGui::PopStyleVar();
	drawLeftPane();
	ImGui::EndChild();
	ImGui::SameLine( 0, 0 );
	ImGui::BeginChild( "##textures", ImVec2( 0, 0 ), ImGuiChildFlags_None,
	                   ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNavInputs );
	TextureQuickBar_draw();
	drawTextures();
	drawContextMenu();
	ImGui::EndChild();
}
} // namespace

void TextureWindow_draw(){
	static bool s_startupShaders = false;
	if ( !s_startupShaders && GlobalOpenGL().contextValid ) {
		s_startupShaders = true; // after the GL setup, as the Qt editor does in its widget's initializeGL()
		TextureBrowser_ShowStartupShaders();
	}
	TextureBrowser_exportTitle( makeCallbackF( +[]( const char* title ){ g_texWindow.m_title = title; } ) );
	TextureQuickBar_update();

	if ( !g_maximized )
		g_texWindow.applyFocusRequest();
	ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( 0, 0 ) );
	const bool visible = ImGui::Begin( StringStream( g_texWindow.m_title, "###", g_texWindow.m_name ), nullptr,
	                                   ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse );
	ImGui::PopStyleVar();
	if ( !g_maximized ) {
		g_texWindow.trackFocus();
		g_hovered = ImGui::IsWindowHovered( ImGuiHoveredFlags_RootAndChildWindows );
	}
	if ( visible ) {
		if ( g_maximized )
			ImGui::TextDisabled( " maximized" );
		else
			drawContents();
	}
	ImGui::End();

	if ( g_maximized ) { // over the docked windows, as the maximized views (mainwindow.cpp)
		g_texWindow.applyFocusRequest();
		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos( viewport->WorkPos );
		ImGui::SetNextWindowSize( viewport->WorkSize );
		ImGui::SetNextWindowViewport( viewport->ID );
		ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( 0, 0 ) );
		ImGui::PushStyleVar( ImGuiStyleVar_WindowBorderSize, 0 );
		ImGui::Begin( "###maximized Textures", nullptr,
		              ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings
		            | ImGuiWindowFlags_NoScrollWithMouse );
		ImGui::PopStyleVar( 2 );
		g_texWindow.trackFocus();
		g_hovered = ImGui::IsWindowHovered( ImGuiHoveredFlags_RootAndChildWindows );
		drawContents();
		ImGui::End();
	}
}

bool TextureWindow_hovered(){
	return g_hovered;
}

bool TextureWindow_maximized(){
	return g_maximized;
}

void TextureWindow_setMaximized( bool maximized ){
	g_maximized = maximized;
	g_texWindow.setFocus();
	UI_requestFrame();
}
