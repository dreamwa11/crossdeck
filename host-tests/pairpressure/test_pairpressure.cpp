#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "PairPressureCore.h"

namespace pp = pairpressure;
using pp::Hand;
using pp::Stage;

namespace {
int failures = 0;
#define CHECK(x)                                               \
  do {                                                         \
    if (!(x)) {                                                \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); \
      ++failures;                                              \
    }                                                          \
  } while (0)

void dice(pp::Game& g, const char* faces) {
  for (int i = 0; i < pp::kDice; ++i) g.die[i] = static_cast<uint8_t>(faces[i] - '0');
}
Hand handOf(const char* faces) {
  pp::Game g;
  dice(g, faces);
  return pp::best(g.die);
}

// The hand from how many of each face there are, largest first: written another
// way from the core's, so the two check each other.
Hand byShape(const uint8_t* die) {
  int of[6] = {};
  for (int i = 0; i < 6; ++i) ++of[die[i] - 1];
  std::sort(of, of + 6, [](int a, int b) { return a > b; });
  std::string s;
  for (const int n : of)
    if (n) s += static_cast<char>('0' + n);
  const struct {
    const char* shape;
    Hand hand;
  } kShapes[] = {{"6", Hand::SixOfAKind},   {"51", Hand::FiveOfAKind}, {"111111", Hand::Straight},
                 {"33", Hand::TwoTriples},  {"42", Hand::FourOfAKind}, {"411", Hand::FourOfAKind},
                 {"222", Hand::ThreePairs}, {"321", Hand::FullHouse},  {"3111", Hand::ThreeOfAKind},
                 {"2211", Hand::TwoPairs},  {"21111", Hand::OnePair}};
  for (const auto& k : kShapes)
    if (s == k.shape) return k.hand;
  return Hand::None;
}

// All 46,656 rolls, against the odds and points on the rules card.
void everyRoll() {
  int ways[pp::kHands] = {};
  int lockable = 0;
  for (int r = 0; r < pp::kRolls; ++r) {
    uint8_t die[6];
    for (int i = 0, n = r; i < 6; ++i, n /= 6) die[i] = static_cast<uint8_t>(n % 6 + 1);
    const Hand hand = pp::best(die);
    ++ways[static_cast<int>(hand)];
    if (hand != byShape(die)) CHECK(!"the same hand both ways");
    // The dice said to make it do, and no choice of dice makes a stronger one.
    if (pp::exact(die, pp::bestDice(die)) != hand) CHECK(!"bestDice makes the best hand");
    Hand top = Hand::None;
    for (int mask = 0; mask <= pp::kAll; ++mask) top = std::max(top, pp::exact(die, static_cast<uint8_t>(mask)));
    lockable += top == hand;
  }
  CHECK(lockable == pp::kRolls);
  const struct {
    Hand hand;
    int points;
    const char* odds;
  } kCard[] = {{Hand::SixOfAKind, 15, "0.01"}, {Hand::FiveOfAKind, 10, "0.4"}, {Hand::Straight, 8, "1.5"},
               {Hand::TwoTriples, 7, "0.6"},   {Hand::FourOfAKind, 6, "5"},    {Hand::ThreePairs, 5, "4"},
               {Hand::FullHouse, 4, "15"},     {Hand::ThreeOfAKind, 3, "15"},  {Hand::TwoPairs, 2, "35"},
               {Hand::OnePair, 1, "23"}};
  int all = 0;
  int stronger = pp::kHands;
  for (const auto& c : kCard) {
    const int i = static_cast<int>(c.hand);
    CHECK(i == --stronger);
    CHECK(pp::points(c.hand) == c.points && pp::waysOf(c.hand) == ways[i]);
    const char* dot = std::strchr(c.odds, '.');
    char counted[16];
    std::snprintf(counted, sizeof(counted), "%.*f", dot ? static_cast<int>(std::strlen(dot + 1)) : 0,
                  100.0 * ways[i] / pp::kRolls);
    if (std::strcmp(counted, c.odds)) std::printf("%s: card %s, counted %s\n", pp::handName(c.hand), c.odds, counted);
    CHECK(!std::strcmp(counted, c.odds));
    CHECK(std::string(c.odds) + "%" == pp::oddsText(c.hand));
    all += ways[i];
  }
  CHECK(all == pp::kRolls && ways[0] == 0);
}

