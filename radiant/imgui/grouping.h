#pragma once

struct ImVec2;

/// The user interface of the groups (radiant/groups.h): the dialog for their names and the strip in the views.

/// registers the commands "GroupCreate" and "GroupRename", those of terrain and those of Groups_construct()
void Grouping_construct();
void Grouping_draw();
/// the strip with the name of the open or selected group, in the top left corner of a view at \p pos;
/// returns true while the pointer is over its button. To be called before the view takes the mouse.
bool Grouping_drawStrip( const ImVec2& pos, const ImVec2& size, bool camera );
/// the selection is one closed group
bool Grouping_isGroupSelected();
