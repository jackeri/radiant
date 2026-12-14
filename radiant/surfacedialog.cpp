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
// Surface Dialog
//
// Leonardo Zide (leo@lokigames.com)
//

#include "surfacedialog.h"

#include "debugging/debugging.h"

#include "iscenegraph.h"
#include "itexdef.h"
#include "iundo.h"
#include "iselection.h"

#include <QGridLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QToolButton>
#include <QGroupBox>
#include <QCheckBox>

#include "signal/isignal.h"
#include "math/vector.h"
#include "texturelib.h"
#include "shaderlib.h"
#include "stringio.h"
#include "os/path.h"

#include "gtkutil/idledraw.h"
#include "gtkutil/dialog.h"
#include "gtkutil/entry.h"
#include "gtkutil/nonmodal.h"
#include "gtkutil/guisettings.h"
#include "gtkutil/spinbox.h"
#include "map.h"
#include "select.h"
#include "patchmanip.h"
#include "brushmanip.h"
#include "patchdialog.h"
#include "preferences.h"
#include "brush_primit.h"
#include "xywindow.h"
#include "mainframe.h"
#include "dialog.h"
#include "brush.h"
#include "patch.h"
#include "commands.h"
#include "stream/stringstream.h"
#include "grid.h"
#include "textureentry.h"


class Increment
{
	float& m_f;
public:
	QDoubleSpinBox* m_spin;
	QLineEdit* m_entry;
	Increment( float& f ) : m_f( f ), m_spin( 0 ), m_entry( 0 ){
	}
	void cancel(){
		entry_set_float( m_entry, m_f );
	}
	typedef MemberCaller<Increment, void(), &Increment::cancel> CancelCaller;
	void apply(){
		m_f = entry_get_float( m_entry );
		m_spin->setSingleStep( m_f );
	}
	typedef MemberCaller<Increment, void(), &Increment::apply> ApplyCaller;
};

void SurfaceInspector_GridChange();

class SurfaceInspector : public Dialog
{
	void BuildDialog() override;

	NonModalEntry *m_textureEntry;

	IdleDraw m_idleDraw;

	QCheckBox* m_surfaceFlags[32];
	QCheckBox* m_contentFlags[32];

	NonModalEntry *m_valueEntry;
public:

// Dialog Data
	float m_fitHorizontal;
	float m_fitVertical;

	Increment m_hshiftIncrement;
	Increment m_vshiftIncrement;
	Increment m_hscaleIncrement;
	Increment m_vscaleIncrement;
	Increment m_rotateIncrement;

	SurfaceInspector() :
		m_idleDraw( UpdateCaller( *this ) ),
		m_hshiftIncrement( g_si_globals.shift[0] ),
		m_vshiftIncrement( g_si_globals.shift[1] ),
		m_hscaleIncrement( g_si_globals.scale[0] ),
		m_vscaleIncrement( g_si_globals.scale[1] ),
		m_rotateIncrement( g_si_globals.rotate ){
		m_fitVertical = 1;
		m_fitHorizontal = 1;
	}

	void constructWindow( QWidget* main_window ){
		Create( main_window );
		AddGridChangeCallback( FreeCaller<void(), SurfaceInspector_GridChange>() );
	}
	void destroyWindow(){
		Destroy();
	}
	bool visible() const {
		return GetWidget()->isVisible();
	}
	void queueDraw(){
		if ( visible() ) {
			m_idleDraw.queueDraw();
		}
	}