void hands() {
  CHECK(handOf("333355") == Hand::FourOfAKind);
  CHECK(handOf("112233") == Hand::ThreePairs && handOf("111222") == Hand::TwoTriples);
  CHECK(handOf("614253") == Hand::Straight && handOf("333551") == Hand::FullHouse);
  pp::Game g;
  dice(g, "333355");
  CHECK(pp::bestDice(g.die) == 0b001111);
  CHECK(pp::exact(g.die, 0b111111) == Hand::None && pp::exact(g.die, 0b110111) == Hand::FullHouse);
  CHECK(pp::exact(g.die, 0b000001) == Hand::None && pp::exact(g.die, 0) == Hand::None);
  CHECK(pp::exact(g.die, 0b110011) == Hand::TwoPairs && pp::exact(g.die, 0b010011) == Hand::None);
}

pp::Table game(const pp::Mode mode, const uint32_t seed = 5) {
  pp::Table t;
  t.rng = seed;
  pp::start(t, mode);
  return t;
}

void classic() {
  pp::Table t = game(pp::Mode::Classic);
  pp::Game& g = t.game;
  CHECK(g.turn == 0 && t.nextFirst == 1 && !pp::toggle(g, 0) && !pp::finish(g));
  CHECK(pp::roll(t) && g.stage == Stage::Play && g.rerolls == 2 && g.kept == 0);
  uint8_t was[6];
  // Kept dice stay, and can go back into play after a reroll.
  CHECK(pp::toggle(g, 0) && pp::toggle(g, 4) && pp::rerollCount(g) == 4);
  std::memcpy(was, g.die, 6);
  CHECK(pp::reroll(t) && g.die[0] == was[0] && g.die[4] == was[4] && g.kept == 0b010001);
  CHECK(pp::toggle(g, 0) && pp::rerollCount(g) == 5 && pp::reroll(t));
  CHECK(!pp::reroll(t) && !pp::toggle(g, 1) && !pp::canReroll(g));
  dice(g, "444422");
  CHECK(pp::finish(g) && g.score[0] == 6 && g.turn == 1 && g.stage == Stage::Ready);
  CHECK(g.scorer == 0 && g.scored == Hand::FourOfAKind && g.gained == 6);

  const auto turn = [&](const char* faces) {
    CHECK(pp::roll(t));
    dice(g, faces);
    CHECK(pp::finish(g));
  };
  // The first there does not end it: the second has a last turn.
  g.score[0] = 27, g.score[1] = 20;
  turn("112345");
  CHECK(g.round == 2 && g.turn == 0 && !pp::lastTurn(g));
  turn("111223");
  CHECK(g.score[0] == 31 && g.stage == Stage::Ready && g.turn == 1 && pp::lastTurn(g));
  turn("222221");
  // 21 + 10 is 31 each: another turn each.
  CHECK(g.score[1] == 31 && g.stage == Stage::Ready && g.turn == 0 && g.round == 3 && !pp::lastTurn(g));
  turn("112345");
  turn("112245");
  CHECK(g.stage == Stage::Over && pp::winner(g) == 1 && !pp::live(g) && !pp::roll(t));
  // The second there first wins at once: they have had the same turns.
  t = game(pp::Mode::Classic);
  g.first = g.turn = 1;
  g.score[0] = 29, g.score[1] = 10;
  turn("112345");
  turn("112345");
  CHECK(g.stage == Stage::Over && pp::winner(g) == 0);
}

