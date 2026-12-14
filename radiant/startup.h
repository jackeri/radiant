/*
   Editor startup and shutdown, shared by the Qt and ImGui editors. Each main() calls, in order:
   Startup_begin, (UI toolkit setup, splash), Startup_core, (main window), Startup_openMap, (event loop),
   Shutdown_map, (delete the main window), Shutdown_core.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

/// streams, debug message handler, environment, paths, version check, log file; false: quit
bool Startup_begin( int argc, char* argv[] );
/// global preferences, game selection, preferences, modules
void Startup_core();
/// opens the map from the command line, the last map or a new one
void Startup_openMap();
/// frees the map, remembers it as the last map
void Shutdown_map();
/// modules, log file
void Shutdown_core();
