#pragma once

// My tables: the reader's own roll tables, from .txt files in /tables on the
// card. This is the file format, the rolling and what is kept of it. No
// hardware and no allocation here, so host-tests/mytables can build it alone
// and the Dessen app compiles it unchanged. The web version keeps the same
// rules in web/tabletop/index.html.
//
// The file format, kept small enough to write on a phone:
//
//   # A line starting with "#" is a note to yourself, never shown.
//   ## Weather            starts a table. Lines before the first "##" make a
//                         table named after the file.
//   01-05 A broken fence  one result, on a range of numbers
//   6 Rain                one result, on one number ("6.", "6:" and "6)" too)
//   96-00 Roll twice      zeros are the top of the die: 00 is 100, 0 is 10
//   Three wolves          one result; with no numbers, all are equally likely
//   - 3 wolves            a leading "- " or "* " says the rest is all text
//
// A table goes by its numbers when any line has a range, or when every line
// starts with a number; otherwise a number is part of the words. Its die is
// its highest number, except a table numbered 11-16, 21-26 .. 61-66, which is
// a d66: two six-sided dice read one after the other.

#include <cstdint>

// How much is kept in memory. The Dessen app, in 64 KB, asks for less.
#ifndef MYTABLES_TABLES
#define MYTABLES_TABLES 120
#endif
#ifndef MYTABLES_ROLLS
#define MYTABLES_ROLLS 30
#endif

namespace mytables {

constexpr int kMaxFiles = 32;
constexpr int kMaxTables = MYTABLES_TABLES;
constexpr uint32_t kFileBytes = 64 * 1024;  // the most of a file that is read
constexpr int kFileNameBytes = 64;
constexpr int kNameBytes = 48;
constexpr int kTextBytes = 240;
constexpr int kLineBytes = 300;  // a longer line is cut
constexpr int kMaxNumber = 1000;
constexpr int kMaxProblems = 40;  // kept with their words; the rest only counted

enum class Style : uint8_t { Even = 0, Numbered, D66 };

struct TableInfo {
  char name[kNameBytes] = {};
  uint32_t at = 0;     // where its first line starts in the file
  uint16_t line = 0;   // the number of that line, from 1
  uint16_t sides = 0;  // the die: the highest number, or how many results
  uint8_t file = 0;
  Style style = Style::Even;
};

// Something in a file that does not work the way it was probably meant. None
// stops the rest of the file.
enum class Trouble : uint8_t {
  NoNumber,    // a line without a number in a numbered table: skipped
  Overlap,     // a number an earlier line has: the earlier one wins
  Gap,         // numbers with no line: rolling one says so
  Backwards,   // "20-10": skipped
  ZeroFirst,   // "00-05": skipped, 00 is 100
  TooBig,      // a number past kMaxNumber: skipped
  NoText,      // a number and nothing after it: skipped
  NoName,      // "##" alone
  NoResults,   // a table with nothing to roll: left out
  Empty,       // a file with no table in it
  NotText,     // not UTF-8 text at all: skipped
  OddLetters,  // some letters are not UTF-8: shown as "?"
  TooLong,     // the file goes past kFileBytes: the rest is not read
  LongName,    // a file name past kFileNameBytes: skipped
  NoRead,      // the file could not be read
  TooMany,     // more tables or files than fit
};
struct Problem {
  Trouble what = Trouble::NoNumber;
  uint8_t file = 0;
  uint16_t line = 0;    // 0 when it is about a whole table or file
  uint16_t a = 0;       // Overlap: the number; Gap: the first run's ends in a, b
  uint16_t b = 0;       // Overlap: the earlier line
  uint16_t more = 0;    // Gap: numbers missing outside the first run
  char quote[32] = {};  // the line, or the table's name
};

// Every table on the card. About 11 KB: heap or static, never a local.
struct Library {
  char file[kMaxFiles][kFileNameBytes] = {};
  uint8_t files = 0;
  TableInfo table[kMaxTables];
  uint8_t tables = 0;
  Problem problem[kMaxProblems];
  uint16_t problems = 0;  // all of them, kept or not
};
void clear(Library& lib);
// The table of that name in that file, or -1.
int find(const Library& lib, const char* file, const char* name);
// "Valley.txt" reads "Valley".
void shownFile(const char* file, char* out, int size);
// "d100", "d66", or "d12" for a dozen equal lines.
void dieName(const TableInfo& t, char* out, int size);
// Where a problem is ("Valley.txt, line 14") and what it is, in words.
void where(const Library& lib, const Problem& p, char* out, int size);
void explain(const Problem& p, char* out, int size);

// A file's bytes: up to `size` of them from `at` into `out`. Returns how many,
// 0 at the end, below 0 when it cannot be read.
struct Source {
  void* ctx = nullptr;
  int (*read)(void* ctx, uint32_t at, char* out, int size) = nullptr;
};

// One roll. The words are kept, not a pointer into the file, so the log reads
// the same after the file changes or goes.
struct Roll {
  char table[kNameBytes] = {};
  char text[kTextBytes] = {};  // empty when the table has nothing for the number
  uint16_t number = 0;
  uint16_t sides = 0;
  uint16_t lo = 0;  // the line's numbers; 0 for Style::Even
  uint16_t hi = 0;
  Style style = Style::Even;
  uint8_t newer = 0;  // readings of the built-in oracles logged since this one
};

// Reads files. Holds its buffers, about 1 KB, so it wants a place off the stack.
class Reader {
 public:
  // Adds a file's tables and problems to `lib`.
  void scan(const Source& source, const char* fileName, Library& lib);
  // Finds the line `number` lands on. False when the file cannot be read.
  bool look(const Source& source, const TableInfo& t, int number, Roll& out);

