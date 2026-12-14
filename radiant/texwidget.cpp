/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */


// Qt texture browser window: directory tree, tags list, filter entry, menus and the GL widget; the browser
// itself is in texwindow.cpp.

#include "texwindow.h"
#include "texturebrowser.h"

#include "ifilesystem.h"
#include "ishaders.h"
#include "qerplugin.h"
#include "stream/stringstream.h"

#include "qtutil/cursor.h"
#include "qtutil/widget.h"
#include "qtutil/glwidget.h"
#include "qtutil/messagebox.h"
#include "qtutil/toolbar.h"
#include "qtutil/image.h"
#include "qtutil/mousepresses.h"
#include "qtutil/guisettings.h"
#include "viewinput_qt.h"
#include "qtmisc.h"
#include "groupdialog.h"
#include "mainframe.h"
#include "select.h"
#include "uidialogs.h"
#include "commands.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QApplication>
#include <QStyle>
#include <QTreeView>
#include <QHeaderView>
#include <QStandardItemModel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QItemDelegate>
#include <QMetaProperty>
#include <QScrollBar>
#include <QSplitter>
#include <QOpenGLWidget>
#include <QTabWidget>
#include <QClipboard>
#include <QToolBar>
#include <QMenu>

/// the Qt widgets of the texture browser
static struct
{
	QWidget* m_parent{};
	QOpenGLWidget* m_gl_widget{};
	QScrollBar* m_texture_scroll{};
	QTabWidget* m_tabs{};
	QTreeView* m_treeView{};
	QListWidget* m_tagsListWidget{};
	QMenu* m_tagsMenu{};
	QLineEdit* m_filter_entry{};
	QAction* m_filter_action{};
	DeferredAdjustment m_scrollAdjustment{ []( int value ){
		//globalOutputStream() << "vertical scroll\n";
		g_TexBro.setOriginY( -value );
	} };
}
g_texBroQt;

void TextureBrowser_updateScrollbar( int max, int value, int page ){
	if( QScrollBar* s = g_texBroQt.m_texture_scroll ){
		s->setMinimum( 0 );
		s->setMaximum( max );
		s->setValue( value );
		s->setPageStep( page );
		s->setSingleStep( 20 );
	}
}

void TextureBrowser_showScrollbar( bool show ){
	if( g_texBroQt.m_texture_scroll != nullptr )
		g_texBroQt.m_texture_scroll->setVisible( show );
}

bool TextureBrowser_tagsShown(){
	return g_texBroQt.m_tabs != nullptr && g_texBroQt.m_tabs->currentIndex() == 1;
}

QWidget* g_page_textures;

void TextureBrowser_toggleShow(){
	GroupDialog_showPage( g_page_textures );
}

void TextureBrowser_show(){
	if ( g_page_textures != nullptr )
		GroupDialog_showPage( g_page_textures );
}

void TextureBrowser_updateTitle(){
	GroupDialog_updatePageTitle( g_page_textures );
}



void TextureGroups_constructTreeModel( TextureGroups groups, QStandardItemModel* model ){
	auto *root = model->invisibleRootItem();

	TextureGroups::const_iterator i = groups.begin();
	while ( i != groups.end() )
	{
		const char* dirName = ( *i ).c_str();
		const char* firstUnderscore = strchr( dirName, '_' );
		StringRange dirRoot( dirName, ( firstUnderscore == 0 ) ? dirName : firstUnderscore + 1 );

		TextureGroups::const_iterator next = std::next( i );
		if ( firstUnderscore != 0
		  && next != groups.end()
		  && string_equal_start( ( *next ).c_str(), dirRoot ) ) {
			auto *subroot = new QStandardItem( CopiedString( StringRange( dirName, firstUnderscore ) ).c_str() );
			root->appendRow( subroot );

			// keep going...
			while ( i != groups.end() && string_equal_start( ( *i ).c_str(), dirRoot ) )
			{
				auto *item = new QStandardItem( ( *i ).c_str() );
				item->setData( ( *i ).c_str(), Qt::ItemDataRole::ToolTipRole );
				subroot->appendRow( item );
				++i;
			}
		}
		else
		{
			auto *item = new QStandardItem( dirName );
			item->setData( dirName, Qt::ItemDataRole::ToolTipRole );
			root->appendRow( item );
			++i;
		}
	}
}

