#include <cstdio>
#include <cstring>
#include <string>

#include "TabletopCore.h"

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

std::string text(const tt::Table& t) {
  static char out[8192];
  CHECK(tt::serialize(t, out, sizeof(out)) > 0);
  return out;
}

std::string nameOf(const tt::Tracker& k) {
  int n = 0;
  return tt::trackNames(n)[k.name];
}

void steps() {
  const struct {
    tt::Rank rank;
    int ticks, count;
    const char* unit;
  } kWant[] = {{tt::Rank::Troublesome, 12, 3, "BOXES"}, {tt::Rank::Dangerous, 8, 2, "BOXES"},
               {tt::Rank::Formidable, 4, 1, "BOX"},     {tt::Rank::Extreme, 2, 2, "TICKS"},
               {tt::Rank::Epic, 1, 1, "TICK"},          {tt::Rank::Plain, 4, 1, "BOX"}};
  for (const auto& w : kWant) {
    tt::Trackers t;
    CHECK(tt::addTracker(t, tt::TrackKind::Track, w.rank));
    CHECK(tt::tickTracker(t, 0, 1) && t.item[0].filled == w.ticks);
    CHECK(tt::stepCount(w.rank) == w.count && !std::strcmp(tt::stepUnit(w.rank), w.unit));
    // One box or one tick, whatever the rank, and never past either end.
    t.item[0].filled = 17;
    t.item[0].result = tt::Progress::Weak;
    CHECK(tt::adjustTrack(t, 0, -4) && t.item[0].filled == 13 && t.item[0].result == tt::Progress::None);
    CHECK(tt::adjustTrack(t, 0, 1) && t.item[0].filled == 14);
    t.item[0].filled = 2;
    CHECK(tt::adjustTrack(t, 0, -4) && t.item[0].filled == 0 && !tt::adjustTrack(t, 0, -1));
    t.item[0].filled = 39;
    CHECK(tt::adjustTrack(t, 0, 4) && t.item[0].filled == 40 && !tt::adjustTrack(t, 0, 1));
  }
  tt::Trackers t;
  tt::addTracker(t, tt::TrackKind::Clock);
  CHECK(!tt::adjustTrack(t, 0, 1) && !tt::adjustTrack(t, 1, 1) && !tt::adjustTrack(t, -1, 1));
}

void plain() {
  tt::Trackers t;
  tt::Rng rng;
  rng.seed(3);
  tt::addTracker(t, tt::TrackKind::Track);
  tt::addTracker(t, tt::TrackKind::Track);
  tt::addTracker(t, tt::TrackKind::Track);
  tt::addTracker(t, tt::TrackKind::Track, tt::Rank::Dangerous);
  CHECK(nameOf(t.item[0]) == "PROJECT" && nameOf(t.item[1]) == "TASK");
  CHECK(nameOf(t.item[2]) == "PROMISE" && nameOf(t.item[3]) == "VOW");
  tt::progressRoll(t, rng, 0);
  CHECK(t.item[0].result == tt::Progress::None);
  tt::progressRoll(t, rng, 3);
  CHECK(t.item[3].result == tt::Progress::None);  // nothing full yet
  t.item[3].filled = 4;
  tt::progressRoll(t, rng, 3);
  CHECK(t.item[3].result != tt::Progress::None);
  // Round the ranks: Plain drops the roll and keeps the progress.
  t.item[3].filled = 9;
  for (int i = 0; i < 4; ++i) tt::cycleSize(t, 3);
  CHECK(tt::isPlain(t.item[3]) && t.item[3].filled == 9 && t.item[3].result == tt::Progress::None);
  tt::cycleSize(t, 3);
  CHECK(t.item[3].size == static_cast<uint8_t>(tt::Rank::Troublesome));
}

// The line as every version before plain tracks wrote it.
void olderSave() {
  static tt::Table t;
  tt::start(t, 7);
  tt::addTracker(t.trackers, tt::TrackKind::Clock);
  std::string s = text(t);
  const size_t at = s.find("C 1 0 4 0 0 0 0 0");
  CHECK(at != std::string::npos);
  if (at == std::string::npos) return;
  s.replace(at, 17, "C 4 0 6 2 1 0 0 0 1 1 9 0 0 0 0 1 4 40 7 3 2 9 1 0 12 2 0 0 0");
  static tt::Table back;
  tt::start(back, 8);
  CHECK(tt::parse(s.c_str(), back));
  CHECK(back.trackers.n == 4);
  const tt::Tracker* k = back.trackers.item;
  CHECK(k[0].kind == tt::TrackKind::Clock && k[0].size == 6 && k[0].filled == 2);
  CHECK(k[1].size == static_cast<uint8_t>(tt::Rank::Dangerous) && k[1].filled == 9 && nameOf(k[1]) == "VOW");
  CHECK(k[2].size == static_cast<uint8_t>(tt::Rank::Epic) && k[2].filled == 40 && nameOf(k[2]) == "DEBT");
  CHECK(k[2].result == tt::Progress::Strong && k[2].dice[0] == 2 && k[2].dice[1] == 9);
  CHECK(k[3].size == static_cast<uint8_t>(tt::Rank::Troublesome) && nameOf(k[3]) == "FIGHT");
  CHECK(text(back) == s);
}