void passRoll() {
  pp::Table t = game(pp::Mode::PassRoll);
  pp::Game& g = t.game;
  const auto rolled = [&](const char* faces) {
    if (g.stage == Stage::Ready)
      CHECK(pp::roll(t));
    else
      CHECK(pp::nextRound(t));
    CHECK(g.stage == Stage::Lock);
    dice(g, faces);
  };
  rolled("335516");
  CHECK(!pp::lock(g) && !pp::reroll(t));
  CHECK(pp::toggle(g, 0) && !pp::lock(g));
  // A weaker hand than the best is theirs to lock; or the best, picked for them.
  CHECK(pp::toggle(g, 1) && pp::exact(g.die, g.kept) == Hand::OnePair);
  pp::pickBest(g);
  CHECK(g.kept == 0b001111 && pp::lock(g) && g.target == Hand::TwoPairs);
  CHECK(g.stage == Stage::Pass && g.turn == 1 && g.rerolls == 1 && pp::takeOver(g));
  // The locked dice are not theirs to put back.
  CHECK(!pp::toggle(g, 0) && pp::toggle(g, 5) && pp::rerollCount(g) == 1);
  // Not beaten yet, so nothing to score before the reroll.
  CHECK(!pp::finish(g) && pp::reroll(t) && !pp::reroll(t));
  CHECK(g.die[0] == 3 && g.die[3] == 5 && g.die[5] == 6);
  dice(g, "335526");
  CHECK(pp::finish(g) && g.score[0] == 4 && g.score[1] == 0 && g.stage == Stage::Result);
  CHECK(g.scorer == 0 && g.gained == 4 && g.endHand == Hand::TwoPairs);

  // Roles swap. The same type of hand does not beat it, a stronger one does.
  rolled("222456");
  CHECK(g.roller == 1 && g.turn == 1 && g.round == 2);
  pp::pickBest(g);
  CHECK(pp::lock(g) && g.turn == 0 && pp::takeOver(g) && pp::reroll(t));
  dice(g, "222455");
  CHECK(pp::finish(g) && g.score[0] == 8 && g.score[1] == 0 && g.endHand == Hand::FullHouse);

  // Locking less than the best can be beaten without a reroll.
  rolled("444116");
  CHECK(g.roller == 0);
  pp::toggle(g, 3), pp::toggle(g, 4);
  CHECK(pp::lock(g) && g.target == Hand::OnePair && pp::takeOver(g) && pp::canScore(g) && pp::finish(g));
  CHECK(g.score[1] == 4);

  // All six locked: nothing to try it with, so it scores double at once.
  const struct {
    const char* faces;
    int gained;
  } kFull[] = {{"112233", 10}, {"111333", 14}, {"123456", 16}};
  for (const auto& f : kFull) {
    g.score[0] = g.score[1] = 0;
    rolled(f.faces);
    pp::pickBest(g);
    CHECK(pp::lock(g) && g.stage == Stage::Result && g.gained == f.gained && g.scorer == g.roller);
  }
  g.score[0] = g.score[1] = 0;
  rolled("666666");
  pp::pickBest(g);
  CHECK(pp::lock(g) && g.stage == Stage::Over && g.gained == 30 && pp::winner(g) == g.roller);
  CHECK(!pp::nextRound(t));
  // A new game: the other player starts.
  pp::start(t, pp::Mode::PassRoll);
  CHECK(g.first == 1 && g.turn == 1 && g.score[0] == 0 && g.round == 1);
}

