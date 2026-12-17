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
   Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301 USA
 */

// main() of the Qt editor; the startup itself is in startup.cpp.

#include "startup.h"

#include "stream/stringstream.h"
#include "mainframe.h"

#include <QApplication>
#include "qtutil/glwidget.h"
#include "qtutil/image.h"
#include "qtutil/mainloop_qt.h"

void show_splash();
void hide_splash();

void qute_messageHandler( QtMsgType type, const QMessageLogContext &context, const QString &msg )
{
	static StringOutputStream buf( 256 );
	buf.clear();
	switch ( type )
	{
	case QtInfoMsg:     buf << "QT INF "; break;
	case QtDebugMsg:    buf << "QT DBG "; break;
	case QtWarningMsg:  buf << "QT WRN "; break;
	case QtCriticalMsg: buf << "QT CRT "; break;
	case QtFatalMsg:    buf << "QT FTL "; break;
	}
	buf << context.category << ": " << msg.toLatin1().constData() << '\n';
	switch ( type )
	{
	case QtInfoMsg:
	case QtDebugMsg:    globalOutputStream() << buf; break;
	case QtWarningMsg:  globalWarningStream() << buf; break;
	case QtCriticalMsg:
	case QtFatalMsg:    globalErrorStream() << buf; break;
	}
}
int main( int argc, char* argv[] ){
#ifdef __linux__
	// Mouse pointer warping functions do not work with the Wayland backend.
	// Forcing the backend to X11 will let us run using XWayland
	// which does provide emulation of this functionality.
	setenv( "QT_QPA_PLATFORM", "xcb", 0 );
#endif

	glwidget_setDefaultFormat(); // must go before QApplication instantiation

	QCoreApplication::setAttribute( Qt::AA_EnableHighDpiScaling );
	// QGuiApplication::setHighDpiScaleFactorRoundingPolicy( Qt::HighDpiScaleFactorRoundingPolicy::PassThrough );
	QCoreApplication::setAttribute( Qt::AA_UseHighDpiPixmaps );

	QApplication qapplication( argc, argv );
	MainLoop_connectQt();
	qInstallMessageHandler( qute_messageHandler );
	QCoreApplication::setOrganizationName( "QtRadiant" );
	QCoreApplication::setApplicationName( "NetRadiant-Custom" );
	QCoreApplication::setApplicationVersion( QT_VERSION_STR );

	if ( !Startup_begin( argc, argv ) ) {
		return EXIT_FAILURE;
	}

	BitmapsPath_set( StringStream( AppPath_get(), "bitmaps/" ) );

	QApplication::setWindowIcon( new_local_icon( "radiant.ico" ) ); // before any windows, after BitmapsPath_set()

	show_splash();

	Startup_core();

//	user_shortcuts_init();

	g_pParentWnd = new MainFrame();

	hide_splash();

	Startup_openMap();

	QObject::connect( &qapplication, &QGuiApplication::applicationStateChanged, []( Qt::ApplicationState state ){
		if ( state == Qt::ApplicationActive )
			Editor_activated();
	} );

	QApplication::exec();

	Shutdown_map();

	delete g_pParentWnd;

//	user_shortcuts_save();

	qInstallMessageHandler( nullptr );

	Shutdown_core();

	return EXIT_SUCCESS;
}
