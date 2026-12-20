// Host tests for the Dessen Cards deck (dessen/apps/cards_core.h), including
// parity with CrossDeck's own Tabletop deck: the same seed must deal the same
// cards in both, jokers or not.
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "../../src/apps_local/tabletop/TabletopCore.h"
#include "../apps/cards_core.h"

static int checks = 0, failed = 0;
#define CHECK(cond, what)                                 \
  do {                                                    \
    ++checks;                                             \
    if (!(cond)) {                                        \
      ++failed;                                           \
      std::printf("FAIL %s (line %d)\n", what, __LINE__); \
    }                                                     \
  } while (0)

static bool same(const cards_deck& a, const cards_deck& b) {
  return a.rng == b.rng && std::memcmp(a.order, b.order, CARDS_MAX) == 0 && a.left == b.left && a.size == b.size &&
         a.jokers == b.jokers && a.back == b.back && a.current == b.current && a.history_len == b.history_len &&
         std::memcmp(a.history, b.history, CARDS_HISTORY) == 0;
}

static bool is_permutation(const cards_deck& d) {
  bool seen[CARDS_MAX] = {};
  for (int i = 0; i < d.size; ++i) {
    if (d.order[i] >= d.size || seen[d.order[i]]) return false;
    seen[d.order[i]] = true;
  }
  return true;
}

