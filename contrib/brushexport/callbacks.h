
#pragma once

#include <string>

#ifdef RADIANT_QT
#include <QWidget>
#include <QGridLayout>
#include <QRadioButton>
#include <QPushButton>
#include <QLabel>
#include <QListWidget>
#include <QLineEdit>
#include <QCheckBox>
#include <QAction>

struct BrushexportDialog
{
	QWidget *window;
	QPushButton *b_export;
	QListWidget *t_materialist;

	QRadioButton *r_collapse;
	QRadioButton *r_collapsebymaterial;
	QRadioButton *r_nocollapse;

	QCheckBox *t_exportmaterials;
	QCheckBox *t_limitmatnames;
	QCheckBox *t_objects;
	QCheckBox *t_weld;

	QLineEdit *ed_materialname;
};

inline BrushexportDialog g_dialog{};
#endif


namespace callbacks {

#ifdef RADIANT_QT
void OnExportClicked( bool choose_path );
void OnAddMaterial();
void OnRemoveMaterial();
#endif
/// asks for the .obj to save (a file dialog: not from a form's draw function); false if cancelled
bool ChooseExportPath( void* parent );
/// the chosen .obj, empty if none yet
const std::string& ExportPath();

} // callbacks
