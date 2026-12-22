// My tables: the parser, the rolling, the words, the log, the settings, and
// the Tabletop save beside them. See run.sh.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>

#include "MyTables.h"
#include "TabletopCore.h"

namespace mt = mytables;
namespace tt = tabletop;

static int failures = 0;
static int checks = 0;
#define CHECK(c)                                               \
  do {                                                         \
    ++checks;                                                  \
    if (!(c)) {                                                \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
      ++failures;                                              \
    }                                                          \
  } while (0)
#define SAME(a, b)                                                                                 \
  do {                                                                                             \
    ++checks;                                                                                      \
    const std::string x = (a), y = (b);                                                            \
    if (x != y) {                                                                                  \
      std::printf("FAIL %s:%d: \"%s\" is not \"%s\"\n", __FILE__, __LINE__, x.c_str(), y.c_str()); \
      ++failures;                                                                                  \
    }                                                                                              \
  } while (0)

static int readText(void* ctx, const uint32_t at, char* out, const int size) {
  const std::string& s = *static_cast<std::string*>(ctx);
  if (at >= s.size()) return 0;
  const size_t n = std::min(static_cast<size_t>(size), s.size() - at);
  std::memcpy(out, s.data() + at, n);
  return static_cast<int>(n);
}
static int readBroken(void*, uint32_t, char*, int) { return -1; }

struct Card {
  std::string text;
  std::unique_ptr<mt::Library> lib{new mt::Library};
  std::unique_ptr<mt::Reader> reader{new mt::Reader};
  mt::Source source() { return {&text, readText}; }
  explicit Card(std::string t, const char* name = "Test.txt") : text(std::move(t)) {
    reader->scan(source(), name, *lib);
  }
  std::string at(const int table, const int number) {
    mt::Roll r;
    if (!reader->look(source(), lib->table[table], number, r)) return "<unread>";
    return r.text;
  }
  std::string said(const int problem) {
    char out[160];
    mt::explain(lib->problem[problem], out, sizeof(out));
    return out;
  }
  std::string place(const int problem) {
    char out[120];
    mt::where(*lib, lib->problem[problem], out, sizeof(out));
    return out;
  }
};

static void testPlainLists() {
  Card c("# a note\nOne\n\n  Two  \r\nThree\n");
  CHECK(c.lib->tables == 1);
  SAME(c.lib->table[0].name, "Test");  // before any ##: named after the file
  CHECK(c.lib->table[0].style == mt::Style::Even);
  CHECK(c.lib->table[0].sides == 3);
  CHECK(c.lib->problems == 0);
  SAME(c.at(0, 1), "One");
  SAME(c.at(0, 2), "Two");
  SAME(c.at(0, 3), "Three");

  // Numbers in only some lines, with no range: they are words.
  Card w("## Woods\n3 wolves\nA bear\n2d6 crows\n12:30, the bell\n6.5 metres of rope\n3-legged dog\n");
  CHECK(w.lib->table[0].style == mt::Style::Even);
  CHECK(w.lib->table[0].sides == 6);
  SAME(w.at(0, 1), "3 wolves");
  SAME(w.at(0, 5), "6.5 metres of rope");
  SAME(w.at(0, 6), "3-legged dog");
  CHECK(w.lib->problems == 0);

  // "- " keeps a number in the words, however many lines start with one.
  Card d("## Woods\n- 3 wolves\n* 2 bears\n- 1-2 crows\n");
  CHECK(d.lib->table[0].style == mt::Style::Even);
  SAME(d.at(0, 1), "3 wolves");
  SAME(d.at(0, 2), "2 bears");
  SAME(d.at(0, 3), "1-2 crows");
}

