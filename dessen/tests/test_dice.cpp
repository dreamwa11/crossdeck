// Host tests for the Dessen Dice pool (dessen/apps/dice_core.h), including
// parity with CrossDeck's own Dice: from one generator state, the same
// operations roll the same faces and keep the same totals.
#include <cstdio>
#include <cstring>

#include "../../src/apps_local/tabletop/TabletopCore.h"
#include "../apps/dice_core.h"

static int checks = 0, failed = 0;
#define CHECK(cond, what)                                 \
  do {                                                    \
    ++checks;                                             \
    if (!(cond)) {                                        \
      ++failed;                                           \
      std::printf("FAIL %s (line %d)\n", what, __LINE__); \
    }                                                     \
  } while (0)

static bool same(const dice_pool& a, const tabletop::Table& t) {
  const tabletop::Dice& b = t.dice;
  if (a.count != b.count || a.rolled != b.rolled || a.totals_len != b.totalsLen || a.rng != t.rng.s) return false;
  for (int i = 0; i < a.count; ++i)
    if (a.pick[i] != b.pick[i] || (a.rolled && a.value[i] != b.value[i])) return false;
  for (int i = 0; i < a.totals_len; ++i)
    if (a.totals[i] != b.totals[i]) return false;
  return true;
}

static bool same(const dice_pool& a, const dice_pool& b) {
  if (a.rng != b.rng || a.count != b.count || a.rolled != b.rolled || a.totals_len != b.totals_len) return false;
  return std::memcmp(a.pick, b.pick, sizeof a.pick) == 0 && std::memcmp(a.value, b.value, sizeof a.value) == 0 &&
         std::memcmp(a.totals, b.totals, sizeof a.totals) == 0;
}