void mixed() {
  pp::Table t = game(pp::Mode::Mixed);
  pp::Game& g = t.game;
  const auto have = [&](const char* faces) {
    if (g.stage == Stage::Ready) CHECK(pp::roll(t));
    CHECK(g.stage == Stage::Play);
    dice(g, faces);
  };
  // `faces` passed on at their best, and what the other player ends with.
  const auto pass = [&](const char* faces, const char* ends) {
    have(faces);
    CHECK(pp::passOn(g));
    pp::pickBest(g);
    CHECK(pp::lock(g) && g.stage == Stage::Pass && g.rerolls == 1 && g.turn != g.roller && pp::takeOver(g));
    pp::reroll(t);
    dice(g, ends);
    CHECK(pp::finish(g));
  };
  // A turn scores as in Classic.
  have("333316");
  CHECK(pp::finish(g) && g.score[0] == 6 && g.turn == 1 && g.stage == Stage::Ready);
  // After a reroll, thinking better of it, and passing after all.
  have("333551");
  CHECK(pp::toggle(g, 0) && pp::reroll(t) && g.rerolls == 1);
  dice(g, "333551");
  CHECK(pp::passOn(g) && !pp::canPass(g) && pp::keepPlaying(g) && g.stage == Stage::Play && g.rerolls == 1);
  CHECK(!pp::keepPlaying(g));
  // Beaten, for the points of what was locked: 4, not four of a kind's 6.
  pass("333551", "333553");
  CHECK(g.endHand == Hand::FourOfAKind);
  CHECK(g.scorer == 0 && g.gained == 4 && g.score[0] == 10 && g.score[1] == 0 && g.stage == Stage::Result);
  // The second player's turn is over, so a new round, and the device is with
  // the first, who rolls.
  CHECK(pp::nextRound(t) && g.round == 2 && g.turn == 0 && g.stage == Stage::Play && g.rerolls == 2 && !g.locked);
  // Not beaten: double. The other player still has a turn of their own.
  pass("333551", "333552");
  CHECK(g.scorer == 0 && g.gained == 8 && g.score[0] == 18);
  CHECK(pp::nextRound(t) && g.round == 2 && g.turn == 1);
  // All six dice are not to be passed, whole; nor locked by way of a weaker hand.
  for (const char* six : {"123456", "112233", "111222", "555555"}) {
    have(six);
    CHECK(!pp::canPass(g) && !pp::passOn(g) && pp::canScore(g));
  }
  // The first player there by passing: the second has a last turn, and can pass.
  g = pp::Game{};
  pp::start(t, pp::Mode::Mixed);
  g.first = g.turn = 0;
  g.score[0] = 24, g.score[1] = 20;
  pass("333551", "333552");
  CHECK(g.score[0] == 32 && g.stage == Stage::Result && pp::nextRound(t) && pp::lastTurn(g));
  pass("444416", "444412");
  // 20 + 12 is 32 each: another turn each.
  CHECK(g.score[1] == 32 && g.stage == Stage::Result && pp::nextRound(t) && g.turn == 0 && !pp::lastTurn(g));
  // The second there and ahead by beating the first's hand: they need no turn.
  pass("333551", "333553");
  CHECK(g.score[1] == 36 && g.stage == Stage::Over && pp::winner(g) == 1);
  // Classic and Pass Roll have none of it.
  t = game(pp::Mode::Classic);
  have("333551");
  CHECK(!pp::canPass(g) && !pp::passOn(g));
}

// How often a hand locked at its best is beaten, over all 1,296 throws of four
// dice, for the best choice of which to throw.
void beaten() {
  for (int r = 0; r < pp::kRolls; r += 7) {
    pp::Game g;
    for (int i = 0, n = r; i < 6; ++i, n /= 6) g.die[i] = static_cast<uint8_t>(n % 6 + 1);
    const Hand hand = pp::best(g.die);
    const uint8_t locked = pp::bestDice(g.die);
    if (locked == pp::kAll) continue;
    int most = 0;
    for (int keep = 0; keep < pp::kAll; ++keep) {
      if ((keep & locked) != locked) continue;
      int wins = 0;
      for (int n = 0; n < 1296; ++n) {
        uint8_t die[6];
        int left = n;
        for (int i = 0; i < 6; ++i) {
          die[i] = g.die[i];
          if (!(keep >> i & 1)) die[i] = static_cast<uint8_t>(left % 6 + 1), left /= 6;
        }
        wins += pp::best(die) > hand;
      }
      most = std::max(most, wins);
    }
    if (most != pp::beatenBy(hand)) {
      std::printf("%s: %d\n", pp::handName(hand), most);
      CHECK(!"beatenBy");
      return;
    }
  }
}