	void Update();
	typedef MemberCaller<SurfaceInspector, void(), &SurfaceInspector::Update> UpdateCaller;
	void ApplyShader();
	typedef MemberCaller<SurfaceInspector, void(), &SurfaceInspector::ApplyShader> ApplyShaderCaller;

//void ApplyTexdef();
//typedef MemberCaller<SurfaceInspector, void(), &SurfaceInspector::ApplyTexdef> ApplyTexdefCaller;
	void ApplyTexdef_HShift();
	typedef MemberCaller<SurfaceInspector, void(), &SurfaceInspector::ApplyTexdef_HShift> ApplyTexdef_HShiftCaller;
	void ApplyTexdef_VShift();
	typedef MemberCaller<SurfaceInspector, void(), &SurfaceInspector::ApplyTexdef_VShift> ApplyTexdef_VShiftCaller;
	void ApplyTexdef_HScale();
	typedef MemberCaller<SurfaceInspector, void(), &SurfaceInspector::ApplyTexdef_HScale> ApplyTexdef_HScaleCaller;
	void ApplyTexdef_VScale();
	typedef MemberCaller<SurfaceInspector, void(), &SurfaceInspector::ApplyTexdef_VScale> ApplyTexdef_VScaleCaller;
	void ApplyTexdef_Rotation();
	typedef MemberCaller<SurfaceInspector, void(), &SurfaceInspector::ApplyTexdef_Rotation> ApplyTexdef_RotationCaller;

	void ApplyFlags();
	typedef MemberCaller<SurfaceInspector, void(), &SurfaceInspector::ApplyFlags> ApplyFlagsCaller;
};

namespace
{
SurfaceInspector* g_SurfaceInspector;

inline SurfaceInspector& getSurfaceInspector(){
	ASSERT_NOTNULL( g_SurfaceInspector );
	return *g_SurfaceInspector;
}
}

void SurfaceInspector_constructWindow( QWidget* main_window ){
	g_SurfaceInspector = new SurfaceInspector;
	getSurfaceInspector().constructWindow( main_window );
}
void SurfaceInspector_destroyWindow(){
	getSurfaceInspector().destroyWindow();
	delete std::exchange( g_SurfaceInspector, nullptr );
}

void SurfaceInspector_queueDraw(){
	if( g_SurfaceInspector != nullptr )
		getSurfaceInspector().queueDraw();
}

texdef_t SurfaceInspector_getDialogTexdef(){
	texdef_t texdef;
	texdef.shift[0] = getSurfaceInspector().m_hshiftIncrement.m_spin->value();
	texdef.shift[1] = getSurfaceInspector().m_vshiftIncrement.m_spin->value();
	texdef.scale[0] = getSurfaceInspector().m_hscaleIncrement.m_spin->value();
	texdef.scale[1] = getSurfaceInspector().m_vscaleIncrement.m_spin->value();
	texdef.rotate = getSurfaceInspector().m_rotateIncrement.m_spin->value();
	return texdef;
}

void SurfaceInspector_getFit( float& horizontal, float& vertical ){
	getSurfaceInspector().exportData();
	horizontal = getSurfaceInspector().m_fitHorizontal;
	vertical = getSurfaceInspector().m_fitVertical;
}

/// projection by the dialog buttons: the values of the dialog
static void SurfaceInspector_ProjectTexture_dialog( EProjectTexture type ){
	getSurfaceInspector().exportData();
	SurfaceInspector_ProjectTexture( type, SurfaceInspector_getDialogTexdef() );
}

// make the shift increments match the grid settings
// the objective being that the shift+arrows shortcuts move the texture by the corresponding grid size
// this depends on the current texture scale used?
// we move the textures in pixels, not world units. (i.e. increment values are in pixel)
// depending on the texture scale it doesn't take the same amount of pixels to move of GetGridSize()
// increment * scale = gridsize
static void OnBtnMatchGrid(){
	const float hscale = getSurfaceInspector().m_hscaleIncrement.m_spin->value();
	const float vscale = getSurfaceInspector().m_vscaleIncrement.m_spin->value();

	if ( hscale == 0 || vscale == 0 ) {
		globalErrorStream() << "ERROR: unexpected scale == 0.0f\n";
		return;
	}

	DoSnapTToGrid( hscale, vscale );
}

