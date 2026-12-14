/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */


// Qt windows of the 2D views: the GL widget forwards input to the core view (xywindow.cpp); the entity
// menu of the views.

#include "xywindow.h"

#include "ientity.h"
#include "ieclass.h"
#include "igl.h"
#include "eclasslib.h"
#include "moduleobserver.h"
#include "string/string.h"
#include "map.h"
#include "mainframe.h"
#include "entity.h"
#include "windowobservers.h"
#include "viewinput_qt.h"
#include "toggleitem.h"
#include "commands.h"
#include "preferencesystem.h"
#include "stringio.h"
#include "qtutil/glwidget.h"
#include "qtutil/cursor.h"
#include "qtutil/fbo.h"
#include "qtutil/widget.h"

#include <QOpenGLWidget>
#include <QMenu>

class XYGLWidget : public QOpenGLWidget, public ViewWindow
{
	XYWnd& m_xywnd;
	FBO *m_fbo{};
	qreal m_scale = 1;
	FreezePointer m_freezePointer;
public:
	QWidget* m_parent{}; ///< own top level window of a floating view

	XYGLWidget( XYWnd& xywnd ) : QOpenGLWidget(), m_xywnd( xywnd ){
		setMouseTracking( true );
	}

	~XYGLWidget() override {
		delete m_fbo;
		glwidget_context_destroyed();
	}

