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


// Qt keyboard and mouse events to the window observers (modifier keys).
#include "windowobservers.h"
#include "viewinput_qt.h"


#include <QWidget>
#include <QMouseEvent>
#include <QKeyEvent>

class : public QObject
{
protected:
	bool eventFilter( QObject *obj, QEvent *event ) override {
		if( event->type() == QEvent::KeyPress ) {
			auto *keyEvent = static_cast<QKeyEvent *>( event );
			switch ( keyEvent->key() )
			{
			case Qt::Key_Alt:
				//globalOutputStream() << "Alt PRESSED\n";
				GlobalWindowObservers_modifierDown( c_modifierAlt );
				break;
			case Qt::Key_Shift:
				//globalOutputStream() << "Shift PRESSED\n";
				GlobalWindowObservers_modifierDown( c_modifierShift );
				break;
			case Qt::Key_Control:
				//globalOutputStream() << "Control PRESSED\n";
				GlobalWindowObservers_modifierDown( c_modifierControl );
				break;
			}
		}
		else if( event->type() == QEvent::KeyRelease ) {
			auto *keyEvent = static_cast<QKeyEvent *>( event );
			switch ( keyEvent->key() )
			{
			case Qt::Key_Alt:
				//globalOutputStream() << "Alt RELEASED\n";
				GlobalWindowObservers_modifierUp( c_modifierAlt );
				break;
			case Qt::Key_Shift:
				//globalOutputStream() << "Shift RELEASED\n";
				GlobalWindowObservers_modifierUp( c_modifierShift );
				break;
			case Qt::Key_Control:
				//globalOutputStream() << "Control RELEASED\n";
				GlobalWindowObservers_modifierUp( c_modifierControl );
				break;
			}
		}
		return QObject::eventFilter( obj, event ); // standard event processing
	}
}
g_keyboard_event_filter;

class : public QObject
{
protected:
	bool eventFilter( QObject *obj, QEvent *event ) override {
		if( event->type() == QEvent::MouseButtonPress
		 || event->type() == QEvent::MouseMove
		 || event->type() == QEvent::MouseButtonRelease ) {
			auto *mouseEvent = static_cast<QMouseEvent *>( event );
			GlobalWindowObservers_updateModifiers( modifiers_for_state( mouseEvent->modifiers() ) );
		}
		return QObject::eventFilter( obj, event ); // standard event processing
	}
}
g_mouse_event_filter;

void GlobalWindowObservers_connectTopLevel( QWidget* window ){
	window->installEventFilter( &g_keyboard_event_filter );
}

void GlobalWindowObservers_connectWidget( QWidget* widget ){
	widget->installEventFilter( &g_mouse_event_filter );
}