static void testNumbers() {
  Card c(
      "## A\n01-05 A broken fence\n6 Rain\n7. Hail\n8: Snow\n9) Sun\n10 - Wind\n11 - 12 Fog\n13\xE2\x80\x93"
      "95 Calm\n"
      "96-00 Roll twice\n## B\n1 x\n2-3 y\n4\tz\n## C\n1 a\n2 b\n0 c\n3-9 d\n## D\n1-999 a\n000 b\n");
  CHECK(c.lib->tables == 4);
  CHECK(c.lib->problems == 0);
  CHECK(c.lib->table[0].sides == 100);
  SAME(c.at(0, 1), "A broken fence");
  SAME(c.at(0, 5), "A broken fence");
  SAME(c.at(0, 6), "Rain");
  SAME(c.at(0, 7), "Hail");
  SAME(c.at(0, 8), "Snow");
  SAME(c.at(0, 9), "Sun");
  SAME(c.at(0, 10), "Wind");
  SAME(c.at(0, 12), "Fog");
  SAME(c.at(0, 13), "Calm");
  SAME(c.at(0, 95), "Calm");
  SAME(c.at(0, 96), "Roll twice");
  SAME(c.at(0, 100), "Roll twice");
  CHECK(c.lib->table[1].sides == 4);
  SAME(c.at(1, 4), "z");
  CHECK(c.lib->table[2].sides == 10);  // 0 is 10
  SAME(c.at(2, 10), "c");
  CHECK(c.lib->table[3].sides == 1000);  // 000 is 1000
  SAME(c.at(3, 1000), "b");
  // Every line numbered and no range: still a numbered table.
  Card n("1 One\n2 Two\n4 Four\n3 Three\n");
  CHECK(n.lib->table[0].style == mt::Style::Numbered);
  SAME(n.at(0, 4), "Four");
}

static void testD66() {
  std::string all = "## Names\n";
  for (int a = 1; a <= 6; ++a)
    for (int b = 1; b <= 6; ++b)
      all += std::to_string(a * 10 + b) + " Name " + std::to_string(a) + std::to_string(b) + "\n";
  Card c(all + "## Runs\n11-13 a\n14-22 b\n23-36 c\n41-66 d\n## Holes\n11-15 a\n23-66 b\n## Not\n11-20 a\n1-10 b\n");
  CHECK(c.lib->tables == 4);
  CHECK(c.lib->table[0].style == mt::Style::D66);
  CHECK(c.lib->table[0].sides == 66);
  SAME(c.at(0, 11), "Name 11");
  SAME(c.at(0, 66), "Name 66");
  CHECK(c.lib->table[1].style == mt::Style::D66);
  SAME(c.at(1, 21), "b");
  // 17 to 20 are not on a d66, so only what it can roll is missing.
  CHECK(c.lib->table[2].style == mt::Style::D66);
  CHECK(c.lib->problems == 1);
  SAME(c.said(0), "Nothing for 16 to 22. Rolling one of those says so.");
  SAME(c.place(0), "Test.txt, Holes");
  CHECK(c.lib->table[3].style == mt::Style::Numbered);
  CHECK(c.lib->table[3].sides == 20);

  // Two dice, each face as likely.
  int seen[67] = {};
  const auto die = [](void*, int n) { return std::rand() % n; };
  for (int i = 0; i < 36000; ++i) {
    const int v = mt::rollNumber(c.lib->table[0], die, nullptr);
    CHECK(v >= 11 && v <= 66 && v % 10 >= 1 && v % 10 <= 6);
    if (v <= 66) ++seen[v];
  }
  for (int a = 1; a <= 6; ++a)
    for (int b = 1; b <= 6; ++b) CHECK(seen[a * 10 + b] > 800 && seen[a * 10 + b] < 1200);
}

static void testMistakes() {
  Card c(
      "## Rumours\n1-10 One\n11-20 Two\n15-25 Three\nWet cat\n40-30 Back\n00-05 Zero\n50-1200 Big\n26-30\n36-50 Last\n"
      "52 Late\n60 End\n##\nx\n## Hollow\n# only a note\n## Fine\na\nb\n");
  const mt::Library& l = *c.lib;
  CHECK(l.tables == 3);
  CHECK(l.table[0].sides == 60);
  SAME(l.table[1].name, "Line 13");
  SAME(l.table[2].name, "Fine");
  CHECK(l.problems == 9);
  // finish() reports a table's own troubles in the order of its lines.
  SAME(c.said(0), "A table with no name after its ##. It is listed as \"Line 13\".");
  SAME(c.said(1), "\"15-25 Three\" overlaps line 3. The first line wins.");
  SAME(c.place(1), "Test.txt, line 4");
  SAME(c.said(2), "\"Wet cat\" has no number, but the rest of the table does. Skipped.");
  SAME(c.place(2), "Test.txt, line 5");
  SAME(c.said(3), "\"40-30 Back\" runs backwards. Put the low number first. Skipped.");
  SAME(c.said(4), "\"00-05 Zero\" starts at zero, but zero is the top of the die. Put it last. Skipped.");
  SAME(c.said(5), "\"50-1200 Big\" goes past 1000, the biggest die. Skipped.");
  SAME(c.said(6), "\"26-30\" has nothing after its number. Skipped.");
  SAME(c.said(7), "Nothing for 26 to 35, and 8 more. Rolling one of those says so.");
  SAME(c.place(7), "Test.txt, Rumours");
  SAME(c.said(8), "This table has no results to roll, so it is not listed.");
  // The first line wins, and a gap is empty rather than a mistake.
  SAME(c.at(0, 15), "Two");
  SAME(c.at(0, 25), "Three");
  SAME(c.at(0, 51), "");
  SAME(c.at(0, 30), "");
  SAME(c.at(1, 1), "x");

  Card gap("1 a\n3 c\n");
  SAME(gap.said(0), "Nothing for 2. Rolling it says so.");
}

