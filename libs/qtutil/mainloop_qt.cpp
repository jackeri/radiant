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

#include "mainloop_qt.h"
#include "mainloop.h"

#include <QCoreApplication>
#include <QTimer>

// Qt drives the main loop timers (libs/mainloop.h) with one single-shot QTimer, owned by the application.
void MainLoop_connectQt(){
	auto *timer = new QTimer( QCoreApplication::instance() );
	timer->setSingleShot( true );
	timer->callOnTimeout( [](){ MainLoop_run(); } );
	static QTimer *s_timer = timer;
	MainLoop_setWakeup( []( int msec ){
		if ( !s_timer->isActive() || s_timer->remainingTime() > msec )
			s_timer->start( msec );
	} );
}
