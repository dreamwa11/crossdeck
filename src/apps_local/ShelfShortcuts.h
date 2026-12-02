#pragma once

// Home's shortcut row: the games and apps opened most recently, one tap from
// Home, under the menu. Fork-local, drawn into the space Home leaves for it.
// Topped up from the start of GAMES when fewer have been opened.

class GfxRenderer;

namespace shelfshortcuts {

// The height Home leaves under its menu for the row.
int reserve();
// Draw into the given box and remember where each tile went.
void draw(GfxRenderer& renderer, int x, int y, int w, int h);
// The shortcut under a tap, if any; opens nothing.
bool hit(int x, int y, int& folder, int& item);

}  // namespace shelfshortcuts