	// ViewWindow
	void queueDraw() override {
		update();
	}
	void setFocus() override {
		QWidget::setFocus();
	}
	void activate() override {
		QWidget* window = m_parent != 0 ? m_parent : MainFrame_getWindow();
		if( !window->isActiveWindow() ){
			window->activateWindow();
			window->raise();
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
	void setTitle( const char* title ) override {
		if ( m_parent != 0 ) {
			m_parent->setWindowTitle( title );
		}
	}

protected:
	void initializeGL() override
	{
		glwidget_context_created( *this );
	}
	void resizeGL( int w, int h ) override
	{
		m_scale = devicePixelRatioF();
		XYWnd_onSizeChanged( m_xywnd, float_to_integer( w * m_scale ), float_to_integer( h * m_scale ) );

		delete m_fbo;
		m_fbo = new FBO( m_xywnd.Width(), m_xywnd.Height(), false, XYWnd_getMSAA() );
	}
	void paintGL() override
	{
		if( m_fbo->m_samples != XYWnd_getMSAA() ){
			delete m_fbo;
			m_fbo = new FBO( m_xywnd.Width(), m_xywnd.Height(), false, XYWnd_getMSAA() );
		}

		if ( Map_Valid( g_map ) && ScreenUpdates_Enabled() && m_fbo->bind() ) {
			XYWnd_drawScene( m_xywnd );
			m_fbo->blit();
			m_fbo->release();
			m_xywnd.overlayDraw();
			GlobalOpenGL_debugAssertNoErrors();
		}
	}

	void mousePressEvent( QMouseEvent *event ) override {
		XYWnd_onMousePress( m_xywnd, viewMouseEvent( *event, m_scale ) );
	}
	void mouseMoveEvent( QMouseEvent *event ) override {
		XYWnd_onMouseMotion( m_xywnd, viewMouseEvent( *event, m_scale ) );
	}
	void mouseReleaseEvent( QMouseEvent *event ) override {
		XYWnd_onMouseRelease( m_xywnd, viewMouseEvent( *event, m_scale ) );
	}
	void wheelEvent( QWheelEvent *event ) override {
		XYWnd_onWheel( m_xywnd, viewWheelEvent( *event, m_scale ) );
	}
	void focusInEvent( QFocusEvent *event ) override {
		XYWnd_onFocusIn( m_xywnd );
	}
};

XYWnd* NewXYWnd(){
	auto *xywnd = new XYWnd();
	auto *widget = new XYGLWidget( *xywnd );
	XYWnd_setWindow( *xywnd, widget );
	GlobalWindowObservers_connectWidget( widget );
	return xywnd;
}

QWidget* XYWnd_getWidget( XYWnd& xywnd ){
	return static_cast<XYGLWidget*>( XYWnd_getWindow( xywnd ) );
}

void XYWnd_setParent( XYWnd& xywnd, QWidget* parent ){
	static_cast<XYGLWidget*>( XYWnd_getWindow( xywnd ) )->m_parent = parent;
}


static QMenu* g_entityMenu = nullptr;

static void entitycreate_activated( const QAction *action ){
	EntityMenu_create( action->text().toLatin1().constData() );
}

class EntityMenu : public QMenu
{
	bool m_mouse_handled{};
	bool m_hide_menu;
public:
	EntityMenu( const char* name ) : QMenu( name ){
	}
protected:
	void mousePressEvent( QMouseEvent *event ) override {
		/* create entities, don't close menu */
		if( event->button() == Qt::MouseButton::LeftButton && event->modifiers() == Qt::KeyboardModifier::ControlModifier ){
			if( QAction *action = actionAt( event->pos() ) ){
				if( action->menu() == nullptr ){
					m_mouse_handled = true;
					m_hide_menu = false;
					entitycreate_activated( action );
					return;
				}
			}
		}
		/* convert entities */
		else if( event->button() == Qt::MouseButton::RightButton ){
			if( QAction *action = actionAt( event->pos() ) ){
				if( action->menu() == nullptr ){
					m_mouse_handled = true;
					m_hide_menu = ( event->modifiers() != Qt::KeyboardModifier::ControlModifier );
					Scene_EntitySetClassname_Selected( action->text().toLatin1().constData() );
					return;
				}
			}
		}
		m_mouse_handled = false;
		m_hide_menu = false;
		QMenu::mousePressEvent( event );
	}
	void mouseReleaseEvent( QMouseEvent *event ) override {
		if( m_mouse_handled ){
			m_mouse_handled = false; // reset, so releases w/o press and clicks on non functional items take standard path
			if( m_hide_menu ){
				g_entityMenu->hide();
			}
			return;
		}
		QMenu::mouseReleaseEvent( event );
	}
};

class EntityClassMenuInserter : public EntityClassVisitor
{
	typedef std::pair<QMenu*, CopiedString> MenuPair;
	typedef std::vector<MenuPair> MenuStack;
	MenuStack m_stack;
	CopiedString m_previous;
public:
	EntityClassMenuInserter( QMenu* menu ){
		m_stack.reserve( 2 );
		m_stack.push_back( MenuPair( menu, "" ) );
	}
	~EntityClassMenuInserter(){
		if ( !m_previous.empty() ) {
			addItem( m_previous.c_str(), "" );
		}
	}
	void visit( EntityClass* e ) override {
		ASSERT_MESSAGE( !string_empty( e->name() ), "entity-class has no name" );
		if ( !m_previous.empty() ) {
			addItem( m_previous.c_str(), e->name() );
		}
		m_previous = e->name();
	}
	void pushMenu( const CopiedString& name ){
		QMenu *submenu = new EntityMenu( name.c_str() );
		m_stack.back().first->addMenu( submenu );
		m_stack.push_back( MenuPair( submenu, name ) );
	}
	void popMenu(){
		m_stack.pop_back();
	}
	void addItem( const char* name, const char* next ){
		const char* underscore = strchr( name, '_' );

		if ( underscore != 0 && underscore != name ) {
			bool nextEqual = string_equal_n( name, next, ( underscore + 1 ) - name );
			const char* parent = m_stack.back().second.c_str();

			if ( !string_empty( parent )
			     && string_length( parent ) == std::size_t( underscore - name )
			     && string_equal_n( name, parent, underscore - name ) ) { // this is a child
			}
			else if ( nextEqual ) {
				if ( m_stack.size() == 2 ) {
					popMenu();
				}
				pushMenu( CopiedString( StringRange( name, underscore ) ) );
			}
			else if ( m_stack.size() == 2 ) {
				popMenu();
			}
		}
		else if ( m_stack.size() == 2 ) {
			popMenu();
		}

		m_stack.back().first->addAction( name );
	}
};

void XYWnd::OnContextMenu(){
	if ( g_entityMenu == 0 ) { // first time, load it up
		g_entityMenu = new EntityMenu( "" );
//		g_entityMenu->setTearOffEnabled( true ); // problematic mouse events override in torn off menu
		QObject::connect( g_entityMenu, &QMenu::triggered, entitycreate_activated ); //will receive submenu actions too

		EntityClassMenuInserter inserter( g_entityMenu );
		GlobalEntityClassManager().forEach( inserter );
	}

	EntityMenu_opened();
	g_entityMenu->popup( QCursor::pos() );
}

ToggleShown g_xy_top_shown( true );

void XY_Top_Shown_Construct( QWidget* parent ){
	g_xy_top_shown.connect( parent );
}

ToggleShown g_yz_side_shown( false );

void YZ_Side_Shown_Construct( QWidget* parent ){
	g_yz_side_shown.connect( parent );
}

ToggleShown g_xz_front_shown( false );

void XZ_Front_Shown_Construct( QWidget* parent ){
	g_xz_front_shown.connect( parent );
}


class EntityClassMenu : public ModuleObserver
{
	std::size_t m_unrealised;
public:
	EntityClassMenu() : m_unrealised( 1 ){
	}
	void realise() override {
		if ( --m_unrealised == 0 ) {
		}
	}
	void unrealise() override {
		if ( ++m_unrealised == 1 ) {
			delete std::exchange( g_entityMenu, nullptr );
		}
	}
};

EntityClassMenu g_EntityClassMenu;



void XYWindow_constructUI(){
	GlobalToggles_insert( "ToggleView", ToggleShown::ToggleCaller( g_xy_top_shown ), ToggleItem::AddCallbackCaller( g_xy_top_shown.m_item ) );
	GlobalToggles_insert( "ToggleSideView", ToggleShown::ToggleCaller( g_yz_side_shown ), ToggleItem::AddCallbackCaller( g_yz_side_shown.m_item ) );
	GlobalToggles_insert( "ToggleFrontView", ToggleShown::ToggleCaller( g_xz_front_shown ), ToggleItem::AddCallbackCaller( g_xz_front_shown.m_item ) );

	GlobalPreferenceSystem().registerPreference( "XYVIS", makeBoolStringImportCallback( ToggleShownImportBoolCaller( g_xy_top_shown ) ), makeBoolStringExportCallback( ToggleShownExportBoolCaller( g_xy_top_shown ) ) );
	GlobalPreferenceSystem().registerPreference( "XZVIS", makeBoolStringImportCallback( ToggleShownImportBoolCaller( g_xz_front_shown ) ), makeBoolStringExportCallback( ToggleShownExportBoolCaller( g_xz_front_shown ) ) );
	GlobalPreferenceSystem().registerPreference( "YZVIS", makeBoolStringImportCallback( ToggleShownImportBoolCaller( g_yz_side_shown ) ), makeBoolStringExportCallback( ToggleShownExportBoolCaller( g_yz_side_shown ) ) );

	GlobalEntityClassManager().attach( g_EntityClassMenu );
}

void XYWindow_destroyUI(){
	GlobalEntityClassManager().detach( g_EntityClassMenu );
}
