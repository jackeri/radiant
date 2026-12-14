/*
   Copyright (C) 2001-2006, William Joseph.
   All Rights Reserved.

   This file is part of GtkRadiant.

   GtkRadiant is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.

   GtkRadiant is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with GtkRadiant; if not, write to the Free Software
   Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 */


// Qt build menu and its editor ("Customize...").

#include "buildproject.h"
#include "qe3.h"
#include "uidialogs.h"
#include "mainframe.h"
#include "preferences.h"
#include "qtmisc.h"
#include "xml/xmlparser.h"
#include "xml/xmlwriter.h"
#include "stream/textfilestream.h"

#include <QDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QTreeWidget>
#include <QScrollBar>
#include <QHeaderView>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QLabel>
#include <QKeyEvent>


void Build_refreshMenu( QMenu* menu );

constexpr Qt::ItemFlags c_itemFlags = Qt::ItemIsSelectable | Qt::ItemIsEditable | Qt::ItemIsEnabled | Qt::ItemNeverHasChildren;
constexpr Qt::ItemFlags c_itemFlagsDraggable = c_itemFlags | Qt::ItemIsDragEnabled;

inline QTreeWidgetItem* new_item( const char *text ){
	auto *item = new QTreeWidgetItem;
	item->setText( 0, text );
	item->setFlags( c_itemFlagsDraggable );
	return item;
}

constexpr char LAST_ITER_STRING[] = "+";
inline void last_iter_append( QTreeWidget* tree ){
	QTreeWidgetItem *item = new_item( LAST_ITER_STRING );
	item->setFlags( c_itemFlags );
	tree->addTopLevelItem( item );
}


void BSPCommandList_Construct( QTreeWidget* tree, Project& project ){
	tree->clear();

	for ( const auto& [ name, commands ] : project )
	{
		tree->addTopLevelItem( new_item( name.c_str() ) );
	}

	last_iter_append( tree );
}

struct ProjectList
{
	Project& m_project;
	QTreeWidget* m_buildView;
	bool m_changed{};
	ProjectList( Project& project ) : m_project( project ){
	}
};

void project_cell_edited( QTreeWidgetItem *item, ProjectList& projectList ){
	Project& project = projectList.m_project;
	const auto new_text = item->text( 0 ).toLatin1();

	Project::iterator i = Project_find( project, item->treeWidget()->indexOfTopLevelItem( item ) );
	if ( i != project.end() ) { // edit
		projectList.m_changed = true;
		if ( new_text.isEmpty() ) { // empty = delete
			project.erase( i );
			delete item;
		}
		else
		{
			i->first = new_text.constData();
		}
	}
	else if ( !new_text.isEmpty() && !string_equal( new_text, LAST_ITER_STRING ) ) { // add new
		projectList.m_changed = true;
		project.push_back( Project::value_type( new_text.constData(), Build() ) );

		item->setFlags( c_itemFlagsDraggable ); // note: calls this function again with upper condition
		last_iter_append( projectList.m_buildView );
		//refresh command field
		item->treeWidget()->currentItemChanged( item, nullptr );
	}

	Build_refreshMenu( g_bsp_menu );
}


Build* g_current_build = 0;

void project_selection_changed( QTreeWidgetItem* buildItem, QTreeWidget* cmdTree ){
	Project& project = g_build_project;

	cmdTree->clear();

	if ( buildItem != nullptr ) {
		Project::iterator x = Project_find( project, buildItem->treeWidget()->indexOfTopLevelItem( buildItem ) );

		if ( x != project.end() ) {
			Build& build = ( *x ).second;
			g_current_build = &build;

			for ( const BuildCommand& cmd : build )
			{
				cmdTree->addTopLevelItem( new_item( cmd.c_str() ) );
			}
			last_iter_append( cmdTree );
		}
		else
		{
			g_current_build = 0;
		}
	}
	else
	{
		g_current_build = 0;
	}
}

void commands_cell_edited( QTreeWidgetItem *item ){
	if ( g_current_build == 0 ) {
		return;
	}
	Build& build = *g_current_build;
	const auto new_text = item->text( 0 ).toLatin1();

	Build::iterator i = Build_find( build, item->treeWidget()->indexOfTopLevelItem( item ) );
	if ( i != build.end() ) { // edit
		g_build_changed = true;
		if ( new_text.isEmpty() ) { // empty = delete
			build.erase( i );
			delete item;
		}
		else
		{
			i->setString( new_text );
		}
	}
	else if ( !new_text.isEmpty() && !string_equal( new_text, LAST_ITER_STRING ) ) { // add new
		g_build_changed = true;
		build.push_back( VariableString( new_text ) );

		item->setFlags( c_itemFlagsDraggable ); // note: calls this function again with upper condition
		last_iter_append( item->treeWidget() );
	}

	Build_refreshMenu( g_bsp_menu );
}