int main() {
  dice_pool d;
  dice_start(&d, 99);
  CHECK(d.count == 2 && d.size == tabletop::kFirstSize && d.pick[0] == 1 && d.pick[1] == 1 && !d.rolled,
        "a fresh pool is two d6, not rolled");
  for (int k = 0; k < DICE_KINDS; ++k)
    CHECK(dice_sides(k) == tabletop::sidesOf(static_cast<tabletop::Die>(k)), "the kinds have CrossDeck's sides");
  bool kinds_same = true;
  for (int k = -2; k < 2200; ++k) {
    kinds_same = kinds_same && (dice_is(k) != 0) == tabletop::isDie(k);
    if (!dice_is(k)) continue;
    const auto die = static_cast<tabletop::Die>(k);
    char mine[DICE_NAME_BYTES], theirs[tabletop::kDieNameBytes];
    dice_name(k, mine), tabletop::dieName(die, theirs);
    kinds_same = kinds_same && dice_sides(k) == tabletop::sidesOf(die) && !std::strcmp(mine, theirs);
    for (int v = 1; v <= dice_sides(k); ++v) {
      dice_face(k, v, mine), tabletop::faceText(die, v, theirs);
      kinds_same = kinds_same && !std::strcmp(mine, theirs);
    }
  }
  CHECK(kinds_same, "every die of any size: the same sides, name and faces");

  // Parity: mixed operations from one generator state, compared every step.
  tabletop::Table t;
  t.dice = tabletop::Dice{};
  t.rng.seed(4242);
  tabletop::addDie(t.dice, tabletop::Die::D6);
  tabletop::addDie(t.dice, tabletop::Die::D6);
  dice_start(&d, 4242);
  uint32_t r = 777;
  const auto rnd = [&r](int n) {
    r ^= r << 13, r ^= r >> 17, r ^= r << 5;
    return static_cast<int>(r % static_cast<uint32_t>(n));
  };
  bool all_same = same(d, t), grouped_same = true;
  for (int step = 0; step < 20000 && all_same; ++step) {
    switch (rnd(5)) {
      case 0:
      case 1:
        tabletop::roll(t);
        dice_roll(&d);
        break;
      case 2: {
        static const int kOther[] = {DICE_FATE, DICE_FATE, DICE_D66, 1002, 1003, 1013, 1030, 2000};
        const int k = rnd(2) ? rnd(DICE_KINDS) : kOther[rnd(8)];
        tabletop::addDie(t.dice, static_cast<tabletop::Die>(k));
        dice_add(&d, k);
        break;
      }
      case 3: {
        const int slot = rnd(DICE_MAX + 1) - 1;
        tabletop::removeDie(t.dice, slot);
        dice_remove(&d, slot);
        break;
      }
      default:
        if (rnd(10) == 0) {
          tabletop::clearDice(t.dice);
          dice_clear(&d);
        }
    }
    all_same = same(d, t);
    char mine[DICE_FORMULA_BYTES], theirs[DICE_FORMULA_BYTES];
    for (int totals = 0; totals < 2 && d.rolled; ++totals) {
      dice_result(&d, totals, mine, sizeof mine);
      tabletop::result(t.dice, totals, theirs, sizeof theirs);
      grouped_same =
          grouped_same && !std::strcmp(mine, theirs) && dice_groups(&d, totals) == tabletop::groups(t.dice, totals);
      for (int i = 0; i < dice_groups(&d, totals); ++i) {
        dice_group_name(&d, totals, i, mine, sizeof mine);
        tabletop::groupName(t.dice, totals, i, theirs, sizeof theirs);
        grouped_same = grouped_same && !std::strcmp(mine, theirs);
      }
    }
    dice_formula(&d, mine, sizeof mine);
    tabletop::formula(t.dice, theirs, sizeof theirs);
    grouped_same = grouped_same && !std::strcmp(mine, theirs);
    const int by = rnd(401) - 200;
    dice_resize(&d, by), tabletop::resizeDie(t, by);
    grouped_same = grouped_same && d.size == t.dieSize;
  }
  CHECK(grouped_same, "and read the same, with totals and by kind");
  CHECK(all_same, "20000 mixed operations roll the same faces and keep the same totals");

  // The log: fifty rolls, every die and its face, and nothing odd read back.
  static dice_log l;
  dice_start(&d, 5);
  dice_keep(&l, &d);
  CHECK(l.len == 0, "nothing is logged before a roll");
  for (int i = 0; i < 60; ++i) dice_roll(&d), dice_keep(&l, &d);
  CHECK(l.len == DICE_LOG && dice_log_ok(&l) && dice_shown(&l, &d), "the last fifty rolls, the newest on the table");
  static dice_pool was;
  dice_of(&l.roll[DICE_LOG - 1], &was);
  CHECK(dice_total(&was) == dice_total(&d), "a logged roll adds up to the same");
  dice_remove(&d, 0);
  CHECK(!dice_shown(&l, &d), "a die taken away is no longer that roll");
  l.roll[3].value[1] = 7;
  CHECK(!dice_log_ok(&l), "a face the die has not got is refused");
  l.roll[3].value[1] = 1, l.roll[4].count = 13;
  CHECK(!dice_log_ok(&l), "and more dice than a pool holds");

  // The pool's own rules.
  dice_start(&d, 5);
  for (int i = 0; i < 20; ++i) dice_add(&d, 6);
  CHECK(d.count == DICE_MAX, "twelve dice at most");
  dice_roll(&d);
  bool in_range = true;
  for (int i = 0; i < d.count; ++i) in_range = in_range && d.value[i] >= 1 && d.value[i] <= dice_sides(d.pick[i]);
  CHECK(in_range, "every face is within its die");
  const int first = dice_total(&d);
  dice_roll(&d);
  CHECK(d.totals_len == 1 && d.totals[0] == first, "a roll keeps the one before it");
  for (int i = 0; i < 10; ++i) dice_roll(&d);
  CHECK(d.totals_len == DICE_HISTORY, "six earlier totals at most");
  CHECK(dice_add(&d, 0) == 0 && d.count == DICE_MAX && d.rolled, "a full pool takes nothing, and stays rolled");

  dice_start(&d, 5);
  dice_roll(&d);
  dice_add(&d, 5);
  dice_add(&d, 1);
  char f[40];
  dice_formula(&d, f, sizeof f);
  CHECK(std::strcmp(f, "3d6 + 1d20") == 0, "the formula counts each kind, d6 first");
  dice_remove(&d, 0);
  dice_formula(&d, f, sizeof f);
  CHECK(std::strcmp(f, "2d6 + 1d20") == 0, "taking a die away");
  dice_formula(&d, f, 6);
  CHECK(std::strcmp(f, "2d6") == 0, "a short buffer keeps whole parts only");
  dice_clear(&d);
  dice_formula(&d, f, sizeof f);
  CHECK(f[0] == 0 && d.count == 0 && !d.rolled, "clear empties the pool");
  dice_roll(&d);
  CHECK(!d.rolled && d.totals_len == 0, "an empty pool does not roll");

  // Save and load.
  dice_start(&d, 31337);
  dice_add(&d, 6);
  dice_roll(&d);
  dice_roll(&d);
  uint8_t buf[DICE_SAVE_BYTES];
  CHECK(dice_save(&d, buf, sizeof buf) == DICE_SAVE_BYTES, "save writes its size");
  dice_pool back;
  dice_start(&back, 1);
  CHECK(dice_load(&back, buf, DICE_SAVE_BYTES) && same(back, d), "load gives back what was saved");
  const dice_pool before = back;
  uint8_t bad[DICE_SAVE_BYTES];
  std::memcpy(bad, buf, sizeof bad);
  bad[0] = 'X';
  CHECK(!dice_load(&back, bad, DICE_SAVE_BYTES), "load refuses the wrong magic");
  std::memcpy(bad, buf, sizeof bad);
  bad[2 + 4] = 9;  // the first die of no kind
  CHECK(!dice_load(&back, bad, DICE_SAVE_BYTES), "load refuses a die of no kind");
  std::memcpy(bad, buf, sizeof bad);
  bad[2 + 4 + 2 * DICE_MAX] = 0;  // a rolled d6 showing 0
  CHECK(!dice_load(&back, bad, DICE_SAVE_BYTES), "load refuses a face off its die");
  std::memcpy(bad, buf, sizeof bad);
  bad[2 + 4 + 4 * DICE_MAX] = 13;  // thirteen dice
  CHECK(!dice_load(&back, bad, DICE_SAVE_BYTES), "load refuses thirteen dice");
  std::memcpy(bad, buf, sizeof bad);
  bad[DICE_SAVE_BYTES - 2] = 66, bad[DICE_SAVE_BYTES - 1] = 0;
  CHECK(!dice_load(&back, bad, DICE_SAVE_BYTES), "load refuses a d66 for a size");
  CHECK(!dice_load(&back, buf, DICE_SAVE_BYTES - 1), "load refuses a short file");
  CHECK(same(back, before), "a refused load leaves the pool alone");

  // Other dice are saved too.
  dice_start(&d, 8);
  dice_add(&d, DICE_D66), dice_add(&d, DICE_FATE), dice_add(&d, dice_kind(1000));
  dice_resize(&d, 100);
  dice_roll(&d);
  CHECK(dice_save(&d, buf, sizeof buf) && dice_load(&back, buf, sizeof buf) && same(back, d) && back.size == 113,
        "dF, d66 and a d1000 are saved, and the size");

  // A pool and a log from before them load as they were.
  uint8_t old[DICE_OLD_BYTES] = {DICE_SAVE_MAGIC, 1, 9, 0, 0, 0, 1, 6, 5};
  old[6 + DICE_MAX] = 3, old[7 + DICE_MAX] = 100, old[8 + DICE_MAX] = 20;
  old[6 + 2 * DICE_MAX] = 3, old[7 + 2 * DICE_MAX] = 1, old[8 + 2 * DICE_MAX] = 44, old[DICE_OLD_BYTES - 1] = 1;
  CHECK(dice_load(&back, old, sizeof old) && back.count == 3 && back.rolled && dice_total(&back) == 123 &&
            back.pick[2] == 5 && back.totals_len == 1 && back.totals[0] == 44 && back.size == DICE_FIRST_SIZE,
        "a version 1 save loads");
  static uint8_t old_log[DICE_OLD_LOG];
  old_log[0] = 2;
  old_log[1] = 2, old_log[2] = 1, old_log[3] = 6, old_log[14] = 4, old_log[15] = 90;
  old_log[26] = 1, old_log[27] = 5, old_log[39] = 17;
  dice_log_old(&l, old_log);
  dice_of(&l.roll[0], &was);
  CHECK(dice_log_ok(&l) && l.len == 2 && dice_total(&was) == 94 && l.roll[1].value[0] == 17, "and so does its log");

  std::printf("dice: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}