static void testOddFiles() {
  CHECK(Card("").lib->tables == 0);
  SAME(Card("").said(0), "There is no table in this file.");
  SAME(Card("# notes only\n\n").said(0), "There is no table in this file.");
  SAME(Card(std::string("\xFF\xFE"
                        "a\0b\0",
                        6))
           .said(0),
       "This is not a plain text file. Save it as UTF-8 text.");
  SAME(Card(std::string("a\0b\0", 4)).said(0), "This is not a plain text file. Save it as UTF-8 text.");
  // A byte-order mark, and no newline at the end.
  Card bom("\xEF\xBB\xBF## Weather\nRain");
  SAME(bom.lib->table[0].name, "Weather");
  SAME(bom.at(0, 1), "Rain");
  // Old line endings alone.
  Card mac("## M\ra\rb\r");
  CHECK(mac.lib->tables == 1 && mac.lib->table[0].sides == 2);
  // Typographic marks become the plain ones; other letters stay.
  Card fancy(
      "## T\nIt\xE2\x80\x99s \xE2\x80\x9C"
      "fine\xE2\x80\x9D\xE2\x80\xA6\nK\xC3\xA5re\nCaf\xE9\n");
  SAME(fancy.at(0, 1), "It's \"fine\"...");
  SAME(fancy.at(0, 2), "K\xC3\xA5re");
  SAME(fancy.at(0, 3), "Caf?");
  SAME(fancy.said(0), "Some letters cannot be read and show as \"?\". Save it as UTF-8 text.");
  // A line longer than is kept, cut between characters.
  std::string wide = "## L\n";
  for (int i = 0; i < 400; ++i) wide += "\xC3\xA5";
  Card l(wide + "\nnext\n");
  CHECK(l.lib->problems == 0);
  CHECK(l.lib->table[0].sides == 2);
  CHECK(l.at(0, 1).size() < static_cast<size_t>(mt::kTextBytes));
  CHECK(l.at(0, 1).find("...") != std::string::npos);
  SAME(l.at(0, 2), "next");
  // Too much file.
  Card big("## B\n" + std::string(70000, 'x') + "\n## After\ny\n");
  CHECK(big.lib->tables == 1);
  SAME(big.said(0), "Only the first 64 KB is read. Split it into smaller files.");
  // A file that cannot be read.
  mt::Library lib;
  mt::Reader reader;
  reader.scan({nullptr, readBroken}, "x.txt", lib);
  CHECK(lib.tables == 0 && lib.problems == 1 && lib.problem[0].what == mt::Trouble::NoRead);
  mt::Roll r;
  CHECK(!reader.look({nullptr, readBroken}, mt::TableInfo{}, 1, r));
  // A name too long for the card's list.
  reader.scan({nullptr, readBroken}, (std::string(90, 'n') + ".txt").c_str(), lib);
  CHECK(lib.problem[1].what == mt::Trouble::LongName);
}

static void testMany() {
  std::string s;
  for (int i = 0; i < 200; ++i) s += "## Table " + std::to_string(i) + "\na\nb\n";
  Card c(s);
  CHECK(c.lib->tables == mt::kMaxTables);
  CHECK(c.lib->problems == 200 - mt::kMaxTables);
  SAME(c.at(100, 2), "b");
  CHECK(mt::find(*c.lib, "Test.txt", "Table 7") == 7);
  CHECK(mt::find(*c.lib, "Test.txt", "Table 700") == -1);
  CHECK(mt::find(*c.lib, "Other.txt", "Table 7") == -1);
  Card d("a\nb\n");
  for (int i = 0; i < 40; ++i) d.reader->scan(d.source(), ("f" + std::to_string(i) + ".txt").c_str(), *d.lib);
  CHECK(d.lib->files == mt::kMaxFiles);
  CHECK(d.lib->tables == mt::kMaxFiles);
}

