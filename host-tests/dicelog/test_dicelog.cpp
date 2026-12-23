#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "DiceLog.h"

namespace dl = dicelog;
namespace tt = tabletop;

namespace {
int failures = 0;
#define CHECK(x)                                               \
  do {                                                         \
    if (!(x)) {                                                \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); \
      ++failures;                                              \
    }                                                          \
  } while (0)

std::string text(const dl::Log& log) {
  std::vector<char> out(dl::kBytes);
  CHECK(dl::serialize(log, out.data(), dl::kBytes) > 0);
  return out.data();
}

void keeps() {
  static tt::Table t;
  tt::start(t, 7);
  tt::clearDice(t.dice);
  dl::Log log;
  dl::add(log, t.dice);
  tt::addDie(t.dice, tt::Die::D6);
  tt::addDie(t.dice, tt::Die::D20);
  dl::add(log, t.dice);
  CHECK(log.len == 0);  // nothing until it is rolled
  for (int i = 1; i <= 120; ++i) {
    tt::roll(t);
    dl::add(log, t.dice);
    CHECK(log.len == (i < dl::kRolls ? i : dl::kRolls) && dl::onTable(log, t.dice));
    CHECK(tt::total(dl::dice(log.roll[log.len - 1])) == tt::total(t.dice));
  }
  // Taking a die away, or adding one, leaves something else on the table.
  tt::removeDie(t.dice, 0);
  CHECK(!dl::onTable(log, t.dice));
  dl::Log back;
  dl::parse(text(log).c_str(), back);
  CHECK(text(back) == text(log) && back.len == dl::kRolls);
}

void file() {
  dl::Log log;
  dl::parse(
      "dice 1\n6:3 6:5 20:14\n1:1\n6:7\n6:0\n4:4\n\n100:100\r\n6:3,\n6:1 6:1 6:1 6:1 6:1 6:1 6:1 6:1 6:1 6:1 6:1 6:1 "
      "6:1",
      log);
  CHECK(text(log) == "dice 1\n6:3 6:5 20:14\n4:4\n100:100\n");
  dl::parse("", log);
  CHECK(log.len == 0);
  // The fullest log fits.
  static tt::Table t;
  tt::start(t, 1);
  while (tt::addDie(t.dice, tt::Die::D100)) {
  }
  t.dice.rolled = true;
  for (auto& v : t.dice.value) v = 100;
  t.dice.value[0] = t.dice.value[1] = 6;
  for (int i = 0; i < dl::kRolls; ++i) dl::add(log, t.dice);
  dl::Log back;
  dl::parse(text(log).c_str(), back);
  CHECK(text(back) == text(log) && back.len == dl::kRolls);
  // Damage: whatever it reads is dice that could be rolled.
  std::mt19937 rng(5);
  const std::string good = text(log);
  for (int run = 0; run < 3000; ++run) {
    std::string bad = good;
    for (int i = 0; i < 40; ++i) bad[rng() % bad.size()] = "0123456789: \n\r\x01\xff"[rng() % 16];
    dl::parse(bad.c_str(), back);
    CHECK(back.len <= dl::kRolls);
    text(back);
  }
}

std::string faces(const tt::Dice& d, const bool totals) {
  char out[tt::kFacesBytes];
  tt::result(d, totals, out, sizeof(out));
  return out;
}

tt::Dice pool(std::initializer_list<std::pair<tt::Die, int>> dice) {
  tt::Dice d;
  for (const auto& [die, value] : dice) {
    CHECK(tt::addDie(d, die));
    d.value[d.count - 1] = static_cast<uint16_t>(value);
  }
  d.rolled = true;
  return d;
}

