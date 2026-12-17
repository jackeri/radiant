#pragma once

class MapCheck;

/// registers the command and preferences
void ProblemList_construct();
/// starts watching the map
void ProblemList_create();
/// a key of an entity changed
void ProblemList_keyValueChanged();
void ProblemList_draw();
/// for plugins
void ProblemList_addCheck( MapCheck& check );
void ProblemList_removeCheck( MapCheck& check );
