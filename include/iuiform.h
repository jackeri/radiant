/*
   Dialog contents for plugins, without a UI toolkit.

   A plugin describes a dialog as a draw function taking a UIForm. The editor calls it on every frame while
   the dialog is shown, and each UIForm call shows one widget at that point and reports what the user did
   (immediate mode). The values live in the plugin; a widget shows the value passed and changes it in place.

       GlobalRadiant().m_pfnFormDialog( "Make Stairs", [&]( UIForm& form ){
           form.intEntry( "Height", height, 1, 4096 );
           form.checkbox( "Use detail brushes", detail );
           return form.okCancel();
       } );

   Labels: text after "##" is not shown; it only makes a label unique ("Color##3d" and "Color##2d").
   Widgets get the label on their right, as one column; widths are in the size of the font (em).

   Modal dialogs (message box, file dialog, m_pfnFormDialog) cannot open while a frame is drawn, which
   is when a draw function runs: open them from UIForm::post(). Changing the scene directly is fine.

   Raw ImGui: imguiContext() is the editor's ImGuiContext*. A plugin that links the same Dear ImGui version
   (libs/imgui) can call ImGui::SetCurrentContext( ( ImGuiContext* )form.imguiContext() ) and then use ImGui
   directly inside its draw function.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "generic/vector.h"
#include "string/string.h"

#include <functional>
#include <vector>

class UIForm
{
public:
	virtual ~UIForm() = default;

	// ---- text and layout
	/// wrapped text
	virtual void label( const char* text ) = 0;
	/// a line; with \p title: a titled section
	virtual void separator( const char* title = nullptr ) = 0;
	/// the next widget goes on the same line
	virtual void sameLine() = 0;
	/// width of the next widget in em; negative: up to that much less than the rest of the line
	virtual void nextWidth( float ems ) = 0;
	/// tooltip of the widget just shown
	virtual void tooltip( const char* text ) = 0;
	/// a titled, indented group up to endGroup(); with \p enabled: a check box in the title switches
	/// it on and off (its contents are then disabled); true if \p enabled was changed
	virtual bool beginGroup( const char* title, bool* enabled = nullptr ) = 0;
	virtual void endGroup() = 0;
	/// widgets up to endDisabled() are greyed out and do not react
	virtual void beginDisabled( bool disabled ) = 0;
	virtual void endDisabled() = 0;

	// ---- widgets: true when the user changed the value or clicked
	virtual bool button( const char* label ) = 0;
	virtual bool checkbox( const char* label, bool& value ) = 0;
	/// one radio button of a group sharing \p value: selected when value == buttonValue
	virtual bool radio( const char* label, int& value, int buttonValue ) = 0;
	virtual bool combo( const char* label, int& index, const std::vector<CopiedString>& items ) = 0;
	/// a combo box with an entry: the text can be typed or picked from \p items
	virtual bool comboEntry( const char* label, CopiedString& value, const std::vector<CopiedString>& items ) = 0;
	virtual bool intEntry( const char* label, int& value, int min, int max, int step = 1 ) = 0;
	/// \p step 0: no -/+ buttons
	virtual bool floatEntry( const char* label, float& value, float min, float max, float step = 0, const char* format = "%.3g" ) = 0;
	virtual bool slider( const char* label, int& value, int min, int max, const char* format = "%d" ) = 0;
	virtual bool floatSlider( const char* label, float& value, float min, float max, const char* format = "%.3g" ) = 0;
	/// a text entry; true when the text was edited and the entry left (or Return pressed)
	virtual bool textEntry( const char* label, CopiedString& value ) = 0;
	/// a text entry with a "..." button opening a file dialog (\p pattern as in the file dialog of the
	/// plugin API) or a folder dialog (pattern null); true when the path changed
	virtual bool pathEntry( const char* label, CopiedString& value, const char* pattern, bool open = true ) = 0;
	virtual bool colour( const char* label, Vector3& value ) = 0;
	/// a list of \p rows rows; \p selected is the selected index, -1 for none
	virtual bool list( const char* label, int& selected, const std::vector<CopiedString>& items, int rows ) = 0;
	/// a table of \p rows (cells as text) under the headers \p columns, \p visibleRows high; a click on a
	/// header sorts by that column (numbers as numbers), first by \p sortColumn; a click on a row or the
	/// Up / Down keys select it: \p selected is its index in \p rows, -1 for none; true when it changed
	virtual bool table( const char* label, const std::vector<CopiedString>& columns, const std::vector<std::vector<CopiedString>>& rows,
	                    int& selected, int visibleRows, int sortColumn = 0, bool sortDescending = false ) = 0;
	/// OK and Cancel buttons (Return and Escape do the same): eIDOK, eIDCANCEL or 0 (EMessageBoxReturn)
	virtual int okCancel( const char* ok = "OK", const char* cancel = "Cancel" ) = 0;

	// ---- other
	/// runs \p call after the frame: for modal dialogs
	virtual void post( std::function<void()> call ) = 0;
	/// the editor's ImGuiContext*, for plugins that use ImGui directly
	virtual void* imguiContext() = 0;
};

/// Shows a modal dialog drawn by \p draw until it returns non-zero; returns that value. Closing the
/// window returns eIDCANCEL. Not from inside a draw function (use UIForm::post).
typedef int ( *PFN_QERAPP_FORMDIALOG )( const char* title, const std::function<int( UIForm& )>& draw );
/// Shows the window \p id (title \p title) drawn by \p draw until it returns false or the user closes it;
/// then \p closed is called (if set; after the frame). The plugin's values persist, so it can be shown
/// again. Showing it while shown brings it to the front with the new \p draw and \p closed.
typedef void ( *PFN_QERAPP_FORMWINDOW )( const char* id, const char* title, const std::function<bool( UIForm& )>& draw, const std::function<void()>& closed );
