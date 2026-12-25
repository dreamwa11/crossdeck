#pragma once

// Pair Pressure, the rules: a dice game for two by Dreamwall.
// Freestanding: no renderer, no Activity, no storage. docs/apps/pairpressure.md
// has the rules in full.
//
// Six dice, first to 30. In Classic you roll, keep and reroll up to twice, and
// score the hand you end with. In Pass Roll one player rolls once and locks a
// hand, and the other rerolls the rest once to beat it: they score their hand if
// it is a stronger type, and if not the first scores double. Mixed is Classic
// where a turn can also end by passing a hand on.

#include <cstdint>

namespace pairpressure {

constexpr int kDice = 6;
constexpr int kFaces = 6;
constexpr int kAll = (1 << kDice) - 1;
constexpr int kTarget = 30;
constexpr int kClassicRerolls = 2;
constexpr int kPassRerolls = 1;
// Every way six dice can fall, which is what the odds are out of.
constexpr int kRolls = 46656;

// Weakest first, so a stronger type compares greater. Six dice always make one:
// with no two alike they are 1 to 6.
enum class Hand : uint8_t {
  None = 0,
  OnePair,
  TwoPairs,
  ThreeOfAKind,
  FullHouse,
  ThreePairs,
  FourOfAKind,
  TwoTriples,
  Straight,
  FiveOfAKind,
  SixOfAKind,
  Count,
};
constexpr int kHands = static_cast<int>(Hand::Count);

int points(Hand hand);
const char* handName(Hand hand);  // "FULL HOUSE"
const char* oddsText(Hand hand);  // "15%", on one roll of all six
int waysOf(Hand hand);            // the same, of kRolls

// The best hand in all six dice, and which dice make it.
Hand best(const uint8_t* die);
uint8_t bestDice(const uint8_t* die);
// The hand these dice make with none left over, or None.
Hand exact(const uint8_t* die, uint8_t mask);

enum class Mode : uint8_t { Classic = 0, PassRoll, Mixed };
constexpr int kModes = 3;

enum class Stage : uint8_t {
  None = 0,  // no game
  Ready,     // `turn` has the device and has not rolled
  Play,      // Classic and Mixed: keep, reroll, score
  Lock,      // Pass Roll and Mixed: the roller picks the dice of a hand
  Pass,      // a hand is locked, and `turn` is about to try it
  Beat,      // keep, reroll, and see
  Result,    // whether it was beaten
  Over,
};

constexpr uint8_t kNobody = 2;

struct Game {
  Mode mode = Mode::Classic;
  Stage stage = Stage::None;
  bool cpu = false;    // player 2 is the computer
  uint8_t first = 0;   // who started the game
  uint8_t turn = 0;    // who is playing now
  uint8_t roller = 0;  // who rolled and locked
  uint8_t rerolls = 0;
  uint8_t score[2] = {0, 0};
  uint8_t die[kDice] = {1, 1, 1, 1, 1, 1};
  uint8_t kept = 0;  // the dice a reroll leaves alone; always has the locked ones
  uint8_t locked = 0;
  Hand target = Hand::None;  // what was locked
  uint16_t round = 1;
  // What just happened: who scored, for what, and whether a locked hand was
  // beaten. `endHand` is what the player trying it ended with.
  uint8_t scorer = kNobody;
  Hand scored = Hand::None;
  uint8_t gained = 0;
  Hand endHand = Hand::None;
};

constexpr int kNameBytes = 25;  // twelve letters of any alphabet the keyboard has

struct Table {
  Game game;
  char name[2][kNameBytes] = {"Player 1", "Player 2"};
  bool cpu = false;       // for the next game
  uint8_t nextFirst = 0;  // who starts it: they take turns
  uint32_t rng = 1;
};

void setName(Table& t, int who, const char* name);  // empty puts the first one back
const char* nameOf(const Table& t, int who);        // "Computer" while it plays

void start(Table& t, Mode mode);
bool live(const Game& g);  // a game to go back to

bool roll(Table& t);            // Ready
bool toggle(Game& g, int die);  // keep a die, or put it back into play
bool canReroll(const Game& g);
bool reroll(Table& t);
int rerollCount(const Game& g);  // how many dice it would throw
bool canScore(const Game& g);
bool finish(Game& g);    // Play and Beat: this is my hand
void pickBest(Game& g);  // Lock: choose the best hand's dice
bool lock(Game& g);
// Mixed: a hand of all six dice cannot be passed, as nothing is left to try it
// with. What is locked is beaten for its own points, not the stronger hand's.
bool canPass(const Game& g);
bool passOn(Game& g);                 // Play: lock a hand instead
bool keepPlaying(Game& g);            // Lock: or not, after all
int prize(const Game& g, Hand hand);  // what beating the locked hand with this scores
bool takeOver(Game& g);               // Pass: the other player has the device
bool nextRound(Table& t);             // Result: they roll at once, the device is theirs
bool lastTurn(const Game& g);         // not Pass Roll: the first player is there already
int winner(const Game& g);            // Over

// The computer: what to keep for the best result on average, worked out over
// every way the dice can fall. The table is one entry per set of six dice where
// any may still be unrolled: C(12, 6).
constexpr int kStates = 924;
struct Brain {
  int64_t worth[kStates];
};
bool cpuToMove(const Game& g);
bool cpuPasses(const Game& g);  // Mixed, stopping here: pass it on rather than score
// How many of the 1,296 ways four dice can fall beat this hand, locked at its
// best, in one reroll.
int beatenBy(Hand hand);
// One thing the player would tap for: a roll, a reroll, a score.
bool cpuStep(Table& t, Brain& brain);
uint8_t plan(const Game& g, Brain& brain);  // the dice to keep

constexpr int kSaveBytes = 256;
int serialize(const Table& t, char* out, int size);  // the length, or -1
bool parse(const char* in, Table& t);                // `t` is left alone if it cannot be

}  // namespace pairpressure
