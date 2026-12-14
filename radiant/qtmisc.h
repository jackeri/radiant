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

#pragma once

#include <QMenu>
#include <QToolBar>
class QMenuBar;
#include "math/vectorfwd.h"
#include "string/stringfwd.h"
#include "uimenu.h"
#include "debugging/debugging.h"
#include <functional>
#include <map>
#include <memory>
#include <vector>

/// Menu that adds to a QMenu.
class QtMenu final : public Menu
{
	QMenu* m_menu;
	QAction* m_before;                          // insert before this action; null appends
	std::vector<QAction*>* m_inserted;          // records the actions of a dynamic section
	std::vector<std::unique_ptr<QtMenu>> m_submenus;
	QAction* m_last{};                          // the item added last
	void insert( QAction* action );
public:
	explicit QtMenu( QMenu* menu, QAction* before = nullptr, std::vector<QAction*>* inserted = nullptr )
		: m_menu( menu ), m_before( before ), m_inserted( inserted ){
	}
	QMenu* qmenu() const {
		return m_menu;
	}
	void addCommand( const char* mnemonic, const char* commandName, Check check ) override;
	void addToggle( const char* mnemonic, const char* toggleName ) override;
	void addCallback( const char* mnemonic, const Callback<void()>& callback, Check check ) override;
	void addLabel( const char* text ) override;
	void addColour( const char* mnemonic, const Callback<Vector3()>& getColour, const Callback<void()>& callback ) override;
	Menu* addMenu( const char* mnemonic ) override;
	void addSeparator() override;
	void setTooltip( const char* text ) override;
	void addDynamic( const Callback<void(Menu&)>& build ) override;
};

/// Menu whose top-level menus go to a QMenuBar: only addMenu() is supported.
class QtMenuBar final : public Menu
{
	QMenuBar* m_bar;
	std::vector<std::unique_ptr<QtMenu>> m_menus;
public:
	explicit QtMenuBar( QMenuBar* bar ) : m_bar( bar ){
	}
	QMenuBar* menuBar() const {
		return m_bar;
	}
	Menu* addMenu( const char* mnemonic ) override;
	void addCommand( const char* mnemonic, const char* commandName, Check check ) override;
	void addToggle( const char* mnemonic, const char* toggleName ) override;
	void addCallback( const char* mnemonic, const Callback<void()>& callback, Check check ) override;
	void addLabel( const char* text ) override;
	void addColour( const char* mnemonic, const Callback<Vector3()>& getColour, const Callback<void()>& callback ) override;
	void addSeparator() override;
	void setTooltip( const char* text ) override;
	void addDynamic( const Callback<void(Menu&)>& build ) override;
};


void GlobalShortcuts_setWidget( QWidget *widget );


// this also sets up the shortcut using command_connect_accelerator
QAction* create_menu_item_with_mnemonic( QMenu *menu, const char *mnemonic, const char* commandName );
// this also sets up the shortcut using command_connect_accelerator
QAction* create_check_menu_item_with_mnemonic( QMenu* menu, const char* mnemonic, const char* commandName );

// this also sets up the shortcut using command_connect_accelerator
QAction* toolbar_append_button( QToolBar* toolbar, const char* description, const char* icon, const char* commandName );
QAction* toolbar_append_button( QToolBar* toolbar, const char* description, const class QIcon& icon, const char* commandName );
// this also sets up the shortcut using command_connect_accelerator
QAction* toolbar_append_toggle_button( QToolBar* toolbar, const char* description, const char* icon, const char* commandName );

void toolbar_append_separator( QToolBar* toolbar );

#include "maintoolbar.h"
/// builds a QToolBar from the core's toolbar description (maintoolbar.h)
class QtToolbar : public Toolbar
{
	QToolBar* m_toolbar;
	QAction* m_last = nullptr;
	std::map<QAction*, std::function<void()>>* m_rightClicks;
public:
	/// \p rightClicks receives the buttons' right click actions (null: there are none)
	QtToolbar( QToolBar* toolbar, std::map<QAction*, std::function<void()>>* rightClicks = nullptr ) : m_toolbar( toolbar ), m_rightClicks( rightClicks ){
	}
	void button( const char* description, const char* icon, const char* commandName ) override {
		m_last = toolbar_append_button( m_toolbar, description, icon, commandName );
	}
	void toggleButton( const char* description, const char* icon, const char* commandName ) override {
		m_last = toolbar_append_toggle_button( m_toolbar, description, icon, commandName );
	}
	void pluginToggleButton( const char* description, const char* icon, const char* commandName ) override {
		m_last = toolbar_append_button( m_toolbar, description, icon, commandName );
		m_last->setCheckable( true );
	}
	void separator() override {
		toolbar_append_separator( m_toolbar );
	}
	void rightClick( std::function<void()> action ) override {
		ASSERT_MESSAGE( m_rightClicks != nullptr && m_last != nullptr, "right click without a button" );
		( *m_rightClicks )[m_last] = std::move( action );
	}
};


void toolbar_construct_control_menu( QMenu *menu );
void toolbar_importState( const char *commandNames );


bool color_dialog( QWidget *parent, Vector3& color, const char* title = "Choose Color" );


class QLineEdit;
void button_clicked_entry_browse_file( QLineEdit* entry );
void button_clicked_entry_browse_directory( QLineEdit* entry );
