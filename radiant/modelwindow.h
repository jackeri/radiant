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
   Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 */

#pragma once

#include <set>
#include <vector>
#include "string/string.h"

class ViewWindow;

/// tree of the model folders and files
class ModelFS
{
public:
	const CopiedString m_folderName;
	ModelFS() = default;
	ModelFS( const StringRange range ) : m_folderName( range ){
	}
	bool operator<( const ModelFS& other ) const {
		return string_less( m_folderName.c_str(), other.m_folderName.c_str() );
	}
	mutable std::set<ModelFS> m_folders;
	mutable std::set<CopiedString> m_files;
	void insert( const char* filepath ) const {
		const char* slash = strchr( filepath, '/' );
		if( slash == nullptr ){
			m_files.emplace( filepath );
		}
		else{
			m_folders.emplace( StringRange( filepath, slash ) ).first->insert( slash + 1 );
		}
	}
};



void ModelBrowser_Construct();
void ModelBrowser_Destroy();


void ModelBrowser_setWindow( ViewWindow* window );
int ModelBrowser_getMSAA();
/// size of the window in pixels
void ModelBrowser_onSizeChanged( int width, int height );
/// renders the models; the caller binds the frame buffer
void ModelBrowser_render();
/// left or right button press at the pixel ( x, y ): starts tracking; left selects the model there
void ModelBrowser_onTrackingPress( bool left, int x, int y );
/// left or right button release: a left click assigns the model to the selected entities, a right click resets the rotations
void ModelBrowser_onTrackingRelease( bool left );
/// creates a misc_model with the selected model in front of the camera
void ModelBrowser_insertModel();
void ModelBrowser_onWheel( float angleDelta );
/// scroll bar moved to \p value
void ModelBrowser_setScroll( int value );
/// loads the models of the folder, given as path components from the root
void ModelBrowser_showFolder( const std::vector<CopiedString>& folders );
/// rescans the model folders
void ModelBrowser_constructTree();

// implemented by the UI
/// scroll bar range 0..max, position, page size
void ModelBrowser_updateScrollbar( int max, int value, int page );
/// the folder tree was rescanned
void ModelBrowser_treeChanged( const ModelFS& root );

// Qt UI
class QWidget* ModelBrowser_constructWindow( QWidget* toplevel );
void ModelBrowser_destroyWindow();

void ModelBrowser_flushReferences();

#include "math/vectorfwd.h"

const Vector3& ModelBrowser_getBackgroundColour();
void ModelBrowser_setBackgroundColour( const Vector3& colour );
