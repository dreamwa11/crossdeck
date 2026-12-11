#include "MapCrawlCore.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace mapcrawl {

namespace {

// The order matches MapCrawlActivity's icon tables.
constexpr Kind kDungeon[kKinds] = {
    {"Entrance", 0, false, {"Daylight behind you, stone ahead.", "A rope hangs down from above.", "A door left ajar."}},
    {"Corridor", 4, false, {"Narrow and damp.", "Scratches on the walls.", "It bends out of sight."}},
    {"Chamber", 4, false, {"Empty, but someone camped here.", "Old furniture, broken.", "Pillars hold up the dark."}},
    {"Monster", 3, false, {"Something sleeps here.", "It sees you first.", "Bones and fresh tracks."}},
    {"Treasure", 2, false, {"A small chest, locked.", "Coins scattered in the dust.", "Something glints on a body."}},
    {"Trap", 2, false, {"A loose flagstone clicks.", "A thin wire at ankle height.", "The air smells wrong."}},
    {"Stairs down", 1, false, {"Steps spiral into the deep.", "A ladder down a shaft.", "A ramp, worn smooth."}},
    {"Shrine", 1, false, {"Candles still burning.", "A defaced statue.", "Offerings, recent ones."}},
    {"Locked door", 2, false, {"Iron, with a heavy lock.", "Barred from the other side.", "A riddle carved on it."}},
    {"Collapsed", 2, true, {"Rubble blocks the way.", "The ceiling came down.", "A solid wall."}},
    {"Water", 1, false, {"A flooded passage.", "A still, black pool.", "An underground stream."}},
    {"Lair", 1, false, {"Something big lives here.", "A throne of junk.", "The smell is unbearable."}},
    {"Secret", 1, false, {"A hidden passage.", "A false wall swings open.", "A hollow under the floor."}},
};

constexpr Kind kWilds[kKinds] = {
    {"Camp", 0, false, {"Your fire, still warm.", "A ring of stones.", "Where the road ended."}},
    {"Plains", 4, false, {"Long grass to the horizon.", "Grazing animals scatter.", "Wind and nothing else."}},
    {"Forest", 4, false, {"Old trees, close together.", "A path someone keeps clear.", "Birdsong stops."}},
    {"Hills", 3, false, {"A view of the land around.", "Sheep and a lone shepherd.", "Cairns on the ridge."}},
    {"Peaks", 2, true, {"Sheer rock, too steep.", "Snow and wind turn you back.", "A cliff edge."}},
    {"River", 2, false, {"A ford, waist deep.", "A ferry and its keeper.", "A broken bridge."}},
    {"Marsh", 2, false, {"Mud to the knee.", "Lights flicker over the water.", "Reeds taller than you."}},
    {"Ruins", 1, false, {"Walls of a fallen keep.", "A circle of standing stones.", "A buried doorway."}},
    {"Village", 2, false, {"Wary faces at the windows.", "A market day.", "Empty houses, doors open."}},
    {"Cave", 1, false, {"Cold air breathes out.", "Paintings on the walls.", "Something has been eating here."}},
    {"Tower", 1, false, {"A lit window, high up.", "A watchtower, abandoned.", "A wizard's, by the look of it."}},
    {"Road", 2, false, {"A milestone, words worn away.", "Fresh cart tracks.", "A gallows at the crossroads."}},
    {"Chapel", 1, false, {"A bell with no rope.", "A hermit tends the garden.", "Graves, some freshly dug."}},
};

uint32_t roll(uint32_t& state) {
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

const Kind* table(const Mode mode) { return mode == Mode::Wilds ? kWilds : kDungeon; }

bool inside(const int x, const int y) { return x >= 0 && x < kCols && y >= 0 && y < kRows; }

}  // namespace

const Kind& kindOf(const Mode mode, const int kind) { return table(mode)[kind >= 0 && kind < kKinds ? kind : 0]; }

const char* modeName(const Mode mode) { return mode == Mode::Wilds ? "Wilds" : "Dungeon"; }

void start(Map& m, const Mode mode, const uint32_t seed) {
  m = Map{};
  m.mode = mode;
  m.rng = seed ? seed : 1;
  m.cell[m.y][m.x] = 1;  // the start
  m.detail[m.y][m.x] = static_cast<uint8_t>(roll(m.rng) % kDetails);
}

bool lit(const Map& m, const int x, const int y) { return inside(x, y) && m.cell[y][x] != 0; }

bool blocked(const Map& m, const int x, const int y) {
  return lit(m, x, y) && kindOf(m.mode, m.cell[y][x] - 1).blocked;
}

int litCount(const Map& m) {
  int n = 0;
  for (int y = 0; y < kRows; ++y)
    for (int x = 0; x < kCols; ++x) n += m.cell[y][x] ? 1 : 0;
  return n;
}

bool reachable(const Map& m, const int x, const int y) {
  if (!inside(x, y) || lit(m, x, y)) return false;
  const int dx = x - m.x;
  const int dy = y - m.y;
  return (dx == 0 && (dy == 1 || dy == -1)) || (dy == 0 && (dx == 1 || dx == -1));
}

Move tapAt(Map& m, const int x, const int y) {
  if (!inside(x, y)) return Move::None;
  if (lit(m, x, y)) {
    if (blocked(m, x, y) || (x == m.x && y == m.y)) return Move::None;
    m.x = static_cast<int8_t>(x);
    m.y = static_cast<int8_t>(y);
    return Move::Stepped;
  }
  if (!reachable(m, x, y)) return Move::None;
  const Kind* t = table(m.mode);
  int total = 0;
  for (int k = 1; k < kKinds; ++k) total += t[k].weight;
  int r = static_cast<int>(roll(m.rng) % static_cast<uint32_t>(total));
  int kind = 1;
  for (; kind < kKinds; ++kind) {
    r -= t[kind].weight;
    if (r < 0) break;
  }
  if (kind >= kKinds) kind = 1;
  m.cell[y][x] = static_cast<uint8_t>(kind + 1);
  m.detail[y][x] = static_cast<uint8_t>(roll(m.rng) % kDetails);
  if (t[kind].blocked) return Move::RevealedBlocked;
  m.x = static_cast<int8_t>(x);
  m.y = static_cast<int8_t>(y);
  return Move::Revealed;
}

int serialize(const Map& m, char* out, const int size) {
  int used = std::snprintf(out, size, "M %d %d %d %lu\n", static_cast<int>(m.mode), m.x, m.y,
                           static_cast<unsigned long>(m.rng));
  if (used < 0 || used >= size) return -1;
  for (int y = 0; y < kRows; ++y) {
    for (int x = 0; x < kCols; ++x) {
      // Two characters a square: the kind as a letter ('.' dark), the detail.
      const char k = m.cell[y][x] ? static_cast<char>('a' + m.cell[y][x] - 1) : '.';
      const char d = static_cast<char>('0' + m.detail[y][x]);
      if (used + 2 >= size) return -1;
      out[used++] = k;
      out[used++] = d;
    }
    if (used + 1 >= size) return -1;
    out[used++] = '\n';
  }
  out[used] = '\0';
  return used;
}

bool parse(const char* in, Map& out) {
  if (!in || in[0] != 'M') return false;
  Map m;
  const char* p = in + 1;
  char* end = nullptr;
  const long mode = std::strtol(p, &end, 10);
  if (end == p) return false;
  p = end;
  const long x = std::strtol(p, &end, 10);
  if (end == p) return false;
  p = end;
  const long y = std::strtol(p, &end, 10);
  if (end == p) return false;
  p = end;
  const unsigned long rng = std::strtoul(p, &end, 10);
  if (end == p) return false;
  p = end;
  if (mode < 0 || mode >= static_cast<long>(Mode::Count) || !inside(static_cast<int>(x), static_cast<int>(y)))
    return false;
  m.mode = static_cast<Mode>(mode);
  m.x = static_cast<int8_t>(x);
  m.y = static_cast<int8_t>(y);
  m.rng = rng ? static_cast<uint32_t>(rng) : 1;
  for (int r = 0; r < kRows; ++r) {
    while (*p == '\n' || *p == ' ') ++p;
    for (int c = 0; c < kCols; ++c) {
      const char k = p[0];
      const char d = k ? p[1] : '\0';
      if (!k || !d) return false;
      if (k != '.') {
        if (k < 'a' || k >= 'a' + kKinds || d < '0' || d >= '0' + kDetails) return false;
        m.cell[r][c] = static_cast<uint8_t>(k - 'a' + 1);
        m.detail[r][c] = static_cast<uint8_t>(d - '0');
      }
      p += 2;
    }
  }
  if (!lit(m, m.x, m.y) || blocked(m, m.x, m.y)) return false;
  out = m;
  return true;
}

}  // namespace mapcrawl
