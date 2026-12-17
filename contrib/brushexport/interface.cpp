

#include "debugging/debugging.h"
#include "callbacks.h"
#include "plugin.h"
#include "qerplugin.h"
#include "export.h"
#include "os/path.h"
#include "string/string.h"
#include <vector>

#ifdef RADIANT_QT
#include <QEvent>
inline void qt_connect_shortcut_override( QWidget *widget ){
	class Filter : public QObject
	{
		using QObject::QObject;
	protected:
		bool eventFilter( QObject *obj, QEvent *event ) override {
			if( event->type() == QEvent::ShortcutOverride ) {
				event->accept();
				return true;
			}
			return QObject::eventFilter( obj, event ); // standard event processing
		}
	};
	widget->installEventFilter( new Filter( widget ) );
}

#include <QKeyEvent>
class Del_QListWidget : public QListWidget
{
	using QListWidget::QListWidget;
protected:
	void keyPressEvent( QKeyEvent *event ) override {
		if( event->matches( QKeySequence::StandardKey::Delete ) )
			callbacks::OnRemoveMaterial();
		QListWidget::keyPressEvent( event );
	}
};

QWidget* create_w_plugplug2(){
	auto *window = g_dialog.window = new QWidget( g_pRadiantWnd, Qt::Dialog | Qt::WindowCloseButtonHint );
	window->setWindowTitle( "BrushExport-Plugin 3.0 by namespace" );
	qt_connect_shortcut_override( window );

	{
		auto *grid = new QGridLayout( window );
		{
			auto *r_collapse = g_dialog.r_collapse = new QRadioButton( "Collapse mesh" );
			r_collapse->setToolTip( "Collapse all brushes into a single group" );
			grid->addWidget( r_collapse, 0, 0 );

			auto *r_collapsebymaterial = g_dialog.r_collapsebymaterial = new QRadioButton( "Collapse by material" );
			r_collapsebymaterial->setToolTip( "Collapse into groups by material" );
			grid->addWidget( r_collapsebymaterial, 1, 0 );

			auto *r_nocollapse = g_dialog.r_nocollapse = new QRadioButton( "Don't collapse" );
			r_nocollapse->setToolTip( "Every brush is stored in its own group" );
			grid->addWidget( r_nocollapse, 2, 0 );
			r_nocollapse->setChecked( true );
		}
		{
			auto *b_export = g_dialog.b_export = new QPushButton( "Save" );
			grid->addWidget( b_export, 0, 1 );
			b_export->setDisabled( true );
			QObject::connect( b_export, &QAbstractButton::clicked, callbacks::OnExportClicked );

			auto *b_exportAs = new QPushButton( "Save As" );
			grid->addWidget( b_exportAs, 1, 1 );
			QObject::connect( b_exportAs, &QAbstractButton::clicked, [](){
				callbacks::OnExportClicked( true );
			} );

			auto *b_close = new QPushButton( "Cancel" );
			grid->addWidget( b_close, 2, 1 );
			QObject::connect( b_close, &QAbstractButton::clicked, window, &QWidget::hide );
		}
		{
			grid->addWidget( new QLabel( "Ignored materials:" ), 3, 0, 1, 2, Qt::AlignmentFlag::AlignHCenter );
		}
		{
			auto *t_materialist = g_dialog.t_materialist = new Del_QListWidget;
			grid->addWidget( t_materialist, 4, 0, 1, 2 );
			t_materialist->setEditTriggers( QAbstractItemView::EditTrigger::DoubleClicked | QAbstractItemView::EditTrigger::EditKeyPressed );
		}
		{
			auto *ed_materialname = g_dialog.ed_materialname = new QLineEdit;
			grid->addWidget( ed_materialname, 5, 0, 1, 2 );
			QObject::connect( ed_materialname, &QLineEdit::returnPressed, callbacks::OnAddMaterial );
		}
		{
			auto *b_addmaterial = new QPushButton( "Add" );
			grid->addWidget( b_addmaterial, 6, 0 );
			QObject::connect( b_addmaterial, &QAbstractButton::clicked, callbacks::OnAddMaterial );

			auto *b_removematerial = new QPushButton( "Remove" );
			grid->addWidget( b_removematerial, 6, 1 );
			QObject::connect( b_removematerial, &QAbstractButton::clicked, callbacks::OnRemoveMaterial );
		}
		{
			auto *t_limitmatnames = g_dialog.t_limitmatnames = new QCheckBox( "Use short material names (max. 20 chars)" );
			grid->addWidget( t_limitmatnames, 7, 0, 1, 2 );

			auto *t_objects = g_dialog.t_objects = new QCheckBox( "Create (o)bjects instead of (g)roups" );
			grid->addWidget( t_objects, 8, 0, 1, 2 );

			auto *t_weld = g_dialog.t_weld = new QCheckBox( "Weld vertices" );
			grid->addWidget( t_weld, 9, 0, 1, 2 );
			t_weld->setToolTip( "inside groups/objects" );
			t_weld->setChecked( true );

			auto *t_exportmaterials = g_dialog.t_exportmaterials = new QCheckBox( "Create material information (.mtl file)" );
			grid->addWidget( t_exportmaterials, 10, 0, 1, 2 );
			t_exportmaterials->setChecked( true );
		}
	}

	return window;
}

