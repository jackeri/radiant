/*
   Command records shared by the command registry (radiant/commands.cpp) and the UI.
   No UI toolkit dependency.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */


#pragma once

/// Lets Qt's event loop run the main loop timers (mainloop.h); call once, after the QApplication exists.
void MainLoop_connectQt();