int main() {
  // A fresh deck: 52 cards, a permutation, nothing on the table.
  cards_deck d;
  cards_start(&d, 12345);
  CHECK(d.size == 52 && d.left == 52, "a fresh deck holds 52 cards");
  CHECK(is_permutation(d), "a shuffle is a permutation of the deck");
  CHECK(d.current == CARDS_NONE && d.history_len == 0, "a fresh deck has nothing on the table");

  // Parity with CrossDeck: start() there shuffles the playing deck first.
  for (uint32_t seed : {1u, 12345u, 0xDEADBEEFu, 424242u}) {
    tabletop::Table t;
    tabletop::start(t, seed);
    cards_deck c;
    cards_start(&c, seed);
    CHECK(std::memcmp(t.cards.order, c.order, 52) == 0, "the same seed deals CrossDeck's order");
    CHECK(t.cards.back == c.back, "the same seed picks CrossDeck's back");
    // With the jokers in, from one generator state on both sides (start()
    // there goes on to shuffle the tarot deck, so it is seeded again).
    t.rng.seed(seed);
    t.jokers = true;
    tabletop::shuffle(t, t.cards, false);
    c.rng = seed;
    c.jokers = 1;
    cards_shuffle(&c);
    CHECK(c.size == 54 && std::memcmp(t.cards.order, c.order, 54) == 0,
          "with jokers, the same generator deals CrossDeck's order");
  }

  // Draws walk the order from the top; the table moves to the strip.
  cards_start(&d, 7);
  const uint8_t first = d.order[51], second = d.order[50];
  CHECK(cards_draw(&d) && d.current == first && d.left == 51, "a draw turns over the top card");
  CHECK(cards_draw(&d) && d.current == second && d.history_len == 1 && d.history[0] == first,
        "the card on the table moves to the strip");
  for (int i = 0; i < 10; ++i) cards_draw(&d);
  CHECK(d.history_len == CARDS_HISTORY, "the strip keeps five");
  CHECK(d.history[CARDS_HISTORY - 1] == d.order[d.left + 1], "the strip's newest is the card drawn before this one");

  // Drawing the whole deck, then once more.
  cards_start(&d, 99);
  bool seen[CARDS_MAX] = {};
  int drawn = 0;
  while (cards_draw(&d)) {
    CHECK(!seen[d.current], "no card comes up twice");
    seen[d.current] = true;
    ++drawn;
  }
  CHECK(drawn == 52 && d.left == 0, "every card comes up once");
  CHECK(cards_draw(&d) == 0, "an empty deck draws nothing");

  // Jokers: the deck grows to 54, reshuffled, and back.
  cards_start(&d, 5);
  cards_draw(&d);
  cards_toggle_jokers(&d);
  CHECK(d.size == 54 && d.left == 54 && d.current == CARDS_NONE && is_permutation(d), "jokers on: 54, reshuffled");
  cards_toggle_jokers(&d);
  CHECK(d.size == 52 && is_permutation(d), "jokers off: 52 again");

  // Names.
  char name[32];
  cards_name(0, name, sizeof name);
  CHECK(std::strcmp(name, "Ace of Spades") == 0, "card 0 is the Ace of Spades");
  cards_name(13 + 11, name, sizeof name);
  CHECK(std::strcmp(name, "Queen of Hearts") == 0, "card 24 is the Queen of Hearts");
  cards_name(52, name, sizeof name);
  CHECK(std::strcmp(name, "Joker") == 0, "card 52 is a Joker");
  cards_name(13 * 2 + 9, name, 6);
  CHECK(std::strcmp(name, "Ten o") == 0, "a short buffer is cut, and ends");
  CHECK(cards_is_red(13) && cards_is_red(26) && !cards_is_red(0) && !cards_is_red(39) && !cards_is_red(52),
        "hearts and diamonds are red; spades, clubs and jokers are not");

  // Save and load, and what load refuses.
  cards_start(&d, 31337);
  cards_toggle_jokers(&d);
  for (int i = 0; i < 8; ++i) cards_draw(&d);
  uint8_t buf[CARDS_SAVE_BYTES + 4];
  const int n = cards_save(&d, buf, sizeof buf);
  CHECK(n == CARDS_SAVE_BYTES, "save writes its size");
  cards_deck back;
  cards_start(&back, 1);
  CHECK(cards_load(&back, buf, n) && same(back, d), "load gives back the saved deck");
  CHECK(cards_save(&d, buf, CARDS_SAVE_BYTES - 1) == 0, "save refuses a short buffer");

  const cards_deck before = back;
  uint8_t bad[CARDS_SAVE_BYTES];
  std::memcpy(bad, buf, sizeof bad);
  bad[0] = 'X';
  CHECK(!cards_load(&back, bad, n), "load refuses the wrong magic");
  std::memcpy(bad, buf, sizeof bad);
  bad[1] = 9;
  CHECK(!cards_load(&back, bad, n), "load refuses another version");
  CHECK(!cards_load(&back, buf, n - 1), "load refuses a short file");
  std::memcpy(bad, buf, sizeof bad);
  bad[2 + 4] = bad[2 + 4 + 1];  // the same card twice in what is left
  CHECK(!cards_load(&back, bad, n), "load refuses a card twice");
  std::memcpy(bad, buf, sizeof bad);
  bad[2 + 4 + CARDS_MAX] = 200;  // left past the deck
  CHECK(!cards_load(&back, bad, n), "load refuses a count past the deck");
  CHECK(same(back, before), "a refused load leaves the deck alone");

  // CrossDeck's table save: a three-card spread from the last two of the 56
  // minors leaves two on the table, and the save must load back (it once
  // did not, and a table that will not load starts over).
  {
    tabletop::Table t;
    tabletop::start(t, 99);
    t.spread = true;
    t.arcana = tabletop::Arcana::Minor;
    tabletop::shuffle(t, t.tarot, true);
    while (t.tarot.left) tabletop::draw(t, t.tarot, tabletop::kSpread, true);
    static char buf[8192];
    const int n = tabletop::serialize(t, buf, sizeof buf);
    tabletop::Table back;
    CHECK(t.tarot.shown == 2, "the 56 minors end on a spread of two");
    CHECK(n > 0 && tabletop::parse(buf, back) && back.tarot.shown == 2 && back.tarot.left == 0,
          "a table with a short spread loads back");
  }

  std::printf("cards: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}
