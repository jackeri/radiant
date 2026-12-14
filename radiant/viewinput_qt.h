/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */


#pragma once

/// \file
/// Qt events to the view input of viewinput.h.

#include "viewinput.h"

#include <QMouseEvent>
#include <QWheelEvent>

inline ButtonIdentifier button_for_button( Qt::MouseButton button ){
	switch ( button )
	{
	case Qt::MouseButton::LeftButton:
		return c_buttonLeft;
	case Qt::MouseButton::MiddleButton:
		return c_buttonMiddle;
	case Qt::MouseButton::RightButton:
		return c_buttonRight;
	default:
		return c_buttonInvalid;
	}
}

inline ModifierFlags modifiers_for_state( Qt::KeyboardModifiers state ){
	ModifierFlags modifiers = c_modifierNone;
	if ( state & Qt::KeyboardModifier::ShiftModifier ) {
		modifiers |= c_modifierShift;
	}
	if ( state & Qt::KeyboardModifier::ControlModifier ) {
		modifiers |= c_modifierControl;
	}
	if ( state & Qt::KeyboardModifier::AltModifier ) {
		modifiers |= c_modifierAlt;
	}
	return modifiers;
}

inline unsigned viewbuttons_for_buttons( Qt::MouseButtons buttons ){
	return ( buttons.testFlag( Qt::MouseButton::LeftButton ) ? c_viewButtonLeft : 0 )
	     | ( buttons.testFlag( Qt::MouseButton::MiddleButton ) ? c_viewButtonMiddle : 0 )
	     | ( buttons.testFlag( Qt::MouseButton::RightButton ) ? c_viewButtonRight : 0 );
}

/// \p scale: device pixel ratio of the widget
inline ViewMouseEvent viewMouseEvent( const QMouseEvent& event, qreal scale ){
	ViewMouseEvent e;
	e.x = event.localPos().x() * scale;
	e.y = event.localPos().y() * scale;
	e.button = button_for_button( event.button() );
	e.buttons = viewbuttons_for_buttons( event.buttons() );
	e.modifiers = modifiers_for_state( event.modifiers() );
	return e;
}

inline ViewWheelEvent viewWheelEvent( const QWheelEvent& event, qreal scale ){
	ViewWheelEvent e;
	e.x = event.position().x() * scale;
	e.y = event.position().y() * scale;
	e.angleDeltaX = event.angleDelta().x();
	e.angleDeltaY = event.angleDelta().y();
	e.modifiers = modifiers_for_state( event.modifiers() );
	return e;
}