// DoSurface will always try to show the surface inspector
// or update it because something new has been selected
// Shamus: It does get called when the SI is hidden, but not when you select something new. ;-)
void DoSurface(){
	getSurfaceInspector().Update();
	//getSurfaceInspector().importData(); //happens in .ShowDlg() anyway
	getSurfaceInspector().ShowDlg();
}

void SurfaceInspector_toggleShown(){
	if ( getSurfaceInspector().visible() ) {
		getSurfaceInspector().HideDlg();
	}
	else
	{
		DoSurface();
	}
}

class : public QObject
{
protected:
	bool eventFilter( QObject *obj, QEvent *event ) override {
		if( event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick ){
			auto *mouseEvent = static_cast<QMouseEvent *>( event );
			if( mouseEvent->button() == Qt::MouseButton::RightButton ){
				SurfaceInspector_FaceFitWidthOnly();
				return true;
			}
		}
		return QObject::eventFilter( obj, event ); // standard event processing
	}
}
OnBtnFaceFitWidthOnly;

class : public QObject
{
protected:
	bool eventFilter( QObject *obj, QEvent *event ) override {
		if( event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick ){
			auto *mouseEvent = static_cast<QMouseEvent *>( event );
			if( mouseEvent->button() == Qt::MouseButton::RightButton ){
				SurfaceInspector_FaceFitHeightOnly();
				return true;
			}
		}
		return QObject::eventFilter( obj, event ); // standard event processing
	}
}
OnBtnFaceFitHeightOnly;

static void OnBtnUnsetFlags(){
	UndoableCommand undo( "flagsUnSetSelected" );
	Select_SetFlags( ContentsFlagsValue( 0, 0, 0, false ) );
}


