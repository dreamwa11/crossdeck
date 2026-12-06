#pragma once

// The pieces CrossDeck's screens are drawn from: a card with a corner index, the
// double frame that marks a selection, a book's cover, and the bottom bars.
// Plain GfxRenderer calls, black on white, nothing grey: the panels these run
// on draw menus in one bit.

#include <GfxRenderer.h>
#include <Icon.h>

#include <string>
#include <vector>

#include "RecentBooksStore.h"
#include "components/themes/BaseTheme.h"  // Rect

namespace deck {

// A playing card's rank for position `i`: A, 2 .. 10, J, Q, K, and round again.
const char* rankFor(int i);

// `icon` at `scale` times its size, pixel for pixel.
void drawIcon(const GfxRenderer& renderer, const freeink::Icon& icon, int x, int y, int scale = 1);

// A card: a rounded frame with a second, finer one inside it, and `rank` in the
// top-left corner when given. White inside; whatever goes on it is the caller's.
void drawCard(const GfxRenderer& renderer, const Rect& r, const char* rank, bool selected);

// The selection: a heavy frame with a second one standing off it.
void drawSelection(const GfxRenderer& renderer, const Rect& r, int radius = 10);

// A book's cover thumb (generated at `thumbHeight`) filling `slot`, or a drawn
// stand-in, framed.
void drawCover(const GfxRenderer& renderer, const RecentBook& book, const Rect& slot, int thumbHeight);

// A progress bar: an outlined track, filled to `percent`.
void drawProgress(const GfxRenderer& renderer, int x, int y, int w, int percent);

// Text centred in a box, cut to fit.
void drawCentered(const GfxRenderer& renderer, int font, const Rect& box, const char* text, bool bold = false);

// Small capitals over a section: "YOUR HAND", "ALSO OPEN".
void drawLabel(const GfxRenderer& renderer, int x, int y, const char* text);

// A name in at most `maxLines` lines of `width`, for a card. Words wrap at
// spaces; a word too wide for a line breaks after an "&", "/" or "-" in it,
// and only failing that is hyphenated, keeping three letters on each side.
std::vector<std::string> wrapName(const GfxRenderer& renderer, int font, const char* name, int width, int maxLines);

// Title Case for a shelf title kept in capitals: "JOKER JAILBREAK" reads
// "Joker Jailbreak", "D&DIAGRAMS" reads "D&Diagrams".
void titleCase(const char* in, char* out, int size);

// --- The bottom bar ----------------------------------------------------------

// Where a tap or a selection on the bar leads.
enum class Target : int8_t { None = -1, Library, GamesApps, Settings, Read, Play, Tools };

// The bar's height, and the y it starts at on a screen `screenHeight` tall.
int barHeight();
int barTop(const GfxRenderer& renderer);

// How many selectable places the bar has, and what place `i` leads to. Suit
// tabs leave out the tab the screen already is; Home is none of them, so it
// has all four. Read is the Library.
int barCount(Target current);
Target barTarget(int i, Target current);

// Draws the bar the settings ask for. `current` is the suit tab this screen is
// (Read on Home, Play or Tools on Games & Apps), `selected` a place in it or -1.
void drawBar(const GfxRenderer& renderer, Target current, int selected);

// What the bar has under (x, y), as last drawn.
Target barAt(int x, int y);

}  // namespace deck
