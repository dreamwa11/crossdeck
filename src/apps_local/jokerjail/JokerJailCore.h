#pragma once

// Joker Jailbreak (Ramon Huiskamp, roofkat): the rules and the state, no
// screen. JokerJailScreens draws it, JokerJailActivity saves it.
//
// The joker sits in the middle of a 3 by 3 table. Four walls of six cards
// stand on its sides, four corners of two (one to three by difficulty) on its
// diagonals, each with its top card face up. One card is matched against one
// or more cards against cards of the other colour with the same total (ace
// 1 .. king 13); the matched cards leave and the cards under them turn up. The rest of
// the deck is the remainder: its top card can be put on the joker, three at
// most. Empty a wall with nothing on the joker and the joker escapes; when no
// match is left and nothing can be put on the joker, the game is lost.
//
// Card ids: 0..51 is suit * 13 + rank - 1 (spades, hearts, diamonds, clubs).

#include <cstdint>

namespace jj {

constexpr int kCards = 52;
constexpr int kStacks = 8;      // walls 0..3 (top, right, bottom, left), corners 4..7
constexpr int kWalls = 4;
constexpr int kWallDepth = 6;
constexpr int kMaxCorner = 3;
constexpr int kJokerMax = 3;
// Places a card can be open in: the eight stacks' tops, then the cards on the
// joker, oldest first (kJoker + k is the k-th). Only the newest is open unless
// the game lets any card on the joker be played.
constexpr int kJoker = kStacks;
constexpr int kOpen = kStacks + kJokerMax;

enum class Over : uint8_t { No = 0, Win, Lose };

// Corners hold 3, 2 or 1 cards: more corner cards, more to match with.
enum class Level : uint8_t { Easy = 0, Normal, Hard, Count };
int cornerDepth(Level level);
const char* levelName(Level level);  // "EASY"

struct Rng {
  uint32_t s = 0x9E3779B9u;
  void seed(uint32_t v) { s = v ? v : 0x9E3779B9u; }
  uint32_t next() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }
  int below(int n) { return n <= 1 ? 0 : static_cast<int>(next() % static_cast<uint32_t>(n)); }
};

struct Stack {
  uint8_t card[kWallDepth] = {};  // bottom first; the last is the face-up top
  uint8_t n = 0;
};

struct Game {
  Rng rng;
  Level level = Level::Normal;
  Stack stack[kStacks];
  uint8_t joker[kJokerMax] = {};  // put on the joker, oldest first; the last is open
  uint8_t nJoker = 0;
  uint8_t remainder[kCards] = {};  // the next card is the last
  uint8_t nRemainder = 0;
  uint16_t matches = 0;
  Over over = Over::No;
  bool jokerAny = false;  // a setting, not saved with the game: any card on the joker can be played
};

inline int rankOf(const uint8_t id) { return id % 13 + 1; }
inline int suitOf(const uint8_t id) { return id / 13; }
inline bool isRed(const uint8_t id) { return suitOf(id) == 1 || suitOf(id) == 2; }
inline bool isWall(const int stack) { return stack < kWalls; }

void newGame(Game& g, uint32_t seed, Level level);

// The open card at a place (a stack, or kJoker + k for a card on the joker), or -1.
int openCard(const Game& g, int place);

// What a selection of places would do. ok when it has both colours and the
// red cards add up to what the black ones do.
struct Check {
  bool ok = false;
  int sumRed = 0;    // what the selected red cards add up to
  int sumBlack = 0;
  int nRed = 0;
  int nBlack = 0;
};
Check check(const Game& g, const uint8_t* places, int n);

bool canPutOnJoker(const Game& g);

// Settle the result again after a rule setting changed mid-game.
void resettle(Game& g);

// Moves. Each returns false and changes nothing when it is not allowed, and
// settles the result (won, lost) when it is.
bool match(Game& g, const uint8_t* places, int n);
bool putOnJoker(Game& g);

// Whether any match exists, and one if so (for a hint): places, how many.
int findMatch(const Game& g, uint8_t* places);
bool anyMove(const Game& g);

// "QUEEN OF HEARTS", "Q"
const char* rankShort(int rank);
void cardName(uint8_t id, char* out, int size);

// Text form for the save file. serialize returns bytes written or -1.
int serialize(const Game& g, char* out, int size);
bool parse(const char* in, Game& g);

}  // namespace jj
