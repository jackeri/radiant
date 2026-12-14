/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

// The Qt window listing the compile feedback messages.

#include "feedback.h"
#include "dialog.h"
#include "mainframe.h"

#include <QTreeWidget>
#include <QHeaderView>
#include <QVBoxLayout>

class FeedbackDialog : public Dialog
{
public:
	QTreeWidget *m_clist{};
protected:
	void BuildDialog() override {
		GetWidget()->setWindowTitle( "Q3Map debug window" );

		auto *tree = m_clist = new QTreeWidget;
		( new QVBoxLayout( GetWidget() ) )->addWidget( tree );
		tree->setColumnCount( 1 );
		tree->setUniformRowHeights( true ); // optimization
		tree->setHorizontalScrollBarPolicy( Qt::ScrollBarPolicy::ScrollBarAlwaysOff );
		tree->setSizeAdjustPolicy( QAbstractScrollArea::SizeAdjustPolicy::AdjustToContents ); // scroll area will inherit column size
		tree->header()->setStretchLastSection( false ); // non greedy column sizing
		tree->header()->setSectionResizeMode( QHeaderView::ResizeMode::ResizeToContents ); // no text elision
		tree->setHeaderHidden( true );
		tree->setRootIsDecorated( false );
		tree->setEditTriggers( QAbstractItemView::EditTrigger::NoEditTriggers );

		// triggered when the user selects an entry in the feedback box
		QObject::connect( tree, &QTreeWidget::currentItemChanged, [tree]( QTreeWidgetItem *current ){
			g_feedback.select( current != nullptr ? tree->indexOfTopLevelItem( current ) : -1 );
		} );
	}
};

static FeedbackDialog g_feedbackDialog;

void FeedbackWindow_update( bool show ){
	if ( g_feedbackDialog.GetWidget() == 0 ) {
		if ( !show )
			return;
		g_feedbackDialog.Create( MainFrame_getWindow() );
	}

	// put stuff in the list
	g_feedbackDialog.m_clist->clear();
	for ( std::size_t i = 0; i != g_feedback.size(); ++i )
	{
		auto *item = new QTreeWidgetItem( g_feedbackDialog.m_clist );
		item->setText( 0, g_feedback.name( i ) );
	}

	if ( show )
		g_feedbackDialog.ShowDlg();
}

void FeedbackWindow_destroy(){
	if ( g_feedbackDialog.GetWidget() != 0 ) {
		g_feedbackDialog.Destroy();
	}
}
