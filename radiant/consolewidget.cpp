/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

// The Qt console widget.

#include "console.h"

#include "stream/stringstream.h"
#include "mainframe.h"

#include <QPlainTextEdit>
#include <QContextMenuEvent>
#include <QMenu>
#include <QApplication>
#include <QClipboard>

QPlainTextEdit* g_console = 0;

class QPlainTextEdit_console : public QPlainTextEdit
{
protected:
	void contextMenuEvent( QContextMenuEvent *event ) override {
		QMenu *menu = createStandardContextMenu();
		connect( menu->addAction( "Copy All" ), &QAction::triggered, [this](){ QApplication::clipboard()->setText( toPlainText() ); } );
		connect( menu->addAction( "Clear" ), &QAction::triggered, this, &QPlainTextEdit::clear );
		menu->exec( event->globalPos() );
		delete menu;
	}
};


QWidget* Console_constructWindow(){
	QPlainTextEdit *text = new QPlainTextEdit_console();
	text->setReadOnly( true );
	text->setUndoRedoEnabled( false );
	text->setMinimumHeight( 10 );
	text->setFocusPolicy( Qt::FocusPolicy::NoFocus );

	{
		g_console = text;

		//globalExtendedASCIICharacterSet().print();

		text->connect( text, &QObject::destroyed, [](){ g_console = nullptr; } );
	}

	return text;
}

//#pragma GCC push_options
//#pragma GCC optimize ("O0")

class GtkTextBufferOutputStream : public TextOutputStream
{
	QPlainTextEdit* textBuffer;
public:
	GtkTextBufferOutputStream( QPlainTextEdit* textBuffer ) : textBuffer( textBuffer ) {
	}
	std::size_t
#ifdef __GNUC__
//__attribute__((optimize("O0")))
#endif
	write( const char* buffer, std::size_t length ) override {
		textBuffer->insertPlainText( QString::fromLatin1( buffer, length ) );
		return length;
	}
};

//#pragma GCC pop_options

void Console_write( int level, const char* buf, std::size_t length, bool newline ){
	if ( g_console == 0 ) {
		return;
	}

	g_console->moveCursor( QTextCursor::End ); // must go before setCurrentCharFormat() & insertPlainText()

	{
		QTextCharFormat format = g_console->currentCharFormat();
		switch ( level )
		{
		case SYS_WRN:
			format.setForeground( QColor( 255, 127, 0 ) );
			break;
		case SYS_ERR:
			format.setForeground( QColor( 255, 0, 0 ) );
			break;
		case SYS_STD:
		case SYS_VRB:
		default:
			format.clearForeground();
			break;
		}
		g_console->setCurrentCharFormat( format );
	}

	{
		GtkTextBufferOutputStream textBuffer( g_console );
		textBuffer << StringRange( buf, length );
	}

	if ( newline ) {
		g_console->ensureCursorVisible();

		// update console widget immediately if we're doing something time-consuming
		if ( !ScreenUpdates_Enabled() && g_console->isVisible() ) {
			ScreenUpdates_process();
		}
	}
}