// dF, d66 and any other size: what they roll, what they say, and their saves.
void special() {
  using tt::Die;
  const Die d13 = tt::dieOf(13);
  char text8[tt::kDieNameBytes];
  CHECK(tt::dieOf(20) == Die::D20 && tt::sidesOf(d13) == 13 && tt::sidesOf(tt::dieOf(1000)) == 1000);
  CHECK(tt::isDie(static_cast<int>(d13)) && !tt::isDie(1006) && !tt::isDie(1066) && !tt::isDie(1001) &&
        !tt::isDie(2001) && !tt::isDie(9) && !tt::isDie(-1));
  // A d66 is two d6 read as tens and ones: 36 faces, no 17 and no 60.
  std::string seen;
  for (int v = 1; v <= tt::sidesOf(Die::D66); ++v) {
    tt::faceText(Die::D66, v, text8);
    seen += text8;
  }
  std::string want;
  for (char a = '1'; a <= '6'; ++a)
    for (char b = '1'; b <= '6'; ++b) want += {a, b};
  CHECK(seen == want);

  const tt::Dice mixed = pool({{Die::D6, 4}, {Die::D66, 17}, {d13, 11}, {Die::Fate, 3}, {Die::D6, 5}, {Die::Fate, 3}});
  CHECK(tt::total(mixed) == 20);
  CHECK(faces(mixed, true) == "20 | +2 | 35" && faces(mixed, false) == "4 5 | 11 | + + | 35");
  char f[tt::kFormulaBytes];
  tt::formula(mixed, f, sizeof(f));
  CHECK(std::string(f) == "2d6 + 1d13 + 2dF + 1d66");
  tt::groupName(mixed, true, 0, f, sizeof(f));
  CHECK(std::string(f) == "2d6 + 1d13" && tt::groups(mixed, true) == 3 && tt::groups(mixed, false) == 4);
  CHECK(faces(pool({{Die::Fate, 1}, {Die::Fate, 1}, {Die::Fate, 2}}), true) == "-2");
  CHECK(faces(pool({{Die::Fate, 1}, {Die::Fate, 3}, {Die::Fate, 2}}), true) == "0");
  CHECK(faces(pool({{Die::D66, 1}, {Die::D66, 36}}), true) == "11 66");

  // Every face of every kind comes up, and nothing else.
  static tt::Table t;
  tt::start(t, 11);
  tt::clearDice(t.dice);
  for (const Die die : {Die::Fate, Die::D66, d13, tt::dieOf(2), tt::dieOf(1000)}) tt::addDie(t.dice, die);
  std::vector<std::vector<int>> hits(5, std::vector<int>(1001));
  dl::Log log;
  for (int i = 0; i < 60000; ++i) {
    tt::roll(t);
    for (int k = 0; k < 5; ++k) ++hits[k][t.dice.value[k]];
  }
  for (int k = 0; k < 5; ++k) {
    const int sides = tt::sidesOf(static_cast<Die>(t.dice.pick[k]));
    int got = 0;
    for (int v = 1; v <= sides; ++v) got += hits[k][v];
    CHECK(got == 60000);
    for (int v = 1; v <= sides; ++v) CHECK(hits[k][v] > 60000 / sides / 3);
  }

  // The log and the table's save keep them.
  dl::add(log, mixed);
  CHECK(text(log) == "dice 1\n6:4 66:35 13:11 F:+ 6:5 F:+\n");
  dl::Log back;
  dl::parse("dice 1\n6:4 66:35 13:11 F:+ 6:5 F:+\n66:17\n66:70\nF:2\nF\n1001:3\n1:1\n1000:1000\n13:14\n", back);
  CHECK(text(back) == "dice 1\n6:4 66:35 13:11 F:+ 6:5 F:+\n1000:1000\n");
  t.dice = mixed;
  tt::resizeDie(t, 100);
  CHECK(t.dieSize == 113);
  static char out[4096];
  CHECK(tt::serialize(t, out, sizeof(out)) > 0);
  static tt::Table again;
  CHECK(tt::parse(out, again) && again.dieSize == 113 && faces(again.dice, false) == faces(mixed, false));
  static char twice[4096];
  CHECK(tt::serialize(again, twice, sizeof(twice)) > 0 && std::string(out) == twice);
  // An older version reads the rest of the file, and the row's dice.
  char* x = std::strstr(out, "\nX ");
  CHECK(x);
  if (x) x[1] = '\0';
  CHECK(tt::parse(out, again) && again.dice.count == 2 && faces(again.dice, false) == "4 5");
  // A damaged line is only that line lost.
  for (const char* bad :
       {"X 66 0 0\n", "X 13 1 1 7 4\n", "X 13 1 1 1006 3\n", "X 13 0 13\n", "X 13 1 2 7 1\n", "X\n"}) {
    CHECK(tt::parse((std::string(out) + bad).c_str(), again) && again.dice.count == 2);
  }

  // The size: 2 to 1000, and past 66 either way.
  t.dieSize = 65;
  tt::resizeDie(t, 1);
  CHECK(t.dieSize == 67);
  tt::resizeDie(t, -1);
  CHECK(t.dieSize == 65);
  tt::resizeDie(t, -100);
  CHECK(t.dieSize == 2);
  t.dieSize = 990;
  tt::resizeDie(t, 100);
  CHECK(t.dieSize == 1000);

  // The fullest log and pool fit.
  tt::clearDice(t.dice);
  while (tt::addDie(t.dice, tt::dieOf(989 + t.dice.count))) {
  }
  t.dice.rolled = true;
  for (auto& v : t.dice.value) v = 989;
  for (int i = 0; i < dl::kRolls; ++i) dl::add(log, t.dice);
  dl::parse(text(log).c_str(), back);
  CHECK(text(back) == text(log) && back.len == dl::kRolls);
  CHECK(tt::groups(t.dice, false) == 12 && faces(t.dice, false).size() == 12 * 3 + 11 * 3);
  tt::formula(t.dice, f, sizeof(f));
  CHECK(std::string(f).find("1d1000") != std::string::npos);
}
}  // namespace

int main() {
  special();
  keeps();
  file();
  if (failures) return 1;
  std::printf("dicelog: all checks passed\n");
  return 0;
}
