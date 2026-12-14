/*
   Copyright (C) 1999-2006 Id Software, Inc. and contributors.
   For a list of contributors, see the accompanying CONTRIBUTORS file.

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


// Qt model browser window: folder tree and the GL widget; the browser itself is in modelwindow.cpp.

#include "modelwindow.h"

#include <deque>

#include "igl.h"
#include "qtutil/glwidget.h"
#include "qtutil/toolbar.h"
#include "qtutil/cursor.h"
#include "qtutil/fbo.h"
#include "qtutil/mousepresses.h"
#include "qtutil/guisettings.h"
#include "qtutil/widget.h"
#include "viewinput_qt.h"
#include "mainframe.h"

#include <QWidget>
#include <QToolBar>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSplitter>
#include <QTreeView>
#include <QHeaderView>
#include <QStandardItemModel>
#include <QScrollBar>
#include <QOpenGLWidget>
#include <QStyle>

/// the Qt widgets of the model browser
static struct
{
	QWidget* m_parent{};
	QScrollBar* m_gl_scroll{};
	QTreeView* m_treeView{};
	DeferredAdjustment m_scrollAdjustment{ ModelBrowser_setScroll };
}
g_modBroQt;

void ModelBrowser_updateScrollbar( int max, int value, int page ){
	if( QScrollBar* s = g_modBroQt.m_gl_scroll ){
		s->setMinimum( 0 );
		s->setMaximum( max );
		s->setValue( value );
		s->setPageStep( page );
		s->setSingleStep( 20 );
	}
}

class ModelBrowserGLWidget : public QOpenGLWidget, public ViewWindow
{
	FBO *m_fbo{};
	qreal m_scale = 1;
	MousePresses m_mouse;
	FreezePointer m_freezePointer;
public:
	ModelBrowserGLWidget() : QOpenGLWidget()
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
		activateParent();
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

	~ModelBrowserGLWidget() override {
		delete m_fbo;
		glwidget_context_destroyed();
	}
protected:
	void initializeGL() override
	{
		glwidget_context_created( *this );
	}
	void resizeGL( int w, int h ) override
	{
		m_scale = devicePixelRatioF();
		const int width = float_to_integer( w * m_scale );
		const int height = float_to_integer( h * m_scale );
		ModelBrowser_onSizeChanged( width, height );

		delete m_fbo;
		m_fbo = new FBO( width, height, true, ModelBrowser_getMSAA() );
	}
	void paintGL() override
	{
		if( ScreenUpdates_Enabled() && m_fbo->bind() ){
			GlobalOpenGL_debugAssertNoErrors();
			ModelBrowser_render();
			GlobalOpenGL_debugAssertNoErrors();
			m_fbo->blit();
			m_fbo->release();
		}
	}

	void mousePressEvent( QMouseEvent *event ) override {
		setFocus();
		const auto press = m_mouse.press( event );
		if( press == MousePresses::Left2x ){
			ModelBrowser_insertModel();
		}
		else if ( press == MousePresses::Left || press == MousePresses::Right ) {
			ModelBrowser_onTrackingPress( press == MousePresses::Left, event->x() * m_scale, event->y() * m_scale );
		}
	}
	void mouseReleaseEvent( QMouseEvent *event ) override {
		const auto release = m_mouse.release( event );
		if ( release == MousePresses::Left || release == MousePresses::Right ) {
			ModelBrowser_onTrackingRelease( release == MousePresses::Left );
		}
	}
	void wheelEvent( QWheelEvent *event ) override {
		setFocus();
		activateParent();
		ModelBrowser_onWheel( event->angleDelta().y() );
	}
private:
	void activateParent(){
		if( !g_modBroQt.m_parent->isActiveWindow() ){
			g_modBroQt.m_parent->activateWindow();
			g_modBroQt.m_parent->raise();
		}
	}
};


static void TreeView_onRowActivated( const QModelIndex& index ){
	std::vector<CopiedString> folders;
	{
		std::deque<QModelIndex> iters;
		iters.push_front( index );
		while( iters.front().parent().isValid() )
			iters.push_front( iters.front().parent() );
		for( const QModelIndex& i : iters )
			folders.emplace_back( i.data( Qt::ItemDataRole::DisplayRole ).toByteArray().constData() );
	}

	ModelBrowser_showFolder( folders );

	//deactivate, so SPACE and RETURN wont be broken for 2d
	g_modBroQt.m_treeView->clearFocus();
}

void ModelBrowser_constructTreeModel( const ModelFS& modelFS, QStandardItemModel* model, QStandardItem* parent ){
	auto *item = new QStandardItem( modelFS.m_folderName.c_str() );
	parent->appendRow( item );
	for( const ModelFS& m : modelFS.m_folders )
		ModelBrowser_constructTreeModel( m, model, item ); //recursion
}

void ModelBrowser_treeChanged( const ModelFS& root ){
	if( g_modBroQt.m_treeView == nullptr )
		return;

	auto *model = new QStandardItemModel( g_modBroQt.m_treeView ); //. ? delete old or clear() & reuse

	{
		if( !root.m_files.empty() ){ // models in the root: add blank item for access
			model->invisibleRootItem()->appendRow( new QStandardItem( "" ) );
		}

		for( const ModelFS& m : root.m_folders )
			ModelBrowser_constructTreeModel( m, model, model->invisibleRootItem() );
	}

	g_modBroQt.m_treeView->setModel( model );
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

QWidget* ModelBrowser_constructWindow( QWidget* toplevel ){
	g_modBroQt.m_parent = toplevel;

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

		toolbar_append_button( toolbar, "Reload Model Folders Tree View", "refresh_modelstree.png", FreeCaller<void(), ModelBrowser_constructTree>() );
	}
	{	// TreeView
		g_modBroQt.m_treeView = new TexBro_QTreeView;
		g_modBroQt.m_treeView->setHeaderHidden( true );
		g_modBroQt.m_treeView->setEditTriggers( QAbstractItemView::EditTrigger::NoEditTriggers );
		g_modBroQt.m_treeView->setUniformRowHeights( true ); // optimization
		g_modBroQt.m_treeView->setFocusPolicy( Qt::FocusPolicy::ClickFocus );
		g_modBroQt.m_treeView->setExpandsOnDoubleClick( false );
		g_modBroQt.m_treeView->header()->setStretchLastSection( false ); // non greedy column sizing; + QHeaderView::ResizeMode::ResizeToContents = no text elision 🤷‍♀️
		g_modBroQt.m_treeView->header()->setSectionResizeMode( QHeaderView::ResizeMode::ResizeToContents );


		QObject::connect( g_modBroQt.m_treeView, &QAbstractItemView::activated, TreeView_onRowActivated );

		ModelBrowser_constructTree();

		vbox->addWidget( g_modBroQt.m_treeView );
	}
	{	// gl_widget
		auto *glwidget = new ModelBrowserGLWidget;
		ModelBrowser_setWindow( glwidget );
		hbox->addWidget( glwidget );
	}
	{	// gl_widget scrollbar
		auto *scroll = g_modBroQt.m_gl_scroll = new QScrollBar;
		hbox->addWidget( scroll );

		QObject::connect( scroll, &QAbstractSlider::valueChanged, []( int value ){
			g_modBroQt.m_scrollAdjustment.value_changed( value );
		} );
	}

	splitter->setStretchFactor( 0, 0 ); // consistent treeview side sizing on resizes
	splitter->setStretchFactor( 1, 1 );
	g_guiSettings.addSplitter( splitter, "ModelBrowser/splitter", { 100, 500 } );
	return splitter;
}

void ModelBrowser_destroyWindow(){
	ModelBrowser_setWindow( nullptr );
}


