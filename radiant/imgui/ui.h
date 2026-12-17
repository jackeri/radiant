/*
   The ImGui editor's window and frame loop, shared by its source files.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include <functional>
#include <string>

struct GLFWwindow;

/// the main window; null before it is created
GLFWwindow* UI_window();
/// draws at least one more frame soon (wakes the main loop)
void UI_requestFrame();
/// runs one frame: events already polled; draws the windows and swaps
void UI_frame();
/// true between ImGui::NewFrame() and ImGui::Render(): no nested frame (modal) can run
bool UI_inFrame();
/// runs \p call after the current frame (or now, outside a frame): for commands that open modal dialogs
void UI_postCall( std::function<void()> call );
/// Runs frames until \p done returns true: the loop of a modal dialog drawn by UI_frame(). Returns false if
/// it could not run (no window yet, or called inside a frame).
bool UI_runModal( const std::function<bool()>& done );
/// Runs a modal dialog of size \p width x \p height (first use; then as the user left it). \p draw draws
/// its contents every frame and returns non-zero to close it with that value; closing the window
/// returns \p cancelValue (non-zero), as does a failure to run.
int UI_dialog( const char* title, float width, float height, std::function<int()> draw, int cancelValue );

// mainwindow.cpp
/// draws the main window contents: dock space, status bar, console, modal dialogs
void MainWindow_draw();
/// the main window lost the input focus (releases frozen pointers)
void MainWindow_focusLost();

// viewports.cpp: ImGui windows outside the main window, each in a system window of its own
/// after the ImGui backends are initialized
void Viewports_install();
/// the preference and its toggle (View > Layout)
void Viewports_construct();
/// before ImGui::NewFrame(): on or off, as set
void Viewports_newFrame();
/// after the main window is drawn: updates and draws the other windows
void Viewports_render();
/// some ImGui window is in a window of its own
bool Viewports_detached();
/// one of the editor's windows has the keyboard focus
bool UI_focused();
/// after events: notices that the editor got or lost the focus
void Viewports_updateFocus();
/// the pointer moved over one of the windows since the last call
bool Viewports_pointerMoved();
bool Viewports_mouseButtonsDown();
/// the window of an ImGui viewport (ImGuiID)
GLFWwindow* Viewports_window( unsigned id );
/// Hides the pointer and locks it to \p window (of ImGui's \p viewport), which gets the focus. For ImGui the
/// pointer stays where it is, so that clicks go to the view that locked it.
void Viewports_capturePointer( GLFWwindow* window, unsigned viewport );
/// the locked pointer's motion since the last call, whole logical pixels
void Viewports_capturedMotion( int& x, int& y );
/// between the GLFW backend's new frame and ImGui::NewFrame()
void Viewports_platformFrame();
/// shows the pointer again, where it was locked
void Viewports_releasePointer();

// menus.cpp
/// records the main menu (after the commands and the user's shortcuts) and activates its shortcuts
void MainMenu_create();
/// draws the main menu bar
void MainMenu_draw();
/// shortcut as shown in menus ("Cmd+S" on macOS)
std::string Shortcut_displayText( const class Shortcut& shortcut );

/// shows a message without the window of the editor, which does not exist yet or any more
void UI_systemMessage( const char* title, const char* text );

/// the editor's name: the window title, the taskbar (Windows, Linux); on macOS the bundle's name (Info.plist)
constexpr const char* UI_appName = RADIANT_APP_NAME;
/// the interface font's size, pixels
constexpr float UI_fontSize = 16;
/// The GL font (texture names, 2D view coordinates...) is sized in points as in the Qt editor, where it was
/// small and hard to read (8 pt: 8 pixels on macOS, which counts 72 points per inch, 11 elsewhere). Here a
/// point counts as at 96 per inch everywhere, then scales as the interface font did against Qt's (13
/// pixels on macOS, 12 elsewhere): 8 pt is 13-14 pixels, a little under the interface's 16.
#if defined( __APPLE__ )
constexpr float UI_glFontScale = 96.f / 72 * UI_fontSize / 13;
#else
constexpr float UI_glFontScale = UI_fontSize / 12; // glfont_create counts 96 per inch here already
#endif

// appicon.cpp
/// the application's icon (Dock icon on macOS, window icon elsewhere), from bitmaps/radiant.ico as Qt's
void AppIcon_set( struct GLFWwindow* window );

// openfiles.cpp: maps dropped on the window, or (macOS) opened from Finder and the Dock
/// before glfwInit (macOS: receives the maps the system opens with the editor)
void OpenFiles_install();
/// after the main window is made: maps dropped on it
void OpenFiles_installDrop( struct GLFWwindow* window );
/// before Startup_openMap: a map that launched the editor is opened in place of the last one
void OpenFiles_takeStartupMap();
/// in the main loop, outside frames: opens a received map (after the save question)
void OpenFiles_process();
/// \p path (if it is a file) goes to the system's recent documents (macOS: the Dock menu)
void OpenFiles_noteRecent( const char* path );

// main.cpp
/// ImGui's monospace font (the text editor)
struct ImFont* UI_monospaceFont();

// commandpalette.cpp: finds and runs commands by name
void CommandPalette_construct();
void CommandPalette_draw();

// toolbar.cpp: the main toolbar and the plugins' buttons under the menu bar, the filter toolbar on the right
void Toolbar_create();
void Toolbar_destroy();
void Toolbar_draw();
/// after the status bar: the strip ends above it
void FilterToolbar_draw();
/// the icons are made again (the theme changed)
void Toolbar_iconsChanged();
/// A button showing \p icon (an .svg of the bitmaps folders, by name) \p size logical pixels square, in the
/// pressed colour when \p selected; a text button showing \p fallback if there is no such icon.
bool UI_iconButton( const char* id, const char* icon, float size, bool selected, const char* fallback );
/// \p icon (as UI_iconButton's) \p size logical pixels square; returns false (and draws nothing) if there is none
bool UI_icon( const char* icon, float size );

// theme.cpp
/// sets ImGui's colours of the chosen GUI theme
void Theme_apply();
/// the theme uses the icons for light backgrounds
bool Theme_lightIcons();
/// the toolbars' buttons have a background only when switched on or under the pointer
bool Theme_flatToolbars();

// shortcuts.cpp
/// runs the shortcuts and key events of the keys pressed and released in this frame
void Shortcuts_frame();
/// releases the held keys of key events (the window lost the focus)
void Shortcuts_releaseAll();
/// a panel takes \p key (an ImGuiKey) in this frame: it is no shortcut in the next frame
void Shortcuts_reserveKey( int key );
/// the key pressed in this frame with the modifiers held; invalid if none (modifier keys alone are none)
class Shortcut Shortcuts_pressed();

// texturebrowser.cpp
/// the texture browser window: made after the views, destroyed before them
void TextureWindow_construct();
void TextureWindow_destroy();
void TextureWindow_draw();
void TextureWindow_focusLost();
/// Maximize view: the texture browser over the whole work area
bool TextureWindow_hovered();
bool TextureWindow_maximized();
void TextureWindow_setMaximized( bool maximized );

// entityinspector.cpp
void EntityInspector_create();
void EntityInspector_draw();
/// the selection or a key of an entity changed: the inspector reads the key values again
void EntityInspector_keyValueChanged();

// build.cpp
/// the build messages of the last compile, while shown
void FeedbackWindow_draw();

// surfaceinspector.cpp
void SurfaceInspector_create();
/// the surface inspector window, while shown (SurfaceInspector_toggleShown)
void SurfaceInspector_draw();

// filedialog.cpp
/// Asks for a folder, starting at \p path; null if cancelled. The path ends with a slash.
const char* UI_folderDialog( const char* title, const char* path );

// layers.cpp
/// the layers window while shown, and the "move to layer" menu (Shift+Q)
void LayersWindow_draw();

// tooldialogs.cpp
/// the tool windows: find / replace textures, arbitrary rotation and scale
void ToolDialogs_draw();

// plugins.cpp
/// starts the plugins (their commands); before the shortcuts are loaded
void Plugins_init();
void Plugins_connectShortcuts();
void PluginsMenu_construct( class Menu& bar );
/// View > Layout: arrangements of the views and panels like the Qt editor's window layouts (mainwindow.cpp)
void ViewLayout_menu( class Menu& view );
/// the plugins' windows (UIForm)
void PluginWindows_draw();

// shadereditor.cpp
void ShaderEditor_draw();

// modelbrowser.cpp
void ModelWindow_construct();
void ModelWindow_destroy();
void ModelWindow_focusLost();
void ModelWindow_draw();

// entitymenu.cpp
/// the entity menu of the views, while open
void EntityMenu_draw();

// entitylist.cpp
/// the entity list window, while shown (EntityList_toggleShown)
void EntityList_draw();