 private:
  struct Line {
    enum Kind : uint8_t { Blank, Heading, Result } kind = Blank;
    bool text = false;    // "- ": never a number
    bool number = false;  // starts with a number or a range, lo..hi
    bool range = false;
    bool zeroFirst = false;
    int32_t lo = 0;
    int32_t hi = 0;
    const char* whole = nullptr;  // the line
    const char* rest = nullptr;   // the line after its number
  };
  void open(const Source& s, uint32_t at, uint16_t lineBefore);
  bool next();  // the next line into `line`; false at the end
  void parse(Line& out);
  void finish(Library& lib, uint8_t file, TableInfo& t, uint32_t end);
  void trouble(Library& lib, uint8_t file, Trouble what, uint16_t at, const char* quote, int a = 0, int b = 0,
               int more = 0);
  int byte();
  uint32_t lineAtEnd() const { return offset - static_cast<uint32_t>(have - pos); }  // where the next line starts

  Source src;
  char window[256] = {};
  int have = 0;         // bytes in the window
  int pos = 0;          // the next one
  uint32_t offset = 0;  // the file offset of the window's end
  bool failed = false;
  bool tooLong = false;
  bool odd = false;  // a byte that is not UTF-8 went by
  char line[kLineBytes] = {};
  uint32_t lineAt = 0;
  uint16_t lineNo = 0;
  uint8_t seen[(kMaxNumber + 8) / 8] = {};
};

// The number for a roll of `t`: `die(ctx, n)` gives 0 to n - 1.
int rollNumber(const TableInfo& t, int (*die)(void* ctx, int n), void* ctx);

// The words of a roll. title is the first sentence, body the rest, meta the
// dice ("Rolled 37 on d100 (31-40)", "Rolled 9 of 12"), brief one line.
void title(const Roll& r, char* out, int size);
void body(const Roll& r, char* out, int size);
void meta(const Roll& r, char* out, int size);
void brief(const Roll& r, char* out, int size);

// The rolls kept, newest last. They sit among the built-in oracles' readings
// by `newer`: how many of those came after.
constexpr int kLog = MYTABLES_ROLLS;
struct Log {
  Roll roll[kLog];
  uint8_t len = 0;
};
void add(Log& log, const Roll& r);
void readingLogged(Log& log);  // a built-in oracle logged a reading
// The log's text form, kept in a file of its own: the Tabletop save keeps the
// format it had, so an older version still reads it. A line that does not
// parse is dropped alone.
constexpr int kLogBytes = kLog * (kNameBytes + kTextBytes + 48) + 16;
int serialize(const Log& log, char* out, int size);
void parse(const char* in, Log& out);

// Which oracles show, and the settings added with them. Kept by name in a file
// of its own; whatever is missing or unknown is left as it starts, so files
// from older and newer versions both read.
enum class Oracle : uint8_t { Fantasy = 0, SciFi, Mystery, OnePage, Recluse, Mythic, Mine, Count };
constexpr int kOracles = static_cast<int>(Oracle::Count);
constexpr int kRollsKept = 6;
constexpr int kDiceTextBytes = 72;
struct Options {
  uint8_t hidden = 0;              // a bit per Oracle
  bool mine = false;               // My tables is the one in use
  bool mythic = false;             // or Mythic is; never both
  bool total = true;               // Dice adds its dice up
  char file[kFileNameBytes] = {};  // the table rolled last
  char table[kNameBytes] = {};
  // The earlier dice, grouped by kind ("4 | 3 8"), newest last: what Dice
  // shows in place of its earlier totals.
  char rolls[kRollsKept][kDiceTextBytes] = {};
  uint8_t rollsLen = 0;
};
// The one in use: `genre` of the Tabletop save, unless one with its own files is.
inline Oracle inUse(const Options& o, int genre) {
  return o.mine ? Oracle::Mine : o.mythic ? Oracle::Mythic : static_cast<Oracle>(genre);
}
inline bool shows(const Options& o, Oracle k) { return !(o.hidden >> static_cast<int>(k) & 1); }
// Shows or hides one. The last one showing cannot be hidden: false then.
bool toggle(Options& o, Oracle k);
// `now`, or when it is hidden the next one that shows.
Oracle visible(const Options& o, Oracle now);
void keepRoll(Options& o, const char* dice);
constexpr int kOptionsBytes = 160 + kFileNameBytes + kNameBytes + kRollsKept * (kDiceTextBytes + 8);
int serialize(const Options& o, char* out, int size);
void parse(const char* in, Options& out);

// The file written to /tables when it is empty, so the format explains itself.
extern const char kExampleName[];
extern const char kExampleFile[];

}  // namespace mytables