class QTreeWidget_drag : public QTreeWidget
{
public:
	QTreeWidget_drag(){
		setColumnCount( 1 );
		setUniformRowHeights( true ); // optimization
		setSizeAdjustPolicy( QAbstractScrollArea::SizeAdjustPolicy::AdjustToContents ); // scroll area will inherit column size
		header()->setStretchLastSection( false ); // non greedy column sizing
		header()->setSectionResizeMode( QHeaderView::ResizeMode::ResizeToContents ); // no text elision
		setHeaderHidden( true );
		setRootIsDecorated( false );
		setDragDropMode( QAbstractItemView::DragDropMode::InternalMove );
	}
protected:
	void mousePressEvent( QMouseEvent* event ) override {
		setDragDropMode( event->modifiers() == Qt::KeyboardModifier::ControlModifier
		                 ? QAbstractItemView::DragDropMode::DragDrop
		                 : QAbstractItemView::DragDropMode::InternalMove );

		event->setModifiers( Qt::KeyboardModifier::NoModifier ); // allows to start drag of selected item too

		QTreeWidget::mousePressEvent( event );
	}

	bool positionBelowLast( const QPoint& pos ) const {
		const QModelIndex index = indexAt( pos );
		return !index.isValid() || // root
		      ( index.row() + 1 == topLevelItemCount() && pos.y() > visualRect( index ).center().y() ); // last item
	}
	void dragMoveEvent( QDragMoveEvent* event ) override {
		if( positionBelowLast( event->pos() ) ){
			event->ignore();
			return;
		}
		QTreeWidget::dragMoveEvent( event );
	}
	bool m_drop = false;
	void dropEvent( QDropEvent* event ) override {
		if( positionBelowLast( event->pos() ) ){
			event->ignore();
			return;
		}
		ASSERT_MESSAGE( !m_drop, "dropEvent() without rowsInserted()" );
		m_drop = true;
		QTreeWidget::dropEvent( event );
	}
};

class QTreeWidget_project : public QTreeWidget_drag
{
	ProjectList& m_projectList;
	BuildPair m_buildpair_copied;
	Project::iterator m_buildpair_dragged;
public:
	QTreeWidget_project( ProjectList& projectList ) : m_projectList( projectList ){
	}
protected:
	void startDrag( Qt::DropActions supportedActions ) override {
		m_buildpair_dragged = Project_find( m_projectList.m_project, indexOfTopLevelItem( currentItem() ) );
		QTreeWidget::startDrag( supportedActions );
	}
	void rowsInserted( const QModelIndex& parent, int start, int end ) override {
		if( std::exchange( m_drop, false ) ){ // insertion source is drop
			auto& list = m_projectList.m_project;
			if( dragDropMode() == QAbstractItemView::DragDropMode::InternalMove ){
				// move to the end of list 1st, so that resulting 'start' index can be used correctly, when moving inside a list farther
				list.splice( list.cend(), list, m_buildpair_dragged );
				list.splice( std::next( list.cbegin(), start ), list, --list.cend() );
			} // note: copy drop emits itemChanged() signal after this function; here text is yet empty
			else if( dragDropMode() == QAbstractItemView::DragDropMode::DragDrop ){
				list.insert( std::next( list.cbegin(), start ), *m_buildpair_dragged );
				// fix item flags, copied item has Qt::ItemIsDropEnabled
				blockSignals( true ); // block itemChanged() with empty text
				topLevelItem( start )->setFlags( c_itemFlagsDraggable );
				blockSignals( false );
			}
			m_projectList.m_changed = true;
			Build_refreshMenu( g_bsp_menu );
		}

		QTreeWidget::rowsInserted( parent, start, end );
	}
	void keyPressEvent( QKeyEvent *event ) override {
		if( QTreeWidgetItem *item = currentItem() ){
			Project& project = m_projectList.m_project;
			Project::iterator x = Project_find( project, indexOfTopLevelItem( item ) );
			if ( event->matches( QKeySequence::StandardKey::Delete ) && x != project.end() ) {
				m_projectList.m_changed = true;
				project.erase( x );
				Build_refreshMenu( g_bsp_menu );

				const int id = indexOfTopLevelItem( item );
				delete item;
				currentItemChanged( topLevelItem( id ), nullptr ); //refresh command field
			}
			else if ( event->matches( QKeySequence::StandardKey::Copy ) && x != project.end() ) {
				m_buildpair_copied = ( *x );
			}
			else if ( event->matches( QKeySequence::StandardKey::Paste ) && !m_buildpair_copied.first.empty() ) {
				m_projectList.m_changed = true;
				project.insert( x, m_buildpair_copied );
				Build_refreshMenu( g_bsp_menu );

				insertTopLevelItem( indexOfTopLevelItem( item ), new_item( m_buildpair_copied.first.c_str() ) );
			}
		}

		QTreeWidget::keyPressEvent( event );
	}
};

