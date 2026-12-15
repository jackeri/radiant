#pragma once

/// Search window: the entities whose properties meet some conditions.

/// registers the command "SearchEntities" and the preference
void Search_construct();
/// starts watching the map
void Search_create();
/// a key of an entity changed
void Search_keyValueChanged();
void Search_draw();