void TextureGroups_constructTreeModel_childless( TextureGroups groups, QStandardItemModel* model ){
	auto *root = model->invisibleRootItem();

	TextureGroups::const_iterator i = groups.begin();
	while ( i != groups.end() )
	{
		const char* dirName = ( *i ).c_str();
		const char* pakName = strrchr( dirName, '/' );
		const char* pakNameEnd = strrchr( dirName, '.' );
		ASSERT_MESSAGE( pakName != 0 && pakNameEnd != 0 && pakNameEnd > pakName, "interesting wad path" );
		{
			auto *item = new QStandardItem( CopiedString( StringRange( pakName + 1, pakNameEnd ) ).c_str() );
			item->setData( dirName, Qt::ItemDataRole::ToolTipRole );
			root->appendRow( item );
			++i;
		}
	}
}

void TextureBrowser_constructTreeStore(){
	TextureGroups groups;
	TextureGroups_constructTreeView( groups );

	auto *model = new QStandardItemModel( g_texBroQt.m_treeView ); //. ? delete old or clear() & reuse

	// store display name in column #0 and load path in data( Qt::ItemDataRole::ToolTipRole )
	// tooltips are only wanted for TextureBrowser::wads, but well
	if( !TextureBrowser::wads )
		TextureGroups_constructTreeModel( groups, model );
	else
		TextureGroups_constructTreeModel_childless( groups, model );

	g_texBroQt.m_treeView->setModel( model );
}

void TreeView_onRowActivated( const QModelIndex& index ){
	auto dirName = index.data( Qt::ItemDataRole::ToolTipRole ).toByteArray();
	if( !dirName.isEmpty() ){ // empty = directory group root
		g_TexBro.m_searchedTags = false;

		if ( !TextureBrowser::wads ) {
			dirName.append( '/' );
		}

		ScopeDisableScreenUpdates disableScreenUpdates( dirName, "Loading Textures" );
		TextureBrowser_ShowDirectory( dirName.data() );
		g_TexBro.queueDraw();
		//deactivate, so SPACE and RETURN wont be broken for 2d
		g_texBroQt.m_treeView->clearFocus();
	}
}

class TexBro_QTreeView : public QTreeView
{
protected:
	bool event( QEvent *event ) override {
		if( event->type() == QEvent::ShortcutOverride ){
			event->accept();
			return true;
		}
		return QTreeView::event( event );
	}
};

void TextureBrowser_createTreeViewTree(){
	g_texBroQt.m_treeView = new TexBro_QTreeView;
	g_texBroQt.m_treeView->setHeaderHidden( true );
	g_texBroQt.m_treeView->setEditTriggers( QAbstractItemView::EditTrigger::NoEditTriggers );
	g_texBroQt.m_treeView->setUniformRowHeights( true ); // optimization
	g_texBroQt.m_treeView->setFocusPolicy( Qt::FocusPolicy::ClickFocus );
	g_texBroQt.m_treeView->setExpandsOnDoubleClick( false );
	g_texBroQt.m_treeView->header()->setStretchLastSection( false ); // non greedy column sizing; + QHeaderView::ResizeMode::ResizeToContents = no text elision 🤷‍♀️
	g_texBroQt.m_treeView->header()->setSectionResizeMode( QHeaderView::ResizeMode::ResizeToContents );

	QObject::connect( g_texBroQt.m_treeView, &QAbstractItemView::activated, TreeView_onRowActivated );

	TextureBrowser_constructTreeStore();
}

