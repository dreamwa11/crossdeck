#include <cstdio>
#include <cstring>
#include <string>

#include "MapCrawlCore.h"
#include "PromptsCore.h"
#include "TurnsCore.h"

static int failures = 0;
#define CHECK(c)                                               \
  do {                                                         \
    if (!(c)) {                                                \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); \
      ++failures;                                              \
    }                                                          \
  } while (0)

static void testPromptsParse() {
  std::string text =
      "\xEF\xBB\xBF# note\r\n"
      "## Part one\n"
      "First prompt  \n"
      "\n"
      "- Second, from a list\n"
      "12. Third, numbered\n"
      "### Part two\n"
      "#not shown\n"
      "Fourth";
  prompts::Deck d;
  prompts::parse(&text[0], d);
  CHECK(d.count == 4);
  CHECK(std::strcmp(d.prompt[0], "First prompt") == 0);
  CHECK(std::strcmp(d.prompt[1], "Second, from a list") == 0);
  CHECK(std::strcmp(d.prompt[2], "Third, numbered") == 0);
  CHECK(std::strcmp(d.prompt[3], "Fourth") == 0);
  CHECK(d.sectionCount == 2);
  CHECK(d.section[0] == 0 && d.section[3] == 1);
  CHECK(std::strcmp(d.sections[1], "Part two") == 0);

  std::string example = prompts::kExampleDeck;
  prompts::parse(&example[0], d);
  CHECK(d.count >= 12);
  CHECK(d.sectionCount == 4);
}

static void testPromptsOrder() {
  prompts::Place p;
  uint16_t a[50];
  prompts::dealOrder(p, 50, a);
  for (int i = 0; i < 50; ++i) CHECK(a[i] == i);
  p.shuffled = true;
  p.seed = 12345;
  prompts::dealOrder(p, 50, a);
  bool seen[50] = {};
  int moved = 0;
  for (int i = 0; i < 50; ++i) {
    CHECK(a[i] < 50 && !seen[a[i]]);
    seen[a[i]] = true;
    moved += a[i] != i;
  }
  CHECK(moved > 10);
  uint16_t b[50];
  prompts::dealOrder(p, 50, b);
  CHECK(std::memcmp(a, b, sizeof(a)) == 0);  // same seed, same shuffle
}

static void testPromptsPlaces() {
  prompts::Places ps;
  std::snprintf(ps.last, sizeof(ps.last), "%s", "Deck two.txt");
  prompts::Place& one = prompts::placeFor(ps, "Deck one.txt");
  one.pos = 4;
  one.shuffled = true;
  one.seed = 99;
  prompts::placeFor(ps, "Deck two.txt").pos = -1;
  char buf[4096];
  CHECK(prompts::serialize(ps, buf, sizeof(buf)) > 0);
  prompts::Places back;
  prompts::parsePlaces(buf, back);
  CHECK(back.n == 2);
  CHECK(std::strcmp(back.last, "Deck two.txt") == 0);
  const prompts::Place* f = prompts::findPlace(back, "Deck one.txt");
  CHECK(f && f->pos == 4 && f->shuffled && f->seed == 99);
  CHECK(prompts::findPlace(back, "nope") == nullptr);
  // Full: the oldest goes.
  for (int i = 0; i < prompts::kMaxDecks + 3; ++i) {
    char n[16];
    std::snprintf(n, sizeof(n), "d%d", i);
    prompts::placeFor(back, n);
  }
  CHECK(back.n == prompts::kMaxDecks);
  CHECK(prompts::findPlace(back, "Deck one.txt") == nullptr);
}

static void testTurns() {
  turns::Turns t;
  CHECK(turns::add(t, "Goblin", 12));
  CHECK(turns::add(t, "Mira", 15));
  CHECK(turns::add(t, "Ogre", 12));
  CHECK(std::strcmp(t.e[0].name, "Mira") == 0);
  CHECK(std::strcmp(t.e[1].name, "Goblin") == 0);  // ties: first added first
  CHECK(std::strcmp(t.e[2].name, "Ogre") == 0);
  turns::next(t);
  CHECK(t.current == 0 && t.round == 1);
  turns::next(t);
  turns::next(t);
  CHECK(t.current == 2);
  turns::next(t);
  CHECK(t.current == 0 && t.round == 2);
  turns::toggleOut(t, 1);
  turns::next(t);
  CHECK(t.current == 2);  // the goblin is down, skipped
  turns::previous(t);
  CHECK(t.current == 0 && t.round == 2);
  // The turn stays with its owner when the order changes.
  const int at = turns::setInit(t, 2, 20);
  CHECK(at == 0 && std::strcmp(t.e[0].name, "Ogre") == 0);
  CHECK(std::strcmp(t.e[t.current].name, "Mira") == 0);
  turns::rename(t, 0, "Big ogre\n");
  CHECK(std::strcmp(t.e[0].name, "Big ogre") == 0);
  char buf[1024];
  CHECK(turns::serialize(t, buf, sizeof(buf)) > 0);
  turns::Turns back;
  CHECK(turns::parse(buf, back));
  CHECK(back.n == 3 && back.round == 2 && back.current == t.current);
  CHECK(std::strcmp(back.e[0].name, "Big ogre") == 0 && back.e[0].init == 20);
  CHECK(back.e[2].out);
  // Removing the one whose turn it is passes it on.
  turns::remove(back, back.current);
  CHECK(back.n == 2 && back.current >= 0 && !back.e[back.current].out);
  turns::restart(back);
  CHECK(back.round == 1 && back.current == -1);
  for (int i = 0; i < turns::kMaxEntries; ++i) turns::add(back, "x", i);
  CHECK(back.n == turns::kMaxEntries);
  CHECK(!turns::parse("garbage", back));
}

