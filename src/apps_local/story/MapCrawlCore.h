#pragma once

// Map Crawl: a map drawn as you explore it. The grid starts dark but for the
// square you stand on; stepping onto a dark square next to you rolls what is
// there -- a room in a dungeon, a terrain in the wilds -- and a line about it.
// Some squares turn out to be walls or peaks and cannot be entered. No
// hardware here, so host-tests/mapcrawl can build it alone.

#include <cstdint>

namespace mapcrawl {

constexpr int kCols = 7;
constexpr int kRows = 8;

enum class Mode : uint8_t { Dungeon = 0, Wilds, Count };

constexpr int kKinds = 13;  // per mode; kind 0 is where you start
constexpr int kDetails = 3;

struct Kind {
  const char* name;
  uint8_t weight;  // how often it turns up; 0 never (the start)
  bool blocked;    // cannot be entered
  const char* detail[kDetails];
};
const Kind& kindOf(Mode mode, int kind);
const char* modeName(Mode mode);

struct Map {
  Mode mode = Mode::Dungeon;
  // 0 dark, otherwise kind + 1. detail[] picks the line for a lit square.
  uint8_t cell[kRows][kCols] = {};
  uint8_t detail[kRows][kCols] = {};
  int8_t x = kCols / 2;  // where you stand
  int8_t y = kRows - 1;
  uint32_t rng = 1;
};

void start(Map& m, Mode mode, uint32_t seed);
bool lit(const Map& m, int x, int y);
bool blocked(const Map& m, int x, int y);
int litCount(const Map& m);

// What a tap on (x, y) does: step onto a lit square, or light a dark one next
// to where you stand (and step onto it unless it is blocked).
enum class Move : uint8_t { None, Stepped, Revealed, RevealedBlocked };
Move tapAt(Map& m, int x, int y);
// Whether a dark square could be lit from where you stand.
bool reachable(const Map& m, int x, int y);

int serialize(const Map& m, char* out, int size);
bool parse(const char* in, Map& out);

}  // namespace mapcrawl