#endif
// global main window, is 0 when not created
// spawn or unhide plugin window
// the window as a plugin form (editors with plugin forms: ImGui)
namespace
{
struct
{
	int collapse = COLLAPSE_NONE;
	bool limitMatNames = false;
	bool objects = false;
	bool weld = true;
	bool exportMaterials = true;
	std::vector<CopiedString> ignored;
	int selected = -1;
	CopiedString name;
} s_form;

void formExport(){
	StringSetWithLambda ignore( []( const std::string& lhs, const std::string& rhs )->bool{
		return string_less_nocase( lhs.c_str(), rhs.c_str() );
	} );
	for ( const CopiedString& name : s_form.ignored )
		ignore.insert( name.c_str() );
	ExportSelection( ignore, collapsemode( s_form.collapse ), s_form.exportMaterials, callbacks::ExportPath(),
	                 s_form.limitMatNames, s_form.objects, s_form.weld );
}

void formAddMaterial(){
	const char* name = path_get_filename_start( s_form.name.c_str() );
	if ( !string_empty( name ) )
		s_form.ignored.emplace_back( name );
	s_form.name = "";
}

bool drawForm( UIForm& form ){
	form.radio( "Collapse mesh", s_form.collapse, COLLAPSE_ALL );
	form.tooltip( "Collapse all brushes into a single group" );
	form.radio( "Collapse by material", s_form.collapse, COLLAPSE_BY_MATERIAL );
	form.tooltip( "Collapse into groups by material" );
	form.radio( "Don't collapse", s_form.collapse, COLLAPSE_NONE );
	form.tooltip( "Every brush is stored in its own group" );

	form.beginDisabled( callbacks::ExportPath().empty() );
	if ( form.button( "Save" ) )
		form.post( formExport );
	form.endDisabled();
	if ( !callbacks::ExportPath().empty() )
		form.tooltip( ( "ReExport to " + callbacks::ExportPath() ).c_str() );
	form.sameLine();
	if ( form.button( "Save As" ) )
		form.post( [](){
			if ( callbacks::ChooseExportPath( nullptr ) )
				formExport();
		} );
	form.sameLine();
	const bool close = form.button( "Cancel" );

	form.separator( "Ignored materials" );
	form.nextWidth( 22 );
	form.list( "##ignored", s_form.selected, s_form.ignored, 6 );
	form.nextWidth( 22 );
	if ( form.textEntry( "##name", s_form.name ) )
		formAddMaterial();
	form.tooltip( "A material to ignore (Return adds it)" );
	if ( form.button( "Add" ) )
		formAddMaterial();
	form.sameLine();
	form.beginDisabled( s_form.selected < 0 || s_form.selected >= int( s_form.ignored.size() ) );
	if ( form.button( "Remove" ) ) {
		s_form.ignored.erase( s_form.ignored.begin() + s_form.selected );
		s_form.selected = -1;
	}
	form.endDisabled();

	form.separator();
	form.checkbox( "Use short material names (max. 20 chars)", s_form.limitMatNames );
	form.checkbox( "Create (o)bjects instead of (g)roups", s_form.objects );
	form.checkbox( "Weld vertices", s_form.weld );
	form.tooltip( "inside groups/objects" );
	form.checkbox( "Create material information (.mtl file)", s_form.exportMaterials );
	return !close;
}
}

void CreateWindow(){
	if ( GlobalRadiant().m_pfnFormWindow != nullptr ) {
		GlobalRadiant().m_pfnFormWindow( "brushexport", "BrushExport-Plugin 3.0 by namespace", drawForm, {} );
		return;
	}
#ifdef RADIANT_QT
	if( g_dialog.window == nullptr )
		g_dialog.window = create_w_plugplug2();
	g_dialog.window->show();
#endif
}
