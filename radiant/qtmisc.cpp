/*
   Copyright (c) 2001, Loki software, inc.
   All rights reserved.

   Redistribution and use in source and binary forms, with or without modification,
   are permitted provided that the following conditions are met:

   Redistributions of source code must retain the above copyright notice, this list
   of conditions and the following disclaimer.

   Redistributions in binary form must reproduce the above copyright notice, this
   list of conditions and the following disclaimer in the documentation and/or
   other materials provided with the distribution.

   Neither the name of Loki software nor the names of its contributors may be used
   to endorse or promote products derived from this software without specific prior
   written permission.

   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS ``AS IS''
   AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
   IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
   DISCLAIMED. IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE FOR ANY
   DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
   (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
   LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
   ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
   (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
   SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

//
// Small functions to help with GTK
//

#include "qtmisc.h"

#include <QMenuBar>

#include "generic/vector.h"
#include "os/path.h"

#include "qtutil/dialog.h"
#include "qtutil/filechooser.h"
#include "qtutil/image.h"
#include "commands.h"
#include "qtutil/accelerator.h"
#include "stream/stringstream.h"
#include "stream/textstream.h"

#include <QCoreApplication>
#include <QLineEdit>
#include <QFileDialog>
#include <QInputDialog>
#include <QMouseEvent>
#include <QMenu>
#include <QPixmap>
#include <QIcon>
#include "mainframe.h"
#include "preferences.h"


void process_gui(){
	QCoreApplication::processEvents();
}

// =============================================================================
// Misc stuff

static QWidget *g_shortcuts_widget = nullptr;

void GlobalShortcuts_setWidget( QWidget *widget ){
	g_shortcuts_widget = widget;
}

inline QAction* command_connect_accelerator( const Command& command ){
	QAction *&action = command.getAction();
	if( action == nullptr ){
		action = new QAction( g_shortcuts_widget );
		g_shortcuts_widget->addAction( action );
		action->setShortcutContext( Qt::ShortcutContext::ApplicationShortcut );
		QObject::connect( action, &QAction::triggered, command.m_callback );
	}
	action->setShortcut( shortcut_to_qt( command.m_accelerator ) );
	return action;
}


inline QAction* command_connect_accelerator_( const char* name ){
	GlobalShortcuts_register( name, 1 );
	return command_connect_accelerator( GlobalCommands_find( name ) );
}

void command_connect_accelerator( const char* name ){
	command_connect_accelerator_( name );
}

void command_disconnect_accelerator( const char* name ){
	const Command& command = GlobalCommands_find( name );
	if( command.getAction() != nullptr )
		command.getAction()->setShortcut( {} );
}


static void action_set_checked_callback( QAction& action, bool enabled ){
	action.setChecked( enabled );
}
typedef ReferenceCaller<QAction, void(bool), action_set_checked_callback> ActionSetCheckedCaller;

inline QAction* toggle_add_accelerator_( const char* name ){
	GlobalShortcuts_register( name, 2 );
	const Toggle& toggle = GlobalToggles_find( name );
	auto *action = command_connect_accelerator( toggle.m_command );
	action->setCheckable( true );
	toggle.m_exportCallback( ActionSetCheckedCaller( *action ) );
	return action;
}

void toggle_add_accelerator( const char* name ){
	toggle_add_accelerator_( name );
}

void toggle_remove_accelerator( const char* name ){
	const Toggle& toggle = GlobalToggles_find( name );
	if( toggle.m_command.getAction() != nullptr )
		toggle.m_command.getAction()->setShortcut( {} );
}

void KeyEvent_connect( const char* name ){
	const KeyEvent& keyEvent = GlobalKeyEvents_find( name );
	keydown_accelerators_add( keyEvent.m_accelerator, keyEvent.m_keyDown );
	keyup_accelerators_add( keyEvent.m_accelerator, keyEvent.m_keyUp );
}

void KeyEvent_disconnect( const char* name ){
	const KeyEvent& keyEvent = GlobalKeyEvents_find( name );
	keydown_accelerators_remove( keyEvent.m_accelerator );
	keyup_accelerators_remove( keyEvent.m_accelerator );
}


void QtMenu::insert( QAction* action ){
	m_last = action;
	m_menu->insertAction( m_before, action );
	if ( m_inserted != nullptr )
		m_inserted->push_back( action );
}

void QtMenu::addCommand( const char* mnemonic, const char* commandName, Check check ){
	auto *action = command_connect_accelerator_( commandName );
	action->setText( mnemonic );
	if ( check != Check::none ) {
		action->setCheckable( true );
		action->setChecked( check == Check::on );
	}
	insert( action );
}

void QtMenu::addToggle( const char* mnemonic, const char* toggleName ){
	auto *action = toggle_add_accelerator_( toggleName );
	action->setText( mnemonic );
	insert( action );
}

void QtMenu::addCallback( const char* mnemonic, const Callback<void()>& callback ){
	auto *action = new QAction( mnemonic, m_menu );
	QObject::connect( action, &QAction::triggered, callback );
	insert( action );
}

void QtMenu::addLabel( const char* text ){
	auto *action = new QAction( text, m_menu );
	action->setEnabled( false );
	insert( action );
}

void QtMenu::addColour( const char* mnemonic, const Callback<Vector3()>& getColour, const Callback<void()>& callback ){
	auto *action = new QAction( mnemonic, m_menu );
	const Vector3 colour = getColour();
	QPixmap pixmap( QSize( 64, 64 ) ); // using larger pixmap, it gets downscaled
	pixmap.fill( QColor::fromRgbF( colour[0], colour[1], colour[2] ) );
	action->setIcon( QIcon( pixmap ) );
	QObject::connect( action, &QAction::triggered, callback );
	insert( action );
}

Menu* QtMenu::addMenu( const char* mnemonic ){
	auto *submenu = new QMenu( mnemonic, m_menu );
	submenu->setTearOffEnabled( g_Layout_enableDetachableMenus.m_value );
	insert( submenu->menuAction() );
	return m_submenus.emplace_back( std::make_unique<QtMenu>( submenu ) ).get();
}

void QtMenu::addSeparator(){
	auto *action = new QAction( m_menu );
	action->setSeparator( true );
	insert( action );
}

void QtMenu::setTooltip( const char* text ){
	if ( m_last != nullptr ) {
		m_last->setToolTip( text );
		m_menu->setToolTipsVisible( true );
	}
}

void QtMenu::addDynamic( const Callback<void(Menu&)>& build ){
	// the section sits before an invisible marker; it is rebuilt each time the menu is about to show
	auto *marker = new QAction( m_menu );
	marker->setVisible( false );
	insert( marker );
	auto inserted = std::make_shared<std::vector<QAction*>>();
	auto rebuild = [menu = m_menu, marker, inserted, build](){
		for ( QAction* action : *inserted ) {
			menu->removeAction( action );
			// delete what this section made; command actions are shared
			if ( QMenu *submenu = action->menu(); submenu != nullptr && submenu->parent() == menu )
				delete submenu;
			else if ( action->parent() == menu )
				delete action;
		}
		inserted->clear();
		QtMenu section( menu, marker, inserted.get() );
		build( section );
	};
	rebuild(); // now too: commands in the section get their shortcuts at startup
	QObject::connect( m_menu, &QMenu::aboutToShow, rebuild );
}

Menu* QtMenuBar::addMenu( const char* mnemonic ){
	auto *menu = m_bar->addMenu( mnemonic );
	menu->setTearOffEnabled( g_Layout_enableDetachableMenus.m_value );
	return m_menus.emplace_back( std::make_unique<QtMenu>( menu ) ).get();
}

static void QtMenuBar_unsupported(){
	ERROR_MESSAGE( "a menu bar holds menus only" );
}
void QtMenuBar::addCommand( const char*, const char*, Check ){ QtMenuBar_unsupported(); }
void QtMenuBar::addToggle( const char*, const char* ){ QtMenuBar_unsupported(); }
void QtMenuBar::addCallback( const char*, const Callback<void()>& ){ QtMenuBar_unsupported(); }
void QtMenuBar::addLabel( const char* ){ QtMenuBar_unsupported(); }
void QtMenuBar::addColour( const char*, const Callback<Vector3()>&, const Callback<void()>& ){ QtMenuBar_unsupported(); }
void QtMenuBar::addSeparator(){ QtMenuBar_unsupported(); }
void QtMenuBar::setTooltip( const char* ){ QtMenuBar_unsupported(); }
void QtMenuBar::addDynamic( const Callback<void(Menu&)>& ){ QtMenuBar_unsupported(); }

QAction* create_check_menu_item_with_mnemonic( QMenu* menu, const char* mnemonic, const char* commandName ){
	auto *action = toggle_add_accelerator_( commandName );
	action->setText( mnemonic );
	menu->addAction( action );
	return action;
}

QAction* create_menu_item_with_mnemonic( QMenu *menu, const char *mnemonic, const char* commandName ){
	auto *action = command_connect_accelerator_( commandName );
	action->setText( mnemonic );
	menu->addAction( action );
	return action;
}


struct ToolbarItem
{
	ToolbarItem( QToolBar *toolbar, QAction *action, const char *commandName, bool separator )
		: m_toolbar( toolbar ), m_action( action ), m_commandName( commandName ), m_separator( separator ) {
	}
	QToolBar *m_toolbar;
	QAction *m_action;
	CopiedString m_commandName; // empty for separator
	const bool m_separator;
	bool m_enabled = true;
};

CopiedString g_toolbarHiddenButtons =
	"%OpenMap%"
	"%SaveMap%"
	"%Undo%"
	"%Redo%"
	"%SelectTouching%"
	"%SelectInside%"
	"%NextView%"
	"%ToggleCubicClip%"
	"%CapCurrentCurve%"
	"%ToggleEntityInspector%"
	"%ToggleConsole%"
	"%ToggleTextures%"
	"%RefreshReferences%"
	"%bobToolz::PolygonBuilder%"
	"%bobToolz::TreePlanter%"
	"%bobToolz::PlotSplines%"
	"%bobToolz::DropEntity%"
	"%bobToolz::FlipTerrain%";

class ToolbarItems
{
	std::vector<ToolbarItem> m_toolbarItems;
	using iterator = decltype( m_toolbarItems )::iterator;
	using reverse_iterator = decltype( m_toolbarItems )::reverse_iterator;
	iterator begin(){
		return m_toolbarItems.begin();
	}
	iterator end(){
		return m_toolbarItems.end();
	}

	void item_enable( iterator item, bool enable ){
		if( ( item->m_enabled = enable ) ){
			for( auto it = item + 1; it != end() && item->m_toolbar == it->m_toolbar; ++it )
				if( it->m_enabled )
					return item->m_toolbar->insertAction( it->m_action, item->m_action ); // insert before next visible toolbar item
			item->m_toolbar->addAction( item->m_action ); // or end
		}
		else
			item->m_toolbar->removeAction( item->m_action );
	}
	void update_separators_visibility(){
		for( auto item = begin(); item != end(); ++item )
		{
			if( item->m_separator ){
				const bool enable =
				[&](){ // check that there are visible items up to the next separator or toolbar end
					for( auto it = item + 1; item != end() && item->m_toolbar == it->m_toolbar && !it->m_separator; ++it )
						if( it->m_enabled )
							return true;
					return false;
				}() &&
				[&](){ // check if any item before is visible // &*rev == &*(it - 1)
					for( auto it = reverse_iterator( item ); it != m_toolbarItems.rend() && item->m_toolbar == it->m_toolbar; ++it )
						if( it->m_enabled )
							return true;
					return false;
				}();

				if( item->m_enabled != enable )
					item_enable( item, enable );
			}
		}
	}
	 // modify particular entires, so that layout dependent entries will not be wiped, when toggling buttons visibility in different layout
	void exportState( const char *commandName, bool enable ){
		auto& entries = g_toolbarHiddenButtons;
		const auto entry = StringStream<64>( '%', commandName, '%' );
		const char *found = strstr( entries.c_str(), entry );
		if( enable && found != nullptr ) // enable = wipe
			entries = StringStream( StringRange( entries.c_str(), found ), found + string_length( entry ) );
		if( !enable && found == nullptr ) // disable = add
			entries = StringStream( entries, entry );
	}
public:
	void importState( const char *commandNames ){
		StringOutputStream str( 64 );
		for( auto& item : *this )
		{
			if( !item.m_separator && strstr( commandNames, str( '%', item.m_commandName, '%' ) ) != nullptr ){
				item.m_toolbar->removeAction( item.m_action );
				item.m_enabled = false;
			}
		}
		update_separators_visibility();
	}
	void construct_control_menu( QMenu *menu ){
		for( auto item = begin(); item != end(); ++item )
		{
			if( !item->m_separator ){
				auto *action = menu->addAction( item->m_action->icon(), item->m_commandName.c_str(), [item, this]( bool checked ){
					item_enable( item, checked );
					update_separators_visibility();
					exportState( item->m_commandName.c_str(), checked );
				} );
				action->setCheckable( true );
				action->setChecked( item->m_enabled );
				// separate different toolbars
				if( auto next = item + 1; next != end() && item->m_toolbar != next->m_toolbar )
					menu->addSeparator();
			}
		}
		// prevent closing the menu on clicks (note: click to detach menu closes it)
		class Filter : public QObject
		{
			using QObject::QObject;
		protected:
			bool eventFilter( QObject *obj, QEvent *event ) override {
				if( event->type() == QEvent::MouseButtonRelease ) {
					auto *mouseEvent = static_cast<QMouseEvent *>( event );
					if( mouseEvent->button() == Qt::MouseButton::LeftButton ){
						auto *menu = static_cast<QMenu *>( obj );
						if( QAction *action = menu->actionAt( mouseEvent->pos() ) ){
							action->trigger();
						}
						event->accept();
						return true;
					}
				}
				return QObject::eventFilter( obj, event ); // standard event processing
			}
		};
		menu->installEventFilter( new Filter( menu ) );
	}
	void push_back( ToolbarItem&& item ){
		m_toolbarItems.push_back( std::move( item ) );
	}
};
static ToolbarItems s_toolbarItems;

void toolbar_importState( const char *commandNames ){
	s_toolbarItems.importState( commandNames );
}
void toolbar_construct_control_menu( QMenu *menu ){
	s_toolbarItems.construct_control_menu( menu );
}


// can update this on QAction::changed() signal, but it's called too often and even on setChecked(); let's only have this on construction
static void toolbar_action_set_tooltip( QAction *action, const char *description ){
	if( QKeySequence_valid( action->shortcut() ) ){
		QString out;
		const char *p = description;
		for( ; *p && *p != '\n'; ++p ) // append 1st line
			out += *p;
		out += " (";
		out += action->shortcut().toString();  // append shortcut
		out += ")";
		for( ; *p; ++p )  // append the rest
			out += *p;
		action->setToolTip( out );
	}
	else{
		action->setToolTip( description );
	}
}

QAction* toolbar_append_button( QToolBar* toolbar, const char* description, const QIcon& icon, const char* commandName ){
	auto *action = command_connect_accelerator_( commandName );
	action->setIcon( icon );
	toolbar_action_set_tooltip( action, description );
	toolbar->addAction( action );
	s_toolbarItems.push_back( { toolbar, action, commandName, false } );
	return action;
}
QAction* toolbar_append_button( QToolBar* toolbar, const char* description, const char* icon, const char* commandName ){
	return toolbar_append_button( toolbar, description, new_local_icon( icon ), commandName );
}

QAction* toolbar_append_toggle_button( QToolBar* toolbar, const char* description, const char* icon, const char* commandName ){
	auto *action = toggle_add_accelerator_( commandName );
	action->setIcon( new_local_icon( icon ) );
	toolbar_action_set_tooltip( action, description );
	toolbar->addAction( action );
	s_toolbarItems.push_back( { toolbar, action, commandName, false } );
	return action;
}

void toolbar_append_separator( QToolBar* toolbar ){
	s_toolbarItems.push_back( { toolbar, toolbar->addSeparator(), "", true } );
}

#include <QColorDialog>
bool color_dialog( QWidget *parent, Vector3& color, const char* title ){
	const QColor clr = QColorDialog::getColor( QColor::fromRgbF( color[0], color[1], color[2] ), parent, title );

	if( clr.isValid() )
		color = Vector3( clr.redF(), clr.greenF(), clr.blueF() );
	return clr.isValid(); // invalid color if the user cancels the dialog
}

// font is a font file path (empty or "Myriad Pro": the bundled font)
bool OpenGLFont_dialog( const char* font, const int size, CopiedString &newfont, int &newsize ){
	QWidget *parent = MainFrame_getWindow();
	const QString file = QFileDialog::getOpenFileName( parent, "OpenGL Font File", font,
		"Fonts (*.ttf *.otf *.ttc);;All files (*)" );
	if( file.isEmpty() )
		return false;
	bool ok;
	const int points = QInputDialog::getInt( parent, "OpenGL Font Size", "Size (points):", size, 4, 72, 1, &ok );
	if( ok ){
		newfont = file.toUtf8().constData();
		newsize = points;
	}
	return ok;
}

void button_clicked_entry_browse_file( QLineEdit* entry ){
	const char *filename = file_dialog( entry, true, "Choose File", entry->text().toLatin1().constData() );

	if ( filename != 0 ) {
		entry->setText( filename );
	}
}

void button_clicked_entry_browse_directory( QLineEdit* entry ){
	const QString dir = dir_dialog( entry,
		path_is_absolute( entry->text().toLatin1().constData() )
		? entry->text()
		: QString() );

	if ( !dir.isEmpty() )
		entry->setText( dir );
}


// Qt implementation of uidialogs.h

#include "uidialogs.h"
#include "qtutil/messagebox.h"

EMessageBoxReturn ui_messageBox( const char* text, const char* title, EMessageBoxType type, int buttons ){
	return qt_MessageBox( MainFrame_getWindow(), text, title, type, buttons );
}

const char* ui_fileDialog( bool open, const char* title, const char* path, const char* pattern, bool want_load, bool want_import, bool want_save ){
	return file_dialog( MainFrame_getWindow(), open, title, path, pattern, want_load, want_import, want_save );
}

bool ui_colorDialog( Vector3& color, const char* title ){
	return color_dialog( MainFrame_getWindow(), color, title );
}

#include <QMessageBox>

ESaveChanges ui_saveChangesDialog( const char* title, const char* text ){
	switch ( QMessageBox::question( MainFrame_getWindow(), title, text,
	                                QMessageBox::StandardButton::Save | QMessageBox::StandardButton::Discard | QMessageBox::StandardButton::Cancel ) )
	{
	case QMessageBox::StandardButton::Save:
		return ESaveChanges::save;
	case QMessageBox::StandardButton::Discard:
		return ESaveChanges::discard;
	default:
		return ESaveChanges::cancel;
	}
}

#include <string>

void PluginAPI_setDialogs( _QERFuncTable_1& table ){
	// The plugin API's window handles are QWidget* while the UI is Qt.
	table.m_pfnMessageBox = []( void* parent, const char* text, const char* caption, EMessageBoxType type, int buttons ){
		return qt_MessageBox( static_cast<QWidget*>( parent ), text, caption, type, buttons );
	};
	table.m_pfnFileDialog = []( void* parent, bool open, const char* title, const char* path, const char* pattern, bool want_load, bool want_import, bool want_save ){
		return file_dialog( static_cast<QWidget*>( parent ), open, title, path, pattern, want_load, want_import, want_save );
	};
	table.m_pfnColorDialog = []( void* parent, Vector3& color, const char* title ){
		return color_dialog( static_cast<QWidget*>( parent ), color, title );
	};
	table.m_pfnDirDialog = []( void* parent, const char* path ) -> const char* {
		static std::string s_result;
		const QString dir = dir_dialog( static_cast<QWidget*>( parent ), path != nullptr ? QString::fromUtf8( path ) : QString() );
		if ( dir.isEmpty() )
		return nullptr;
		s_result = dir.toUtf8().constData();
		return s_result.c_str();
	};
}