static QMenu* TextureBrowser_constructViewMenu(){
	auto *menu = new QMenu( "View" );

	menu->setTearOffEnabled( g_Layout_enableDetachableMenus.m_value );

	create_check_menu_item_with_mnemonic( menu, "Hide Unused", "ShowInUse" );
	create_menu_item_with_mnemonic( menu, "Show All", "ShowAllTextures" );
	menu->addSeparator();


	// we always want to show shaders but don't want a "Show Shaders" menu for doom3 and .wad file games
	if ( g_pGameDescription->mGameType == "doom3" || TextureBrowser::wads ) {
		g_TexBro.m_showShaders = true;
	}
	else
	{
		create_check_menu_item_with_mnemonic( menu, "Show Shaders", "ToggleShowShaders" );
		create_check_menu_item_with_mnemonic( menu, "Show Textures", "ToggleShowTextures" );
		menu->addSeparator();
	}

	if ( g_pGameDescription->mGameType != "doom3" && !TextureBrowser::wads ) {
		create_check_menu_item_with_mnemonic( menu, "ShaderList Only", "ToggleShowShaderlistOnly" );
	}
	if ( !TextureBrowser::wads ) {
		create_check_menu_item_with_mnemonic( menu, "Hide Image Missing", "FilterNotex" );
		menu->addSeparator();
	}

	create_check_menu_item_with_mnemonic( menu, "Fixed Size", "FixedSize" );
	create_check_menu_item_with_mnemonic( menu, "Transparency", "EnableAlpha" );

	menu->addSeparator();
	create_check_menu_item_with_mnemonic( menu, "Tags GUI", "TagsToggleGui" );

	return menu;
}


static QMenu* TextureBrowser_constructTagsMenu(){
	auto *menu = new QMenu( "Tags" );

	menu->setTearOffEnabled( g_Layout_enableDetachableMenus.m_value );

	create_menu_item_with_mnemonic( menu, "Add tag", "TagAdd" );
	create_menu_item_with_mnemonic( menu, "Rename tag", "TagRename" );
	create_menu_item_with_mnemonic( menu, "Delete tag", "TagDelete" );
	menu->addSeparator();
	create_menu_item_with_mnemonic( menu, "Copy tags from selected", "TagCopy" );
	create_menu_item_with_mnemonic( menu, "Paste tags to selected", "TagPaste" );
	menu->addSeparator();
	create_menu_item_with_mnemonic( menu, "Search tag", "TagSearch" );
	create_menu_item_with_mnemonic( menu, "Search Untagged", "TagSearchUntagged" );

	return menu;
}

void TextureBrowser_tagsEnableGui( bool enable ){
	if( enable )
		g_texBroQt.m_tabs->addTab( g_texBroQt.m_tagsListWidget, "Tags" );
	else
		g_texBroQt.m_tabs->removeTab( 1 );
}

class Tags_QListWidget : public QListWidget
{
	using QListWidget::QListWidget;
protected:
	bool event( QEvent *event ) override {
		if( event->type() == QEvent::ShortcutOverride ){
			event->accept();
			return true;
		}
		return QListWidget::event( event );
	}
	void contextMenuEvent( QContextMenuEvent *event ) override {
		g_texBroQt.m_tagsMenu->popup( event->globalPos() );
	}
};

void TextureBrowser_tagsSetCheckboxesForShader( const char *shader ){
	std::vector<CopiedString> assigned_tags;
	TagBuilder.GetShaderTags( shader, assigned_tags );

	const auto contains = [&assigned_tags]( const char *tag )->bool {
		for( auto it = assigned_tags.cbegin(); it != assigned_tags.cend(); ++it )
			if( string_equal( tag, it->c_str() ) ){
				assigned_tags.erase( it ); // assuming / hoping that tag names are unique, thus can run faster
				return true;
			}
		return false;
	};

	for( int i = 0; i < g_texBroQt.m_tagsListWidget->count(); ++i )
	{
		auto *item = g_texBroQt.m_tagsListWidget->item( i );
		item->setCheckState( contains( item->data( Qt::ItemDataRole::DisplayRole ).toByteArray() )? Qt::CheckState::Checked : Qt::CheckState::Unchecked );
	}
}

void TextureBrowser_tagAssignmentChanged( const QModelIndex &index ){
	const bool assigned = Qt::CheckState::Checked == static_cast<Qt::CheckState>( index.data( Qt::ItemDataRole::CheckStateRole ).toInt() );
	const auto tag = index.data( Qt::ItemDataRole::DisplayRole ).toByteArray();

	if( assigned ){
		if ( !TagBuilder.CheckShaderTag( g_TexBro.m_shader.c_str() ) ) {
			// create a custom shader/texture entry
			IShader* ishader = QERApp_Shader_ForName( g_TexBro.m_shader.c_str() );

			if ( ishader->IsDefault() ) {
				// it's a texture
				TagBuilder.AddShaderNode( g_TexBro.m_shader.c_str(), TextureType::CUSTOM, NodeShaderType::TEXTURE );
			}
			else {
				// it's a shader
				TagBuilder.AddShaderNode( g_TexBro.m_shader.c_str(), TextureType::CUSTOM, NodeShaderType::SHADER );
			}
			ishader->DecRef();
		}
		TagBuilder.AddShaderTag( g_TexBro.m_shader.c_str(), tag, NodeTagType::TAG );
	}
	else{
		TagBuilder.DeleteShaderTag( g_TexBro.m_shader.c_str(), tag );
	}
}

