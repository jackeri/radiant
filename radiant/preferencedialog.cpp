/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

// The Qt preferences dialog and game selection dialog.

#include "preferencedialog.h"

#include "uidialogs.h"
#include "qtutil/messagebox.h"
#include "stream/stringstream.h"
#include "mainframe.h"

#include <QCoreApplication>
#include <QGridLayout>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QTreeView>
#include <QStandardItemModel>
#include <QGroupBox>
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QHeaderView>
#include <QVBoxLayout>


PreferenceItem* DialogPageBuilder::appendCheckBox( const char* name, const char* flag, const BoolImportCallback& importCallback, const BoolExportCallback& exportCallback ){
	return item( m_dialog.addCheckBox( m_grid, name, flag, importCallback, exportCallback ) );
}
PreferenceItem* DialogPageBuilder::appendCombo( const char* name, StringArrayRange values, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ){
	return item( m_dialog.addCombo( m_grid, name, values, importCallback, exportCallback ) );
}
PreferenceItem* DialogPageBuilder::appendDeferredCombo( const char* name, const Callback<StringArrayRange()>& values, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ){
	// the dialog is built before OpenGL is initialised: fill the values when the combo is first shown
	class Filter : public QObject
	{
		Callback<StringArrayRange()> m_values;
	public:
		Filter( QObject* parent, const Callback<StringArrayRange()>& values ) : QObject( parent ), m_values( values ){
		}
	protected:
		bool eventFilter( QObject *obj, QEvent *event ) override {
			if( event->type() == QEvent::Polish ) {
				QComboBox *combo = static_cast<QComboBox *>( obj );
				for( const char *c : m_values() )
					combo->addItem( c );
				obj->removeEventFilter( this );
			}
			return QObject::eventFilter( obj, event ); // standard event processing
		}
	};
	QComboBox *combo = m_dialog.addCombo( m_grid, name, StringArrayRange(), importCallback, exportCallback );
	combo->installEventFilter( new Filter( combo, values ) );
	return item( combo );
}
PreferenceItem* DialogPageBuilder::appendSlider( const char* name, int lower, int upper, int step_increment, int page_increment, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ){
	m_dialog.addSlider( m_grid, name, lower, upper, step_increment, page_increment, importCallback, exportCallback );
	return nullptr;
}
PreferenceItem* DialogPageBuilder::appendSlider( const char* name, double lower, double upper, double step_increment, double page_increment, const FloatImportCallback& importCallback, const FloatExportCallback& exportCallback ){
	m_dialog.addSlider( m_grid, name, lower, upper, step_increment, page_increment, importCallback, exportCallback );
	return nullptr;
}
PreferenceItem* DialogPageBuilder::appendRadio( const char* name, StringArrayRange names, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ){
	m_dialog.addRadio( m_grid, name, names, importCallback, exportCallback );
	return nullptr;
}
PreferenceItem* DialogPageBuilder::appendRadioIcons( const char* name, StringArrayRange icons, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ){
	m_dialog.addRadioIcons( m_grid, name, icons, importCallback, exportCallback );
	return nullptr;
}
PreferenceItem* DialogPageBuilder::appendEntry( const char* name, const StringImportCallback& importCallback, const StringExportCallback& exportCallback ){
	return item( m_dialog.addTextEntry( m_grid, name, importCallback, exportCallback ) );
}
PreferenceItem* DialogPageBuilder::appendPathEntry( const char* name, bool browse_directory, const StringImportCallback& importCallback, const StringExportCallback& exportCallback ){
	m_dialog.addPathEntry( m_grid, name, browse_directory, importCallback, exportCallback );
	return nullptr;
}
PreferenceItem* DialogPageBuilder::appendSpinner( const char* name, int lower, int upper, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ){
	return item( m_dialog.addSpinner( m_grid, name, lower, upper, importCallback, exportCallback ) );
}
PreferenceItem* DialogPageBuilder::appendSpinner( const char* name, double lower, double upper, const FloatImportCallback& importCallback, const FloatExportCallback& exportCallback, int decimals ){
	return item( m_dialog.addSpinner( m_grid, name, lower, upper, importCallback, exportCallback, decimals ) );
}


/*!
   =========================================================
   Games selection dialog
   =========================================================
 */

class GameDialogWindow : public Dialog
{
public:
	void BuildDialog() override;
};

void GameDialogWindow::BuildDialog(){
	GetWidget()->setWindowTitle( "Global Preferences" );

	auto *vbox = new QVBoxLayout( GetWidget() );
	vbox->setSizeConstraint( QLayout::SizeConstraint::SetFixedSize );
	{
		auto *frame = new QGroupBox( "Game settings" );
		vbox->addWidget( frame );

		auto *grid = new QGridLayout( frame );
		grid->setAlignment( Qt::AlignmentFlag::AlignTop );
		grid->setColumnStretch( 0, 111 );
		grid->setColumnStretch( 1, 333 );
		{
			PreferencesPage preferencesPage( DialogPage( *this, grid ) );
			Global_constructPreferences( preferencesPage );
			g_GamesDialog.CreateGlobalFrame( preferencesPage, true );
		}
	}
	{
		auto *buttons = new QDialogButtonBox( QDialogButtonBox::StandardButton::Ok );
		vbox->addWidget( buttons );
		QObject::connect( buttons, &QDialogButtonBox::accepted, GetWidget(), &QDialog::accept );
	}
}

