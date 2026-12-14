/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */


// Qt window of the camera view: the GL widget forwards input to the core view (camwindow.cpp).

#include "camwindow.h"

#include "igl.h"
#include "map.h"
#include "mainframe.h"
#include "windowobservers.h"
#include "viewinput_qt.h"
#include "toggleitem.h"
#include "commands.h"
#include "qtutil/glwidget.h"
#include "qtutil/cursor.h"
#include "qtutil/fbo.h"
#include "qtutil/widget.h"
#include "qtmisc.h"

#include <QOpenGLWidget>

class CamGLWidget : public QOpenGLWidget, public ViewWindow
{
	CamWnd& m_camwnd;
	FBO *m_fbo{};
	qreal m_scale = 1;
	FreezePointer m_freezePointer;
public:
	QWidget* m_parent{}; ///< top level window of the view

	CamGLWidget( CamWnd& camwnd ) : QOpenGLWidget(), m_camwnd( camwnd ) {
		setMouseTracking( true );
	}

	~CamGLWidget() override {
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
		if( !m_parent->isActiveWindow() ){
			m_parent->activateWindow();
			m_parent->raise();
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

protected:
	void initializeGL() override
	{
		glwidget_context_created( *this );
	}
	void resizeGL( int w, int h ) override
	{
		m_scale = devicePixelRatioF();
		CamWnd_onSizeChanged( m_camwnd, float_to_integer( w * m_scale ), float_to_integer( h * m_scale ) );

		delete m_fbo;
		m_fbo = new FBO( CamWnd_getWidth( m_camwnd ), CamWnd_getHeight( m_camwnd ), true, CamWnd_getMSAA() );
	}
	void paintGL() override
	{
		if( m_fbo->m_samples != CamWnd_getMSAA() ){
			delete m_fbo;
			m_fbo = new FBO( CamWnd_getWidth( m_camwnd ), CamWnd_getHeight( m_camwnd ), true, CamWnd_getMSAA() );
		}

		if ( Map_Valid( g_map ) && ScreenUpdates_Enabled() && m_fbo->bind() ) {
			CamWnd_drawScene( m_camwnd );
			m_fbo->blit();
			m_fbo->release();
			CamWnd_drawOverlay( m_camwnd );
			GlobalOpenGL_debugAssertNoErrors();
		}
	}

	void mousePressEvent( QMouseEvent *event ) override {
		CamWnd_onMousePress( m_camwnd, viewMouseEvent( *event, m_scale ) );
	}
	void mouseMoveEvent( QMouseEvent *event ) override {
		CamWnd_onMouseMotion( m_camwnd, viewMouseEvent( *event, m_scale ) );
	}
	void mouseReleaseEvent( QMouseEvent *event ) override {
		CamWnd_onMouseRelease( m_camwnd, viewMouseEvent( *event, m_scale ) );
	}
	void wheelEvent( QWheelEvent *event ) override {
		CamWnd_onWheel( m_camwnd, viewWheelEvent( *event, m_scale ) );
	}
};

CamWnd* NewCamWnd(){
	CamWnd* camwnd = CamWnd_new();
	auto *widget = new CamGLWidget( *camwnd );
	CamWnd_setWindow( *camwnd, widget );
	GlobalWindowObservers_connectWidget( widget );
	return camwnd;
}

void DeleteCamWnd( CamWnd* camwnd ){
	CamWnd_delete( camwnd );
}

QWidget* CamWnd_getWidget( CamWnd& camwnd ){
	return static_cast<CamGLWidget*>( CamWnd_getWindow( camwnd ) );
}

void CamWnd_setParent( CamWnd& camwnd, QWidget* parent ){
	static_cast<CamGLWidget*>( CamWnd_getWindow( camwnd ) )->m_parent = parent;
}

static ToggleShown g_camera_shown( true );

void CamWnd_Shown_Construct( QWidget* parent ){
	g_camera_shown.connect( parent );
}

void CamWnd_constructUI(){
	GlobalToggles_insert( "ToggleCamera", ToggleShown::ToggleCaller( g_camera_shown ), ToggleItem::AddCallbackCaller( g_camera_shown.m_item ), Shortcut( "Ctrl+Shift+C" ) );
}

void CamWnd_constructToolbar( QToolBar* toolbar ){
	toolbar_append_toggle_button( toolbar, "Cubic clip the camera view", "view_cubicclipping.png", "ToggleCubicClip" );
}