class Tags_QItemDelegate : public QItemDelegate
{
	using QItemDelegate::QItemDelegate;
protected:
	/* track user edit of tag name */
	void setModelData( QWidget *editor, QAbstractItemModel *model, const QModelIndex &index ) const override {
		const QByteArray propname = editor->metaObject()->userProperty().name();
		const auto newName = propname.isEmpty()? QByteArray() : editor->property( propname ).toByteArray();
		if ( newName.isEmpty() ){
			qt_MessageBox( g_texBroQt.m_parent, "New tag name is empty :0", ":o", EMessageBoxType::Error );
		}
		else if( const auto oldName = index.data( Qt::ItemDataRole::DisplayRole ).toByteArray(); oldName != newName ){ // is changed
			if( g_TexBro.m_all_tags.contains( newName.constData() ) ){	// found in existing names
				qt_MessageBox( g_texBroQt.m_parent, "New tag name is already taken :0", newName.constData(), EMessageBoxType::Error );
			}
			else{
				TagBuilder.RenameShaderTag( oldName, newName.constData() );

				g_TexBro.m_all_tags.erase( oldName.constData() );
				g_TexBro.m_all_tags.insert( newName.constData() );

				QItemDelegate::setModelData( editor, model, index ); // normal processing
			}
		}
	}
	bool editorEvent( QEvent *event, QAbstractItemModel *model, const QStyleOptionViewItem &option, const QModelIndex &index ) override {
		/* let's do some infamous juggling to track user induced CheckState change */
		if( event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::KeyPress ){
			if( const QVariant value = index.data( Qt::ItemDataRole::CheckStateRole ); value.isValid() ){
				const bool ret = QItemDelegate::editorEvent( event, model, option, index );
				if( ret && value != index.data( Qt::ItemDataRole::CheckStateRole ) ){
					TextureBrowser_tagAssignmentChanged( index );
				}
				return ret;
			}
		}
		return QItemDelegate::editorEvent( event, model, option, index );
	}
};

void TextureBrowser_searchTags(){
	const auto selected = g_texBroQt.m_tagsListWidget->selectedItems();

	if ( !selected.empty() ) {
		auto buffer = StringStream( "/root/*/*[tag='" );
		auto tags_searched = StringStream( "[TAGS] " );

		for ( auto it = selected.begin(); it != selected.end(); ++it )
		{
			const auto tag = ( *it )->text().toLatin1();
			buffer << tag.constData();
			tags_searched << tag.constData();
			if ( it + 1 != selected.end() ) {
				buffer << "' and tag='";
				tags_searched << ", ";
			}
		}

		buffer << "']";

		g_TexBro.m_found_shaders.clear(); // delete old list
		TagBuilder.TagSearch( buffer, g_TexBro.m_found_shaders );

		if ( !g_TexBro.m_found_shaders.empty() ) { // found something
			globalOutputStream() << "Found " << g_TexBro.m_found_shaders.size() << " textures and shaders with " << tags_searched << '\n';
			ScopeDisableScreenUpdates disableScreenUpdates( "Searching...", "Loading Textures" );

			for ( const CopiedString& shader : g_TexBro.m_found_shaders )
			{
				TexturePath_loadTexture( shader.c_str() );
			}
		}
		TextureBrowser_SetHideUnused( g_TexBro, false );
		g_TexBro.m_searchedTags = true;
		g_TextureBrowser_currentDirectory = tags_searched;

		g_TexBro.heightChanged();
		g_TexBro.m_originInvalid = true;
		TextureBrowser_updateTitle();

		//deactivate, so SPACE and RETURN wont be broken for 2d
		g_texBroQt.m_tagsListWidget->clearFocus();
	}
}

