/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "qerplugin.h" // EMessageBoxType, EMessageBoxReturn
#include "math/vectorfwd.h"
#include "string/stringfwd.h"

// Dialogs the core uses. Each UI implements them, over its main window.

EMessageBoxReturn ui_messageBox( const char* text, const char* title = RADIANT_APP_NAME, EMessageBoxType type = EMessageBoxType::Info, int buttons = 0 );

enum class ESaveChanges { save, discard, cancel };
/// Asks whether to save changes before continuing (Save / Discard / Cancel).
ESaveChanges ui_saveChangesDialog( const char* title, const char* text );

/// Fills the dialog functions of the plugin API; its window handles are the UI's.
void PluginAPI_setDialogs( struct _QERFuncTable_1& table );

/// Returns null if cancelled. See PFN_QERAPP_FILEDIALOG for the arguments.
const char* ui_fileDialog( bool open, const char* title, const char* path = nullptr, const char* pattern = nullptr, bool want_load = false, bool want_import = false, bool want_save = false );

/// Returns true if the user accepted; \p color is the initial and the chosen colour.
bool ui_colorDialog( Vector3& color, const char* title = "Choose Color" );

bool DoLightIntensityDlg( int *intensity );
void DoShaderInfoDlg( const char* name, const char* filename, const char* title );
void DoShaderView( const char *shaderFileName, const char *shaderName, bool external_editor );
void DoInstallDevFilesDlg( const char *enginePath );

enum class EBrushPrefab;
enum class EPatchPrefab;
void DoNewPatchDlg( EPatchPrefab prefab, int minrows, int mincols, int defrows, int defcols, int maxrows, int maxcols );
void DoCapDlg();
void DoPatchDeformDlg();
void DoPatchThickenDlg();
/// Asks for the settings of a new terrain in place of the selected brushes, or of the selected terrain. ImGui editor only.
void DoNewTerrainDlg();
void DoTerrainFromGroundDlg();
void DoTerrainSettingsDlg();
void DoTerrainImportDlg();
void DoTerrainExportDlg();
void DoSides( EBrushPrefab type );
void DoAbout();
void DoMapInfo();
/// Asks for the OpenGL font (a font file) and its size.
bool OpenGLFont_dialog( const char* font, const int size, CopiedString &newfont, int &newsize );
void CSG_Tool();
/// Tool windows rotating / scaling the selection by typed values.
void DoRotateDlg();
void DoScaleDlg();
/// Selects a brush by entity and brush number.
void DoFind();

/// Command running the external shader editor (preference).
extern CopiedString g_TextEditor_editorCommand;
