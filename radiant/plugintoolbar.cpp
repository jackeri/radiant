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

#include "plugintoolbar.h"


#include "itoolbar.h"
#include "qtmisc.h"
#include "qtutil/image.h"
#include "modulesystem.h"

#include "stream/stringstream.h"
#include "os/file.h"
#include "os/path.h"

#include "mainframe.h"
#include "plugin.h"
#include "pluginmanager.h"

QToolBar* g_plugin_toolbar = 0;

void PluginToolbar_populate(){
	QtToolbar adapter( g_plugin_toolbar );
	PluginToolbar_construct( adapter );
}

void PluginToolbar_clear(){
#if 0 // unused, intended for "Refresh"
	container_remove_all( GTK_CONTAINER( g_plugin_toolbar ) );
#endif
}

void create_plugin_toolbar( QToolBar *toolbar ){
	g_plugin_toolbar = toolbar;
	PluginToolbar_populate();
}