// Any bytes at all: every table listed rolls every number it can, and nothing
// reads or writes out of bounds (the sanitizers are watching).
static void testNoise() {
  const char* const bits[] = {"## ",          "#",  "\n",  "\r\n", "- ", "1",  "0",  "00",          "-",
                              "\xE2\x80\x93", ". ", ") ",  " ",    "a",  "66", "11", "1000",        "\xC3\xA5",
                              "\xE9",         "\t", "x\n", "12",   ":",  "\r", "|",  "999999999999"};
  std::srand(3);
  for (int round = 0; round < 6000; ++round) {
    std::string s;
    const int n = std::rand() % 60;
    for (int i = 0; i < n; ++i) s += bits[std::rand() % (sizeof(bits) / sizeof(bits[0]))];
    if (round % 7 == 0) s += std::string(static_cast<size_t>(std::rand() % 700), "a\xC3\xA5 "[std::rand() % 4]);
    Card c(s);
    for (int i = 0; i < c.lib->tables; ++i) {
      const mt::TableInfo& t = c.lib->table[i];
      CHECK(t.sides >= 1 && t.sides <= mt::kMaxNumber);
      int filled = 0;
      for (int v = 1; v <= t.sides; ++v) filled += c.at(i, v).empty() ? 0 : 1;
      CHECK(filled > 0);
      if (t.style == mt::Style::Even) CHECK(filled == t.sides);
    }
    for (int i = 0; i < c.lib->problems && i < mt::kMaxProblems; ++i) CHECK(!c.said(i).empty() && !c.place(i).empty());
  }
}

static std::string words(const mt::Roll& r, void (*f)(const mt::Roll&, char*, int), const int size = 256) {
  char out[256];
  f(r, out, size);
  return out;
}

static void testWords() {
  mt::Roll r;
  std::strcpy(r.table, "Weather");
  std::strcpy(r.text, "Fog off the river. It lifts by noon, or it does not lift at all.");
  r.number = 37;
  r.sides = 100;
  r.style = mt::Style::Numbered;
  r.lo = 31;
  r.hi = 40;
  SAME(words(r, mt::title), "Fog off the river");
  SAME(words(r, mt::body), "It lifts by noon, or it does not lift at all.");
  SAME(words(r, mt::meta), "Rolled 37 on d100 (31-40)");
  SAME(words(r, mt::brief), "Weather: Fog off the river");
  SAME(words(r, mt::title, 10), "Fog of...");
  std::strcpy(r.text, "Mr. Finch waits. He is late.");
  SAME(words(r, mt::title), "Mr. Finch waits");
  std::strcpy(r.text, "Is it over? No!");
  SAME(words(r, mt::title), "Is it over?");
  SAME(words(r, mt::body), "No!");
  std::strcpy(r.text, "And then...");
  SAME(words(r, mt::title), "And then...");
  SAME(words(r, mt::body), "");
  r.lo = r.hi = 6;
  SAME(words(r, mt::meta), "Rolled 37 on d100");
  r.text[0] = '\0';
  r.number = 59;
  SAME(words(r, mt::title), "Nothing for 59");
  r.style = mt::Style::Even;
  r.sides = 72;
  SAME(words(r, mt::meta), "Rolled 59 of 72");
}

