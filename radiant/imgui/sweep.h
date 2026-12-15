#pragma once

/// Sweep tool: brushes that carry the selected faces on around a bend, an S-bend or a spiral stair.

/// registers the command "ToggleSweep" and the preferences
void Sweep_construct();
/// starts and stops showing the preview in the views
void Sweep_create();
void Sweep_destroy();
void Sweep_draw();
