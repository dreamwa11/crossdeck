#pragma once

// Pair Pressure on screen: freestanding builders over the plain Table. The
// drawing helpers are Tabletop's own shapes, copied, and its fonts are bound
// the same way, so a name in any alphabet the keyboard has reads.

#include "../tabletop/TabletopScreens.h"
#include "../ui/ToyboxScreen.h"
#include "PairPressureCore.h"

namespace pairpressureui {

namespace fui = freeink::ui;

enum : fui::ActionId {
  ActionBack = 1,
  ActionContinue = 2,
  ActionNew = 3,      // value = Mode: start it, or ask first
  ActionConfirm = 4,  // value = Mode: start it over the game there is
  ActionName = 5,     // value = player
  ActionComputer = 6,
  ActionHands = 7,
  ActionRules = 8,  // value = page
  ActionDie = 9,    // value = which
  ActionRoll = 10,
  ActionReroll = 11,
  ActionScore = 12,
  ActionBest = 13,
  ActionLock = 14,
  ActionReady = 15,
  ActionNextRound = 16,
  ActionComputerStep = 17,
  ActionPass = 18,
  ActionKeepPlaying = 19,
};

enum class Screen : uint8_t { Menu, Confirm, Rules, Hands, Game };

void useFonts(tabletopui::FontBinder* binder);

void buildMenu(toybox::Screen& screen, const pairpressure::Table& table);
void buildConfirm(toybox::Screen& screen, const pairpressure::Table& table, pairpressure::Mode mode);
// Two pages: Classic and Pass Roll, then Mixed.
void buildRules(toybox::Screen& screen, int page);
void buildHands(toybox::Screen& screen);
void buildGame(toybox::Screen& screen, const pairpressure::Table& table);

}  // namespace pairpressureui
