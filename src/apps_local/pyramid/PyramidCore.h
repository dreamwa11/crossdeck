#pragma once

// Pyramid, the classic patience: the rules and the state, no screen.
//
// Twenty-eight cards make a pyramid of seven rows, each card overlapping two
// in the row below; the other twenty-four are the stock. A card is open when
// no card lies on it. Two open cards that add up to 13 leave together (ace 1,
// jack 11, queen 12); a king is 13 on its own. The stock turns one card at a
// time onto the waste, whose top card is open too. When the stock runs out the
// waste turns back into it, as many times as the difficulty allows (on Easy,
// until a whole time through removes nothing). Clear the pyramid to win.
//
// Places: 0..27 the pyramid, row by row from the top (row r holds r + 1
// cards; place r * (r + 1) / 2 + c), then kWaste.

#include <cstdint>

#include "../patience/PatienceCards.h"

namespace pyramid {

constexpr int kRows = 7;
constexpr int kPyramid = 28;
constexpr int kWaste = kPyramid;
constexpr int kStockMax = pk::kCards - kPyramid;
constexpr uint8_t kGone = 0xFF;

// How many times the stock can be gone through: every time, three, once.
enum class Level : uint8_t { Easy = 0, Normal, Hard, Count };
const char* levelName(Level level);
int passesFor(Level level);  // 0 = no limit

inline int placeOf(const int row, const int col) { return row * (row + 1) / 2 + col; }
inline int rowOf(const int place) {
  int r = 0;
  while (placeOf(r + 1, 0) <= place) ++r;
  return r;
}

enum class Over : uint8_t { No = 0, Win, Lose };

struct Game {
  pk::Rng rng;
  Level level = Level::Normal;
  uint8_t card[kPyramid] = {};  // kGone once removed
  uint8_t stock[kStockMax] = {};  // the next card is the last
  uint8_t nStock = 0;
  uint8_t waste[kStockMax] = {};  // the top is the last
  uint8_t nWaste = 0;
  uint8_t pass = 1;  // which time through the stock this is
  uint8_t removed = 0;  // pyramid cards cleared
  bool idle = true;  // nothing has left since the stock was last turned back
  Over over = Over::No;
};

void newGame(Game& g, uint32_t seed, Level level);
// The open card at a place, or -1.
int openCard(const Game& g, int place);
bool isOpen(const Game& g, int place);
// Whether these places (one king, or two adding up to 13) can leave.
bool canRemove(const Game& g, const uint8_t* places, int n);
// Moves: each returns false and changes nothing when not allowed, and settles
// the result when it is.
bool remove(Game& g, const uint8_t* places, int n);
// Turn the stock's next card onto the waste, or turn the waste back over.
bool turn(Game& g);
bool canTurn(const Game& g);
int passesLeft(const Game& g);  // -1 = no limit
// A move to suggest: places of a removal (1 or 2), or 0 if none.
int findRemoval(const Game& g, uint8_t* places);

int serialize(const Game& g, char* out, int size);
bool parse(const char* in, Game& g);

}  // namespace pyramid
