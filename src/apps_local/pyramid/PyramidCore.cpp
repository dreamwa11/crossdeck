#include "PyramidCore.h"

#include <cstdio>
#include <utility>

namespace pyramid {

const char* levelName(const Level level) {
  switch (level) {
    case Level::Easy:
      return "EASY";
    case Level::Hard:
      return "HARD";
    default:
      return "NORMAL";
  }
}

int passesFor(const Level level) { return level == Level::Easy ? 0 : level == Level::Normal ? 3 : 1; }

namespace {

int value(const uint8_t id) { return pk::rankOf(id); }

// Settle the result: a cleared pyramid wins; nothing to remove and nothing to
// turn loses.
void settle(Game& g) {
  if (g.removed == kPyramid) {
    g.over = Over::Win;
    return;
  }
  uint8_t p[2];
  if (findRemoval(g, p) == 0 && !canTurn(g)) g.over = Over::Lose;
}

}  // namespace

void newGame(Game& g, const uint32_t seed, const Level level) {
  g = Game{};
  g.rng.seed(seed);
  g.level = level;
  uint8_t deck[pk::kCards];
  pk::shuffled(g.rng, deck);
  for (int i = 0; i < kPyramid; ++i) g.card[i] = deck[i];
  g.nStock = kStockMax;
  for (int i = 0; i < kStockMax; ++i) g.stock[i] = deck[kPyramid + i];
  g.pass = 1;
  settle(g);
}

bool isOpen(const Game& g, const int place) {
  if (place == kWaste) return g.nWaste > 0;
  if (place < 0 || place >= kPyramid || g.card[place] == kGone) return false;
  const int r = rowOf(place);
  if (r == kRows - 1) return true;
  const int c = place - placeOf(r, 0);
  return g.card[placeOf(r + 1, c)] == kGone && g.card[placeOf(r + 1, c + 1)] == kGone;
}

int openCard(const Game& g, const int place) {
  if (!isOpen(g, place)) return -1;
  return place == kWaste ? g.waste[g.nWaste - 1] : g.card[place];
}

bool canRemove(const Game& g, const uint8_t* places, const int n) {
  if (g.over != Over::No) return false;
  if (n == 1) {
    const int id = openCard(g, places[0]);
    return id >= 0 && value(static_cast<uint8_t>(id)) == 13;
  }
  if (n != 2 || places[0] == places[1]) return false;
  const int a = openCard(g, places[0]);
  const int b = openCard(g, places[1]);
  return a >= 0 && b >= 0 && value(static_cast<uint8_t>(a)) + value(static_cast<uint8_t>(b)) == 13;
}

bool remove(Game& g, const uint8_t* places, const int n) {
  if (!canRemove(g, places, n)) return false;
  g.idle = false;
  for (int i = 0; i < n; ++i) {
    if (places[i] == kWaste) {
      --g.nWaste;
    } else {
      g.card[places[i]] = kGone;
      ++g.removed;
    }
  }
  settle(g);
  return true;
}

int passesLeft(const Game& g) {
  const int limit = passesFor(g.level);
  return limit == 0 ? -1 : limit - g.pass;
}

bool canTurn(const Game& g) {
  if (g.nStock) return true;
  if (g.nWaste == 0 || passesLeft(g) == 0) return false;
  // With no limit, going round again only helps if the last time round did.
  return passesLeft(g) > 0 || !g.idle;
}

bool turn(Game& g) {
  if (g.over != Over::No || !canTurn(g)) return false;
  if (g.nStock) {
    g.waste[g.nWaste++] = g.stock[--g.nStock];
  } else {
    // The waste turns back over: its bottom card is the stock's next again.
    for (int i = 0; i < g.nWaste; ++i) g.stock[i] = g.waste[g.nWaste - 1 - i];
    g.nStock = g.nWaste;
    g.nWaste = 0;
    if (g.pass < 255) ++g.pass;
    g.idle = true;
  }
  settle(g);
  return true;
}

int findRemoval(const Game& g, uint8_t* places) {
  int open[kPyramid + 1];
  int n = 0;
  for (int p = 0; p <= kWaste; ++p)
    if (isOpen(g, p)) open[n++] = p;
  // Kings first, then the pyramid's lowest pairs.
  for (int i = 0; i < n; ++i) {
    if (value(static_cast<uint8_t>(openCard(g, open[i]))) == 13) {
      places[0] = static_cast<uint8_t>(open[i]);
      return 1;
    }
  }
  for (int i = n - 1; i >= 0; --i) {
    for (int j = i - 1; j >= 0; --j) {
      if (value(static_cast<uint8_t>(openCard(g, open[i]))) + value(static_cast<uint8_t>(openCard(g, open[j]))) ==
          13) {
        places[0] = static_cast<uint8_t>(open[j]);
        places[1] = static_cast<uint8_t>(open[i]);
        return 2;
      }
    }
  }
  return 0;
}

int serialize(const Game& g, char* out, const int size) {
  int used = std::snprintf(out, size, "Y1 %lu %d %d %d %d %d\n", static_cast<unsigned long>(g.rng.s),
                           static_cast<int>(g.level), g.pass, g.removed, static_cast<int>(g.over), g.idle ? 1 : 0);
  if (used < 0 || used >= size) return -1;
  for (int i = 0; i < kPyramid; ++i) {
    const int k = std::snprintf(out + used, size - used, "%s%d", i ? " " : "", g.card[i] == kGone ? -1 : g.card[i]);
    if (k < 0 || k >= size - used) return -1;
    used += k;
  }
  for (const auto& pile : {std::make_pair(g.stock, g.nStock), std::make_pair(g.waste, g.nWaste)}) {
    if (used + 2 >= size) return -1;
    out[used++] = '\n';
    const int k = pk::writeCards(out + used, size - used, pile.first, pile.second);
    if (k < 0) return -1;
    used += k;
  }
  if (used + 2 >= size) return -1;
  out[used++] = '\n';
  out[used] = '\0';
  return used;
}

bool parse(const char* in, Game& out) {
  long v[6];
  if (in[0] != 'Y' || in[1] != '1') return false;
  const char* p = in + 2;
  for (long& x : v)
    if (!pk::readNum(p, x)) return false;
  Game g;
  g.rng.seed(static_cast<uint32_t>(static_cast<unsigned long>(v[0])));
  if (v[1] < 0 || v[1] >= static_cast<long>(Level::Count)) return false;
  g.level = static_cast<Level>(v[1]);
  if (v[2] < 1 || v[2] > 255 || v[3] < 0 || v[3] > kPyramid || v[4] < 0 || v[4] > 2) return false;
  g.pass = static_cast<uint8_t>(v[2]);
  g.over = static_cast<Over>(v[4]);
  g.idle = v[5] != 0;
  bool seen[pk::kCards] = {};
  int removed = 0;
  for (int i = 0; i < kPyramid; ++i) {
    long c;
    if (!pk::readNum(p, c) || c < -1 || c >= pk::kCards) return false;
    if (c < 0) {
      g.card[i] = kGone;
      ++removed;
      continue;
    }
    if (seen[c]) return false;
    seen[c] = true;
    g.card[i] = static_cast<uint8_t>(c);
  }
  g.removed = static_cast<uint8_t>(removed);
  for (int pile = 0; pile < 2; ++pile) {
    long n;
    if (!pk::readNum(p, n) || n < 0 || n > kStockMax) return false;
    uint8_t* cards = pile == 0 ? g.stock : g.waste;
    for (int i = 0; i < n; ++i) {
      long c;
      if (!pk::readNum(p, c) || c < 0 || c >= pk::kCards || seen[c]) return false;
      seen[c] = true;
      cards[i] = static_cast<uint8_t>(c);
    }
    (pile == 0 ? g.nStock : g.nWaste) = static_cast<uint8_t>(n);
  }
  out = g;
  return true;
}

}  // namespace pyramid