static void testLog() {
  auto log = std::make_unique<mt::Log>();
  mt::Roll r;
  std::strcpy(r.table, "T");
  for (int i = 1; i <= mt::kLog + 5; ++i) {
    r.number = static_cast<uint16_t>(i);
    std::snprintf(r.text, sizeof(r.text), i % 5 ? "%d, and K\xC3\xA5re" : "", i);
    mt::add(*log, r);
    if (i % 3 == 0) mt::readingLogged(*log);
  }
  CHECK(log->len == mt::kLog);
  CHECK(log->roll[0].number == 6);
  CHECK(log->roll[mt::kLog - 1].newer == 0);
  auto buffer = std::make_unique<char[]>(mt::kLogBytes);
  CHECK(mt::serialize(*log, buffer.get(), mt::kLogBytes) > 0);
  auto back = std::make_unique<mt::Log>();
  mt::parse(buffer.get(), *back);
  CHECK(back->len == log->len);
  for (int i = 0; i < log->len; ++i) {
    CHECK(back->roll[i].number == log->roll[i].number && back->roll[i].newer == log->roll[i].newer);
    SAME(back->roll[i].text, log->roll[i].text);
  }
  // The fullest log there can be fits its buffer.
  std::memset(r.table, 'W', mt::kNameBytes - 1);
  std::memset(r.text, 'W', mt::kTextBytes - 1);
  r.number = r.sides = r.lo = r.hi = 1000;
  for (int i = 0; i < mt::kLog; ++i) mt::add(*log, r);
  for (int i = 0; i < 300; ++i) mt::readingLogged(*log);
  CHECK(mt::serialize(*log, buffer.get(), mt::kLogBytes) > 0);
  mt::parse(buffer.get(), *back);
  CHECK(back->len == mt::kLog && back->roll[0].newer == 255);
  CHECK(mt::serialize(*log, buffer.get(), 100) == -1);
  // Nonsense costs only its own line.
  mt::parse("M1\nrubbish\n5 6 0 0 0 0\tT\tHello\n9 9 9\tT\tx\n5000 6 0 0 0 0\tT\tx\n", *back);
  CHECK(back->len == 1);
  SAME(back->roll[0].text, "Hello");
  mt::parse("", *back);
  CHECK(back->len == 0);
}

static void testOptions() {
  mt::Options o;
  CHECK(o.total && !o.mine && o.hidden == 0);
  for (int i = 0; i < mt::kOracles - 1; ++i) CHECK(mt::toggle(o, static_cast<mt::Oracle>(i)));
  CHECK(!mt::toggle(o, mt::Oracle::Mine));  // the last one stays
  CHECK(mt::shows(o, mt::Oracle::Mine));
  CHECK(mt::visible(o, mt::Oracle::Fantasy) == mt::Oracle::Mine);
  CHECK(mt::toggle(o, mt::Oracle::SciFi));
  CHECK(mt::visible(o, mt::Oracle::Fantasy) == mt::Oracle::SciFi);
  CHECK(mt::visible(o, mt::Oracle::Mystery) == mt::Oracle::Mine);
  o.mine = true;
  o.total = false;
  std::strcpy(o.file, "My valley.txt");
  std::strcpy(o.table, "Who is on the road?");
  for (int i = 0; i < 8; ++i) mt::keepRoll(o, ("4 | " + std::to_string(i) + " 8").c_str());
  char buffer[mt::kOptionsBytes];
  CHECK(mt::serialize(o, buffer, sizeof(buffer)) > 0);
  mt::Options b;
  mt::parse(buffer, b);
  CHECK(b.hidden == o.hidden && b.mine && !b.total && b.rollsLen == mt::kRollsKept);
  SAME(b.file, o.file);
  SAME(b.table, o.table);
  SAME(b.rolls[5], "4 | 7 8");
  // From a newer version, with an oracle and a setting this one has not got.
  mt::parse("hidden someday recluse\nsparkle on\ntotal off\n", b);
  CHECK(!mt::shows(b, mt::Oracle::Recluse) && mt::shows(b, mt::Oracle::Fantasy) && !b.total);
  mt::parse("hidden fantasy scifi mystery onepage recluse mythic mytables\n", b);
  CHECK(b.hidden == 0);
  // Settings from before Mythic: it shows, and nothing else changes.
  mt::parse("hidden fantasy scifi mystery onepage recluse\nmine on\ntotal on\nfile a.txt\ntable b\n", b);
  CHECK(mt::shows(b, mt::Oracle::Mythic) && mt::inUse(b, 0) == mt::Oracle::Mine);
  mt::parse("hidden\nmine off\nmythic on\n", b);
  CHECK(mt::inUse(b, 2) == mt::Oracle::Mythic);
  mt::parse("hidden\nmine on\nmythic on\n", b);
  CHECK(b.mine && !b.mythic);
  // The fullest settings fit.
  std::memset(o.file, 'W', mt::kFileNameBytes - 1);
  std::memset(o.table, 'W', mt::kNameBytes - 1);
  for (int i = 0; i < 6; ++i) mt::keepRoll(o, std::string(200, '9').c_str());
  CHECK(mt::serialize(o, buffer, sizeof(buffer)) > 0);
}