void TextureBrowser_addTag(){
	auto tag = StringStream<64>( "NewTag" );
	int index = 0;
	while( g_TexBro.m_all_tags.contains( tag.c_str() ) )
		tag( "NewTag", ++index );

	auto *item = new QListWidgetItem( tag.c_str() );
	item->setFlags( Qt::ItemIsSelectable | Qt::ItemIsEditable | Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemNeverHasChildren );
	item->setCheckState( Qt::CheckState::Unchecked ); // is needed to see checkbox
	g_texBroQt.m_tagsListWidget->addItem( item );

	g_TexBro.m_all_tags.insert( tag.c_str() );

	g_texBroQt.m_tagsListWidget->scrollToItem( item );
	g_texBroQt.m_tagsListWidget->editItem( item );
}

void TextureBrowser_renameTag(){
	const auto selected = g_texBroQt.m_tagsListWidget->selectedItems();

	if ( !selected.empty() ) {
		g_texBroQt.m_tagsListWidget->editItem( selected.front() );
	}
}

void TextureBrowser_deleteTag(){
	const auto selected = g_texBroQt.m_tagsListWidget->selectedItems();
	if ( !selected.empty() ) {
		if ( eIDYES == qt_MessageBox( g_texBroQt.m_parent, "Are you sure you want to delete the selected tags?", "Delete Tag", EMessageBoxType::Question ) ) {
			for( auto *item : selected ){
				auto tag = item->text().toLatin1();
				delete item;
				TagBuilder.DeleteTag( tag.constData() );
				g_TexBro.m_all_tags.erase( tag.constData() );
			}
		}
	}
}

void TextureBrowser_ContextMenu( TextureBrowser& texBro, qreal deviceScale ){
	// find click pos this way, because mouse release event occurs in the widget center due to freezepointer
	const QPoint cursorPos = QCursor::pos();
	const QPoint clickPos = g_texBroQt.m_gl_widget->mapFromGlobal( cursorPos ) * deviceScale;
	// get either clicked or active shader
	IShader* shader = Texture_At( texBro, clickPos.x(), clickPos.y() );
	if( shader != nullptr )
		shader->IncRef();
	else
		shader = QERApp_Shader_ForName( texBro.m_shader.c_str() );

	auto *menu = new QMenu( g_texBroQt.m_parent );
	menu->setAttribute( Qt::WA_DeleteOnClose );
	// copyable shader name
	menu->addAction( new_local_icon( "copy.png" ), shader->getName(), [&](){
		QApplication::clipboard()->setText( shader->getName() );
	} );

	menu->addSeparator();

	menu->addAction( "Open Shader", [&](){
		DoShaderView( shader->getShaderFileName(), shader->getName(), false );
	} )->setDisabled( shader->IsDefault() );

	menu->addAction( "Open Shader Externally", [&](){
		DoShaderView( shader->getShaderFileName(), shader->getName(), true );
	} )->setDisabled( shader->IsDefault() );

	menu->addAction( "Shader Info", [&](){
		DoShaderInfoDlg( shader->getName(), shader->getShaderFileName(), "Shader Info" );
	} )->setDisabled( shader->IsDefault() );

	menu->addSeparator();

	menu->addAction( "Select Textured Objects", [&](){
		Scene_BrushPatchSelectByShader( shader->getName() );
	} );
	menu->addAction( "Select Textured Surfaces", [&](){
		Select_FacesAndPatchesByShader( shader->getName() );
	} );

	menu->addSeparator();

	auto *subMenu = menu->addMenu( "-> Recent" );
	for( const auto& folder : texBro.m_recent_folders ){
		subMenu->addAction( folder.c_str(), [&texBro, folder = folder.c_str()](){
			ScopeDisableScreenUpdates disableScreenUpdates( folder, "Loading Textures" );
			TextureBrowser_ShowDirectory( folder );
			texBro.queueDraw();
		} );
	}
	subMenu->setDisabled( texBro.m_recent_folders.empty() ); // click empty submenu, then normal = qt warning

	menu->addAction( "-> Shader's Folder", [&](){
		TextureBrowser_ShowDirectoryOfShader( texBro, shader->getName() );
	} )->setDisabled( TextureBrowser::wads );
	// -> common/
	menu->addAction( QString( "-> " ) + TextureBrowser_getCommonShadersDir(), [&](){
		ScopeDisableScreenUpdates disableScreenUpdates( TextureBrowser_getCommonShadersDir(), "Loading Textures" );
		TextureBrowser_ShowDirectory( TextureBrowser_getCommonShadersDir() );
		texBro.queueDraw();
	} );

	menu->exec( cursorPos ); // ->popup() kills *&shader
	shader->DecRef();
}


