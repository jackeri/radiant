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

EMessageBoxReturn ui_messageBox( const char* text, const char* title = "NetRadiant", EMessageBoxType type = EMessageBoxType::Info, int buttons = 0 );

/// Returns null if cancelled. See PFN_QERAPP_FILEDIALOG for the arguments.
const char* ui_fileDialog( bool open, const char* title, const char* path = nullptr, const char* pattern = nullptr, bool want_load = false, bool want_import = false, bool want_save = false );

/// Returns true if the user accepted; \p color is the initial and the chosen colour.
bool ui_colorDialog( Vector3& color, const char* title = "Choose Color" );

bool DoLightIntensityDlg( int *intensity );
void DoShaderInfoDlg( const char* name, const char* filename, const char* title );
void DoShaderView( const char *shaderFileName, const char *shaderName, bool external_editor );
void DoInstallDevFilesDlg( const char *enginePath );

enum class EBrushPrefab;
void DoSides( EBrushPrefab type );
void DoAbout();

/// Command running the external shader editor (preference).
extern CopiedString g_TextEditor_editorCommand;
