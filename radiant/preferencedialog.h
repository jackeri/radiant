/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

// Qt preferences dialogs.

#include "preferences.h"
#include "dialog.h"

#include <memory>

/// Builds a preferences page into a grid of a Dialog.
class DialogPageBuilder final : public PreferencesPageBuilder
{
	Dialog& m_dialog;
	QGridLayout* m_grid;
	static PreferenceItem* item( QWidget* widget ){
		return reinterpret_cast<PreferenceItem*>( widget );
	}
public:
	DialogPageBuilder( Dialog& dialog, QGridLayout* grid ) : m_dialog( dialog ), m_grid( grid ){
	}
	PreferenceItem* appendCheckBox( const char* name, const char* flag, const BoolImportCallback& importCallback, const BoolExportCallback& exportCallback ) override;
	PreferenceItem* appendCombo( const char* name, StringArrayRange values, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ) override;
	PreferenceItem* appendDeferredCombo( const char* name, const Callback<StringArrayRange()>& values, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ) override;
	PreferenceItem* appendSlider( const char* name, int lower, int upper, int step_increment, int page_increment, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ) override;
	PreferenceItem* appendSlider( const char* name, double lower, double upper, double step_increment, double page_increment, const FloatImportCallback& importCallback, const FloatExportCallback& exportCallback ) override;
	PreferenceItem* appendRadio( const char* name, StringArrayRange names, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ) override;
	PreferenceItem* appendRadioIcons( const char* name, StringArrayRange icons, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ) override;
	PreferenceItem* appendEntry( const char* name, const StringImportCallback& importCallback, const StringExportCallback& exportCallback ) override;
	PreferenceItem* appendPathEntry( const char* name, bool browse_directory, const StringImportCallback& importCallback, const StringExportCallback& exportCallback ) override;
	PreferenceItem* appendSpinner( const char* name, int lower, int upper, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ) override;
	PreferenceItem* appendSpinner( const char* name, double lower, double upper, const FloatImportCallback& importCallback, const FloatExportCallback& exportCallback, int decimals ) override;
	void connectToggleDependency( PreferenceItem* dependent, PreferenceItem* toggle ) override;
};

inline PreferencesPage DialogPage( Dialog& dialog, QGridLayout* grid ){
	return PreferencesPage( std::make_shared<DialogPageBuilder>( dialog, grid ) );
}

/// The Qt widget of a preferences item, as DialogPageBuilder returns it.
template<typename Widget>
Widget* PreferenceItem_widget( PreferenceItem* item ){
	return reinterpret_cast<Widget*>( item );
}

void PreferencesDialog_constructWindow( QWidget* main_window );
void PreferencesDialog_destroyWindow();