class QTreeWidget_commands : public QTreeWidget_drag
{
	BuildCommand m_buildcommand_copied;
	Build::iterator m_buildcommand_dragged;
protected:
	void startDrag( Qt::DropActions supportedActions ) override {
		ASSERT_NOTNULL( g_current_build );
		m_buildcommand_dragged = Build_find( *g_current_build, indexOfTopLevelItem( currentItem() ) );
		QTreeWidget::startDrag( supportedActions );
	}
	void rowsInserted( const QModelIndex& parent, int start, int end ) override {
		setFixedHeight( sizeHintForRow( 0 ) * std::max( topLevelItemCount(), 4 ) // custom height management
			+ horizontalScrollBar()->sizeHint().height() + frameWidth() * 2 );

		if( std::exchange( m_drop, false ) ){ // insertion source is drop
			ASSERT_NOTNULL( g_current_build );
			Build& list = *g_current_build;
			if( dragDropMode() == QAbstractItemView::DragDropMode::InternalMove ){
				// move to the end of list 1st, so that resulting 'start' index can be used correctly, when moving inside a list farther
				list.splice( list.cend(), list, m_buildcommand_dragged );
				list.splice( std::next( list.cbegin(), start ), list, --list.cend() );
			} // note: copy drop emits itemChanged() signal after this function; here text is yet empty
			else if( dragDropMode() == QAbstractItemView::DragDropMode::DragDrop ){
				list.insert( std::next( list.cbegin(), start ), *m_buildcommand_dragged );
				// fix item flags, copied item has Qt::ItemIsDropEnabled
				blockSignals( true ); // block itemChanged() with empty text
				topLevelItem( start )->setFlags( c_itemFlagsDraggable );
				blockSignals( false );
			}
			g_build_changed = true;
		}

		QTreeWidget::rowsInserted( parent, start, end );
	}
	void keyPressEvent( QKeyEvent *event ) override {
		if( g_current_build != nullptr ) {
			Build& build = *g_current_build;
			if( QTreeWidgetItem *item = currentItem() ){
				Build::iterator x = Build_find( build, indexOfTopLevelItem( item ) );
				if ( event->matches( QKeySequence::StandardKey::Delete ) && x != build.end() ) {
					g_build_changed = true;
					build.erase( x );
					delete item;
				}
				else if ( event->matches( QKeySequence::StandardKey::Copy ) && x != build.end() ) {
					m_buildcommand_copied = ( *x );
				}
				else if ( event->matches( QKeySequence::StandardKey::Paste ) && !string_empty( m_buildcommand_copied.c_str() ) ) {
					g_build_changed = true;
					build.insert( x, m_buildcommand_copied );
					insertTopLevelItem( indexOfTopLevelItem( item ), new_item( m_buildcommand_copied.c_str() ) );
				}
			}
		}

		QTreeWidget::keyPressEvent( event );
	}
};

#include "qtutil/guisettings.h"
#include <QTableWidget>
#include <QStyledItemDelegate>
#include <QLineEdit>
#include <QApplication>
#include <QClipboard>
#include <QToolTip>
#include "stream/memstream.h"
#include "qtutil/image.h"

