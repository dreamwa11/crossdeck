#pragma once

// CrossDeck's own interface: a Home of open books and a hand of shortcuts over
// three buttons, Games & Apps as a table of cards, and Settings in tabs. It is
// the UI theme named CrossDeck (Settings > Display > UI Theme), built on
// CrossPlay's screens through a few marked seams so a CrossPlay update does not
// have to be merged into it.
//
// Two choices of its own, kept on the card in /.crosspoint/deck.cfg rather than
// in CrossPointSettings, for the same reason:
//
//   Home layout  Hand of books -- the open books fanned like a hand of cards,
//                the current one raised in front -- or Lead and row, the
//                current book large and the others in a row of small cards.
//   Bottom bar   Three buttons on Home (Library, Games & Apps, Settings), the
//                default, or Suit tabs: Read, Play, Tools and Settings as a bar
//                on Home and on Games & Apps.

#include <cstdint>

namespace deck {

// True while CrossDeck is the UI theme.
bool active();
// Home wears CrossDeck's bottom bar (CrossDeck, and Cover Grid), so Games &
// Apps opens as CrossDeck's card grid.
bool barHome();

enum class Layout : uint8_t { Hand = 0, Row = 1 };
enum class Bar : uint8_t { Buttons = 0, Suits = 1 };

Layout layout();
void setLayout(Layout layout);
Bar bar();
void setBar(Bar bar);

}  // namespace deck