class Filter_QLineEdit : public QLineEdit
{
protected:
	void enterEvent( QEvent *event ) override {
		setFocus();
	}
	void leaveEvent( QEvent *event ) override {
		clearFocus();
	}
	bool event( QEvent *event ) override {
		if( event->type() == QEvent::ShortcutOverride ){
			auto *keyEvent = static_cast<QKeyEvent*>( event );
			if( keyEvent->key() == Qt::Key_Escape ){
				clear();
				event->accept();
			}
		}
		return QLineEdit::event( event );
	}
};

void TextureBrowser_filterSetModeIcon( QAction *action ){
	action->setIcon( new_local_icon(
		g_TextureBrowser_filter_searchFromStart
		? "search_from_start.png"
		: "search.png" ) );
}


class TexWndGLWidget : public QOpenGLWidget, public ViewWindow
{
	TextureBrowser& m_texBro;
	qreal m_scale = 1;
	MousePresses m_mouse;
	FreezePointer m_freezePointer;
public:
	TexWndGLWidget( TextureBrowser& textureBrowser ) : QOpenGLWidget(), m_texBro( textureBrowser )
	{
	}

	// ViewWindow
	void queueDraw() override {
		update();
	}
	void setFocus() override {
		QWidget::setFocus();
	}
	void activate() override {
		if( !g_texBroQt.m_parent->isActiveWindow() ){
			g_texBroQt.m_parent->activateWindow();
			g_texBroQt.m_parent->raise();
		}
	}
	WindowVector centre() const override {
		const QPoint center = rect().center();
		return WindowVector( center.x(), center.y() ) * devicePixelRatioF();
	}
	void freezePointer( std::function<void( int, int, const ViewMouseEvent& )> motionDelta, std::function<void()> focusOut ) override {
		m_freezePointer.freeze_pointer( this,
			[motionDelta]( int x, int y, const QMouseEvent *event ){
				motionDelta( x, y, viewMouseEvent( *event, 1 ) );
			},
			focusOut );
	}
	void unfreezePointer( bool centerize ) override {
		m_freezePointer.unfreeze_pointer( centerize );
	}

	~TexWndGLWidget() override {
		glwidget_context_destroyed();
	}
protected:
	void initializeGL() override
	{
		glwidget_context_created( *this );
		// show definitely after gl init, otherwise crash
		TextureBrowser_ShowStartupShaders();
	}
	void resizeGL( int w, int h ) override
	{
		m_scale = devicePixelRatioF();
		m_texBro.m_width = float_to_integer( w * m_scale );
		m_texBro.m_height = float_to_integer( h * m_scale );
		m_texBro.heightChanged();
		m_texBro.m_originInvalid = true;
	}
	void paintGL() override
	{
		GlobalOpenGL_debugAssertNoErrors();
		m_texBro.draw();
		GlobalOpenGL_debugAssertNoErrors();
	}

	void mousePressEvent( QMouseEvent *event ) override {
		setFocus();
		const auto press = m_mouse.press( event );
		if( press == MousePresses::Left2x || press == MousePresses::Right2x ){
			mouseDoubleClick( press );
		}
		else if ( press == MousePresses::Right ) {
			TextureBrowser_Tracking_MouseDown( m_texBro );
		}
		else if ( press == MousePresses::Left || press == MousePresses::Middle ) {
			if ( !event->modifiers().testFlag( Qt::KeyboardModifier::ShiftModifier ) )
				SelectTexture( m_texBro, event->x() * m_scale, event->y() * m_scale, press == MousePresses::Middle );
		}
	}
	void mouseDoubleClick( MousePresses::Result press ){
		/* load directory, containing active shader + focus on it */
		if ( press == MousePresses::Left2x && !TextureBrowser::wads ) {
			TextureBrowser_ShowDirectoryOfShader( m_texBro, m_texBro.m_shader.c_str() );
		}
		else if ( press == MousePresses::Right2x ) {
		}
	}
	void mouseReleaseEvent( QMouseEvent *event ) override {
		const auto release = m_mouse.release( event );
		if ( release == MousePresses::Right ) {
			TextureBrowser_Tracking_MouseUp( m_texBro );
			if( m_texBro.m_move_amount < 16 )
				TextureBrowser_ContextMenu( m_texBro, m_scale );
		}
		else if ( release == MousePresses::Left && event->modifiers().testFlag( Qt::KeyboardModifier::ShiftModifier ) ) {
			TextureBrowser_ViewShader( m_texBro, event->modifiers().testFlag( Qt::KeyboardModifier::ControlModifier ), event->x() * m_scale, event->y() * m_scale );
		}
	}
	void wheelEvent( QWheelEvent *event ) override {
		setFocus();

		if( !g_texBroQt.m_parent->isActiveWindow() ){
			g_texBroQt.m_parent->activateWindow();
			g_texBroQt.m_parent->raise();
		}

		const int originy = m_texBro.getOriginY() + std::copysign( m_texBro.m_mouseWheelScrollIncrement, event->angleDelta().y() );
		m_texBro.setOriginY( originy );
	}
};


