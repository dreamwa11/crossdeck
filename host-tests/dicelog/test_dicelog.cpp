#include <cstdio>
#include <cstring>
#include <random>
#include <string>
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
      "dice 1\n6:3 6:5 20:14\n7:1\n6:7\n6:0\n4:4\n\n100:100\r\n6:3,\n6:1 6:1 6:1 6:1 6:1 6:1 6:1 6:1 6:1 6:1 6:1 6:1 "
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
  std::memset(t.dice.value, 100, sizeof(t.dice.value));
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
}  // namespace

int main() {
  keeps();
  file();
  if (failures) return 1;
  std::printf("dicelog: all checks passed\n");
  return 0;
}
