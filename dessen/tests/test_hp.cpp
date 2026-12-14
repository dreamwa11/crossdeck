// Host tests for the Dessen Hit Points counters (dessen/apps/hp_core.h),
// including parity with CrossDeck's own HitPoints: the same operations in
// the same order leave both in the same state.
#include <cstdio>
#include <cstring>

#include "../../src/apps_local/tabletop/TabletopCore.h"
#include "../apps/hp_core.h"

static int checks = 0, failed = 0;
#define CHECK(cond, what)                                 \
  do {                                                    \
    ++checks;                                             \
    if (!(cond)) {                                        \
      ++failed;                                           \
      std::printf("FAIL %s (line %d)\n", what, __LINE__); \
    }                                                     \
  } while (0)

static bool same(const hp_state& a, const tabletop::HitPoints& b) {
  for (int i = 0; i < HP_COUNTERS; ++i)
    if (a.value[i] != b.value[i] || a.start[i] != b.start[i] || std::strcmp(a.name[i], b.name[i]) != 0) return false;
  if (a.changes != b.changes) return false;
  for (int i = 0; i < a.changes; ++i)
    if (a.change[i] != b.change[i]) return false;
  return true;
}

static bool same(const hp_state& a, const hp_state& b) {
  if (a.shown != b.shown || a.changes != b.changes) return false;
  for (int i = 0; i < HP_COUNTERS; ++i)
    if (a.value[i] != b.value[i] || a.start[i] != b.start[i] || std::memcmp(a.name[i], b.name[i], HP_NAME_BYTES))
      return false;
  return std::memcmp(a.change, b.change, sizeof a.change) == 0;
}

