#include "PairPressureCore.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace pairpressure {

namespace {

struct HandInfo {
  const char* name;
  uint8_t points;
  uint16_t ways;
  const char* odds;
};
constexpr HandInfo kInfo[kHands] = {
    {"", 0, 0, ""},
    {"ONE PAIR", 1, 10800, "23%"},
    {"TWO PAIRS", 2, 16200, "35%"},
    {"THREE OF A KIND", 3, 7200, "15%"},
    {"FULL HOUSE", 4, 7200, "15%"},
    {"THREE PAIRS", 5, 1800, "4%"},
    {"FOUR OF A KIND", 6, 2250, "5%"},
    {"TWO TRIPLES", 7, 300, "0.6%"},
    {"STRAIGHT 1-6", 8, 720, "1.5%"},
    {"FIVE OF A KIND", 10, 180, "0.4%"},
    {"SIX OF A KIND", 15, 6, "0.01%"},
};
const HandInfo& info(const Hand hand) {
  const int i = static_cast<int>(hand);
  return kInfo[i < kHands ? i : 0];
}

struct Counts {
  uint8_t of[kFaces + 1] = {};
  uint8_t kinds = 0;  // how many faces show
  uint8_t dice = 0;
  uint8_t most = 0;    // the largest group
  uint8_t groups = 0;  // how many faces show twice or more
  uint8_t threes = 0;  // how many show three times or more
};
Counts count(const uint8_t* die, const uint8_t mask) {
  Counts c;
  for (int i = 0; i < kDice; ++i)
    if (mask >> i & 1) ++c.of[die[i]], ++c.dice;
  for (int f = 1; f <= kFaces; ++f) {
    if (c.of[f]) ++c.kinds;
    if (c.of[f] > c.most) c.most = c.of[f];
    if (c.of[f] >= 2) ++c.groups;
    if (c.of[f] >= 3) ++c.threes;
  }
  return c;
}

uint32_t next(uint32_t& state) {
  if (state == 0) state = 0x9E3779B9u;
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

void throwDice(Table& t, const uint8_t mask) {
  for (int i = 0; i < kDice; ++i)
    if (mask >> i & 1) t.game.die[i] = static_cast<uint8_t>(next(t.rng) % kFaces + 1);
}

int otherOf(const int who) { return 1 - who; }

void give(Game& g, const int who, const Hand hand, const int gained) {
  g.scorer = static_cast<uint8_t>(who);
  g.scored = hand;
  g.gained = static_cast<uint8_t>(gained);
  g.score[who] = static_cast<uint8_t>(g.score[who] + gained);
}

// Classic and Mixed: whether these scores end the game after a turn of `who`.
// The second player always has as many turns as the first, unless they are there
// and ahead without it.
bool decided(const Game& g, const int who, const int first, const int second) {
  if (who == g.first) return second >= kTarget && second > first;
  return (first >= kTarget || second >= kTarget) && first != second;
}
bool decided(const Game& g, const int who) { return decided(g, who, g.score[g.first], g.score[otherOf(g.first)]); }

// Nothing left to throw at a locked hand, or the player is content.
void settle(Game& g) {
  g.endHand = best(g.die);
  if (g.endHand > g.target)
    give(g, otherOf(g.roller), g.endHand, prize(g, g.endHand));
  else
    give(g, g.roller, g.target, 2 * points(g.target));
  const bool over = g.mode == Mode::Mixed ? decided(g, g.roller) : g.score[g.scorer] >= kTarget;
  g.stage = over ? Stage::Over : Stage::Result;
}

}  // namespace

int points(const Hand hand) { return info(hand).points; }
const char* handName(const Hand hand) { return info(hand).name; }
const char* oddsText(const Hand hand) { return info(hand).odds; }
int waysOf(const Hand hand) { return info(hand).ways; }

Hand best(const uint8_t* die) {
  const Counts c = count(die, kAll);
  if (c.most == 6) return Hand::SixOfAKind;
  if (c.most == 5) return Hand::FiveOfAKind;
  if (c.kinds == 6) return Hand::Straight;
  if (c.threes == 2) return Hand::TwoTriples;
  if (c.most == 4) return Hand::FourOfAKind;
  if (c.groups == 3) return Hand::ThreePairs;
  if (c.most == 3) return c.groups == 2 ? Hand::FullHouse : Hand::ThreeOfAKind;
  return c.groups == 2 ? Hand::TwoPairs : Hand::OnePair;
}

uint8_t bestDice(const uint8_t* die) {
  const Hand hand = best(die);
  if (hand == Hand::Straight) return kAll;
  const Counts c = count(die, kAll);
  // Four of a kind plus a pair is four of a kind: only the largest group.
  const int least = hand == Hand::FourOfAKind ? 4 : 2;
  uint8_t mask = 0;
  for (int i = 0; i < kDice; ++i)
    if (c.of[die[i]] >= least) mask |= static_cast<uint8_t>(1 << i);
  return mask;
}

Hand exact(const uint8_t* die, const uint8_t mask) {
  const Counts c = count(die, mask);
  if (c.dice == 6 && c.kinds == 6) return Hand::Straight;
  if (c.dice < 2 || c.groups != c.kinds) return Hand::None;
  if (c.kinds == 1) {
    constexpr Hand kOf[] = {Hand::OnePair, Hand::ThreeOfAKind, Hand::FourOfAKind, Hand::FiveOfAKind, Hand::SixOfAKind};
    return kOf[c.dice - 2];
  }
  if (c.kinds == 3) return Hand::ThreePairs;
  if (c.dice == 4) return Hand::TwoPairs;
  if (c.dice == 5) return Hand::FullHouse;
  return c.threes == 2 ? Hand::TwoTriples : Hand::None;
}

void setName(Table& t, const int who, const char* name) {
  if (who < 0 || who > 1) return;
  char out[kNameBytes];
  int n = 0;
  int letters = 0;
  while (*name == ' ') ++name;
  for (; *name && n < kNameBytes - 1; ++name) {
    const auto c = static_cast<unsigned char>(*name);
    if ((c & 0xC0) != 0x80 && ++letters > 12) break;
    out[n++] = c < 0x20 || c == 0x7F ? ' ' : *name;
  }
  // Never half a letter at the end.
  if (*name && (static_cast<unsigned char>(*name) & 0xC0) == 0x80) {
    while (n && (static_cast<unsigned char>(out[n - 1]) & 0xC0) == 0x80) --n;
    if (n) --n;
  }
  while (n && out[n - 1] == ' ') --n;
  out[n] = '\0';
  if (n)
    std::memcpy(t.name[who], out, sizeof(out));
  else
    std::snprintf(t.name[who], kNameBytes, "Player %d", who == 0 ? 1 : 2);
}

const char* nameOf(const Table& t, const int who) {
  const bool cpu = t.game.stage == Stage::None ? t.cpu : t.game.cpu;
  return who == 1 && cpu ? "Computer" : t.name[who == 1 ? 1 : 0];
}

void start(Table& t, const Mode mode) {
  Game g;
  g.mode = mode;
  g.stage = Stage::Ready;
  g.cpu = t.cpu;
  g.first = g.turn = g.roller = t.nextFirst;
  t.nextFirst = static_cast<uint8_t>(otherOf(t.nextFirst));
  t.game = g;
}

bool live(const Game& g) { return g.stage != Stage::None && g.stage != Stage::Over; }

bool roll(Table& t) {
  Game& g = t.game;
  if (g.stage != Stage::Ready) return false;
  throwDice(t, kAll);
  g.kept = 0;
  g.locked = 0;
  g.target = Hand::None;
  if (g.mode != Mode::PassRoll) {
    g.rerolls = kClassicRerolls;
    g.stage = Stage::Play;
  } else {
    g.roller = g.turn;
    g.rerolls = 0;
    g.stage = Stage::Lock;
  }
  return true;
}

bool toggle(Game& g, const int die) {
  if (die < 0 || die >= kDice || (g.locked >> die & 1)) return false;
  const bool choosing = g.stage == Stage::Lock || ((g.stage == Stage::Play || g.stage == Stage::Beat) && g.rerolls > 0);
  if (!choosing) return false;
  g.kept ^= static_cast<uint8_t>(1 << die);
  return true;
}

int rerollCount(const Game& g) {
  int n = 0;
  for (int i = 0; i < kDice; ++i) n += g.kept >> i & 1 ? 0 : 1;
  return n;
}

bool canReroll(const Game& g) {
  return (g.stage == Stage::Play || g.stage == Stage::Beat) && g.rerolls > 0 && g.kept != kAll;
}

bool reroll(Table& t) {
  Game& g = t.game;
  if (!canReroll(g)) return false;
  throwDice(t, static_cast<uint8_t>(kAll & ~g.kept));
  --g.rerolls;
  return true;
}

bool canScore(const Game& g) {
  if (g.stage == Stage::Play) return true;
  // With a reroll in hand there is nothing to stop for until the hand is beaten.
  return g.stage == Stage::Beat && (g.rerolls == 0 || best(g.die) > g.target);
}

bool finish(Game& g) {
  if (!canScore(g)) return false;
  if (g.stage == Stage::Beat) {
    settle(g);
    return true;
  }
  const Hand hand = best(g.die);
  give(g, g.turn, hand, points(hand));
  g.rerolls = 0;
  if (decided(g, g.turn)) {
    g.stage = Stage::Over;
    return true;
  }
  if (g.turn != g.first) ++g.round;
  g.turn = static_cast<uint8_t>(otherOf(g.turn));
  g.stage = Stage::Ready;
  return true;
}

void pickBest(Game& g) {
  if (g.stage == Stage::Lock) g.kept = bestDice(g.die);
}

bool lock(Game& g) {
  if (g.stage != Stage::Lock) return false;
  const Hand hand = exact(g.die, g.kept);
  if (hand == Hand::None || (g.mode == Mode::Mixed && g.kept == kAll)) return false;
  g.target = hand;
  g.locked = g.kept;
  g.turn = static_cast<uint8_t>(otherOf(g.roller));
  g.rerolls = kPassRerolls;
  if (g.locked == kAll) {
    // Every die is locked: there is nothing to try it with.
    g.rerolls = 0;
    settle(g);
  } else {
    g.stage = Stage::Pass;
  }
  return true;
}

bool canPass(const Game& g) { return g.mode == Mode::Mixed && g.stage == Stage::Play && bestDice(g.die) != kAll; }

bool passOn(Game& g) {
  if (!canPass(g)) return false;
  g.roller = g.turn;
  g.stage = Stage::Lock;
  return true;
}

bool keepPlaying(Game& g) {
  if (g.mode != Mode::Mixed || g.stage != Stage::Lock) return false;
  g.stage = Stage::Play;
  return true;
}

int prize(const Game& g, const Hand hand) { return points(g.mode == Mode::Mixed ? g.target : hand); }

bool takeOver(Game& g) {
  if (g.stage != Stage::Pass) return false;
  g.stage = Stage::Beat;
  return true;
}

bool nextRound(Table& t) {
  Game& g = t.game;
  if (g.stage != Stage::Result) return false;
  g.turn = static_cast<uint8_t>(otherOf(g.roller));
  if (g.mode == Mode::PassRoll || g.roller != g.first) ++g.round;
  g.stage = Stage::Ready;
  // Mixed's computer has some thinking to do after its roll: that is a step.
  if (g.mode == Mode::Mixed && cpuToMove(g)) return true;
  roll(t);
  if (cpuToMove(g)) pickBest(g);
  return true;
}

bool lastTurn(const Game& g) {
  const bool own = g.stage == Stage::Ready || g.stage == Stage::Play || g.stage == Stage::Lock;
  return g.mode != Mode::PassRoll && own && g.turn != g.first && g.score[g.first] >= kTarget;
}

int winner(const Game& g) { return g.score[1] > g.score[0] ? 1 : 0; }

// ---- the computer -------------------------------------------------------------

namespace {

// Six dice in order, 0 for one not rolled yet, as a number from 0 to 923.
using Dice = uint8_t[kDice];
int rankOf(const Dice& sorted) {
  static constexpr uint16_t kChoose[12][7] = {
      {1, 0, 0, 0, 0, 0, 0},        {1, 1, 0, 0, 0, 0, 0},           {1, 2, 1, 0, 0, 0, 0},
      {1, 3, 3, 1, 0, 0, 0},        {1, 4, 6, 4, 1, 0, 0},           {1, 5, 10, 10, 5, 1, 0},
      {1, 6, 15, 20, 15, 6, 1},     {1, 7, 21, 35, 35, 21, 7},       {1, 8, 28, 56, 70, 56, 28},
      {1, 9, 36, 84, 126, 126, 84}, {1, 10, 45, 120, 210, 252, 210}, {1, 11, 55, 165, 330, 462, 462}};
  int rank = 0;
  for (int i = 0; i < kDice; ++i) rank += kChoose[sorted[i] + i][i + 1];
  return rank;
}

void sorted(const uint8_t* die, const uint8_t mask, Dice& out) {
  int n = 0;
  uint8_t of[kFaces + 1] = {};
  for (int i = 0; i < kDice; ++i) ++of[mask >> i & 1 ? die[i] : 0];
  for (int f = 0; f <= kFaces; ++f)
    for (int k = 0; k < of[f]; ++k) out[n++] = static_cast<uint8_t>(f);
}

// The next set of six in order; false after the last.
bool following(Dice& d) {
  int i = kDice - 1;
  while (i >= 0 && d[i] == kFaces) --i;
  if (i < 0) return false;
  const uint8_t v = static_cast<uint8_t>(d[i] + 1);
  for (; i < kDice; ++i) d[i] = v;
  return true;
}

// Everything is scaled by 6^12, so two rerolls' averages stay whole numbers.
constexpr int64_t kScale = 2176782336LL;
// Winning or losing the game outweighs any points.
constexpr int kWin = 100;

// Points gained, less points given, and the game if that decides it. Classic and
// Mixed: the turn is `who`'s, and the player at the dice is `me`.
int outcome(const Game& g, const int who, const int me, const int mine, const int theirs) {
  const int have = g.score[me] + mine;
  const int they = g.score[otherOf(me)] + theirs;
  const bool over = me == g.first ? decided(g, who, have, they) : decided(g, who, they, have);
  return mine - theirs + (!over ? 0 : have > they ? kWin : -kWin);
}

// Out of 1,296: passing these six on, at their best, on average.
int64_t passWorth(const Game& g, const Hand hand) {
  const int p = points(hand);
  const int beaten = beatenBy(hand);
  return static_cast<int64_t>(1296 - beaten) * outcome(g, g.turn, g.turn, 2 * p, 0) +
         static_cast<int64_t>(beaten) * outcome(g, g.turn, g.turn, 0, p);
}

// What ending with these six is worth to the player at the dice.
int64_t payoff(const Game& g, const uint8_t* d) {
  const Hand hand = best(d);
  if (g.stage == Stage::Beat) {
    const bool beats = hand > g.target;
    const int won = prize(g, hand);
    const int lost = 2 * points(g.target);
    if (g.mode == Mode::Mixed) return outcome(g, g.roller, g.turn, beats ? won : 0, beats ? 0 : lost) * kScale;
    if (beats) return (won + (g.score[g.turn] + won >= kTarget ? kWin : 0)) * kScale;
    return (-lost - (g.score[g.roller] + lost >= kTarget ? kWin : 0)) * kScale;
  }
  const int64_t score = outcome(g, g.turn, g.turn, points(hand), 0) * kScale;
  if (g.mode != Mode::Mixed || bestDice(d) == kAll) return score;
  const int64_t pass = passWorth(g, hand) * (kScale / 1296);
  return pass > score ? pass : score;
}

// From the worth of six rolled dice to that of any set still to be thrown: each
// is the average over its next die.
void average(Brain& b) {
  for (int empty = 1; empty <= kDice; ++empty) {
    Dice d = {};
    do {
      if (d[empty - 1] != 0 || (empty < kDice && d[empty] == 0)) continue;
      int64_t sum = 0;
      for (uint8_t f = 1; f <= kFaces; ++f) {
        // `f` in place of the last 0, moved up to where it belongs.
        Dice with;
        int n = 0;
        for (int i = 0; i < empty - 1; ++i) with[n++] = 0;
        int i = empty;
        while (i < kDice && d[i] < f) with[n++] = d[i++];
        with[n++] = f;
        while (i < kDice) with[n++] = d[i++];
        sum += b.worth[rankOf(with)];
      }
      b.worth[rankOf(d)] = sum / kFaces;
    } while (following(d));
  }
}

bool holds(const uint8_t* die, const uint8_t mask, const Dice& locked) {
  uint8_t of[kFaces + 1] = {};
  for (int i = 0; i < kDice; ++i)
    if (mask >> i & 1) ++of[die[i]];
  for (const uint8_t f : locked)
    if (f && of[f]-- == 0) return false;
  return true;
}

}  // namespace

uint8_t plan(const Game& g, Brain& b) {
  Dice locked;
  sorted(g.die, g.locked, locked);
  Dice d = {1, 1, 1, 1, 1, 1};
  do {
    b.worth[rankOf(d)] = payoff(g, d);
  } while (following(d));
  average(b);
  for (int left = 1; left < g.rerolls; ++left) {
    // With a reroll after this one, six dice are worth their best keep. That
    // only reads sets with a die still to throw, or the six themselves.
    Dice six = {1, 1, 1, 1, 1, 1};
    do {
      int64_t most = b.worth[rankOf(six)];
      for (int mask = 0; mask < kAll; ++mask) {
        if (!holds(six, static_cast<uint8_t>(mask), locked)) continue;
        Dice keep;
        sorted(six, static_cast<uint8_t>(mask), keep);
        const int64_t w = b.worth[rankOf(keep)];
        if (w > most) most = w;
      }
      b.worth[rankOf(six)] = most;
    } while (following(six));
    average(b);
  }
  // Keeping all six ends the turn: that is worth what they score now.
  uint8_t choice = kAll;
  int64_t most = payoff(g, g.die);
  for (int mask = 0; mask < kAll; ++mask) {
    if ((mask & g.locked) != g.locked) continue;
    Dice keep;
    sorted(g.die, static_cast<uint8_t>(mask), keep);
    const int64_t w = b.worth[rankOf(keep)];
    if (w > most) most = w, choice = static_cast<uint8_t>(mask);
  }
  // Nothing to stop for while the hand is not beaten.
  if (choice == kAll && g.stage == Stage::Beat && best(g.die) <= g.target) choice = g.locked;
  return choice;
}

int beatenBy(const Hand hand) {
  // Counted by the host test over every reroll. Six dice are never tried.
  constexpr uint16_t kBeaten[kHands] = {0, 1176, 864, 936, 432, 0, 396, 0, 0, 216, 0};
  const int i = static_cast<int>(hand);
  return i < kHands ? kBeaten[i] : 0;
}

bool cpuPasses(const Game& g) {
  if (!canPass(g)) return false;
  const Hand hand = best(g.die);
  return passWorth(g, hand) > static_cast<int64_t>(1296) * outcome(g, g.turn, g.turn, points(hand), 0);
}

bool cpuToMove(const Game& g) { return g.cpu && g.turn == 1 && live(g) && g.stage != Stage::Result; }

bool cpuStep(Table& t, Brain& brain) {
  Game& g = t.game;
  if (!cpuToMove(g)) return false;
  const auto think = [&] {
    if (g.rerolls) g.kept = plan(g, brain);
  };
  switch (g.stage) {
    case Stage::Ready:
      roll(t);
      if (g.stage == Stage::Lock)
        pickBest(g);
      else
        think();
      return true;
    case Stage::Lock:
      pickBest(g);
      return lock(g);
    case Stage::Pass:
      takeOver(g);
      think();
      return true;
    case Stage::Play:
    case Stage::Beat:
      if (!canReroll(g) && cpuPasses(g)) {
        passOn(g);
        pickBest(g);
        return true;
      }
      if (!canReroll(g)) return finish(g);
      reroll(t);
      think();
      return true;
    default:
      return false;
  }
}

// ---- the save -----------------------------------------------------------------

int serialize(const Table& t, char* out, const int size) {
  const Game& g = t.game;
  const int n = std::snprintf(
      out, size, "PAIR 1\n%d %d %lu\n%s\n%s\n%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n",
      t.cpu ? 1 : 0, t.nextFirst, static_cast<unsigned long>(t.rng), t.name[0], t.name[1], static_cast<int>(g.mode),
      static_cast<int>(g.stage), g.cpu ? 1 : 0, g.first, g.turn, g.roller, g.rerolls, g.score[0], g.score[1], g.die[0],
      g.die[1], g.die[2], g.die[3], g.die[4], g.die[5], g.kept, g.locked, static_cast<int>(g.target), g.round, g.scorer,
      static_cast<int>(g.scored), g.gained, static_cast<int>(g.endHand));
  return n > 0 && n < size ? n : -1;
}

namespace {
bool number(const char*& p, const unsigned long max, unsigned long& out) {
  while (*p == ' ') ++p;
  if (*p < '0' || *p > '9') return false;
  char* end = nullptr;
  out = std::strtoul(p, &end, 10);
  p = end;
  return out <= max;
}
bool line(const char*& p, char* out, const int size) {
  const char* end = std::strchr(p, '\n');
  if (!end || end == p || end - p >= size) return false;
  std::memcpy(out, p, static_cast<size_t>(end - p));
  out[end - p] = '\0';
  p = end + 1;
  return true;
}
}  // namespace

bool parse(const char* in, Table& t) {
  if (std::strncmp(in, "PAIR 1\n", 7) != 0) return false;
  const char* p = in + 7;
  Table r;
  unsigned long v = 0;
  if (!number(p, 1, v)) return false;
  r.cpu = v == 1;
  if (!number(p, 1, v)) return false;
  r.nextFirst = static_cast<uint8_t>(v);
  if (!number(p, 0xFFFFFFFFul, v) || *p++ != '\n') return false;
  r.rng = static_cast<uint32_t>(v);
  char name[kNameBytes];
  for (int i = 0; i < 2; ++i) {
    if (!line(p, name, sizeof(name))) return false;
    setName(r, i, name);
  }
  constexpr uint16_t kMax[23] = {kModes - 1, 7, 1, 1, 1,    1,    kClassicRerolls, 99,    99,      6,          6,
                                 6,          6, 6, 6, kAll, kAll, kHands - 1,      65535, kNobody, kHands - 1, 30,
                                 kHands - 1};
  uint16_t n[23];
  for (int i = 0; i < 23; ++i) {
    if (!number(p, kMax[i], v)) return false;
    n[i] = static_cast<uint16_t>(v);
  }
  Game& g = r.game;
  g.mode = static_cast<Mode>(n[0]);
  g.stage = static_cast<Stage>(n[1]);
  g.cpu = n[2] == 1;
  g.first = static_cast<uint8_t>(n[3]);
  g.turn = static_cast<uint8_t>(n[4]);
  g.roller = static_cast<uint8_t>(n[5]);
  g.rerolls = static_cast<uint8_t>(n[6]);
  for (int i = 0; i < 2; ++i) g.score[i] = static_cast<uint8_t>(n[7 + i]);
  for (int i = 0; i < kDice; ++i) {
    if (n[9 + i] == 0) return false;
    g.die[i] = static_cast<uint8_t>(n[9 + i]);
  }
  g.kept = static_cast<uint8_t>(n[15]);
  g.locked = static_cast<uint8_t>(n[16]);
  g.target = static_cast<Hand>(n[17]);
  g.round = n[18];
  g.scorer = static_cast<uint8_t>(n[19]);
  g.scored = static_cast<Hand>(n[20]);
  g.gained = static_cast<uint8_t>(n[21]);
  g.endHand = static_cast<Hand>(n[22]);
  // What the stage says has to be true of the rest.
  const bool passing = g.stage == Stage::Pass || g.stage == Stage::Beat || g.stage == Stage::Result;
  if ((passing || g.stage == Stage::Lock) && g.mode == Mode::Classic) return false;
  if (g.stage == Stage::Play && g.mode == Mode::PassRoll) return false;
  if ((g.locked & ~g.kept) != 0) return false;
  if (passing && (exact(g.die, g.locked) != g.target || g.target == Hand::None || g.turn == g.roller)) return false;
  if ((g.stage == Stage::Result || g.stage == Stage::Over) && g.scorer == kNobody) return false;
  t = r;
  return true;
}

}  // namespace pairpressure
