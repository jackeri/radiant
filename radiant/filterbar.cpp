#include "filterbar.h"
#include "qtmisc.h"
#include "maintoolbar.h"

#include <QContextMenuEvent>
#include <QEvent>
#include <QMouseEvent>

#include <functional>
#include <map>

// The buttons are described by the core (FilterToolbar_construct, maintoolbar.cpp); here a right click on
// a button runs its action in place of the toolbar's menu.
class FilterToolbarHandler : public QObject
{
	const std::function<void()>* findAction( const QPoint pos ) const {
		if( QAction *action = m_toolbar->actionAt( pos ) )
			if( auto it = m_actions.find( action ); it != m_actions.end() )
				return &it->second;
		return nullptr;
	}
protected:
	bool eventFilter( QObject *obj, QEvent *event ) override {
		if( event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick ){
			auto *mouseEvent = static_cast<QMouseEvent *>( event );
			if( mouseEvent->button() == Qt::MouseButton::RightButton ){
				if( auto *action = findAction( mouseEvent->pos() ) ){
					( *action )();
					return true;
				}
			}
		}
		else if( event->type() == QEvent::ContextMenu ){ // suppress context menu on special buttons
			auto *contextEvent = static_cast<QContextMenuEvent *>( event );
			if( contextEvent->reason() == QContextMenuEvent::Reason::Mouse && findAction( contextEvent->pos() ) )
				return true;
		}
		else if( event->type() == QEvent::Enter ){
			FilterToolbar_pointerEntered();
		}
		return QObject::eventFilter( obj, event ); // standard event processing
	}
	const QToolBar *m_toolbar;
public:
	FilterToolbarHandler( QToolBar *toolbar ) : QObject( toolbar ), m_toolbar( toolbar ){
	}
	std::map<QAction*, std::function<void()>> m_actions;
};


void create_filter_toolbar( QToolBar *toolbar ){
	auto *handler = new FilterToolbarHandler( toolbar );
	toolbar->installEventFilter( handler );
	QtToolbar builder( toolbar, &handler->m_actions );
	FilterToolbar_construct( builder );
}
