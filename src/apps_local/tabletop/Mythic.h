#pragma once

// Mythic Game Master Emulator Second Edition, as an oracle: the Fate Chart,
// scenes, random events, the Meaning Tables and the two lists. By Tana Pigeon,
// Word Mill Games, CC BY-NC 4.0, www.wordmillgames.com; unofficial. The book's
// words and numbers are in mythic/, under that license and not under MIT; this
// file is the rolling and what is kept of it.
//
// No hardware and no allocation here, so host-tests/mythic builds it alone and
// the web version (web/tabletop/index.html) keeps the same rules and file.

#include <cstdint>

namespace mythic {

constexpr int kOdds = 9;      // Certain first, Impossible last
constexpr int kEvenOdds = 4;  // 50/50
constexpr int kStartChaos = 5;
constexpr int kMaxChaos = 9;
constexpr int kTables = 47;
constexpr int kLines = 25;  // of a list, in five sections of five
constexpr int kSection = 5;
constexpr int kCopies = 3;  // times one name can be on a list
constexpr int kNameBytes = 40;
constexpr int kLog = 30;

enum class List : uint8_t { Threads = 0, Characters, Count };
constexpr int kLists = static_cast<int>(List::Count);

enum class Kind : uint8_t { Ask = 0, Scene, Event, Words, Line, Chaos, Count };

// One roll. It keeps its dice, and the name a list gave, since lists change.
struct Reading {
  uint8_t kind = 0;
  uint8_t what = 0;           // Ask: the odds. Words: the table. Line: the list.
  uint8_t chaos = 0;          // the Chaos Factor it was rolled at; Chaos: before
  uint8_t roll = 0;           // Ask: d100. Scene: d10. Chaos: after
  uint8_t focus = 0;          // the event's d100, 0 with no event
  uint8_t line = 0;           // of the list, from 1; 0 when none was rolled
  uint8_t word[2] = {};       // d100 each, 0 for none
  uint8_t adjust[2] = {};     // of the Scene Adjustment Table, 0 for none
  uint8_t readings = 0;       // built-in readings logged since
  uint8_t rolls = 0;          // My tables' rolls logged since
  char who[kNameBytes] = {};  // empty when the line was
};

struct State {
  uint8_t chaos = kStartChaos;
  char list[kLists][kLines][kNameBytes] = {};
  Reading log[kLog];  // newest last
  uint8_t len = 0;
};

// `roll(ctx, n)` gives 0 to n - 1.
struct Dice {
  void* ctx = nullptr;
  int (*roll)(void* ctx, int n) = nullptr;
};

// Each rolls, and logs it.
void ask(State& s, const Dice& dice, int odds);
void scene(State& s, const Dice& dice);
void event(State& s, const Dice& dice);
void words(State& s, const Dice& dice, int table);
// Rolls until a line with a name comes up. False when the list is empty.
bool pickLine(State& s, const Dice& dice, List which);
// One up or down, 1 to 9. Steps in a row are one entry in the log.
void stepChaos(State& s, bool up);
// The newest roll, past any changes of the Chaos Factor; null when none.
const Reading* newest(const State& s);
// That one again.
void again(State& s, const Dice& dice);

int chanceOf(int odds, int chaos);  // of a yes, out of 100
const char* oddsName(int odds);
const char* tableName(int table);
void tableKey(int table, char* out, int size);  // shorter, for its button: "Motivations"
const char* listName(List which);

// The lists. A name goes on the first empty line, and a removed one leaves its
// line empty, as on paper.
enum class Added : uint8_t { Yes, Full, Thrice, Blank };
Added add(State& s, List which, const char* name);
void rename(State& s, List which, int line, const char* name);
void remove(State& s, List which, int line);
void clearList(State& s, List which);
int count(const State& s, List which);

// The other oracles' logs moved on, so the three can be read as one.
void readingLogged(State& s);
void rollLogged(State& s);

// What a reading says. Each may come out empty.
void heading(const Reading& r, char* out, int size);  // "50/50, CHAOS 6"
void title(const Reading& r, char* out, int size);    // "Exceptional Yes"
void body(const Reading& r, char* out, int size);     // a sentence, for a scene
void focus(const Reading& r, char* out, int size);    // "Random event: NPC Action"
void who(const Reading& r, char* out, int size);      // the name, or what to do without one
void meaning(const Reading& r, char* out, int size);  // "Divide / Project"
void meta(const Reading& r, char* out, int size);     // the dice
void brief(const Reading& r, char* out, int size);    // one line
// The log's words under the title: body, focus, who and meaning together.
void detail(const Reading& r, char* out, int size);

// A text file of its own. A line that does not parse is dropped alone.
constexpr int kSaveBytes = kLists * kLines * (kNameBytes + 16) + kLog * (kNameBytes + 56) + 64;
int serialize(const State& s, char* out, int size);
void parse(const char* in, State& out);

}  // namespace mythic