static void testMap() {
  mapcrawl::Map m;
  mapcrawl::start(m, mapcrawl::Mode::Dungeon, 42);
  CHECK(mapcrawl::litCount(m) == 1);
  CHECK(mapcrawl::tapAt(m, 0, 0) == mapcrawl::Move::None);  // too far
  const int sx = m.x;
  const int sy = m.y;
  const auto mv = mapcrawl::tapAt(m, sx, sy - 1);
  CHECK(mv == mapcrawl::Move::Revealed || mv == mapcrawl::Move::RevealedBlocked);
  CHECK(mapcrawl::litCount(m) == 2);
  // Walk the whole map by always lighting something reachable.
  for (int step = 0; step < 400; ++step) {
    bool any = false;
    for (int y = 0; y < mapcrawl::kRows && !any; ++y)
      for (int x = 0; x < mapcrawl::kCols && !any; ++x)
        if (mapcrawl::reachable(m, x, y)) {
          mapcrawl::tapAt(m, x, y);
          any = true;
        }
    if (!any) {
      // Step to any other lit, open square.
      for (int y = 0; y < mapcrawl::kRows && !any; ++y)
        for (int x = 0; x < mapcrawl::kCols && !any; ++x)
          if (mapcrawl::lit(m, x, y) && !mapcrawl::blocked(m, x, y) && (x != m.x || y != m.y) &&
              step % 7 == (x + y) % 7)
            any = mapcrawl::tapAt(m, x, y) == mapcrawl::Move::Stepped;
    }
  }
  CHECK(mapcrawl::litCount(m) > 20);
  CHECK(!mapcrawl::blocked(m, m.x, m.y));
  char buf[1024];
  CHECK(mapcrawl::serialize(m, buf, sizeof(buf)) > 0);
  mapcrawl::Map back;
  CHECK(mapcrawl::parse(buf, back));
  CHECK(std::memcmp(back.cell, m.cell, sizeof(m.cell)) == 0 && back.x == m.x && back.y == m.y && back.rng == m.rng);
  CHECK(!mapcrawl::parse("M 9 0 0 1\n", back));
  mapcrawl::start(m, mapcrawl::Mode::Wilds, 7);
  CHECK(std::strcmp(mapcrawl::kindOf(m.mode, m.cell[m.y][m.x] - 1).name, "Camp") == 0);
}

// The card's "Then ...": always who next() would give, asked first.
static void testTurnsUpNext() {
  turns::Turns t;
  bool up = true;
  CHECK(turns::upNext(t, &up) == -1);
  CHECK(!up);
  for (int i = 0; i < 5; ++i) CHECK(turns::add(t, "P", 20 - i));
  turns::toggleOut(t, 0);
  turns::toggleOut(t, 3);
  for (int step = 0; step < 40; ++step) {
    if (step == 17) turns::toggleOut(t, 3);
    const int round = t.round;
    const int want = turns::upNext(t, &up);
    turns::next(t);
    CHECK(t.current == want);
    CHECK(up == (t.round > round));
  }
  // The only one left follows themself, a round later.
  for (int i = 0; i < t.n; ++i)
    if (!t.e[i].out && i != t.current) turns::toggleOut(t, i);
  CHECK(turns::upNext(t, &up) == t.current);
  CHECK(up);
  turns::toggleOut(t, t.current);
  CHECK(turns::upNext(t) == -1);
}

int main() {
  testPromptsParse();
  testPromptsOrder();
  testPromptsPlaces();
  testTurns();
  testTurnsUpNext();
  testMap();
  if (failures) {
    std::printf("%d failure(s)\n", failures);
    return 1;
  }
  std::printf("story: all passed\n");
  return 0;
}
