#pragma once

// Joker Jailbreak on screen: freestanding builders over the Game.
//
// The board is the table as it is laid out: the joker in the middle of a 3 by
// 3 grid, a wall on each side and a corner on each diagonal, each showing its
// top card with the count of cards under it. Under the grid, the remainder
// and a message saying what the selected cards add up to; then HINT and MATCH.
// The cards on the joker lie across it at a slant, or, when any of them may be
// played, overlap down it so each can be tapped.

#include "../ui/ToyboxScreen.h"
#include "JokerJailCore.h"

namespace jjui {

namespace fui = freeink::ui;

enum : fui::ActionId {
  ActionMenu = 1,
  ActionPlace = 2,  // value = a stack, or jj::kJoker + k for the k-th card on the joker
  ActionDeck = 3,
  ActionMatch = 4,
  ActionHint = 5,
  ActionMenuRow = 6,
  ActionRulesNext = 7,
  ActionRulesBack = 8,
  ActionNewGame = 9,
  ActionViewTable = 10,
};

enum class Screen : uint8_t { Menu = 0, Board, Rules };
enum class MenuRow : int { Continue = 0, NewGame, Rules, Level, JokerCards, Count };

struct BoardModel {
  const jj::Game* game = nullptr;
  const uint8_t* sel = nullptr;  // selected places
  int nSel = 0;
  const char* note = nullptr;  // a word after a tap, in place of the usual line
  bool showEnd = false;
};

struct MenuModel {
  bool canContinue = false;
  jj::Level level = jj::Level::Normal;
  bool jokerAny = false;
  int played = 0;
  int won = 0;
};

// The six Rubik cuts, smallest first.
enum class Face : uint8_t { Tile = 0, Button, Ui, Display, Large, Huge };
struct FontBinder {
  virtual ~FontBinder() = default;
  virtual void bind(fui::FontId slot, Face face) = 0;
};
void useFonts(FontBinder* binder);

void buildBoard(toybox::Screen& screen, const BoardModel& model);
void buildMenu(toybox::Screen& screen, const MenuModel& model);
void buildRules(toybox::Screen& screen, int page);
int rulesPages();

}  // namespace jjui