class CustomDelegate0 : public QStyledItemDelegate
{
public:
	void setModelData( QWidget *editor, QAbstractItemModel *model, const QModelIndex &index ) const override {
		if ( QLineEdit *lineEdit = qobject_cast<QLineEdit*>( editor  ) ) {
			const auto text = lineEdit->text().toLatin1();
			if( text != LAST_ITER_STRING && !g_build_tools.contains( text.constData() ) ){ // somethig new
				const auto oldtext = index.data().toString().toLatin1();
				if( oldtext == LAST_ITER_STRING ){   // new tool
					g_build_tools[ text.constData() ]; // insert
					g_tools_changed = true;
					model->setData( index, lineEdit->text(), Qt::ItemDataRole::DisplayRole );
					// add new last row
					model->insertRow( model->rowCount() );
					model->setData( model->index( model->rowCount() - 1, 0 ), LAST_ITER_STRING, Qt::ItemDataRole::DisplayRole );
				}
				else{ // new name
					auto tool = g_build_tools.extract( oldtext.constData() );
					tool.key() = text.constData();
					g_build_tools.insert( std::move( tool ) );
					g_tools_changed = true;
					model->setData( index, lineEdit->text(), Qt::ItemDataRole::DisplayRole );
				}
			}
		}
	}
};

// Custom delegate to handle different display and edit text
class CustomDelegate1 : public QStyledItemDelegate
{
public:
	QWidget* createEditor( QWidget *parent, const QStyleOptionViewItem& option, const QModelIndex& index ) const override {
		return index.siblingAtColumn( 0 ).data().toString() == LAST_ITER_STRING
		       ? nullptr // disable editing of special field
		       : QStyledItemDelegate::createEditor( parent, option, index );
	}
	// Set the editor's data (xml from Qt::UserRole)
	void setEditorData( QWidget *editor, const QModelIndex &index ) const override {
		if ( QLineEdit *lineEdit = qobject_cast<QLineEdit*>( editor ) ) {
			lineEdit->setText( index.data( Qt::ItemDataRole::UserRole ).toString() );
		}
	}
	// Save the edited data back to Qt::UserRole and update Qt::DisplayRole
	void setModelData( QWidget *editor, QAbstractItemModel *model, const QModelIndex &index ) const override {
		if ( QLineEdit *lineEdit = qobject_cast<QLineEdit*>( editor ) ) {
			model->setData( index, lineEdit->text(), Qt::ItemDataRole::UserRole );
			// Optionally update display text based on edit text
			const auto text = ( "<var name=\"DUMMY\">" + lineEdit->text() + "</var>" ).toLatin1();
			BufferInputStream projectLine( text, text.length() );
			XMLStreamParser parser( projectLine );
			Project project;
			Tools tools;
			ProjectXMLConstructor constructor( project, tools );
			XMLParser importer( constructor );

			parser.exportXML( importer );

			build_init_variables();
			const auto thisname = index.siblingAtColumn( 0 ).data().toString().toLatin1();
			for ( const auto& [ name, tool ] : g_build_tools )
			{
				if( string_equal( name.c_str(), thisname.constData() ) ) // preceding tools are usable inside current one
					break;
				build_set_variable( name.c_str(), tool.evaluate().c_str() );
			}

			Tool& newtool = tools.begin()->second;
			model->setData( index, newtool.evaluate().c_str(), Qt::ItemDataRole::DisplayRole );
			g_build_tools[ thisname.constData() ] = std::move( newtool );
			g_tools_changed = true;
			build_clear_variables();
		}
	}
};

