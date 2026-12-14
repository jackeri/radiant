/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include <list>
#include "generic/callback.h"

/// A boolean state shown in several places (menu check marks, toolbar buttons): each place registers an
/// import callback, and update() pushes the current state to all of them.
class ToggleItem
{
	BoolExportCallback m_exportCallback;
	typedef std::list<BoolImportCallback> ImportCallbacks;
	ImportCallbacks m_importCallbacks;
public:
	ToggleItem( const BoolExportCallback& exportCallback ) : m_exportCallback( exportCallback ){
	}

	void update(){
		for ( const auto& cb : m_importCallbacks )
		{
			m_exportCallback( cb );
		}
	}

	void addCallback( const BoolImportCallback& callback ){
		m_importCallbacks.push_back( callback );
		m_exportCallback( callback );
	}
	typedef MemberCaller<ToggleItem, void(const BoolImportCallback&), &ToggleItem::addCallback> AddCallbackCaller;
};