int main() {
  hp_state h;
  hp_init(&h);
  CHECK(h.value[0] == 20 && h.start[0] == 20 && h.shown == 1 && h.changes == 0, "a fresh counter is 20 of 20");
  CHECK(std::strcmp(hp_shown_name(&h, 0), "You") == 0 && std::strcmp(hp_shown_name(&h, 2), "Foe 2") == 0,
        "the default names");

  // Parity: a long run of mixed operations, compared after every step.
  tabletop::HitPoints ref;
  hp_init(&h);
  uint32_t r = 12345;
  const auto rnd = [&r](int n) {
    r ^= r << 13, r ^= r >> 17, r ^= r << 5;
    return static_cast<int>(r % static_cast<uint32_t>(n));
  };
  static const char* const names[] = {"",          "Goblin",           "  padded  ", "Ödla", "A very long counter name",
                                      "tab\there", "Ünïcödé ñames ok", "x"};
  bool all_same = true;
  for (int step = 0; step < 20000 && all_same; ++step) {
    const int which = rnd(4) - (rnd(10) == 0 ? 1 : 0);  // now and then -1 or 3, which both ignore
    switch (rnd(6)) {
      case 0:
      case 1: {
        static const int deltas[] = {1, -1, 5, -5, 300, -300, 0};
        const int d = deltas[rnd(7)];
        tabletop::hpAdd(ref, which, d);
        hp_add(&h, which, d);
        break;
      }
      case 2:
        tabletop::hpResetOne(ref, which);
        hp_reset_one(&h, which);
        break;
      case 3: {
        const int s = rnd(1100) - 50;
        tabletop::hpStart(ref, which, s);
        hp_set_start(&h, which, s);
        break;
      }
      case 4: {
        const char* n = names[rnd(8)];
        tabletop::hpName(ref, which, n);
        hp_name(&h, which, n, static_cast<int>(std::strlen(n)));
        break;
      }
      default:
        if (rnd(20) == 0) {
          tabletop::hpReset(ref);
          hp_reset(&h);
        }
    }
    all_same = same(h, ref);
  }
  CHECK(all_same, "20000 mixed operations leave both in the same state");

  // The limits and the changes strip.
  hp_init(&h);
  hp_add(&h, 0, 5000);
  CHECK(h.value[0] == 999 && h.change[0] == 979, "a counter stops at 999, and the change is what moved");
  hp_add(&h, 0, 1);
  CHECK(h.changes == 1, "a change that moves nothing is not kept");
  for (int i = 0; i < 12; ++i) hp_add(&h, 0, -1);
  CHECK(h.changes == HP_CHANGES && h.change[HP_CHANGES - 1] == -1, "eight changes kept, newest last");
  hp_add(&h, 1, -3);
  CHECK(h.value[1] == 17 && h.changes == HP_CHANGES, "a foe's changes are not kept");

  char line[64];
  hp_init(&h);
  hp_changes_line(&h, line, sizeof line);
  CHECK(std::strcmp(line, "No changes yet.") == 0, "no changes says so");
  hp_add(&h, 0, 5);
  hp_add(&h, 0, -3);
  hp_add(&h, 0, -12);
  hp_changes_line(&h, line, sizeof line);
  CHECK(std::strcmp(line, "+5  -3  -12") == 0, "changes read newest last");
  hp_changes_line(&h, line, 6);
  CHECK(std::strcmp(line, "+5") == 0, "a short line keeps whole changes only");

  // Starting values cycle, and a start resets that counter.
  hp_init(&h);
  hp_add(&h, 1, -4);
  hp_next_start(&h, 1);
  CHECK(h.start[1] == 21 && h.value[1] == 21, "20 is followed by 21, and the counter starts there");
  hp_set_start(&h, 1, 50);
  hp_next_start(&h, 1);
  CHECK(h.start[1] == 10, "after 50 comes 10");
  hp_set_start(&h, 1, 33);
  hp_next_start(&h, 1);
  CHECK(h.start[1] == 10, "an unusual start goes back to 10");

  // How many show.
  hp_init(&h);
  hp_cycle_shown(&h);
  CHECK(h.shown == 2, "one, then two");
  hp_cycle_shown(&h);
  hp_cycle_shown(&h);
  CHECK(h.shown == 1, "three, then one again");

  // Names: cut without splitting a character, spaces trimmed.
  // "Gülle Gülle Gül..." reaches 16 bytes right after the third ü's lead
  // byte: that byte goes, in both.
  hp_name(&h, 0, "Gülle Gülle Gülle", 20);
  CHECK(std::strcmp(h.name[0], "Gülle Gülle G") == 0, "a cut right after a lead byte drops it");
  tabletop::hpName(ref, 0, "Gülle Gülle Gülle");
  CHECK(std::strcmp(ref.name[0], "Gülle Gülle G") == 0, "and CrossDeck's does too");
  // "Gülle Gülle " is 14 bytes; 16 hold two of the euro sign's three. It
  // goes, and so does the space before it.
  hp_name(&h, 0, "Gülle Gülle €", 17);
  CHECK(std::strcmp(h.name[0], "Gülle Gülle") == 0, "a cut inside a character drops it");
  hp_name(&h, 0, "", 0);
  CHECK(std::strcmp(hp_shown_name(&h, 0), "You") == 0, "an empty name brings the default back");

  // Save and load.
  hp_init(&h);
  hp_cycle_shown(&h);
  hp_add(&h, 0, -7);
  hp_add(&h, 1, 12);
  hp_set_start(&h, 2, 40);
  hp_name(&h, 1, "Ogre", 4);
  uint8_t buf[HP_SAVE_BYTES];
  CHECK(hp_save(&h, buf, sizeof buf) == HP_SAVE_BYTES, "save writes its size");
  hp_state back;
  hp_init(&back);
  CHECK(hp_load(&back, buf, HP_SAVE_BYTES) && same(back, h), "load gives back what was saved");
  const hp_state before = back;
  uint8_t bad[HP_SAVE_BYTES];
  std::memcpy(bad, buf, sizeof bad);
  bad[0] = 'X';
  CHECK(!hp_load(&back, bad, HP_SAVE_BYTES), "load refuses the wrong magic");
  std::memcpy(bad, buf, sizeof bad);
  bad[2] = 0xff, bad[3] = 0x7f;  // a value of 32767
  CHECK(!hp_load(&back, bad, HP_SAVE_BYTES), "load refuses a value past 999");
  std::memcpy(bad, buf, sizeof bad);
  bad[2 + HP_COUNTERS * 4] = 4;  // four counters shown
  CHECK(!hp_load(&back, bad, HP_SAVE_BYTES), "load refuses four counters");
  std::memcpy(bad, buf, sizeof bad);
  bad[HP_SAVE_BYTES - 1] = 'x';  // the last name does not end
  CHECK(!hp_load(&back, bad, HP_SAVE_BYTES), "load refuses a name that does not end");
  CHECK(!hp_load(&back, buf, HP_SAVE_BYTES - 1), "load refuses a short file");
  CHECK(same(back, before), "a refused load leaves the counters alone");

  std::printf("hp: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}
