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

//
// Leonardo Zide (leo@lokigames.com)
//

#include "patchdialog.h"

#include "itexdef.h"

#include "debugging/debugging.h"

#include <QGroupBox>
#include <QHBoxLayout>
#include "gtkutil/spinbox.h"
#include "gtkutil/nonmodal.h"
#include "dialog.h"
#include "uidialogs.h"
#include "mainframe.h"
#include "patchmanip.h"
#include "patch.h"


class Subdivisions
{
public:
	QGroupBox* m_enabled;
	NonModalSpinner* m_horizontal;
	NonModalSpinner* m_vertical;
	Subdivisions() : m_enabled( 0 ), m_horizontal( 0 ), m_vertical( 0 ){
	}
	void update(){
		PatchFixedSubdivisions subdivisions;
		Scene_PatchGetFixedSubdivisions( subdivisions );

		m_enabled->setChecked( subdivisions.m_enabled );

		m_horizontal->setValue( subdivisions.m_x );
		m_vertical->setValue( subdivisions.m_y );
	}
	void cancel(){
		update();
	}
	typedef MemberCaller<Subdivisions, void(), &Subdivisions::cancel> CancelCaller;
	void apply(){
		Scene_PatchSetFixedSubdivisions(
		    PatchFixedSubdivisions(
		        m_enabled->isChecked(),
		        static_cast<std::size_t>( m_horizontal->value() ),
		        static_cast<std::size_t>( m_vertical->value() )
		    )
		);
	}
	typedef MemberCaller<Subdivisions, void(), &Subdivisions::apply> ApplyCaller;
};



static Subdivisions *g_subdivisions;

QGroupBox* patch_tesselation_create(){
	g_subdivisions = new Subdivisions;

	auto *frame = g_subdivisions->m_enabled = new QGroupBox( "Fixed Tesselation" );

	auto *hbox = new QHBoxLayout( frame );
	hbox->setContentsMargins( 0, 0, 0, 0 );

	auto *hspin = g_subdivisions->m_horizontal = new NonModalSpinner( 1, MAX_PATCH_SUBDIVISIONS, 4, 0, 1 );
	hspin->setCallbacks( Subdivisions::ApplyCaller( *g_subdivisions ), Subdivisions::CancelCaller( *g_subdivisions ) );
	auto *wlabel = new SpinBoxLabel( "H", hspin );
	hbox->addWidget( wlabel, 0, Qt::AlignmentFlag::AlignRight );
	hbox->addWidget( hspin, 0, Qt::AlignmentFlag::AlignLeft );

	auto *vspin = g_subdivisions->m_vertical = new NonModalSpinner( 1, MAX_PATCH_SUBDIVISIONS, 4, 0, 1 );
	vspin->setCallbacks( Subdivisions::ApplyCaller( *g_subdivisions ), Subdivisions::CancelCaller( *g_subdivisions ) );
	auto *hlabel = new SpinBoxLabel( "V", vspin );
	hbox->addWidget( hlabel, 0, Qt::AlignmentFlag::AlignRight );
	hbox->addWidget( vspin, 0, Qt::AlignmentFlag::AlignLeft );

	QObject::connect( frame, &QGroupBox::toggled, [hspin, wlabel, vspin, hlabel]( bool on ){
		hspin->setVisible( on );
		wlabel->setVisible( on );
		vspin->setVisible( on );
		hlabel->setVisible( on );
	} );
	frame->setCheckable( true );
	frame->setChecked( false );
	QObject::connect( frame, &QGroupBox::clicked, Subdivisions::ApplyCaller( *g_subdivisions ) );

	return frame;
}

void patch_tesselation_update(){
	if( g_subdivisions != nullptr ){
		g_subdivisions->update();
	}
}