EMessageBoxReturn BuildMenuDialog_construct( ProjectList& projectList ){
	static auto [dialog, rootLayout] = [](){
		auto *dialog = new QDialog( MainFrame_getWindow(), Qt::Dialog | Qt::WindowCloseButtonHint );
		dialog->setWindowTitle( "Build Menu" );
		g_guiSettings.addWindow( dialog, "BuildMenu/geometry", 700, 500 );
		auto *rootLayout = new QHBoxLayout( dialog );
		rootLayout->setContentsMargins( 0, 0, 0, 0 );
		return std::pair( dialog, rootLayout );
	}();

	auto *container = new QWidget; // use container widget to easily remove window content
	rootLayout->addWidget( container );

	{
		auto *grid = new QGridLayout( container );
		{
			auto *buttons = new QDialogButtonBox;
			buttons->setOrientation( Qt::Orientation::Vertical );
			// rejection via dialog means will return DialogCode::Rejected (0), eID* > 0
			QObject::connect( buttons->addButton( QDialogButtonBox::StandardButton::Ok ),
								&QAbstractButton::clicked, [dialog = dialog](){ dialog->done( eIDOK ); } );
			QObject::connect( buttons->addButton( QDialogButtonBox::StandardButton::Cancel ),
								&QAbstractButton::clicked, dialog, &QDialog::reject );
			QObject::connect( buttons->addButton( QDialogButtonBox::StandardButton::Reset ),
								&QAbstractButton::clicked, [dialog = dialog](){ dialog->done( eIDNO ); } );
			buttons->button( QDialogButtonBox::StandardButton::Reset )->setToolTip( "Reset to editor start state" );
			grid->addWidget( buttons, 0, 1 );
		}
		QTreeWidget* buildView = nullptr;
		{
			auto *frame = new QGroupBox( "Build menu" );
			grid->addWidget( frame, 0, 0 );
			grid->setRowStretch( 0, 1 );
			{
				auto *tree = projectList.m_buildView = buildView = new QTreeWidget_project( projectList );
				tree->setHorizontalScrollBarPolicy( Qt::ScrollBarPolicy::ScrollBarAlwaysOff );
				( new QHBoxLayout( frame ) )->addWidget( tree );

				QObject::connect( tree, &QTreeWidget::itemChanged, [&projectList]( QTreeWidgetItem *item, int column ){
					project_cell_edited( item, projectList );
				} );
			}
		}
		{
			auto *frame = new QGroupBox( "Commandline" );
			grid->addWidget( frame, 1, 0 );
			{
				auto *tree = new QTreeWidget_commands;
				tree->setVerticalScrollBarPolicy( Qt::ScrollBarPolicy::ScrollBarAlwaysOff );
				( new QHBoxLayout( frame ) )->addWidget( tree );

				QObject::connect( tree, &QTreeWidget::itemChanged, []( QTreeWidgetItem *item, int column ){
					commands_cell_edited( item );
				} );
				QObject::connect( buildView, &QTreeWidget::currentItemChanged, [tree]( QTreeWidgetItem *current, QTreeWidgetItem *previous ){
					project_selection_changed( current, tree );
				} );
			}
		}
		{
			auto *expander = new QGroupBox( "Build Variables" );
			expander->setFlat( true );
			expander->setCheckable( true );
			expander->setChecked( false );
			grid->addWidget( expander, 2, 0 );

			auto *containerWidget = new QWidget;
			( new QVBoxLayout( expander ) )->addWidget( containerWidget );
			containerWidget->hide();
			QObject::connect( expander, &QGroupBox::clicked, containerWidget, &QWidget::setVisible );
			auto *vbox = new QVBoxLayout( containerWidget );
			vbox->setContentsMargins( 0, 0, 0, 0 );

			build_init_variables();
			{ // immutable variables
				vbox->addWidget( new QLabel( "Constants:" ) );
				QIcon icon = new_local_icon( "copy.png" );
				auto *table = new QTableWidget( 0, 2 );
				vbox->addWidget( table );
				table->setEditTriggers( QAbstractItemView::EditTrigger::NoEditTriggers );
				table->setSelectionMode( QAbstractItemView::SelectionMode::SingleSelection );
				table->horizontalHeader()->setStretchLastSection( true );
				table->horizontalHeader()->setSectionResizeMode( 0, QHeaderView::ResizeMode::ResizeToContents );
				table->verticalHeader()->setSectionResizeMode( QHeaderView::ResizeMode::ResizeToContents );
				table->setSizeAdjustPolicy( QAbstractScrollArea::SizeAdjustPolicy::AdjustToContents );
				table->setVerticalScrollBarPolicy( Qt::ScrollBarPolicy::ScrollBarAlwaysOff );
				table->horizontalHeader()->hide();
				table->verticalHeader()->hide();

				QObject::connect( table, &QTableWidget::itemClicked, []( QTableWidgetItem *item ){
					if( item->column() == 0 ){
						QApplication::clipboard()->setText( item->text() );
						QTableWidget *table = item->tableWidget();
						QToolTip::showText( table->mapToGlobal( table->visualItemRect( item ).bottomLeft() ), "Copied to clipboard.", table, QRect(), 666 );
					}
				} );

				for( const auto& [ name, var ] : g_build_variables ){
					table->insertRow( table->rowCount() );
					table->setItem( table->rowCount() - 1, 0, new QTableWidgetItem( icon, '[' + QString( name.c_str() ) + ']' ) );
					table->setItem( table->rowCount() - 1, 1, new QTableWidgetItem( var.c_str() ) );
				}
			}
			build_init_tools();
			{ // mutable 'Tool' variables
				vbox->addWidget( new QLabel( "Editables:" ) );
				auto *table = new QTableWidget( 0, 2 );
				vbox->addWidget( table );
				table->horizontalHeader()->hide();
				// table->setHorizontalHeaderLabels( { "Name", "Variable" } );
				table->setSelectionMode( QAbstractItemView::SelectionMode::SingleSelection );
				table->horizontalHeader()->setStretchLastSection( true );
				table->setWordWrap( true );
				table->verticalHeader()->setSectionResizeMode( QHeaderView::ResizeMode::ResizeToContents );
				table->setItemDelegateForColumn( 0, new CustomDelegate0 );
				table->setItemDelegateForColumn( 1, new CustomDelegate1 );

				for ( auto& [ name, tool ] : g_build_tools ){
					table->insertRow( table->rowCount() );
					table->setItem( table->rowCount() - 1, 0, new QTableWidgetItem( name.c_str() ) );

					auto *item = new QTableWidgetItem( g_build_variables[ name ].c_str() );
					table->setItem( table->rowCount() - 1, 1, item );
					StringOutputStream stream( 256 ); // store xml representation
					{
						XMLStreamWriter writer( stream ); // destructor dumps to stream
						tool.exportXML( writer );
					}
					item->setData( Qt::ItemDataRole::UserRole, strchr( stream, '>' ) + 1 ); // skip xml header
				}
				table->insertRow( table->rowCount() );
				table->setItem( table->rowCount() - 1, 0, new QTableWidgetItem( LAST_ITER_STRING ) );
			}
			build_clear_variables();
		}
	}

	BSPCommandList_Construct( projectList.m_buildView, g_build_project );

	const auto ret = static_cast<EMessageBoxReturn>( dialog->exec() );
	delete container;
	return ret;
}

