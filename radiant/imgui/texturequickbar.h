/*
   The texture browser's quick bar: favourite and recently used textures above the textures.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

void TextureQuickBar_construct();
void TextureQuickBar_destroy();
/// once a frame: notices the browser's selected texture changing (the recent list)
void TextureQuickBar_update();
/// the bar, at the cursor, the width of the window; nothing if it is hidden or empty
void TextureQuickBar_draw();
/// View menu item: show the bar
void TextureQuickBar_menuItem();
bool TextureQuickBar_isFavourite( const char* shader );
void TextureQuickBar_setFavourite( const char* shader, bool favourite );
