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

#pragma once

#include "command.h"
#include "generic/callback.h"
#include "string/string.h"
#include <map>

struct ShortcutValue{
	Shortcut accelerator;
	const Shortcut accelerator_default;
	int type; // 0 = !isRegistered, 1 = command, 2 = toggle
	ShortcutValue( const Shortcut& a ) : accelerator( a ), accelerator_default( a ), type( 0 ){
	}
};
typedef std::map<CopiedString, ShortcutValue> Shortcuts;

extern Shortcuts g_shortcuts;

template<typename Functor>
void GlobalShortcuts_foreach( Functor& functor ){
	for ( auto& [name, shortcut] : g_shortcuts )
		functor( name.c_str(), shortcut.accelerator );
}



const Shortcut& GlobalShortcuts_insert( const char* name, const Shortcut& accelerator = {} );
void GlobalShortcuts_register( const char* name, int type ); // 1 = command, 2 = toggle
void GlobalShortcuts_reportUnregistered();

void GlobalCommands_insert( const char* name, const Callback<void()>& callback, const Shortcut& accelerator = {} );
const Command& GlobalCommands_find( const char* name );

void GlobalToggles_insert( const char* name, const Callback<void()>& callback, const BoolExportCallback& exportCallback, const Shortcut& accelerator = {} );
const Toggle& GlobalToggles_find( const char* name );

void GlobalKeyEvents_insert( const char* name, const Callback<void()>& keyDown, const Callback<void()>& keyUp, const Shortcut& accelerator = {} );
const KeyEvent& GlobalKeyEvents_find( const char* name );

// implemented by the UI: make the shortcut of a command or toggle active (also done by adding it to a menu)
void command_connect_accelerator( const char* commandName );
void command_disconnect_accelerator( const char* commandName );
void toggle_add_accelerator( const char* commandName );
void toggle_remove_accelerator( const char* name );
/// key down and up handlers of a key event (GlobalKeyEvents_insert) on its shortcut
void KeyEvent_connect( const char* name );
void KeyEvent_disconnect( const char* name );


/// Activates or removes the shortcut of a registered command or toggle.
void connect_accelerator( const char *name );
void disconnect_accelerator( const char *name );

// implemented by the UI: the shortcut editor
void DoCommandListDlg();

void LoadCommandMap( const char* path );
void SaveCommandMap( const char* path );
