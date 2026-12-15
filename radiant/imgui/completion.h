/*
   Text entries completing texture and shader names, as the Qt editor's completer (textureentry.h).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "imgui.h"

#include <cstddef>

enum class NameList
{
	textures,   ///< loaded textures and shaders under textures/, without that prefix (TextureNameList)
	allShaders, ///< shaders and loaded textures, full names (AllShadersNameList)
	shaders,    ///< shaders, full names (ShaderList)
};

/// is \p name in the list, ignoring case?
bool NameList_contains( NameList names, const char* name );

/// Places the next window, a list of \p size, under a line of text from \p top to \p bottom at \p x, or above
/// it without room below. The list may reach out of the text's window \p viewport where windows can.
void setNextListPlace( const ImGuiViewport* viewport, float x, float top, float bottom, ImVec2 size );

/// ImGui::InputText offering the names of \p names that start with the typed text (ignoring case) in a
/// list under the entry, shown after typing. Up / Down select a name, Return or a click takes it: it
/// replaces the text in \p buffer and the entry is left. \p filter is a character filter
/// (ImGuiInputTextFlags_CallbackCharFilter); other callbacks are not supported. \p hint is shown while the
/// entry is empty. Returns what InputText returns, or true when a name was taken.
bool InputTextCompleted( const char* label, char* buffer, std::size_t size, NameList names,
                         ImGuiInputTextFlags flags = 0, ImGuiInputTextCallback filter = nullptr, const char* hint = nullptr );
