#include "JokerJailCore.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace jj {

namespace {

constexpr const char* kRanks[13] = {"A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};
constexpr const char* kRankWords[13] = {"ACE", "TWO", "THREE", "FOUR", "FIVE", "SIX",  "SEVEN",
                                        "EIGHT", "NINE", "TEN", "JACK", "QUEEN", "KING"};
constexpr const char* kSuits[4] = {"SPADES", "HEARTS", "DIAMONDS", "CLUBS"};
constexpr const char* kLevels[3] = {"EASY", "NORMAL", "HARD"};

bool num(const char*& p, long& out) {
  while (*p == ' ' || *p == '\n' || *p == '\r') ++p;
  char* end = nullptr;
  out = std::strtol(p, &end, 10);
  if (end == p) return false;
  p = end;
  return true;
}

// Lost once nothing can be matched and nothing can go on the joker.
void settle(Game& g) {
  for (int w = 0; w < kWalls; ++w) {
    if (g.stack[w].n == 0 && g.nJoker == 0) {
      g.over = Over::Win;
      return;
    }
  }
  if (!anyMove(g)) g.over = Over::Lose;
}

}  // namespace

int cornerDepth(const Level level) {
  switch (level) {
    case Level::Easy:
      return 3;
    case Level::Hard:
      return 1;
    default:
      return 2;
  }
}

const char* levelName(const Level level) { return kLevels[static_cast<int>(level) % 3]; }

const char* rankShort(const int rank) { return kRanks[(rank - 1) % 13]; }

void cardName(const uint8_t id, char* out, const int size) {
  std::snprintf(out, size, "%s OF %s", kRankWords[rankOf(id) - 1], kSuits[suitOf(id)]);
}

void newGame(Game& g, const uint32_t seed, const Level level) {
  Game n;
  n.rng.seed(seed);
  n.level = level;
  uint8_t deck[kCards];
  for (int i = 0; i < kCards; ++i) deck[i] = static_cast<uint8_t>(i);
  for (int i = kCards - 1; i > 0; --i) {
    const int j = n.rng.below(i + 1);
    const uint8_t t = deck[i];
    deck[i] = deck[j];
    deck[j] = t;
  }
  int k = 0;
  const int corner = cornerDepth(level);
  for (int s = 0; s < kStacks; ++s) {
    const int depth = isWall(s) ? kWallDepth : corner;
    for (int d = 0; d < depth; ++d) n.stack[s].card[n.stack[s].n++] = deck[k++];
  }
  while (k < kCards) n.remainder[n.nRemainder++] = deck[k++];
  g = n;
  settle(g);
}

int openCard(const Game& g, const int place) {
  if (place >= kJoker && place < kOpen) {
    const int k = place - kJoker;
    if (k >= g.nJoker || (!g.jokerAny && k != g.nJoker - 1)) return -1;
    return g.joker[k];
  }
  if (place < 0 || place >= kStacks) return -1;
  const Stack& s = g.stack[place];
  return s.n ? s.card[s.n - 1] : -1;
}

Check check(const Game& g, const uint8_t* places, const int n) {
  Check c;
  bool seen[kOpen] = {};
  for (int i = 0; i < n; ++i) {
    const int p = places[i];
    if (p >= kOpen || seen[p]) return c;
    seen[p] = true;
    const int id = openCard(g, p);
    if (id < 0) return c;
    const int v = rankOf(static_cast<uint8_t>(id));
    if (isRed(static_cast<uint8_t>(id))) {
      c.sumRed += v;
      ++c.nRed;
    } else {
      c.sumBlack += v;
      ++c.nBlack;
    }
  }
  c.ok = c.nRed > 0 && c.nBlack > 0 && c.sumRed == c.sumBlack;
  return c;
}

void resettle(Game& g) {
  if (g.over == Over::No) settle(g);
}

bool canPutOnJoker(const Game& g) { return g.over == Over::No && g.nRemainder > 0 && g.nJoker < kJokerMax; }

bool match(Game& g, const uint8_t* places, const int n) {
  if (g.over != Over::No || !check(g, places, n).ok) return false;
  // Cards on the joker leave newest first, so the indexes of the rest hold.
  for (int k = kJokerMax - 1; k >= 0; --k) {
    for (int i = 0; i < n; ++i) {
      if (places[i] != kJoker + k) continue;
      for (int j = k + 1; j < g.nJoker; ++j) g.joker[j - 1] = g.joker[j];
      --g.nJoker;
    }
  }
  for (int i = 0; i < n; ++i)
    if (places[i] < kStacks) --g.stack[places[i]].n;
  ++g.matches;
  settle(g);
  return true;
}

bool putOnJoker(Game& g) {
  if (!canPutOnJoker(g)) return false;
  g.joker[g.nJoker++] = g.remainder[--g.nRemainder];
  settle(g);
  return true;
}

int findMatch(const Game& g, uint8_t* places) {
  int open[kOpen];
  int nOpen = 0;
  for (int p = 0; p < kOpen; ++p)
    if (openCard(g, p) >= 0) open[nOpen++] = p;
  // Every set of open cards with both colours and equal totals; the smallest wins.
  int best = 0;
  int bestCount = kOpen + 1;
  for (int mask = 1; mask < (1 << nOpen); ++mask) {
    int red = 0;
    int black = 0;
    int count = 0;
    for (int b = 0; b < nOpen; ++b) {
      if (!(mask & (1 << b))) continue;
      const uint8_t id = static_cast<uint8_t>(openCard(g, open[b]));
      (isRed(id) ? red : black) += rankOf(id);
      ++count;
    }
    if (red && black && red == black && count < bestCount) {
      best = mask;
      bestCount = count;
    }
  }
  if (!best) return 0;
  int n = 0;
  for (int b = 0; b < nOpen; ++b)
    if (best & (1 << b)) places[n++] = static_cast<uint8_t>(open[b]);
  return n;
}

bool anyMove(const Game& g) {
  if (g.nRemainder > 0 && g.nJoker < kJokerMax) return true;
  uint8_t places[kOpen];
  return findMatch(g, places) > 0;
}

// J1 seed level matches over
// eight stacks: n cards...
// joker: n cards...
// remainder: n cards...
int serialize(const Game& g, char* out, const int size) {
  int used = std::snprintf(out, size, "J1 %lu %d %d %d\n", static_cast<unsigned long>(g.rng.s),
                           static_cast<int>(g.level), g.matches, static_cast<int>(g.over));
  if (used < 0 || used >= size) return -1;
  const auto list = [&](const uint8_t* cards, const int n) {
    int k = std::snprintf(out + used, size - used, "%d", n);
    if (k < 0 || k >= size - used) return false;
    used += k;
    for (int i = 0; i < n; ++i) {
      k = std::snprintf(out + used, size - used, " %d", cards[i]);
      if (k < 0 || k >= size - used) return false;
      used += k;
    }
    k = std::snprintf(out + used, size - used, "\n");
    if (k < 0 || k >= size - used) return false;
    used += k;
    return true;
  };
  for (const Stack& s : g.stack)
    if (!list(s.card, s.n)) return -1;
  if (!list(g.joker, g.nJoker) || !list(g.remainder, g.nRemainder)) return -1;
  return used;
}

bool parse(const char* in, Game& out) {
  if (std::strncmp(in, "J1 ", 3) != 0) return false;
  const char* p = in + 3;
  Game g;
  long v[4];
  for (long& x : v)
    if (!num(p, x)) return false;
  if (v[1] < 0 || v[1] >= static_cast<long>(Level::Count) || v[3] < 0 || v[3] > 2 || v[2] < 0) return false;
  g.rng.seed(static_cast<uint32_t>(static_cast<unsigned long>(v[0])));
  g.level = static_cast<Level>(v[1]);
  g.matches = static_cast<uint16_t>(v[2]);
  g.over = static_cast<Over>(v[3]);
  bool used[kCards] = {};
  const auto list = [&](uint8_t* cards, uint8_t& n, const int max) {
    long c;
    if (!num(p, c) || c < 0 || c > max) return false;
    n = static_cast<uint8_t>(c);
    for (int i = 0; i < n; ++i) {
      long id;
      if (!num(p, id) || id < 0 || id >= kCards || used[id]) return false;
      used[id] = true;
      cards[i] = static_cast<uint8_t>(id);
    }
    return true;
  };
  for (Stack& s : g.stack)
    if (!list(s.card, s.n, kWallDepth)) return false;
  if (!list(g.joker, g.nJoker, kJokerMax) || !list(g.remainder, g.nRemainder, kCards)) return false;
  out = g;
  return true;
}

}  // namespace jj
