#pragma once

// The classic solitaires' shared kit: type, controls, a small card face, and
// the three screens every one of them has besides its table -- the title
// menu, the rules pages and the ending. Each game is its own shelf entry with
// its own rules core and table; this is what they draw with.

#include <cstdint>
#include <initializer_list>

#include "../ui/ToyboxScreen.h"
#include "PatienceCards.h"

namespace pk {

namespace fui = freeink::ui;

// ---- screen ----

constexpr int kW = 480;
constexpr int kH = 800;
constexpr int kM = 16;
constexpr int kTopH = 42;
constexpr int kButtonH = 52;
constexpr int kButtonsY = kH - 8 - kButtonH;

// The actions every game shares; a game's own start at ActionGame.
enum : fui::ActionId {
  ActionMenu = 1,
  ActionMenuRow = 2,  // value = row
  ActionRulesNext = 3,
  ActionRulesBack = 4,
  ActionNewGame = 5,
  ActionViewTable = 6,
  ActionGame = 20,
};

// The six Rubik cuts, smallest first.
enum class Face : uint8_t { Tile = 0, Button, Ui, Display, Large, Huge };
struct FontBinder {
  virtual ~FontBinder() = default;
  virtual void bind(fui::FontId slot, Face face) = 0;
};
void useFonts(FontBinder* binder);

fui::Rect rect(int x, int y, int w, int h);
void say(toybox::Screen& screen, const fui::Rect& box, const char* text, Face f,
         fui::TextAlign align = fui::TextAlign::Center, bool paper = false);
void sayGrey(toybox::Screen& screen, const fui::Rect& box, const char* text, Face f,
             fui::TextAlign align = fui::TextAlign::Center);
int widthOf(toybox::Screen& screen, const char* text, Face f);
Face fit(toybox::Screen& screen, const char* text, int width, std::initializer_list<Face> faces);
// Lines broken at spaces, drawn one under another; returns how many. With
// `draw` false it only counts.
int lines(toybox::Screen& screen, const fui::Rect& box, const char* text, Face f, int lineH, int maxLines,
          fui::TextAlign align = fui::TextAlign::Left, bool draw = true);
// A message bottom-aligned in its box, however many lines it takes.
void message(toybox::Screen& screen, const fui::Rect& box, const char* text);

void hotspot(toybox::Screen& screen, const fui::Rect& r, fui::ActionId action, int value = 0);
void button(toybox::Screen& screen, const fui::Rect& r, const char* label, fui::ActionId action, bool solid = true,
            int value = 0);
void buttonOff(toybox::Screen& screen, const fui::Rect& r, const char* label);
void dashed(toybox::Screen& screen, const fui::Rect& r, int t = 2);
// A count in a pill centred on cx.
void pill(toybox::Screen& screen, int cx, int y, const char* text, bool solid);
// The title, a grey byline, and the menu button at the right.
void topBar(toybox::Screen& screen, const char* title, const char* byline);

// ---- cards ----

enum class Ink : uint8_t { Normal = 0, Picked, Dimmed };
// A face-up card: the rank with its suit beside it in the top-left corner and,
// when the card is tall enough, a big suit in the middle. Picked is drawn in
// reverse; Dimmed (a card that cannot be played yet) has a grey face.
void cardFace(toybox::Screen& screen, const fui::Rect& r, uint8_t id, Ink ink = Ink::Normal, bool bigSuit = true);
void cardBack(toybox::Screen& screen, const fui::Rect& r);
void cardSlot(toybox::Screen& screen, const fui::Rect& r);
void suit(toybox::Screen& screen, const fui::Rect& box, int suit, int px, bool paper = false);

// ---- the screens around the table ----

struct RulesPage {
  const char* title;
  const char* body;
};

struct MenuSpec {
  const char* kicker;  // "A CLASSIC PATIENCE"
  const char* title;   // one line, or two split at '\n'
  const char* stats;   // under the art, or null
  const char* const* rows;
  int nRows;
  bool canContinue;  // row 0 is CONTINUE
  void (*art)(toybox::Screen& screen, const fui::Rect& box);
};
void buildMenu(toybox::Screen& screen, const MenuSpec& spec);

void buildRules(toybox::Screen& screen, const RulesPage* pages, int n, int page);

struct EndSpec {
  const char* kicker;
  const char* title;
  const char* line;  // the score, small
  const char* body;
  void (*art)(toybox::Screen& screen, const fui::Rect& box);
};
void buildEnding(toybox::Screen& screen, const EndSpec& spec);

}  // namespace pk
