#pragma once

// Tabletop: a deck of playing cards, a tarot deck and a bag of dice. No rules,
// no screen: the state and the randomness, freestanding so host-tests can run
// it. TabletopScreens draws it, TabletopActivity saves it.
//
// Card ids:
//   playing: 0..51 is suit * 13 + rank - 1 (spades, hearts, diamonds, clubs;
//            ace = 1 .. king = 13), 52 and 53 are the jokers.
//   tarot:   0..21 the major arcana by number, 22..77 the minor arcana,
//            22 + suit * 14 + rank - 1 (wands, cups, swords, pentacles;
//            ace = 1 .. 10, page 11, knight 12, queen 13, king 14).

#include <cstdint>

#include "TabletopOracle.h"

namespace tabletop {

constexpr int kPlayingCards = 52;
constexpr int kJokers = 2;
constexpr int kTarotCards = 78;
constexpr int kMajors = 22;
constexpr int kMaxDeck = kTarotCards;
constexpr int kHistory = 5;    // earlier draws kept for the strip under the card
constexpr int kSpread = 3;     // past, present, future
constexpr int kBacks = 3;      // The Pale Motel's diamonds, chevrons and rays
constexpr int kTarotBack = 2;  // the rays are tarot's; the other two are the playing deck's

// Which tarot cards the deck holds: all 78, the 22 majors or the 56 minors.
enum class Arcana : uint8_t { All = 0, Major, Minor, Count };

// The seven on the row, then the two that are not for adding up with others: a
// Fate die (dF: -, 0 or +) and a d66 (two d6 read as tens and ones). Any other
// size is kSizedDie and its sides: a d13 is 1013.
enum class Die : uint16_t { D4 = 0, D6, D8, D10, D12, D20, D100, Count, Fate = Count, D66 };
constexpr int kDieKinds = static_cast<int>(Die::Count);
constexpr int kSizedDie = 1000;
constexpr int kMinSides = 2;
constexpr int kMaxSides = 1000;
constexpr int kFirstSize = 13;  // what More dice offers before it is changed
constexpr int kMaxDice = 12;
constexpr int kRollHistory = 6;

// What it rolls below: 3 for a dF, 36 for a d66.
int sidesOf(Die die);
Die dieOf(int sides);  // one of the seven where there is one
bool isDie(int code);
bool addsUp(Die die);  // not a dF or a d66
constexpr int kDieNameBytes = 8;
void dieName(Die die, char* out);  // "d6", "dF", "d1000"
// What a value (1 to its sides) shows: "5", "35" on a d66, "-", "0" or "+".
void faceText(Die die, int value, char* out);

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

// A drawn card. `reversed` only ever set on tarot.
struct Drawn {
  uint8_t id = 0;
  bool reversed = false;
};

// One deck: the cards still to draw, in order (the next card is last), and
// what has been drawn, newest last.
struct Deck {
  uint8_t order[kMaxDeck] = {};
  uint8_t left = 0;
  uint8_t size = 0;  // the full deck: 52, 54 or 78
  uint8_t back = 0;  // which of kBacks the deck wears, picked at each shuffle
  Drawn current[kSpread] = {};
  uint8_t shown = 0;  // cards on the table from the last draw: 0, 1 or 3
  Drawn history[kHistory] = {};
  uint8_t historyLen = 0;
};

struct Dice {
  uint16_t pick[kMaxDice] = {};  // Die per slot
  uint8_t count = 0;
  uint16_t value[kMaxDice] = {};  // from 1; faceText has what it shows
  bool rolled = false;
  uint16_t totals[kRollHistory] = {};  // earlier totals, newest last
  uint8_t totalsLen = 0;
};

// Hit points: one counter, two or three (you and up to two foes). Each starts
// at its own value; the first keeps its latest changes, newest last.
constexpr int kCounters = 3;
constexpr int kHpNameBytes = 17;  // sixteen characters and the end
constexpr int kHpChanges = 8;
constexpr int kHpMax = 999;
struct HitPoints {
  int16_t value[kCounters] = {20, 20, 20};
  int16_t start[kCounters] = {20, 20, 20};
  uint8_t shown = 1;                // how many counters are on screen
  int16_t change[kHpChanges] = {};  // the first counter's, newest last
  uint8_t changes = 0;
  // What each counter is called; empty means the default ("YOU", "FOE").
  char name[kCounters][kHpNameBytes] = {};
};
// Renames a counter: printable characters only, cut to fit, "" for the default.
void hpName(HitPoints& h, int which, const char* name);
void hpAdd(HitPoints& h, int which, int delta);
void hpReset(HitPoints& h);
void hpResetOne(HitPoints& h, int which);  // back to its start; the first's changes go too
void hpStart(HitPoints& h, int which, int start);

// Clocks and progress tracks: up to four, each named from a short list.
//
// A clock (Blades in the Dark) is a circle of 4, 6 or 8 slices; when the last
// fills, its event happens. A track is boxes of four ticks, ten unless its length
// is changed. Ironsworn's (CC BY
// 4.0) have a rank: each MARK adds what it gives (troublesome three boxes, epic
// one tick), and a progress roll sets the full boxes against two d10; that is a
// rule about ten boxes, so a shorter track has no roll. A plain
// one is no game's: a box a MARK, and no roll.
constexpr int kTrackers = 4;
constexpr int kTrackBoxes = 10;
enum class TrackKind : uint8_t { Clock = 0, Track };
enum class Rank : uint8_t { Troublesome = 0, Dangerous, Formidable, Extreme, Epic, Plain, Count };
enum class Progress : uint8_t { None = 0, Miss, Weak, Strong };
struct Tracker {
  TrackKind kind = TrackKind::Clock;
  uint8_t size = 4;                  // a clock's slices (4, 6, 8); a track's Rank
  uint8_t filled = 0;                // slices, or ticks
  uint8_t name = 0;                  // into clockNames() or trackNames()
  Progress result = Progress::None;  // a track's last progress roll
  uint8_t dice[2] = {};
  uint8_t length = kTrackBoxes;  // a track's boxes, 1 to 10
};
struct Trackers {
  Tracker item[kTrackers];
  uint8_t n = 0;
};
const char* const* clockNames(int& n);
const char* const* trackNames(int& n);
const char* rankName(Rank rank);
int ticksFor(Rank rank);  // what one MARK adds
// The same in words: 2 and "BOXES", or 1 and "TICK".
int stepCount(Rank rank);
const char* stepUnit(Rank rank);
inline bool isPlain(const Tracker& k) {
  return k.kind == TrackKind::Track && k.size == static_cast<uint8_t>(Rank::Plain);
}
// Each returns false and changes nothing when the move is not allowed.
bool addTracker(Trackers& t, TrackKind kind, Rank rank = Rank::Plain);
bool removeTracker(Trackers& t, int i);
bool tickTracker(Trackers& t, int i, int dir);    // a slice or a MARK, either way
bool adjustTrack(Trackers& t, int i, int ticks);  // a track by so many, whatever its rank
void cycleSize(Trackers& t, int i);               // 4, 6, 8 slices; or the next rank
void cycleName(Trackers& t, int i);
// A track a box longer or shorter: round from ten to its shortest and back, which
// is one box, or as many as have a tick in them.
bool stretchTrack(Trackers& t, int i, int dir);
bool canStretch(const Tracker& k);
bool isFull(const Tracker& k);
bool hasRoll(const Tracker& k);  // a rank and all ten boxes
bool canRoll(const Tracker& k);  // and a full one: a roll with none always misses
void progressRoll(Trackers& t, Rng& rng, int i);
// What the trackers' own line in a save has no room for: lengths, and names newer
// than it. A line of its own, only when there is something to say, that older
// versions skip; oldName() is what they read. Bytes written, or -1.
int oldName(const Tracker& k);
int writeTrackExtras(const Trackers& t, char* out, int size);
void readTrackExtras(const char* in, Trackers& t);

struct Table {
  Rng rng;
  Deck cards;
  Deck tarot;
  Dice dice;
  uint16_t dieSize = kFirstSize;  // the size More dice is set to
  bool jokers = false;
  bool reversals = true;
  bool spread = false;          // tarot draws three at a time
  Arcana arcana = Arcana::All;  // which part of the tarot deck is shuffled in
  Oracle oracle;
  HitPoints hp;
  Trackers trackers;
};

// A fresh table: both decks full and shuffled, two six-sided dice.
void start(Table& t, uint32_t seed);

// Gather every card back and shuffle. The playing deck takes the jokers
// setting as it stands, the tarot deck the arcana one.
void shuffle(Table& t, Deck& deck, bool tarot);

// Draw `n` cards (1 or 3). The cards on the table move to the history strip.
// Fewer are drawn if the deck runs short; returns how many.
int draw(Table& t, Deck& deck, int n, bool tarot);

bool addDie(Dice& d, Die die);
void removeDie(Dice& d, int slot);
void clearDice(Dice& d);
void roll(Table& t);
int total(const Dice& d);          // without the dF and d66
void resizeDie(Table& t, int by);  // More dice's size; never 66, which is a d66

// What a roll says, in parts. By kind, smallest die first and dF and d66 last;
// or, with totals, the dice that add up, then the dF's own sum, then the d66s.
constexpr int kFacesBytes = 100;
constexpr int kFormulaBytes = 144;
int groups(const Dice& d, bool totals);
void groupValue(const Dice& d, bool totals, int i, const char* space, char* out, int size);
void groupName(const Dice& d, bool totals, int i, char* out, int size);
// Every part's values: "4 | 3 8" for a d6 and two d10s, "11 | +2 | 35" with totals.
void result(const Dice& d, bool totals, char* out, int size);
inline void grouped(const Dice& d, char* out, int size) { result(d, false, out, size); }
void formula(const Dice& d, char* out, int size);  // "2d6 + 1d20"

// Names for the screens.
const char* majorName(int n);         // "THE STAR"
const char* roman(int n);             // 0 -> "0", 17 -> "XVII"
const char* rankWord(int rank);       // tarot ranks 1..14: "ACE" .. "KING"
const char* rankShort(int rank);      // playing 1..13: "A", "2" .. "K"
const char* tarotSuitName(int suit);  // "WANDS"
const char* playingSuitName(int suit);
// "SEVEN OF CUPS", "THE STAR", "QUEEN OF HEARTS", "JOKER"
void cardName(uint8_t id, bool tarot, char* out, int size);

inline bool isMajor(uint8_t id) { return id < kMajors; }
inline int tarotSuit(uint8_t id) { return (id - kMajors) / 14; }
inline int tarotRank(uint8_t id) { return (id - kMajors) % 14 + 1; }
inline bool isJoker(uint8_t id) { return id >= kPlayingCards; }
inline int playingSuit(uint8_t id) { return id / 13; }
inline int playingRank(uint8_t id) { return id % 13 + 1; }

// Text form for the save file. serialize returns bytes written or -1.
int serialize(const Table& t, char* out, int size);
bool parse(const char* in, Table& t);

}  // namespace tabletop
