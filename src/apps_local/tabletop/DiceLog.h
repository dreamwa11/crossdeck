#pragma once

// The dice rolled before: every die and its face, so the log can say what made
// a total. In a file of its own, so tabletop.sav reads the same in versions from
// before it. No hardware here; host-tests/dicelog builds it alone.

#include <cstdint>

#include "TabletopCore.h"

namespace dicelog {

constexpr int kRolls = 50;

struct Roll {
  uint8_t count = 0;
  uint16_t pick[tabletop::kMaxDice] = {};
  uint16_t value[tabletop::kMaxDice] = {};
};

struct Log {
  Roll roll[kRolls];  // newest last
  uint8_t len = 0;
};

// Adds the dice on the table, once they have been rolled.
void add(Log& log, const tabletop::Dice& d);
// Whether the newest roll is the one on the table.
bool onTable(const Log& log, const tabletop::Dice& d);
// A roll as dice, for tabletop::total and grouped.
tabletop::Dice dice(const Roll& r);

// "dice 1", then a roll a line, each die its sides and its face: "6:3 6:5
// 20:14", and "F:+" and "66:35" for a dF and a d66. A line that cannot be is
// dropped alone.
constexpr int kBytes = 16 + kRolls * tabletop::kMaxDice * 10;
int serialize(const Log& log, char* out, int size);
void parse(const char* in, Log& out);

}  // namespace dicelog