void GameDialog_run(){
	GameDialogWindow window;
	window.Create( nullptr );
	window.DoModal();
	window.Destroy();
}


/*!
   =========================================================
   Preferences dialog
   =========================================================
 */

class PrefsDialogWindow : public Dialog
{
public:
	QStackedWidget *m_notebook;
	QTreeView *m_treeview;
protected:
	void BuildDialog() override;
	void PostModal( QDialog::DialogCode code ) override;
};

PrefsDialogWindow g_PrefsDialogWindow;

static void OnButtonClean( Dialog *dlg ){
	// make sure this is what the user wants
	if ( qt_MessageBox( dlg->GetWidget(),
	                     "This will close " RADIANT_APP_NAME " and clean the corresponding registry entries.\n"
	                     "Next time you start " RADIANT_APP_NAME " it will be good as new. Do you wish to continue?",
	                     "Reset Registry", EMessageBoxType::Warning, eIDYES | eIDNO ) == eIDYES ) {
		dlg->EndModal( QDialog::DialogCode::Rejected );

		g_preferences_globals.disable_ini = true;
		Preferences_Reset();
		QCoreApplication::quit();
	}
}

static void Widget_connectToggleDependency( QWidget* self, QCheckBox* toggleButton ){
	class EnabledTracker : public QObject
	{
		QCheckBox *const m_checkbox;
		QWidget *const m_dependent;
	public:
		EnabledTracker( QCheckBox *checkbox, QWidget *dependent ) : QObject( checkbox ), m_checkbox( checkbox ), m_dependent( dependent ){
			m_checkbox->installEventFilter( this );
		}
	protected:
		bool eventFilter( QObject *obj, QEvent *event ) override {
			if( event->type() == QEvent::EnabledChange ) {
				m_dependent->setEnabled( m_checkbox->checkState() && m_checkbox->isEnabled() );
			}
			return QObject::eventFilter( obj, event ); // standard event processing
		}
	};
	new EnabledTracker( toggleButton, self ); // track graying out for chained dependencies
	QObject::connect( toggleButton, &QCheckBox::stateChanged, [self, toggleButton]( int state ){ // track being checked
		self->setEnabled( state && toggleButton->isEnabled() );
	} );
	self->setEnabled( toggleButton->checkState() && toggleButton->isEnabled() ); // apply dependency effect right away
}
void DialogPageBuilder::connectToggleDependency( PreferenceItem* dependent, PreferenceItem* toggle ){
	Widget_connectToggleDependency( reinterpret_cast<QWidget*>( dependent ), reinterpret_cast<QCheckBox*>( toggle ) );
}


QStandardItem* PreferenceTree_appendPage( QStandardItemModel* model, QStandardItem* parent, const char* name, int pageIndex ){
	auto *item = new QStandardItem( name );
	item->setData( pageIndex, Qt::ItemDataRole::UserRole );
	parent->appendRow( item );
	return item;
}

auto PreferencePages_addPage( QStackedWidget* notebook, const char* name ){
	auto *frame = new QGroupBox( name );
	auto *grid = new QGridLayout( frame );
	grid->setAlignment( Qt::AlignmentFlag::AlignTop );
	grid->setColumnStretch( 0, 111 );
	grid->setColumnStretch( 1, 333 );
	return std::pair( notebook->addWidget( frame ), grid );
}

class PreferenceTreeGroup : public PreferenceGroup
{
	Dialog& m_dialog;
	QStackedWidget* m_notebook;
	QStandardItemModel* m_model;
	QStandardItem *m_group;
public:
	PreferenceTreeGroup( Dialog& dialog, QStackedWidget* notebook, QStandardItemModel* model, QStandardItem *group ) :
		m_dialog( dialog ),
		m_notebook( notebook ),
		m_model( model ),
		m_group( group ){
	}
	PreferencesPage createPage( const char* treeName, const char* frameName ) override {
		const auto [ pageIndex, layout ] = PreferencePages_addPage( m_notebook, frameName );
		PreferenceTree_appendPage( m_model, m_group, treeName, pageIndex );
		return DialogPage( m_dialog, layout );
	}
};