void LoadBuildMenu();

void DoBuildMenu(){
	ProjectList projectList( g_build_project );
	Project bakProj = g_build_project;
	const size_t bakLastIdx = Project_find( g_build_project, g_lastExecutedBuild );
	Tools bakTools( g_build_tools );

	const EMessageBoxReturn ret = BuildMenuDialog_construct( projectList );

	if ( ret == eIDCANCEL || ret == 0 ) {
		if ( projectList.m_changed || g_build_changed || g_tools_changed ){
			g_build_project.swap( bakProj );
			g_lastExecutedBuild = std::next( g_build_project.cbegin(), bakLastIdx );
			g_build_tools.swap( bakTools );
			Build_refreshMenu( g_bsp_menu );
		}
	}
	else if( ret == eIDNO ){//RESET
		build_commands_clear();
		LoadBuildMenu();

		Build_refreshMenu( g_bsp_menu );
	}
	else if ( projectList.m_changed || g_tools_changed ) {
		g_build_changed = true;
	}
}



#include "qtutil/menu.h"
#include "mainframe.h"
#include "preferences.h"

class BuildMenuItem
{
	/* using build index to pass build reference: it is okay for now, as we rebuild g_BuildMenuItems entirely on any modification
	   using build name before was faulty design, as builds may have equal names */
	const size_t m_buildIdx;
public:
	QAction* m_item{};
	BuildMenuItem( size_t buildIdx ) : m_buildIdx( buildIdx ){
	}
	void run() const {
		RunBSP( m_buildIdx );
	}
	typedef ConstMemberCaller<BuildMenuItem, void(), &BuildMenuItem::run> RunCaller;
};

typedef std::list<BuildMenuItem> BuildMenuItems;
BuildMenuItems g_BuildMenuItems;


QMenu* g_bsp_menu;

void Build_constructMenu( QMenu* menu ){
	size_t buildIdx{};
	for ( const auto& [ name, commands ] : g_build_project )
	{
		g_BuildMenuItems.push_back( BuildMenuItem( buildIdx++ ) );
		if ( is_separator( name, commands ) ) {
			g_BuildMenuItems.back().m_item = menu->addSeparator();
		}
		else
		{
			g_BuildMenuItems.back().m_item = create_menu_item_with_mnemonic( menu, name.c_str(), BuildMenuItem::RunCaller( g_BuildMenuItems.back() ) );
			{
				QString str;
				for( const BuildCommand& cmd : commands ){
					str += cmd.c_str();
					str += '\n';
				}
				str.truncate( str.size() - 1 );
				g_BuildMenuItems.back().m_item->setToolTip( str );
			}
		}
	}
}


void Build_refreshMenu( QMenu* menu ){
	for ( const BuildMenuItem& item : g_BuildMenuItems )
	{
		menu->removeAction( item.m_item );
	}

	g_BuildMenuItems.clear();

	Build_constructMenu( menu );
}