static void testExample(const char* path) {
  std::ifstream in(path, std::ios::binary);
  std::stringstream s;
  s << in.rdbuf();
  SAME(s.str(), mt::kExampleFile);
  Card c(mt::kExampleFile, mt::kExampleName);
  CHECK(c.lib->tables == 4);
  CHECK(c.lib->problems == 0);
  CHECK(c.lib->table[0].sides == 100);
  CHECK(c.lib->table[1].style == mt::Style::Even && c.lib->table[1].sides == 7);
  CHECK(c.lib->table[2].style == mt::Style::D66);
  CHECK(c.lib->table[3].sides == 6);
}

// A Tabletop save written before My tables existed reads the same and is
// written back byte for byte, so an older version can still read it.
static const char kOldSave[] =
    "T4 931318748 0 1 0 0\n"
    "52 51 1 0 2 33 21 41 39 45 5 36 27 0 6 46 20 35 51 3 49 16 8 47 34 9 44 19 10 32 48 13 22 11 50 1 17 43 40 14 29 "
    "30 7 23 26 25 12 28 37 38 4 18 24 42 31 30 0\n"
    "78 77 1 2 64 28 2 16 7 3 72 50 49 32 21 46 8 71 25 77 52 33 10 55 35 23 9 20 40 24 30 74 66 53 56 44 65 57 61 11 "
    "13 76 43 59 4 68 63 58 54 45 1 14 29 19 17 38 31 27 73 12 62 6 34 51 42 22 5 15 0 36 26 47 67 41 37 48 70 18 69 "
    "60 39 150 0\n"
    "3 1 1 3 1 6 1 10 1 10\n"
    "P 2 4 14\n"
    "0 0 2 90 84 73 6 0 46 30 1 1\n"
    "0 1 2 1 98 68 2 0 0 0 0 0\n"
    "0 2 2 32 6 25 0 0 0 0 0 0\n"
    "0 3 2 100 62 69 61 23 4 0 30 0\n"
    "1 0 2 83 38 3 42 8 83 7 2 4\n"
    "1 1 2 34 1 57 0 0 0 0 0 0\n"
    "1 2 2 52 81 6 0 0 0 0 0 0\n"
    "1 3 2 47 79 22 30 34 2 14 94 0\n"
    "2 0 2 62 19 7 13 12 17 31 3 3\n"
    "2 1 2 32 9 10 3 0 0 0 0 0\n"
    "2 2 2 39 35 26 0 0 0 0 0 0\n"
    "2 3 2 53 10 12 1 18 8 13 16 0\n"
    "3 0 1 1 1 4 255 255 255 255 255 255\n"
    "4 0 2 1 1 6 3 0 0 0 0 0\n"
    "I 1 17 20 20 20 20 20 1 -3\n"
    "C 2 1 1 8 0 0 0 0 0 4 0 0 0 0 0\n"
    "N 0: 9:Old troll 0:\n";

static void testOldSave() {
  tt::Table t;
  CHECK(tt::parse(kOldSave, t));
  CHECK(t.oracle.len == 14 && t.oracle.genre == tt::Genre::Recluse);
  SAME(t.hp.name[1], "Old troll");
  char out[4096];
  CHECK(tt::serialize(t, out, sizeof(out)) > 0);
  SAME(out, kOldSave);
  // The oracles an older version knows. A new one must not be written there:
  // it would refuse the whole save.
  CHECK(tt::kGenres == 5);
}

static void testGrouped() {
  tt::Dice d;
  tt::addDie(d, tt::Die::D10);
  tt::addDie(d, tt::Die::D6);
  tt::addDie(d, tt::Die::D10);
  d.value[0] = 3;
  d.value[1] = 4;
  d.value[2] = 8;
  char out[mt::kDiceTextBytes];
  tt::grouped(d, out, sizeof(out));
  SAME(out, "4 | 3 8");
  while (tt::addDie(d, tt::Die::D100)) {
  }
  for (int i = 0; i < d.count; ++i) d.value[i] = 100;
  tt::grouped(d, out, sizeof(out));
  SAME(out, "100 | 100 100 | 100 100 100 100 100 100 100 100 100");
}

int main(int argc, char** argv) {
  testPlainLists();
  testNumbers();
  testD66();
  testMistakes();
  testOddFiles();
  testMany();
  testNoise();
  testWords();
  testLog();
  testOptions();
  if (argc > 1) testExample(argv[1]);
  testOldSave();
  testGrouped();
  std::printf("mytables: %d checks, %d failed\n", checks, failures);
  return failures ? 1 : 0;
}