class : public QObject
{
protected:
	bool eventFilter( QObject *obj, QEvent *event ) override {
		// QEvent::KeyPress & return true: override QDialog keyPressEvent also
		if( event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress ) {
			auto *keyEvent = static_cast<QKeyEvent *>( event );
			if( keyEvent->key() == Qt::Key_Return
			 || keyEvent->key() == Qt::Key_Enter
			 || keyEvent->key() == Qt::Key_Escape
			 || keyEvent->key() == Qt::Key_Tab
			 || ( ( keyEvent->modifiers() == Qt::KeyboardModifier::NoModifier
			     || keyEvent->modifiers() == Qt::KeyboardModifier::KeypadModifier ) // do not filter editor's shortcuts with modifiers
			  && ( keyEvent->key() == Qt::Key_Up
			    || keyEvent->key() == Qt::Key_Down
			    || keyEvent->key() == Qt::Key_PageUp
			    || keyEvent->key() == Qt::Key_PageDown ) )
			){
				event->accept();
				return true;
			}
		}
		// clear focus widget while showing to keep global shortcuts working
#ifdef WIN32
		else if( event->type() == QEvent::Show ) {
#else
		else if( event->type() == QEvent::WindowActivate ) { // fixme hack hack: events order varies in OSes, QEvent::Show doesn't work in Linux
		// QEvent::WindowActivate seems preferable for usability, but allows QLineEdit content selection w/o focusing it in WIN32
#endif
			QTimer::singleShot( 0, [obj](){
				if( static_cast<QWidget*>( obj )->focusWidget() != nullptr )
					static_cast<QWidget*>( obj )->focusWidget()->clearFocus();
			} );
		}
		return QObject::eventFilter( obj, event ); // standard event processing
	}
}
g_pressedKeysFilter;

// =============================================================================
// SurfaceInspector class

void SurfaceInspector::BuildDialog(){
	GetWidget()->setWindowTitle( "Surface Inspector" );

	g_guiSettings.addWindow( GetWidget(), "SurfaceInspector/geometry", 99, 99 );

	GetWidget()->installEventFilter( &g_pressedKeysFilter );

//.	window_connect_focus_in_clear_focus_widget( window );

	{
		auto *vbox = new QVBoxLayout( GetWidget() );
		{
			auto *form = new QFormLayout;
			vbox->addLayout( form );
			{
				m_textureEntry = new NonModalEntry( ApplyShaderCaller( *this ), UpdateCaller( *this ) );
				GlobalTextureEntryCompletion::instance().connect( m_textureEntry );
				form->addRow( "Texture", m_textureEntry );
			}
		}
		{
			auto *grid = new QGridLayout; // 5 x 5
			vbox->addLayout( grid );

			struct GridRowAdder
			{
				QGridLayout * const m_grid;
				const int m_colLabel;
				const int m_colField;
				int m_row = 0;
				void addRow( QWidget *label, QWidget *field ){
					m_grid->addWidget( label, m_row, m_colLabel );
					m_grid->addWidget( field, m_row, m_colField );
					++m_row;
				}
				void addRow( const char *label, QWidget *field ){
					addRow( new QLabel( label ), field );
				}
			};

			{
				GridRowAdder adder{ grid, 0, 2 };
				adder.m_grid->setColumnStretch( adder.m_colField, 1 );
				{
					auto *spin = new NonModalSpinner( -8192, 8192, 0, 2, 2 );
					spin->setCallbacks( ApplyTexdef_HShiftCaller( *this ), UpdateCaller( *this ) );
					m_hshiftIncrement.m_spin = spin;
					adder.addRow( new SpinBoxLabel( "Horizontal shift", spin ), spin );
				}
				{
					auto *spin = new NonModalSpinner( -8192, 8192, 0, 2, 2 );
					spin->setCallbacks( ApplyTexdef_VShiftCaller( *this ), UpdateCaller( *this ) );
					m_vshiftIncrement.m_spin = spin;
					adder.addRow( new SpinBoxLabel( "Vertical shift", spin ), spin );
				}
				{
					auto *spin = new NonModalSpinner( -8192, 8192, .5, 5, .5 );
					spin->setCallbacks( ApplyTexdef_HScaleCaller( *this ), UpdateCaller( *this ) );
					m_hscaleIncrement.m_spin = spin;
					adder.addRow( new SpinBoxLabel( "Horizontal stretch", spin ), spin );

					auto *b = new QToolButton;
					adder.m_grid->addWidget( b, adder.m_row - 1, adder.m_colLabel + 1 );
					b->setText( "-" );
					QObject::connect( b, &QAbstractButton::clicked, SurfaceInspector_InvertTextureHorizontally );
				}
				{
					auto *spin = new NonModalSpinner( -8192, 8192, .5, 5, .5 );
					spin->setCallbacks( ApplyTexdef_VScaleCaller( *this ), UpdateCaller( *this ) );
					m_vscaleIncrement.m_spin = spin;
					adder.addRow( new SpinBoxLabel( "Vertical stretch", spin ), spin );

					auto *b = new QToolButton;
					adder.m_grid->addWidget( b, adder.m_row - 1, adder.m_colLabel + 1 );
					b->setText( "-" );
					QObject::connect( b, &QAbstractButton::clicked, SurfaceInspector_InvertTextureVertically );
				}
				{
					auto *spin = new NonModalSpinner( -360, 360, 0, 2, 45, true );
					spin->setCallbacks( ApplyTexdef_RotationCaller( *this ), UpdateCaller( *this ) );
					m_rotateIncrement.m_spin = spin;
					adder.addRow( new SpinBoxLabel( "Rotate", spin ), spin );
				}
			}
			{
				GridRowAdder adder{ grid, 3, 4 };
				{
					auto *entry = new NonModalEntry( Increment::ApplyCaller( m_hshiftIncrement ), Increment::CancelCaller( m_hshiftIncrement ) );
					m_hshiftIncrement.m_entry = entry;
					adder.addRow( "Step", entry );
				}
				{
					auto *entry = new NonModalEntry( Increment::ApplyCaller( m_vshiftIncrement ), Increment::CancelCaller( m_vshiftIncrement ) );
					m_vshiftIncrement.m_entry = entry;
					adder.addRow( "Step", entry );
				}
				{
					auto *entry = new NonModalEntry( Increment::ApplyCaller( m_hscaleIncrement ), Increment::CancelCaller( m_hscaleIncrement ) );
					m_hscaleIncrement.m_entry = entry;
					adder.addRow( "Step", entry );
				}
				{
					auto *entry = new NonModalEntry( Increment::ApplyCaller( m_vscaleIncrement ), Increment::CancelCaller( m_vscaleIncrement ) );
					m_vscaleIncrement.m_entry = entry;
					adder.addRow( "Step", entry );
				}
				{
					auto *entry = new NonModalEntry( Increment::ApplyCaller( m_rotateIncrement ), Increment::CancelCaller( m_rotateIncrement ) );
					m_rotateIncrement.m_entry = entry;
					adder.addRow( "Step", entry );
				}
			}
		}
		{
			// match grid button
			auto *b = new QPushButton( "Match Grid" );
			b->setMinimumWidth( 10 );
			vbox->addWidget( b, 0, Qt::AlignmentFlag::AlignRight );
			QObject::connect( b, &QAbstractButton::clicked, OnBtnMatchGrid );
		}

		{
			auto *frame = new QGroupBox( "Texturing" );
			vbox->addWidget( frame );
			auto *grid = new QGridLayout( frame ); // 4 x 4
			{
				auto *b = new QPushButton( "Width" );
				b->setMinimumWidth( 10 );
				b->setToolTip( "Fit texture width, scale height\nRightClick: fit width, keep height" );
				grid->addWidget( b, 0, 2 );
				QObject::connect( b, &QAbstractButton::clicked, SurfaceInspector_FaceFitWidth );
				b->installEventFilter( &OnBtnFaceFitWidthOnly );
			}
			{
				auto *b = new QPushButton( "Height" );
				b->setMinimumWidth( 10 );
				b->setToolTip( "Fit texture height, scale width\nRightClick: fit height, keep width" );
				grid->addWidget( b, 0, 3 );
				QObject::connect( b, &QAbstractButton::clicked, SurfaceInspector_FaceFitHeight );
				b->installEventFilter( &OnBtnFaceFitHeightOnly );
			}
			{
				auto *b = new QPushButton( "Reset" );
				b->setMinimumWidth( 10 );
				grid->addWidget( b, 1, 0 );
				QObject::connect( b, &QAbstractButton::clicked, SurfaceInspector_ResetTexture );
			}
			{
				auto *b = new QPushButton( "Fit" );
				b->setMinimumWidth( 10 );
				grid->addWidget( b, 1, 1 );
				QObject::connect( b, &QAbstractButton::clicked, SurfaceInspector_FitTexture );
			}
			{
				auto *spin = new DoubleSpinBox( 0, 1 << 9, 1, 3, 1 );
				grid->addWidget( spin, 1, 2 );
				AddDialogData( *spin, m_fitHorizontal );
			}
			{
				auto *spin = new DoubleSpinBox( 0, 1 << 9, 1, 3, 1 );
				grid->addWidget( spin, 1, 3 );
				AddDialogData( *spin, m_fitVertical );
			}
			{
				grid->addWidget( new QLabel( "Project:" ), 2, 0 );
			}
			{
				auto *b = new QPushButton( "Axial" );
				b->setMinimumWidth( 10 );
				b->setToolTip( "Axial projection (along nearest axis)" );
				grid->addWidget( b, 2, 1 );
				QObject::connect( b, &QAbstractButton::clicked, [](){ SurfaceInspector_ProjectTexture_dialog( eProjectAxial ); } );
			}
			{
				auto *b = new QPushButton( "Ortho" );
				b->setMinimumWidth( 10 );
				b->setToolTip( "Project along active ortho view" );
				grid->addWidget( b, 2, 2 );
				QObject::connect( b, &QAbstractButton::clicked, [](){ SurfaceInspector_ProjectTexture_dialog( eProjectOrtho ); } );
			}
			{
				auto *b = new QPushButton( "Cam" );
				b->setMinimumWidth( 10 );
				b->setToolTip( "Project along camera view direction" );
				grid->addWidget( b, 2, 3 );
				QObject::connect( b, &QAbstractButton::clicked, [](){ SurfaceInspector_ProjectTexture_dialog( eProjectCam ); } );
			}
			{
				grid->addWidget( new QLabel( "Patch:" ), 3, 0 );
			}
			{
				auto *b = new QPushButton( "Natural" );
				b->setMinimumWidth( 10 );
				grid->addWidget( b, 3, 1 );
				QObject::connect( b, &QAbstractButton::clicked, Patch_NaturalTexture );
			}
			if ( g_pGameDescription->mGameType == "doom3" ){
				grid->addWidget( patch_tesselation_create(), 3, 2, 1, 2 );
			}
		}
		if ( !string_empty( g_pGameDescription->getKeyValue( "si_flags" ) ) )
		{
			{
				auto *frame = new QGroupBox( "Surface Flags" );
				frame->setCheckable( true );
				frame->setChecked( false );
				vbox->addWidget( frame );

				auto *box = new QVBoxLayout( frame );
				box->setContentsMargins( 0, 0, 0, 0 );
				auto *container = new QWidget;
				box->addWidget( container );
				auto *grid = new QGridLayout( container );

				// QObject::connect( frame, &QGroupBox::clicked, container, &QWidget::setVisible );
				QObject::connect( frame, &QGroupBox::clicked, [container, wnd = GetWidget()]( bool checked ){
					container->setVisible( checked );
					QTimer::singleShot( 0, [wnd](){ wnd->adjustSize(); wnd->resize( 99, 99 ); } );
				} );
				container->setVisible( false );
				{
					QCheckBox** p = m_surfaceFlags;

					for ( int c = 0; c != 4; ++c )
					{
						for ( int r = 0; r != 8; ++r )
						{
							auto *check = new QCheckBox( getSurfaceFlagName( c * 8 + r ) );
							grid->addWidget( check, r, c );
							*p++ = check;
							QObject::connect( check, &QAbstractButton::clicked, ApplyFlagsCaller( *this ) );
						}
					}
				}
			}
			{
				auto *frame = new QGroupBox( "Content Flags" );
				frame->setCheckable( true );
				frame->setChecked( false );
				vbox->addWidget( frame );

				auto *box = new QVBoxLayout( frame );
				box->setContentsMargins( 0, 0, 0, 0 );
				auto *container = new QWidget;
				box->addWidget( container );
				auto *grid = new QGridLayout( container );

				QObject::connect( frame, &QGroupBox::clicked, [container, wnd = GetWidget()]( bool checked ){
					container->setVisible( checked );
					QTimer::singleShot( 0, [wnd](){ wnd->adjustSize(); wnd->resize( 99, 99 ); } );
				} );
				container->setVisible( false );
				{
					QCheckBox** p = m_contentFlags;

					for ( int c = 0; c != 4; ++c )
					{
						for ( int r = 0; r != 8; ++r )
						{
							auto *check = new QCheckBox( getContentFlagName( c * 8 + r ) );
							grid->addWidget( check, r, c );
							*p++ = check;
							QObject::connect( check, &QAbstractButton::clicked, ApplyFlagsCaller( *this ) );
						}
					}
					// not allowed to modify detail flag using Surface Inspector
					m_contentFlags[BRUSH_DETAIL_FLAG]->setEnabled( false );
				}
			}
			{
				auto *frame = new QGroupBox( "Value" );
				vbox->addWidget( frame );
				{
					{
						m_valueEntry = new NonModalEntry( ApplyFlagsCaller( *this ), UpdateCaller( *this ) );
					}
					{
						auto *b = new QPushButton( "Unset" );
						b->setToolTip( "Unset flags" );
						QObject::connect( b, &QAbstractButton::clicked, OnBtnUnsetFlags );

						auto *form = new QFormLayout( frame );
						form->addRow( m_valueEntry, b );
					}
				}
			}
		}
		vbox->addStretch( 1 );
	}
}

/*
   ==============
   Update

   Set the fields to the current texdef (i.e. map/texdef -> dialog widgets)
   if faces selected (instead of brushes) -> will read this face texdef, else current texdef
   if only patches selected, will read the patch texdef
   ===============
 */

void SurfaceInspector::Update(){
	const char * name = SurfaceInspector_GetSelectedShader();

	if ( shader_is_texture( name ) ) {
		m_textureEntry->setText( shader_get_textureName( name ) );
	}
	else
	{
		m_textureEntry->clear();
	}

	texdef_t shiftScaleRotate;
	if( SurfaceInspector_patchMode() )
		ShiftScaleRotate_fromPatch( shiftScaleRotate, SurfaceInspector_GetSelectedTexdef() );
	else
		ShiftScaleRotate_fromFace( shiftScaleRotate, SurfaceInspector_GetSelectedTexdef() );

	{
		m_hshiftIncrement.m_spin->setValue( shiftScaleRotate.shift[0] );
		m_hshiftIncrement.m_spin->setSingleStep( g_si_globals.shift[0] );
		entry_set_float( m_hshiftIncrement.m_entry, g_si_globals.shift[0] );
	}

	{
		m_vshiftIncrement.m_spin->setValue( shiftScaleRotate.shift[1] );
		m_vshiftIncrement.m_spin->setSingleStep( g_si_globals.shift[1] );
		entry_set_float( m_vshiftIncrement.m_entry, g_si_globals.shift[1] );
	}

	{
		m_hscaleIncrement.m_spin->setValue( shiftScaleRotate.scale[0] );
		m_hscaleIncrement.m_spin->setSingleStep( g_si_globals.scale[0] );
		entry_set_float( m_hscaleIncrement.m_entry, g_si_globals.scale[0] );
	}

	{
		m_vscaleIncrement.m_spin->setValue( shiftScaleRotate.scale[1] );
		m_vscaleIncrement.m_spin->setSingleStep( g_si_globals.scale[1] );
		entry_set_float( m_vscaleIncrement.m_entry, g_si_globals.scale[1] );
	}

	{
		m_rotateIncrement.m_spin->setValue( shiftScaleRotate.rotate );
		m_rotateIncrement.m_spin->setSingleStep( g_si_globals.rotate );
		entry_set_float( m_rotateIncrement.m_entry, g_si_globals.rotate );
	}

	patch_tesselation_update();

	if ( !string_empty( g_pGameDescription->getKeyValue( "si_flags" ) ) ) {
		ContentsFlagsValue flags( SurfaceInspector_GetSelectedFlags() );

		entry_set_int( m_valueEntry, flags.m_value );

		for ( QCheckBox** p = m_surfaceFlags; p != m_surfaceFlags + 32; ++p )
		{
			( *p )->setChecked( flags.m_surfaceFlags & ( 1 << ( p - m_surfaceFlags ) ) );
		}

		for ( QCheckBox** p = m_contentFlags; p != m_contentFlags + 32; ++p )
		{
			( *p )->setChecked( flags.m_contentFlags & ( 1 << ( p - m_contentFlags ) ) );
		}
	}
}

/*
   ==============
   Apply

   Reads the fields to get the current texdef (i.e. widgets -> MAP)
   in brush primitive mode, grab the fake shift scale rot and compute a new texture matrix
   ===============
 */
void SurfaceInspector::ApplyShader(){
	const auto name = StringStream<64>( GlobalTexturePrefix_get(), PathCleaned( m_textureEntry->text().toLatin1().constData() ) );

	// TTimo: detect and refuse invalid texture names (at least the ones with spaces)
	if ( !texdef_name_valid( name ) ) {
		globalErrorStream() << "invalid texture name " << SingleQuoted( name ) << '\n';
		SurfaceInspector_queueDraw();
		return;
	}

	UndoableCommand undo( "textureNameSetSelected" );
	Select_SetShader( name );
}
#if 0
void SurfaceInspector::ApplyTexdef(){
	texdef_t shiftScaleRotate;

	shiftScaleRotate.shift[0] = m_hshiftIncrement.m_spin->value();
	shiftScaleRotate.shift[1] = m_vshiftIncrement.m_spin->value();
	shiftScaleRotate.scale[0] = m_hscaleIncrement.m_spin->value();
	shiftScaleRotate.scale[1] = m_vscaleIncrement.m_spin->value();
	shiftScaleRotate.rotate = m_rotateIncrement.m_spin->value();

	TextureProjection projection;
	ShiftScaleRotate_toFace( shiftScaleRotate, projection );

	UndoableCommand undo( "textureProjectionSetSelected" );
	Select_SetTexdef( projection );
}
#endif
void SurfaceInspector::ApplyTexdef_HShift(){
	const float value = m_hshiftIncrement.m_spin->value();
	const auto command = StringStream<64>( "textureProjectionSetSelected -hShift ", value );
	UndoableCommand undo( command );
	Select_SetTexdef( &value, 0, 0, 0, 0 );
	Patch_SetTexdef( &value, 0, 0, 0, 0 );
}

void SurfaceInspector::ApplyTexdef_VShift(){
	const float value = m_vshiftIncrement.m_spin->value();
	const auto command = StringStream<64>( "textureProjectionSetSelected -vShift ", value );
	UndoableCommand undo( command );
	Select_SetTexdef( 0, &value, 0, 0, 0 );
	Patch_SetTexdef( 0, &value, 0, 0, 0 );
}

void SurfaceInspector::ApplyTexdef_HScale(){
	const float value = m_hscaleIncrement.m_spin->value();
	const auto command = StringStream<64>( "textureProjectionSetSelected -hScale ", value );
	UndoableCommand undo( command );
	Select_SetTexdef( 0, 0, &value, 0, 0 );
	Patch_SetTexdef( 0, 0, &value, 0, 0 );
}

void SurfaceInspector::ApplyTexdef_VScale(){
	const float value = m_vscaleIncrement.m_spin->value();
	const auto command = StringStream<64>( "textureProjectionSetSelected -vScale ", value );
	UndoableCommand undo( command );
	Select_SetTexdef( 0, 0, 0, &value, 0 );
	Patch_SetTexdef( 0, 0, 0, &value, 0 );
}

void SurfaceInspector::ApplyTexdef_Rotation(){
	const float value = m_rotateIncrement.m_spin->value();
	const auto command = StringStream<64>( "textureProjectionSetSelected -rotation ", float_to_integer( value * 100.f ) / 100.f );
	UndoableCommand undo( command );
	Select_SetTexdef( 0, 0, 0, 0, &value );
	Patch_SetTexdef( 0, 0, 0, 0, &value );
}

void SurfaceInspector::ApplyFlags(){
	unsigned int surfaceflags = 0;
	for ( QCheckBox** p = m_surfaceFlags; p != m_surfaceFlags + 32; ++p )
	{
		if ( ( *p )->isChecked() ) {
			surfaceflags |= ( 1 << ( p - m_surfaceFlags ) );
		}
	}

	unsigned int contentflags = 0;
	for ( QCheckBox** p = m_contentFlags; p != m_contentFlags + 32; ++p )
	{
		if ( ( *p )->isChecked() ) {
			contentflags |= ( 1 << ( p - m_contentFlags ) );
		}
	}

	int value = entry_get_int( m_valueEntry );

	UndoableCommand undo( "flagsSetSelected" );
	Select_SetFlags( ContentsFlagsValue( surfaceflags, contentflags, value, true ) );
}



