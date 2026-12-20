// Map Crawl: a dungeon or a stretch of wilds drawn as you explore it,
// CrossDeck's storytelling tool. The grid starts dark but for where you stand;
// stepping onto a dark square next to you rolls what is there and a line about
// it. The rules and the marks are CrossDeck's own (MapCrawlCore.cpp and
// MapCrawlIcons.h), compiled in unchanged.
//
// Touch: tap a dark square next to you to explore it, any square you have
// seen to go back to it. Buttons, as in Dice: Prev/Next move between the
// squares next to you and the keys, Confirm steps or presses, Back leaves.
// Saved in the app's own folder.
#include <cstdio>
#include <cstring>

#include "ui.h"
// clang-format off
#include "../../src/apps_local/story/MapCrawlCore.h"
#include "../../src/apps_local/story/MapCrawlIcons.h"
// clang-format on

namespace {

enum Kind : uint8_t { T_CELL, T_NEW, T_KINDS };

const freeink::Icon* const kDungeonIcons[mapcrawl::kKinds] = {
    &icon_mc_entrance_32, &icon_mc_corridor_32, &icon_mc_chamber_32, &icon_mc_monster_32, &icon_mc_treasure_32,
    &icon_mc_trap_32,     &icon_mc_stairs_32,   &icon_mc_shrine_32,  &icon_mc_locked_32,  nullptr,
    &icon_mc_water_32,    &icon_mc_lair_32,     &icon_mc_secret_32,
};
const freeink::Icon* const kWildsIcons[mapcrawl::kKinds] = {
    &icon_mc_camp_32,  &icon_mc_plains_32, &icon_mc_forest_32, &icon_mc_hills_32,   nullptr,
    &icon_mc_river_32, &icon_mc_marsh_32,  &icon_mc_ruins_32,  &icon_mc_village_32, &icon_mc_cave_32,
    &icon_mc_tower_32, &icon_mc_road_32,   &icon_mc_chapel_32,
};

const freeink::Icon* icon_for(mapcrawl::Mode mode, int kind) {
  if (kind < 0 || kind >= mapcrawl::kKinds) return nullptr;
  return mode == mapcrawl::Mode::Wilds ? kWildsIcons[kind] : kDungeonIcons[kind];
}

mapcrawl::Map map;
int info_x = -1, info_y = -1;  // the square described under the map
int armed = -1;                // a New key pressed once: 0 dungeon, 1 wilds

// ---- saving --------------------------------------------------------------------

char save_path[160];
int save_len;
char save_buf[64 + mapcrawl::kRows * (2 * mapcrawl::kCols + 1) + 64];

void save() {
  if (!save_len) return;
  const int n = mapcrawl::serialize(map, save_buf, sizeof save_buf);
  if (n > 0) dsn_fs_write(save_path, save_len, save_buf, n);
}

void load_or_start() {
  const int n = dsn_fs_app_dir(save_path, sizeof save_path - 12);
  if (n > 0 && n < static_cast<int>(sizeof save_path) - 12) {
    std::memcpy(save_path + n, "/map.txt", 9);
    save_len = n + 8;
    const int got = dsn_fs_read(save_path, save_len, save_buf, sizeof save_buf - 1);
    if (got > 0) {
      save_buf[got] = 0;
      mapcrawl::Map m;
      if (mapcrawl::parse(save_buf, m)) {
        map = m;
        info_x = map.x, info_y = map.y;
        return;
      }
    }
  }
  mapcrawl::start(map, mapcrawl::Mode::Dungeon, dsn_random());
  info_x = map.x, info_y = map.y;
  save();
}

// ---- the screen ----------------------------------------------------------------------

const char* mode_name() { return map.mode == mapcrawl::Mode::Wilds ? "Wilds" : "Dungeon"; }

bool next_to_you(int c, int r) {
  const int dx = c - map.x, dy = r - map.y;
  return (dx == 0 && (dy == 1 || dy == -1)) || (dy == 0 && (dx == 1 || dx == -1));
}

// Dashes round a dark square you can step into.
void dashed(int x, int y, int s) {
  for (int k = 4; k < s - 4; k += 6) {
    dsn_fill(x + k, y + 4, 3, 2, DSN_BLACK);
    dsn_fill(x + k, y + s - 6, 3, 2, DSN_BLACK);
    dsn_fill(x + 4, y + k, 2, 3, DSN_BLACK);
    dsn_fill(x + s - 6, y + k, 2, 3, DSN_BLACK);
  }
}

void grid(int gx, int gy, int cell) {
  const int gw = cell * mapcrawl::kCols, gh = cell * mapcrawl::kRows;
  for (int r = 0; r < mapcrawl::kRows; ++r) {
    for (int c = 0; c < mapcrawl::kCols; ++c) {
      const int cx = gx + c * cell, cy = gy + r * cell;
      if (!mapcrawl::lit(map, c, r)) {
        if (mapcrawl::reachable(map, c, r))
          dashed(cx, cy, cell);
        else
          dsn_fill(cx, cy, cell, cell, DSN_LIGHT_GRAY);
        continue;
      }
      if (mapcrawl::blocked(map, c, r)) {
        dsn_fill(cx, cy, cell, cell, DSN_BLACK);
        continue;
      }
      const freeink::Icon* icon = icon_for(map.mode, map.cell[r][c] - 1);
      if (icon) {
        const int is = cell >= icon->w + 8 ? icon->w : cell - 6;
        dsn_bitmap(cx + (cell - is) / 2, cy + (cell - is) / 2, is, is, icon->bits, (icon->w + 7) / 8 * icon->h,
                   icon->w, icon->h, DSN_BITMAP_MASK, is == icon->w ? DSN_BITMAP_CENTER : DSN_BITMAP_STRETCH,
                   DSN_BLACK, 0);
      }
    }
  }
  // Grid lines over it all, then where you stand, then the square described.
  for (int c = 0; c <= mapcrawl::kCols; ++c) dsn_fill(gx + c * cell - (c == mapcrawl::kCols), gy, 1, gh, DSN_BLACK);
  for (int r = 0; r <= mapcrawl::kRows; ++r) dsn_fill(gx, gy + r * cell - (r == mapcrawl::kRows), gw, 1, DSN_BLACK);
  dsn_stroke(gx - 2, gy - 2, gw + 4, gh + 4, DSN_BLACK, 2, 0, DSN_CORNERS_ALL);
  dsn_stroke(gx + map.x * cell + 2, gy + map.y * cell + 2, cell - 4, cell - 4, DSN_BLACK, 4, 0, DSN_CORNERS_ALL);
  if (info_x >= 0 && (info_x != map.x || info_y != map.y) && mapcrawl::lit(map, info_x, info_y)) {
    const bool solid = mapcrawl::blocked(map, info_x, info_y);
    dsn_stroke(gx + info_x * cell + 5, gy + info_y * cell + 5, cell - 10, cell - 10, solid ? DSN_WHITE : DSN_BLACK, 2,
               0, DSN_CORNERS_ALL);
  }
  char report[96];
  std::snprintf(report, sizeof report, "map\n%s\nexplored=%d\nat=%d,%d", mode_name(), mapcrawl::litCount(map), map.x,
                map.y);
  ui::describe(gx, gy, gw, gh, report);

  // The squares as targets: the ones next to you that you could step to are
  // focus stops; any other seen square is a tap to walk back to it.
  for (int r = 0; r < mapcrawl::kRows; ++r)
    for (int c = 0; c < mapcrawl::kCols; ++c) {
      if (c == map.x && r == map.y) continue;
      const bool lit = mapcrawl::lit(map, c, r);
      const bool can = lit ? !mapcrawl::blocked(map, c, r) : mapcrawl::reachable(map, c, r);
      if (!can) continue;
      const bool stop = next_to_you(c, r);
      const int cx = gx + c * cell, cy = gy + r * cell;
      ui::add_target(cx, cy, cell, cell, T_CELL, r * mapcrawl::kCols + c, stop);
      if (stop) {
        // The focus ring, inside the square so the grid stays readable.
        const ui::Target& t = ui::targets[ui::ntargets - 1];
        if (ui::has_buttons && ui::ntargets - 1 == ui::focus)
          dsn_stroke(t.x + 6, t.y + 6, t.w - 12, t.h - 12, DSN_BLACK, 3, 4, DSN_CORNERS_ALL);
        const char* dir = r < map.y ? "North" : r > map.y ? "South" : c < map.x ? "West" : "East";
        char say[64];
        if (lit)
          std::snprintf(say, sizeof say, "button\n%s to the %s", dir,
                        mapcrawl::kindOf(map.mode, map.cell[r][c] - 1).name);
        else
          std::snprintf(say, sizeof say, "button\nExplore %s", dir);
        ui::describe(cx, cy, cell, cell, say);
      }
    }
}

void info(int x, int y, int iw, int ih) {
  dsn_fill_round(x, y, iw, ih, DSN_WHITE, 12, DSN_CORNERS_ALL);
  dsn_stroke(x, y, iw, ih, DSN_BLACK, 2, 12, DSN_CORNERS_ALL);
  if (info_x < 0 || !mapcrawl::lit(map, info_x, info_y)) return;
  const mapcrawl::Kind& k = mapcrawl::kindOf(map.mode, map.cell[info_y][info_x] - 1);
  const char* detail = k.detail[map.detail[info_y][info_x] % mapcrawl::kDetails];
  const int in = ui::GUTTER;
  const int lines = (ih - 2 * 8 - ui::lh_body) / ui::lh_small;
  const int need = ui::lines_for(detail, DSN_FONT_SMALL, 0, iw - 2 * in);
  const int shown = need < lines ? need : lines;
  const int ty = y + (ih - ui::lh_body - shown * ui::lh_small) / 2;
  ui::text(x + in, ty, iw - 2 * in, ui::lh_body, k.name, DSN_FONT_BODY, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  ui::paragraph(x + in, ty + ui::lh_body, iw - 2 * in, detail, DSN_FONT_SMALL, 0, lines);
  char report[160];
  int n = std::snprintf(report, sizeof report, "square\n%s", k.name);
  ui::add_prop(report, n, sizeof report, "detail", detail);
  ui::describe(x, y, iw, ih, report);
}

void new_keys(int x, int y, int kw, bool stacked) {
  const char* l0 = armed == 0 ? "Tap Again" : "New Dungeon";
  const char* l1 = armed == 1 ? "Tap Again" : "New Wilds";
  const int bw = stacked ? kw : (kw - ui::GAP) / 2;
  ui::capsule(x, y, bw, ui::bar_h, l0, T_NEW, 0, armed == 0, true,
              armed == 0 ? "New Dungeon: tap again" : "New Dungeon");
  const int x1 = stacked ? x : x + bw + ui::GAP, y1 = stacked ? y + ui::bar_h + ui::GAP : y;
  ui::capsule(x1, y1, bw, ui::bar_h, l1, T_NEW, 1, armed == 1, true, armed == 1 ? "New Wilds: tap again" : "New Wilds");
}

void paint() {
  char seen[24];
  std::snprintf(seen, sizeof seen, "%d explored", mapcrawl::litCount(map));
  ui::bar("Map Crawl", mode_name());
  const int sw = ui::text_w(seen, DSN_FONT_BODY, 0);
  ui::text(ui::bar_right() - sw, 8 + (ui::bar_h - ui::lh_body) / 2, sw, ui::lh_body, seen, DSN_FONT_BODY,
           DSN_ALIGN_RIGHT, 0);

  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER;
  const int top = ui::content_top();
  const int bottom = ui::h - ui::hint_h - ui::GUTTER;
  const int info_h = ui::lh_body + 3 * ui::lh_small + 16;
  if (ui::w > ui::h) {
    // Wide: the map on the left, as tall as fits; what is here and the keys
    // on the right.
    int cell = (bottom - top) / mapcrawl::kRows;
    const int most = (width * 6 / 10) / mapcrawl::kCols;
    if (cell > most) cell = most;
    grid(left + 2, top + 2, cell - 0);
    const int rx = left + cell * mapcrawl::kCols + ui::GUTTER + 4, rw = ui::w - ui::GUTTER - rx;
    info(rx, top, rw, info_h);
    new_keys(rx, bottom - 2 * ui::bar_h - ui::GAP, rw, true);
  } else {
    const int keys_y = bottom - ui::bar_h;
    const int info_y = keys_y - ui::GUTTER - info_h;
    int cell = (info_y - ui::GUTTER - top) / mapcrawl::kRows;
    if (cell > width / mapcrawl::kCols) cell = width / mapcrawl::kCols;
    grid((ui::w - cell * mapcrawl::kCols) / 2, top + 2, cell);
    info(left, info_y, width, info_h);
    new_keys(left, keys_y, width, false);
  }
}

void start(int& kind, int& index) {
  // A square next to you that is dark first, else any you could step to.
  kind = T_CELL, index = -1;
  const int dirs[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
  for (int pass = 0; pass < 2 && index < 0; ++pass)
    for (const auto& d : dirs) {
      const int c = map.x + d[0], r = map.y + d[1];
      if (c < 0 || r < 0 || c >= mapcrawl::kCols || r >= mapcrawl::kRows) continue;
      const bool ok = pass == 0 ? mapcrawl::reachable(map, c, r)
                                : mapcrawl::lit(map, c, r) && !mapcrawl::blocked(map, c, r);
      if (ok) {
        index = r * mapcrawl::kCols + c;
        break;
      }
    }
  if (index < 0) kind = T_NEW, index = 0;
}

const char* confirm(int kind) { return kind == T_CELL ? "Step" : kind == T_NEW ? "New" : ""; }

void press(const ui::Target& t) {
  if (t.kind == T_NEW) {
    if (armed != t.index) {
      armed = t.index;
      return;
    }
    armed = -1;
    mapcrawl::start(map, t.index ? mapcrawl::Mode::Wilds : mapcrawl::Mode::Dungeon, dsn_random());
    info_x = map.x, info_y = map.y;
    save();
    ui::refocus();
    return;
  }
  armed = -1;
  const int c = t.index % mapcrawl::kCols, r = t.index / mapcrawl::kCols;
  if (mapcrawl::tapAt(map, c, r) == mapcrawl::Move::None) return;
  info_x = c, info_y = r;
  save();
  ui::refocus();
}

}  // namespace

int main() {
  ui::init();
  load_or_start();
  const ui::Screen screen = {paint, start, confirm, "Exit"};
  ui::frame(screen);
  for (;;) {
    ui::Input in;
    ui::Target t;
    const ui::Got got = ui::next_input(in, t);
    if (got == ui::Got::Nothing) continue;
    if (got == ui::Got::Input) {
      if (in == ui::Input::Back) return 0;
      press(t);
    }
    ui::frame(screen);
  }
}
