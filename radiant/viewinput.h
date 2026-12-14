/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */


#pragma once

/// \file
/// Input of the editor views (camera, 2D views, browsers) without a UI toolkit: each UI converts its
/// events to these and implements ViewWindow for the window showing a view.

#include "windowobserver.h"
#include "math/vector.h"
#include "generic/callback.h"
#include "mainloop.h"
#include <functional>

/// mouse buttons held (ViewMouseEvent::buttons)
enum : unsigned
{
	c_viewButtonLeft = 1 << 0,
	c_viewButtonMiddle = 1 << 1,
	c_viewButtonRight = 1 << 2,
};

/// Mouse event of a view; position in device pixels from the top left corner of the view.
struct ViewMouseEvent
{
	float x = 0;
	float y = 0;
	ButtonIdentifier button = c_buttonInvalid; ///< button pressed or released; invalid for motion
	unsigned buttons = 0;                       ///< buttons held (c_viewButton*)
	ModifierFlags modifiers = c_modifierNone;

	WindowVector pos() const {
		return WindowVector( x, y );
	}
	bool held( unsigned button ) const {
		return ( buttons & button ) != 0;
	}
	bool modifier( ModifierFlags flag ) const {
		return ( modifiers & flag ) != c_modifierNone;
	}
};

/// Wheel event of a view; angle deltas in eighths of a degree (120 per notch), as Qt gives them.
struct ViewWheelEvent
{
	float x = 0;
	float y = 0;
	int angleDeltaX = 0;
	int angleDeltaY = 0;
	ModifierFlags modifiers = c_modifierNone;
};

/// The window that shows a view, implemented by each UI.
class ViewWindow
{
public:
	virtual ~ViewWindow() = default;
	/// repaint soon
	virtual void queueDraw() = 0;
	/// keyboard focus to the view
	virtual void setFocus() = 0;
	/// activates and raises the top level window of the view, if not active
	virtual void activate() = 0;
	/// centre of the view in device pixels
	virtual WindowVector centre() const = 0;
	/// Hides the pointer and keeps it in the view; reports its motion as deltas (logical pixels) with the
	/// event that caused it. \p focusOut is called when the application loses focus.
	virtual void freezePointer( std::function<void( int, int, const ViewMouseEvent& )> motionDelta, std::function<void()> focusOut ) = 0;
	/// Releases the pointer; \p centerize puts it in the centre of the view, else where it was frozen.
	virtual void unfreezePointer( bool centerize ) = 0;
	/// title of the view's own top level window, if it has one
	virtual void setTitle( const char* title ){
	}
};


/// Keeps the last motion event and applies it once the main loop is next idle.
class DeferredMotion
{
	ViewMouseEvent m_mouseMoveEvent;
	const std::function<void( const ViewMouseEvent& )> m_func;
	MainLoopTimer m_timer;
	void invoke(){
		m_func( m_mouseMoveEvent );
	}
public:
	template<class Functor>
	DeferredMotion( Functor func ) : m_func( func ), m_timer( MemberCaller<DeferredMotion, void(), &DeferredMotion::invoke>( *this ) ){
	}
	void motion( const ViewMouseEvent& event ){
		m_mouseMoveEvent = event;
		if( !m_timer.isActive() )
			m_timer.start();
	}
};


/// Keeps the last motion event, for applying it once later.
class DeferredMotion2
{
	ViewMouseEvent m_mouseMoveEvent;
	const std::function<void( const ViewMouseEvent& )> m_func;
public:
	template<class Functor>
	DeferredMotion2( Functor func ) : m_func( func ){
	}
	void motion( const ViewMouseEvent& event ){
		m_mouseMoveEvent = event;
	}
	void invoke(){
		m_func( m_mouseMoveEvent );
	}
	typedef MemberCaller<DeferredMotion2, void(), &DeferredMotion2::invoke> InvokeCaller;
};

/// Sums motion deltas, for applying them once later.
class DeferredMotionDelta2
{
	ViewMouseEvent m_mouseMoveEvent;
	std::function<void( int, int, const ViewMouseEvent& )> m_func;
	int m_delta_x = 0;
	int m_delta_y = 0;
public:
	template<class Functor>
	DeferredMotionDelta2( Functor func ) : m_func( func ){
	}
	void motion_delta( int x, int y, const ViewMouseEvent& event ){
		m_delta_x += x;
		m_delta_y += y;
		m_mouseMoveEvent = event;
	}
	void invoke(){
		m_func( m_delta_x, m_delta_y, m_mouseMoveEvent );
		m_delta_x = 0;
		m_delta_y = 0;
	}
	typedef MemberCaller<DeferredMotionDelta2, void(), &DeferredMotionDelta2::invoke> InvokeCaller;
};
