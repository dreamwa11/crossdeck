#pragma once

// CrossDeck's Home, drawn and answered for HomeActivity while CrossDeck is the
// UI theme: the open books (Hand of books or Lead and row), your four shortcuts
// as a hand of cards, and the bottom bar.
//
// HomeActivity keeps what it owns -- the recent books, their cover thumbs, the
// selection index, the activity switches -- and hands them in; this decides
// what goes where and what a press or a tap means.
//
// The selection runs books first, then shortcuts, then the bar's places.

#include <vector>

#include "RecentBooksStore.h"

class GfxRenderer;
class MappedInputManager;

namespace deckhome {

// The height the cover thumbs are generated at: the front card's.
constexpr int kThumbHeight = 226;

// What Home should do after input.
struct Action {
  enum Kind { None, Redraw, Book, Shortcut, Library, GamesApps, Tools, Settings } kind = None;
  int a = 0;  // Book: the book; Shortcut: the folder
  int b = 0;  // Shortcut: the item
};

void render(const GfxRenderer& renderer, const std::vector<RecentBook>& books, int& selector);
Action input(MappedInputManager& mappedInput, const std::vector<RecentBook>& books, int& selector);

}  // namespace deckhome
