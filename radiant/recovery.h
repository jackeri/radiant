/*
   Recovery of unsaved work after the editor ended without closing properly.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

/// Before the first map is opened: if an earlier session ended badly with unsaved changes, asks whether to
/// open the copy of them. Returns true if it opened one.
bool Recovery_offer();
/// the copy is being loaded under its own name, before it gets the map's
bool Recovery_opening();
/// starts this session's record and installs the crash handlers
void Recovery_begin();
/// the editor closes properly: removes the record
void Recovery_end();
/// once a second: keeps the record's map name, forgets the copy when the map has no unsaved changes
void Recovery_check();
/// the unsaved changes of the map were written to \p copy (autosave, snapshot)
void Recovery_setCopy( const char* copy );
/// The editor is about to die: writes the unsaved changes to a file of their own, once.
void Recovery_emergencySave();