QWidget* TextureBrowser_constructWindow( QWidget* toplevel ){
	g_texBroQt.m_parent = toplevel;

	auto *splitter = new QSplitter;
	auto *containerWidgetLeft = new QWidget; // Adding a QLayout to a QSplitter is not supported, use proxy widget
	auto *containerWidgetRight = new QWidget; // Adding a QLayout to a QSplitter is not supported, use proxy widget
	splitter->addWidget( containerWidgetLeft );
	splitter->addWidget( containerWidgetRight );
	auto *vbox = new QVBoxLayout( containerWidgetLeft );
	auto *hbox = new QHBoxLayout( containerWidgetRight );

	hbox->setContentsMargins( 0, 0, 0, 0 );
	vbox->setContentsMargins( 0, 0, 0, 0 );
	hbox->setSpacing( 0 );
	vbox->setSpacing( 0 );


	{	// menu bar
		auto *toolbar = new QToolBar;
		vbox->addWidget( toolbar );
		const int iconSize = toolbar->style()->pixelMetric( QStyle::PixelMetric::PM_SmallIconSize );
		toolbar->setIconSize( QSize( iconSize, iconSize ) );

		QMenu* menu_view = TextureBrowser_constructViewMenu();

		//show detached menu over floating tex bro and main wnd...
		menu_view->setParent( toolbar, menu_view->windowFlags() ); //don't reset windowFlags

		//view menu button
		toolbar_append_button( toolbar, "View", "texbro_view.png", PointerCaller<QMenu, void(), +[]( QMenu *menu ){ menu->popup( QCursor::pos() ); }>( menu_view ) );

		toolbar_append_button( toolbar, "Find / Replace...", "texbro_find-replace.png", "FindReplaceTextures" );

		toolbar_append_button( toolbar, "Flush & Reload Shaders", "texbro_refresh.png", "RefreshShaders" );
	}
	{	// filter entry
		QLineEdit *entry = g_texBroQt.m_filter_entry = new Filter_QLineEdit;
		vbox->addWidget( entry );
		entry->setClearButtonEnabled( true );
		entry->setFocusPolicy( Qt::FocusPolicy::ClickFocus );

		QAction *action = g_texBroQt.m_filter_action = entry->addAction( QIcon(), QLineEdit::LeadingPosition );
		TextureBrowser_filterSetModeIcon( action );
		action->setToolTip( "toggle match mode ( start / any position )" );

		QObject::connect( entry, &QLineEdit::textChanged, []( const QString& text ){
			g_TexBro.m_filter_string = text.toLatin1().constData();
			g_TexBro.heightChanged();
			g_TexBro.m_originInvalid = true;
		} );
		QObject::connect( action, &QAction::triggered, GlobalToggles_find( "SearchFromStart" ).m_command.m_callback );
	}
	{	// Texture TreeView
		TextureBrowser_createTreeViewTree();
	}
	{	// gl_widget
		auto *glwidget = new TexWndGLWidget( g_TexBro );
		g_texBroQt.m_gl_widget = glwidget;
		TextureBrowser_attachWindow( glwidget );

		hbox->addWidget( g_texBroQt.m_gl_widget );
	}
	{	// gl_widget scrollbar
		auto *scroll = g_texBroQt.m_texture_scroll = new QScrollBar;
		hbox->addWidget( scroll );

		QObject::connect( scroll, &QAbstractSlider::valueChanged, []( int value ){
			g_texBroQt.m_scrollAdjustment.value_changed( value );
		} );

		scroll->setVisible( g_TexBro.m_showTextureScrollbar );
	}

	{ // tag stuff
		g_texBroQt.m_tagsListWidget = new Tags_QListWidget;
		g_texBroQt.m_tagsListWidget->setSortingEnabled( true );
		g_texBroQt.m_tagsListWidget->setSelectionMode( QAbstractItemView::SelectionMode::ExtendedSelection );
		g_texBroQt.m_tagsListWidget->setEditTriggers( QAbstractItemView::EditTrigger::SelectedClicked | QAbstractItemView::EditTrigger::EditKeyPressed );
		g_texBroQt.m_tagsListWidget->setUniformItemSizes( true ); // optimization
		g_texBroQt.m_tagsListWidget->setFocusPolicy( Qt::FocusPolicy::ClickFocus );

		g_texBroQt.m_tagsListWidget->setItemDelegate( new Tags_QItemDelegate( g_texBroQt.m_tagsListWidget ) );

		QObject::connect( g_texBroQt.m_tagsListWidget, &QListWidget::activated, TextureBrowser_searchTags );

		TagBuilder.GetAllTags( g_TexBro.m_all_tags );
		for ( const CopiedString& tag : g_TexBro.m_all_tags ){
			auto *item = new QListWidgetItem( tag.c_str() );
			item->setFlags( Qt::ItemIsSelectable | Qt::ItemIsEditable | Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemNeverHasChildren );
			item->setCheckState( Qt::CheckState::Unchecked ); // is needed to see checkbox
			g_texBroQt.m_tagsListWidget->addItem( item );
		}
	}
	{	// tag context menu
		g_texBroQt.m_tagsMenu = TextureBrowser_constructTagsMenu();

		//show detached menu over floating tex bro and main wnd...
		g_texBroQt.m_tagsMenu->setParent( g_texBroQt.m_tagsListWidget, g_texBroQt.m_tagsMenu->windowFlags() ); //don't reset windowFlags
	}

	{	// Texture/Tag notebook
		g_texBroQt.m_tabs = new QTabWidget;
		g_texBroQt.m_tabs->setFocusPolicy( Qt::FocusPolicy::ClickFocus );
		g_texBroQt.m_tabs->setDocumentMode( true );
		g_texBroQt.m_tabs->setTabBarAutoHide( true );
		g_texBroQt.m_tabs->addTab( g_texBroQt.m_treeView, "Textures" );
		static_cast<QObject*>( g_texBroQt.m_tagsListWidget )->setParent( g_texBroQt.m_tabs );
		TextureBrowser_tagsEnableGui( g_TexBro.m_tags );
		vbox->addWidget( g_texBroQt.m_tabs );

		QObject::connect( g_texBroQt.m_tabs, &QTabWidget::currentChanged, []( int index ){
			if( index == 1 )
				TextureBrowser_tagsSetCheckboxesForShader( g_TexBro.m_shader.c_str() );
		} );
	}

	splitter->setStretchFactor( 0, 0 ); // consistent treeview side sizing on resizes
	splitter->setStretchFactor( 1, 1 );
	g_guiSettings.addSplitter( splitter, "TextureBrowser/splitter", { 100, 800 } );
	return splitter;
}

void TextureBrowser_destroyWindow(){
	TextureBrowser_detachWindow();
}



void TextureBrowser_filterModeChanged(){
	TextureBrowser_filterSetModeIcon( g_texBroQt.m_filter_action );
}

void TextureBrowser_constructUI(){
	GlobalCommands_insert( "TagSearch", makeCallbackF( TextureBrowser_searchTags ) );
	GlobalCommands_insert( "TagAdd", makeCallbackF( TextureBrowser_addTag ) );
	GlobalCommands_insert( "TagRename", makeCallbackF( TextureBrowser_renameTag ) );
	GlobalCommands_insert( "TagDelete", makeCallbackF( TextureBrowser_deleteTag ) );
	GlobalCommands_insert( "ToggleTextures", makeCallbackF( TextureBrowser_toggleShow ), Shortcut( "T" ) );
}