void newSave() {
  static tt::Table t, back;
  tt::start(t, 7);
  tt::addTracker(t.trackers, tt::TrackKind::Track);
  tt::tickTracker(t.trackers, 0, 1);
  tt::start(back, 8);
  CHECK(tt::parse(text(t).c_str(), back) && back.trackers.n == 1);
  CHECK(tt::isPlain(back.trackers.item[0]) && back.trackers.item[0].filled == 4);
  CHECK(nameOf(back.trackers.item[0]) == "PROJECT" && text(back) == text(t));
}

// Length: 1 to 10, round both ways, never shorter than what is in it.
void length() {
  tt::Trackers t;
  tt::Rng rng;
  rng.seed(5);
  tt::addTracker(t, tt::TrackKind::Track, tt::Rank::Formidable);
  tt::Tracker& k = t.item[0];
  CHECK(k.length == 10 && tt::hasRoll(k) && !tt::canRoll(k) && tt::canStretch(k));
  CHECK(tt::stretchTrack(t, 0, 1) && k.length == 1);
  CHECK(tt::stretchTrack(t, 0, -1) && k.length == 10);
  for (int i = 0; i < 4; ++i) CHECK(tt::stretchTrack(t, 0, 1));
  CHECK(k.length == 4 && !tt::hasRoll(k));
  // Marks stop at its own end, and there is no roll however full it is.
  for (int i = 0; i < 6; ++i) tt::tickTracker(t, 0, 1);
  CHECK(k.filled == 16 && tt::isFull(k) && !tt::adjustTrack(t, 0, 1));
  tt::progressRoll(t, rng, 0);
  CHECK(k.result == tt::Progress::None);
  CHECK(tt::adjustTrack(t, 0, -1) && k.filled == 15);
  CHECK(tt::stretchTrack(t, 0, -1) && k.length == 10 && k.filled == 15);
  CHECK(tt::stretchTrack(t, 0, 1) && k.length == 4 && k.filled == 15);
  // Back at ten it rolls; changing the length takes the result away.
  tt::stretchTrack(t, 0, -1);
  tt::progressRoll(t, rng, 0);
  CHECK(k.result != tt::Progress::None);
  CHECK(tt::stretchTrack(t, 0, -1) && k.length == 9 && k.result == tt::Progress::None);
  k.length = 10;
  k.filled = 37;
  CHECK(!tt::canStretch(k) && !tt::stretchTrack(t, 0, -1) && !tt::stretchTrack(t, 0, 1) && k.length == 10);
  tt::addTracker(t, tt::TrackKind::Clock);
  CHECK(!tt::stretchTrack(t, 1, 1) && !tt::stretchTrack(t, 2, 1) && !tt::stretchTrack(t, -1, 1));
}

// Lengths and PROMISE are a line of their own. Without it, as an older version
// reads the file, every track is there: ten boxes, and TASK for PROMISE.
void lengthSave() {
  static tt::Table t, back;
  tt::start(t, 7);
  tt::addTracker(t.trackers, tt::TrackKind::Clock);
  tt::addTracker(t.trackers, tt::TrackKind::Track);
  tt::addTracker(t.trackers, tt::TrackKind::Track, tt::Rank::Epic);
  CHECK(text(t).find("\nL ") == std::string::npos);
  t.trackers.item[1].length = 3;
  t.trackers.item[1].filled = 11;
  t.trackers.item[1].name = 10;
  CHECK(nameOf(t.trackers.item[1]) == "PROMISE");
  for (const bool dice : {false, true}) {
    if (dice) t.dieSize = 30;  // and the dice's line after it
    const std::string s = text(t);
    tt::start(back, 8);
    CHECK(tt::parse(s.c_str(), back) && text(back) == s);
    CHECK(back.trackers.item[1].length == 3 && back.trackers.item[1].filled == 11);
    CHECK(nameOf(back.trackers.item[1]) == "PROMISE" && back.trackers.item[2].length == 10);
    CHECK(back.dieSize == t.dieSize);
    const size_t at = s.find("\nL ");
    CHECK(at != std::string::npos);
    if (at == std::string::npos) return;
    const size_t end = s.find('\n', at + 1);
    std::string old = s.substr(0, at) + s.substr(end);
    CHECK(tt::parse(old.c_str(), back) && back.trackers.n == 3 && back.trackers.item[1].length == 10);
    CHECK(nameOf(back.trackers.item[1]) == "TASK" && back.trackers.item[1].filled == 11);
    // A bad line changes nothing.
    for (const char* bad :
         {"\nL 10 0 2 10 10 0", "\nL 10 0 11 10 10 0", "\nL 10 0 3 11 10 0", "\nL 10 0 3", "\nL 10 0 3 10 0 0"}) {
      old = s.substr(0, at) + bad + s.substr(end);
      CHECK(tt::parse(old.c_str(), back) && back.trackers.n == 3 && back.trackers.item[1].length == 10);
    }
  }
}
}  // namespace

int main() {
  steps();
  plain();
  olderSave();
  newSave();
  length();
  lengthSave();
  std::printf(failures ? "%d failed\n" : "tracks: ok\n", failures);
  return failures != 0;
}
