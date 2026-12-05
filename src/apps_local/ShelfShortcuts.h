#pragma once

// Home's shortcut row: four games or apps one tap from Home, under the menu.
// Fork-local, drawn into the space Home leaves for it.
//
// Two modes, picked in Settings > Display > Home Shortcuts (homerow/): FAVOURITES (the default), the items
// chosen there in their order; or RECENT, the ones opened most recently. A
// short RECENT row is topped up from the start of GAMES; a short FAVOURITES row
// is topped up from what was opened last, or left with empty spots.
//
// Kept in /.crosspoint/shelf-favorites.cfg: "favorites" or "recent" on the
// first line, then "fill" or "empty" after a space and " off" when the row is hidden, then a favourite's title per
// line. Titles, not rows, for the reason ShelfHidden.h gives. No file means favourites, starting with Tabletop.

class GfxRenderer;

namespace shelfshortcuts {

// The height Home leaves under its menu for the row.
int reserve();
// Draw into the given box and remember where each tile went.
void draw(GfxRenderer& renderer, int x, int y, int w, int h);
// The shortcut under a tap, if any; opens nothing.
bool hit(int x, int y, int& folder, int& item);
// The row's items, as folder and item indexes, without drawing them; how many
// (up to 4). For a Home that draws the row its own way (CrossDeck's).
int pickItems(int* folders, int* items);

// The row can be switched off; Home then gives its space back to the menu.
bool enabled();
void setEnabled(bool on);

constexpr int kFavorites = 4;
bool favoritesMode();
void setFavoritesMode(bool on);
// Whether favourites mode fills its empty spots with recent items.
bool fillEmpty();
void setFillEmpty(bool on);
int favoriteCount();
const char* favoriteTitle(int i);
// Where `title` stands among the favourites, 0-based, or -1.
int favoriteIndex(const char* title);
// Add it at the end, or take it out. Adding to a full row changes nothing and
// returns false.
bool toggleFavorite(const char* title);

}  // namespace shelfshortcuts