class DialogPreferenceTree : public PreferenceTree
{
	Dialog& m_dialog;
	QStackedWidget* m_notebook;
	QStandardItemModel* m_model;
	std::unique_ptr<PreferenceTreeGroup> m_group;
public:
	DialogPreferenceTree( Dialog& dialog, QStackedWidget* notebook, QStandardItemModel* model ) :
		m_dialog( dialog ), m_notebook( notebook ), m_model( model ){
	}
	PreferencesPage createTopPage( const char* treeName, const char* frameName ) override {
		const auto [ pageIndex, layout ] = PreferencePages_addPage( m_notebook, frameName );
		QStandardItem *item = PreferenceTree_appendPage( m_model, m_model->invisibleRootItem(), treeName, pageIndex );
		m_group = std::make_unique<PreferenceTreeGroup>( m_dialog, m_notebook, m_model, item );
		return DialogPage( m_dialog, layout );
	}
	PreferenceGroup& group() override {
		return *m_group;
	}
};

void PrefsDialogWindow::BuildDialog(){
	GetWidget()->setWindowTitle( RADIANT_APP_NAME " Preferences" );

	{
		auto *grid = new QGridLayout( GetWidget() );
		grid->setSizeConstraint( QLayout::SizeConstraint::SetFixedSize );
		{
			auto *buttons = new QDialogButtonBox( QDialogButtonBox::StandardButton::Ok | QDialogButtonBox::StandardButton::Cancel );
			grid->addWidget( buttons, 1, 1 );
			QObject::connect( buttons, &QDialogButtonBox::accepted, GetWidget(), &QDialog::accept );
			QObject::connect( buttons, &QDialogButtonBox::rejected, GetWidget(), &QDialog::reject );
			QObject::connect( buttons->addButton( "Clean", QDialogButtonBox::ButtonRole::ResetRole ), &QPushButton::clicked, [this](){ OnButtonClean( this ); } );
		}

		{
			{
				// prefs pages notebook
				m_notebook = new QStackedWidget;
				grid->addWidget( m_notebook, 0, 1 );
				{
					m_treeview = new QTreeView;
					m_treeview->setHeaderHidden( true );
					m_treeview->setEditTriggers( QAbstractItemView::EditTrigger::NoEditTriggers );
					m_treeview->setUniformRowHeights( true ); // optimization
					m_treeview->setHorizontalScrollBarPolicy( Qt::ScrollBarPolicy::ScrollBarAlwaysOff );
					m_treeview->setSizeAdjustPolicy( QAbstractScrollArea::SizeAdjustPolicy::AdjustToContents ); // scroll area will inherit column size
					m_treeview->setSizePolicy( QSizePolicy::Policy::Fixed, m_treeview->sizePolicy().verticalPolicy() );
					m_treeview->header()->setStretchLastSection( false ); // non greedy column sizing; + QHeaderView::ResizeMode::ResizeToContents = no text elision 🤷‍♀️
					m_treeview->header()->setSectionResizeMode( QHeaderView::ResizeMode::ResizeToContents );
					grid->addWidget( m_treeview, 0, 0, 2, 1 );

					// store display name in column #0 and page index in data( Qt::ItemDataRole::UserRole )
					auto *model = new QStandardItemModel( m_treeview );
					m_treeview->setModel( model );

					QObject::connect( m_treeview->selectionModel(), &QItemSelectionModel::currentChanged, [this]( const QModelIndex& current ){
						m_notebook->setCurrentIndex( current.data( Qt::ItemDataRole::UserRole ).toInt() );
					} );

					{
						DialogPreferenceTree tree( *this, m_notebook, model );
						PreferencesDialog_constructTree( tree );
					}
					// convenience calls
					m_treeview->expandAll();
					m_treeview->setCurrentIndex( m_treeview->model()->index( 0, 0 ) );
				}
			}
		}
	}
}

void PrefsDialogWindow::PostModal( QDialog::DialogCode code ){
	if ( code == QDialog::DialogCode::Accepted ) {
		Preferences_Save();
		UpdateAllWindows();
	}
}

void PreferencesDialog_constructWindow( QWidget* main_window ){
	g_PrefsDialogWindow.Create( main_window );
}
void PreferencesDialog_destroyWindow(){
	g_PrefsDialogWindow.Destroy();
}


void PreferencesDialog_showDialog(){
	//if ( ConfirmModified( "Edit Preferences" ) && g_Preferences.DoModal() == eIDOK ) {
	g_PrefsDialogWindow.m_treeview->setFocus(); // focus tree to have it immediately available for text search
	if ( g_PrefsDialogWindow.DoModal() == QDialog::DialogCode::Accepted ) {
		if ( !g_restart_required.empty() ) {
			auto message = StringStream( "Preference changes require a restart:\n\n" );
			for ( const auto *i : g_restart_required )
				message << i << '\n';
			g_restart_required.clear();
			message << "\nRestart now?";

			if( ui_messageBox( message, "Restart is required", EMessageBoxType::Question ) == eIDYES )
				Radiant_Restart();
		}
	}
}





