/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "generic/callback.h"
#include "shortcut.h"

class QAction; // Qt UI: the menu/toolbar action bound to a command; removed with the Qt UI

class Command
{
	mutable QAction *m_action{};
public:
	QAction*& getAction() const {
		return m_action;
	}
	Callback<void()> m_callback;
	const Shortcut& m_accelerator;
	Command( const Callback<void()>& callback, const Shortcut& accelerator ) : m_callback( callback ), m_accelerator( accelerator ){
	}
};

class Toggle
{
public:
	Command m_command;
	BoolExportCallback m_exportCallback;
	Toggle( const Callback<void()>& callback, const Shortcut& accelerator, const BoolExportCallback& exportCallback ) : m_command( callback, accelerator ), m_exportCallback( exportCallback ){
	}
};

class KeyEvent
{
public:
	const Shortcut& m_accelerator;
	Callback<void()> m_keyDown;
	Callback<void()> m_keyUp;
	KeyEvent( const Shortcut& accelerator, const Callback<void()>& keyDown, const Callback<void()>& keyUp ) : m_accelerator( accelerator ), m_keyDown( keyDown ), m_keyUp( keyUp ){
	}
};