// The computer's sums against ones worked out another way.
void brain() {
  static pp::Brain b;
  constexpr double kScale = 2176782336.0;
  pp::Table t = game(pp::Mode::Classic);
  pp::Game& g = t.game;
  g.cpu = true;
  g.stage = Stage::Play;
  dice(g, "123456");
  // What a whole turn is worth on average, played as well as it can be.
  g.rerolls = 3;
  pp::plan(g, b);
  CHECK(std::fabs(b.worth[0] / kScale - 5.590834783) < 1e-6);
  // One throw of six is worth the odds times the points.
  g.rerolls = 1;
  pp::plan(g, b);
  double sum = 0;
  for (int h = 1; h < pp::kHands; ++h) sum += pp::points(static_cast<Hand>(h)) * pp::waysOf(static_cast<Hand>(h));
  CHECK(std::fabs(b.worth[0] / kScale - sum / pp::kRolls) < 1e-6);
  CHECK(pp::plan(g, b) == pp::kAll);  // a straight, against anything else it could try
  g.rerolls = 2;
  dice(g, "333316");
  CHECK(pp::plan(g, b) == 0b001111);

  // In Mixed a full house is an even choice, and five of a kind is passed on.
  t = game(pp::Mode::Mixed);
  g.cpu = true;
  g.first = g.turn = 1;
  g.stage = Stage::Play;
  const struct {
    const char* faces;
    bool passes;
  } kStops[] = {{"333126", false}, {"335516", false}, {"333551", false},
                {"333316", true},  {"333331", true},  {"333333", false}};
  for (const auto& k : kStops) {
    dice(g, k.faces);
    CHECK(pp::cpuPasses(g) == k.passes);
  }
  // Behind on the last turn, a hand that is not enough by itself is passed.
  g.first = 0;
  g.score[0] = 31, g.score[1] = 24;
  dice(g, "333551");
  CHECK(pp::cpuPasses(g));
  g.score[1] = 28;
  CHECK(!pp::cpuPasses(g));

  // Trying a locked hand: how often it is beaten, over every throw of the rest.
  const struct {
    const char* faces;
    Hand target;
    double beaten;
  } kTries[] = {{"335516", Hand::TwoPairs, 2.0 / 3},    {"333126", Hand::ThreeOfAKind, 0.7222},
                {"333551", Hand::FullHouse, 1.0 / 3},   {"333316", Hand::FourOfAKind, 0.3056},
                {"333331", Hand::FiveOfAKind, 1.0 / 6}, {"331246", Hand::OnePair, 0.9074}};
  for (const auto& k : kTries) {
    t = game(pp::Mode::PassRoll, 77);
    CHECK(pp::roll(t));
    dice(g, k.faces);
    pp::pickBest(g);
    CHECK(pp::lock(g) && g.target == k.target && pp::takeOver(g));
    g.cpu = true;
    const pp::Game before = g;
    const uint8_t keep = pp::plan(g, b);
    CHECK((keep & g.locked) == g.locked && keep != pp::kAll);
    int wins = 0;
    for (int i = 0; i < 60000; ++i) {
      g = before;
      g.kept = keep;
      pp::reroll(t);
      wins += pp::best(g.die) > g.target;
    }
    if (std::fabs(wins / 60000.0 - k.beaten) > 0.02) std::printf("%s: %f\n", k.faces, wins / 60000.0);
    CHECK(std::fabs(wins / 60000.0 - k.beaten) <= 0.02);
  }
}

