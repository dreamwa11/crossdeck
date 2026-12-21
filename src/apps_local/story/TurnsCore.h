#pragma once

// Turns: who acts next in a fight or a scene. Everyone has an initiative; the
// list stays highest first (ties in the order they were added), one entry has
// the turn, and passing the turn on from the last one starts the next round.
// No hardware here, so host-tests/turns can build it alone.

#include <cstdint>

namespace turns {

constexpr int kMaxEntries = 10;
constexpr int kNameBytes = 17;  // sixteen characters and the end
constexpr int kInitMin = -9;
constexpr int kInitMax = 99;

struct Entry {
  char name[kNameBytes] = {};
  int16_t init = 10;
  bool out = false;  // down or gone: kept on the list, skipped for turns
  uint8_t seq = 0;   // the order it was added, for ties
};

struct Turns {
  Entry e[kMaxEntries];
  int n = 0;
  int round = 1;
  int current = -1;  // the entry whose turn it is, or -1 before the first
  uint8_t nextSeq = 0;
};

// Adds someone (false when the list is full). Returns their index in `added`.
bool add(Turns& t, const char* name, int init, int* added = nullptr);
void remove(Turns& t, int i);
void rename(Turns& t, int i, const char* name);
// Changes an initiative and re-sorts; the turn stays with whoever had it.
// Returns where entry `i` is now.
int setInit(Turns& t, int i, int init);
void toggleOut(Turns& t, int i);
// The turn passes to the next one in; past the last, the round goes up.
void next(Turns& t);
// The turn goes back one; before the first, to the end of the last round.
void previous(Turns& t);
// Who has the turn after this one (the first, before anyone has): what next()
// would give, without giving it. -1 when everyone is out. `newRound` says
// whether the round goes up on the way.
int upNext(const Turns& t, bool* newRound = nullptr);
// A new fight with the same people: round 1, nobody's turn, everyone in.
void restart(Turns& t);
void clear(Turns& t);

int serialize(const Turns& t, char* out, int size);
bool parse(const char* in, Turns& out);

}  // namespace turns
