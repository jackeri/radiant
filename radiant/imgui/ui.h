/*
   The ImGui editor's window and frame loop, shared by its source files.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include <functional>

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

// mainwindow.cpp
/// draws the main window contents: dock space, status bar, console, modal dialogs
void MainWindow_draw();
/// the main window lost the input focus (releases frozen pointers)
void MainWindow_focusLost();