// Whole games against someone pressing at random, saved and read at every step.
void games() {
  static pp::Brain b;
  uint32_t r = 12345;
  const auto rnd = [&](const int n) {
    r = r * 1664525u + 1013904223u;
    return static_cast<int>((r >> 8) % static_cast<uint32_t>(n));
  };
  int won[2] = {};
  int firsts[2] = {};
  for (int i = 0; i < 400; ++i) {
    static pp::Table t;
    t.cpu = true;
    t.rng = 1000u + static_cast<uint32_t>(i);
    pp::start(t, static_cast<pp::Mode>(i / 2 % 3));
    pp::Game& g = t.game;
    ++firsts[g.first];
    int steps = 0;
    while (g.stage != Stage::Over && ++steps < 20000) {
      if (pp::cpuToMove(g)) {
        const pp::Game before = g;
        CHECK(pp::cpuStep(t, b));
        CHECK(std::memcmp(&before, &g, sizeof(g)) != 0);
      } else if (g.mode == pp::Mode::Mixed && rnd(8) == 0) {
        if (!pp::passOn(g)) pp::keepPlaying(g);
      } else {
        switch (rnd(8)) {
          case 0:
            pp::roll(t);
            break;
          case 1:
            pp::reroll(t);
            break;
          case 2:
            pp::finish(g);
            break;
          case 3:
            pp::pickBest(g);
            break;
          case 4:
            pp::lock(g);
            break;
          case 5:
            pp::takeOver(g);
            break;
          case 6:
            pp::nextRound(t);
            break;
          default:
            pp::toggle(g, rnd(7));
            break;
        }
      }
      char out[pp::kSaveBytes];
      char again[pp::kSaveBytes];
      pp::Table back;
      if (pp::serialize(t, out, sizeof(out)) < 0 || !pp::parse(out, back) ||
          pp::serialize(back, again, sizeof(again)) < 0 || std::strcmp(out, again)) {
        std::printf("%s", out);
        CHECK(!"every state is saved and read back");
        return;
      }
    }
    CHECK(g.stage == Stage::Over && std::max(g.score[0], g.score[1]) >= pp::kTarget && g.score[0] != g.score[1]);
    ++won[pp::winner(g)];
  }
  CHECK(firsts[0] == 200 && won[1] > 300);
  std::printf("pairpressure: the computer won %d of 400 against random presses\n", won[1]);
}

void saves() {
  pp::Table t;
  char out[pp::kSaveBytes];
  pp::setName(t, 0, "  Robin ");
  pp::setName(t, 1, "\xC3\x85sa-\xC3\x96rjan-Lars");  // Åsa-Örjan-Lars
  CHECK(!std::strcmp(t.name[0], "Robin") && !std::strcmp(t.name[1], "\xC3\x85sa-\xC3\x96rjan-La"));
  pp::setName(t, 0, "WWWWWWWWWWWWWWWWWWWW");
  CHECK(std::strlen(t.name[0]) == 12);
  CHECK(pp::serialize(t, out, sizeof(out)) > 0);
  pp::Table back;
  CHECK(pp::parse(out, back) && !std::strcmp(back.name[1], t.name[1]) && back.game.stage == Stage::None);
  pp::setName(t, 0, "   ");
  CHECK(!std::strcmp(t.name[0], "Player 1"));
  t.cpu = true;
  CHECK(!std::strcmp(pp::nameOf(t, 1), "Computer") && !std::strcmp(pp::nameOf(t, 0), "Player 1"));
  // A game keeps the opponent it started with.
  t.cpu = false;
  pp::start(t, pp::Mode::Classic);
  t.cpu = true;
  CHECK(std::strcmp(pp::nameOf(t, 1), "Computer") != 0);
  for (const char* bad :
       {"", "PAIR 1\n", "PAIR 2\n0 0 1\nA\nB\n", "PAIR 1\n0 0 1\nA\nB\n0 1 0\n", "PAIR 1\n0 0 1\n\nB\n",
        "PAIR 1\n0 0 1\nA\nB\n0 1 0 0 0 0 0 0 0 1 1 1 1 1 7 0 0 0 1 2 0 0 0\n",
        "PAIR 1\n0 0 1\nA\nB\n1 5 0 0 1 0 1 0 0 1 2 3 4 5 5 3 3 1 1 2 0 0 0\n",
        "PAIR 1\n0 0 1\nA\nB\n0 3 0 0 0 0 0 0 0 1 1 1 1 1 1 0 0 0 1 2 0 0 0\n"}) {
    pp::Table keep = t;
    CHECK(!pp::parse(bad, keep) && keep.game.stage == t.game.stage);
  }
}
}  // namespace

int main() {
  everyRoll();
  hands();
  classic();
  passRoll();
  mixed();
  beaten();
  brain();
  games();
  saves();
  std::printf(failures ? "%d failed\n" : "pairpressure: ok\n", failures);
  return failures != 0;
}
