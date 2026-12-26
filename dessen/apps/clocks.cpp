// Clocks: up to four clocks and progress tracks, CrossDeck's Tabletop Clocks.
// A clock (Blades in the Dark) is a circle of 4, 6 or 8 slices that fills
// towards an event; a track is one to ten boxes of four ticks: a plain one goes a
// box at a time, one of Ironsworn's (CC BY 4.0) by its rank, and at ten boxes is
// settled with a progress roll. Either goes a tick at a time too, and editing
// sets its length. The rules are CrossDeck's own TabletopCore.cpp, compiled in unchanged.
//
// Touch: tap; tap a clock's picture to fill a slice. Buttons, as in Dice:
// Prev/Next move between the controls, Confirm presses, Back leaves. Saved in the app's own
// folder.
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ui.h"
// clang-format off
#include "../../src/apps_local/tabletop/TabletopCore.h"
// clang-format on

namespace tt = tabletop;

namespace {

enum Kind : uint8_t { T_EDIT, T_TICK, T_ROLL, T_NAME, T_SIZE, T_REMOVE, T_ADD, T_ADJUST, T_LENGTH };

tt::Trackers trackers;
tt::Rng rng;
bool editing;

// ---- saving --------------------------------------------------------------------

char save_path[160];
int save_len;
char save_buf[512];
constexpr char kMagic[] = "DSN-CLOCKS 1";

void save() {
  if (!save_len) return;
  int n = std::snprintf(save_buf, sizeof save_buf, "%s %u %d\n", kMagic, static_cast<unsigned>(rng.s), trackers.n);
  for (int i = 0; i < trackers.n; ++i) {
    const tt::Tracker& k = trackers.item[i];
    n += std::snprintf(save_buf + n, sizeof save_buf - n, "%d %d %d %d %d %d %d\n", static_cast<int>(k.kind), k.size,
                       k.filled, tt::oldName(k), static_cast<int>(k.result), k.dice[0], k.dice[1]);
  }
  // Lengths and newer names go on a line of their own, which older versions skip.
  const int more = tt::writeTrackExtras(trackers, save_buf + n, static_cast<int>(sizeof save_buf) - n);
  if (more > 0) n += more;
  dsn_fs_write(save_path, save_len, save_buf, n);
}

bool read_int(const char*& p, long lo, long hi, long& out) {
  char* end = nullptr;
  out = std::strtol(p, &end, 10);
  if (end == p || out < lo || out > hi) return false;
  p = end;
  return true;
}

bool load() {
  const int got = dsn_fs_read(save_path, save_len, save_buf, sizeof save_buf - 1);
  if (got <= 0) return false;
  save_buf[got] = 0;
  const int m = static_cast<int>(sizeof kMagic) - 1;
  if (std::strncmp(save_buf, kMagic, m) != 0) return false;
  const char* p = save_buf + m;
  uint32_t seed;
  long n;
  if (!ui::read_u32(p, seed) || !read_int(p, 0, tt::kTrackers, n)) return false;
  tt::Trackers t;
  t.n = static_cast<uint8_t>(n);
  for (int i = 0; i < n; ++i) {
    long v[7];
    for (long& x : v)
      if (!read_int(p, -1, 255, x)) return false;
    tt::Tracker& k = t.item[i];
    if (v[0] > 1) return false;
    k.kind = static_cast<tt::TrackKind>(v[0]);
    const bool clock = k.kind == tt::TrackKind::Clock;
    if (clock ? (v[1] != 4 && v[1] != 6 && v[1] != 8) : v[1] >= static_cast<long>(tt::Rank::Count)) return false;
    if (v[2] < 0 || v[2] > (clock ? v[1] : tt::kTrackBoxes * 4) || v[3] < 0 || v[4] < 0 || v[4] > 3) return false;
    int names = 0;
    clock ? tt::clockNames(names) : tt::trackNames(names);
    if (v[3] >= names) return false;
    k.size = static_cast<uint8_t>(v[1]), k.filled = static_cast<uint8_t>(v[2]), k.name = static_cast<uint8_t>(v[3]);
    k.result = static_cast<tt::Progress>(v[4]);
    k.dice[0] = static_cast<uint8_t>(v[5] < 0 ? 0 : v[5]), k.dice[1] = static_cast<uint8_t>(v[6] < 0 ? 0 : v[6]);
  }
  tt::readTrackExtras(save_buf, t);
  trackers = t;
  rng.seed(seed);
  return true;
}

void load_or_start() {
  const int n = dsn_fs_app_dir(save_path, sizeof save_path - 12);
  if (n > 0 && n < static_cast<int>(sizeof save_path) - 12) {
    std::memcpy(save_path + n, "/clocks.txt", 12);
    save_len = n + 11;
    if (load()) return;
  }
  // A first look with something to see: one clock, one plain track.
  rng.seed(dsn_random());
  tt::addTracker(trackers, tt::TrackKind::Clock);
  tt::addTracker(trackers, tt::TrackKind::Track);
  save();
}

// ---- words ------------------------------------------------------------------------

void name_of(const tt::Tracker& k, char* out, int size) {
  int n = 0;
  const char* const* names = k.kind == tt::TrackKind::Clock ? tt::clockNames(n) : tt::trackNames(n);
  ui::title_case(names[k.name < n ? k.name : 0], out, size);
}

void size_of(const tt::Tracker& k, char* out, int size) {
  if (k.kind == tt::TrackKind::Clock)
    std::snprintf(out, size, "%d Slices", k.size);
  else
    ui::title_case(tt::rankName(static_cast<tt::Rank>(k.size)), out, size);
}

void status_of(const tt::Tracker& k, char* out, int size) {
  if (k.kind == tt::TrackKind::Clock) {
    if (tt::isFull(k))
      std::snprintf(out, size, "Full: it happens");
    else
      std::snprintf(out, size, "%d of %d", k.filled, k.size);
    return;
  }
  if (k.result != tt::Progress::None) {
    const char* r = k.result == tt::Progress::Strong ? "Strong hit"
                    : k.result == tt::Progress::Weak ? "Weak hit"
                                                     : "Miss";
    std::snprintf(out, size, "%s", r);
    return;
  }
  const int ticks = k.filled % 4;
  const int n = std::snprintf(out, size, "%d box%s", k.filled / 4, k.filled / 4 == 1 ? "" : "es");
  if (ticks) std::snprintf(out + n, size - n, ", %d tick%s", ticks, ticks == 1 ? "" : "s");
}

// What one Mark adds: "2 boxes", "1 tick".
void step_of(const tt::Tracker& k, char* out, int size) {
  const auto rank = static_cast<tt::Rank>(k.size);
  const int n = tt::stepCount(rank);
  std::snprintf(out, size, "%d %s%s", n, tt::ticksFor(rank) >= 4 ? "box" : "tick",
                n == 1                    ? ""
                : tt::ticksFor(rank) >= 4 ? "es"
                                          : "s");
}

// Under a track's name: what a roll set against what, or what it needs, or what
// a Mark adds.
void note_of(const tt::Tracker& k, char* out, int size) {
  if (k.result != tt::Progress::None) {
    std::snprintf(out, size, "%d box%s vs %d and %d", k.filled / 4, k.filled / 4 == 1 ? "" : "es", k.dice[0],
                  k.dice[1]);
  } else if (tt::hasRoll(k) && !tt::canRoll(k)) {
    std::snprintf(out, size, "Roll needs a full box");
  } else {
    char rank[24], step[16];
    size_of(k, rank, sizeof rank);
    step_of(k, step, sizeof step);
    std::snprintf(out, size, "%s: %s a mark", rank, step);
  }
}

// ---- pictures ---------------------------------------------------------------------

// sin(k * 360/48 degrees) * 1024: 48 steps divide into 4, 6 and 8 slices.
constexpr int16_t kSin[48] = {0,     134,   265,  392,  512,  623,  724,  812,  887,  946,  989,  1015,
                              1024,  1015,  989,  946,  887,  812,  724,  623,  512,  392,  265,  134,
                              0,     -134,  -265, -392, -512, -623, -724, -812, -887, -946, -989, -1015,
                              -1024, -1015, -989, -946, -887, -812, -724, -623, -512, -392, -265, -134};
int px(int cx, int r, int step) { return cx + r * kSin[step % 48] / 1024; }
int py(int cy, int r, int step) { return cy - r * kSin[(step + 12) % 48] / 1024; }

// A clock face: a circle cut into slices from twelve o'clock, clockwise, the
// filled ones black.
void clock_face(int cx, int cy, int r, int slices, int filled) {
  dsn_fill_round(cx - r, cy - r, 2 * r + 1, 2 * r + 1, DSN_BLACK, r, DSN_CORNERS_ALL);
  const int in = r - 3;
  dsn_fill_round(cx - in, cy - in, 2 * in + 1, 2 * in + 1, DSN_WHITE, in, DSN_CORNERS_ALL);
  const int per = 48 / slices;
  for (int s = 0; s < filled; ++s)
    for (int k = s * per; k < (s + 1) * per; ++k)
      dsn_triangle(cx, cy, px(cx, in, k), py(cy, in, k), px(cx, in, k + 1), py(cy, in, k + 1), DSN_BLACK);
  for (int s = 0; s < slices; ++s) {
    // A spoke shows white between two filled slices, black anywhere else.
    const bool white = s < filled && (s + slices - 1) % slices < filled && filled > 1;
    dsn_line(cx, cy, px(cx, in, s * per), py(cy, in, s * per), 3, white ? DSN_WHITE : DSN_BLACK);
  }
}

// Boxes of four ticks, the same size whatever the length: "\", then "/", then a bar across, then solid.
void track_boxes(int x, int y, int bw, int bh, int ticks, int length) {
  const int box = (bw - 9 * 4) / 10;
  for (int b = 0; b < length; ++b) {
    const int bx = x + b * (box + 4);
    const int k = ticks - b * 4;
    if (k >= 4) {
      dsn_fill_round(bx, y, box, bh, DSN_BLACK, 4, DSN_CORNERS_ALL);
      continue;
    }
    dsn_stroke(bx, y, box, bh, DSN_BLACK, 2, 4, DSN_CORNERS_ALL);
    if (k >= 1) dsn_line(bx + 4, y + 4, bx + box - 5, y + bh - 5, 3, DSN_BLACK);
    if (k >= 2) dsn_line(bx + box - 5, y + 4, bx + 4, y + bh - 5, 3, DSN_BLACK);
    if (k >= 3) dsn_line(bx + 4, y + bh / 2, bx + box - 5, y + bh / 2, 3, DSN_BLACK);
  }
}

// ---- the screen ----------------------------------------------------------------------

void band(int i, int x, int y, int bw, int bh) {
  const tt::Tracker& k = trackers.item[i];
  const bool clock = k.kind == tt::TrackKind::Clock;
  char name[24], status[48], say[80], step[16], size[24];
  name_of(k, name, sizeof name);
  status_of(k, status, sizeof status);
  step_of(k, step, sizeof step);
  size_of(k, size, sizeof size);
  dsn_stroke(x, y, bw, bh, DSN_BLACK, 2, 12, DSN_CORNERS_ALL);
  const int in = 12;
  const int keys_y = y + bh - in - ui::bar_h;
  int left = x + in;
  if (clock) {
    // Editing, the keys take the band's whole width under a smaller picture.
    int d = editing ? keys_y - y - 2 * in + 4 : bh - 2 * in;
    if (d > bw / 3) d = bw / 3;
    const int cx = x + in + d / 2, cy = editing ? y + in + d / 2 : y + bh / 2;
    clock_face(cx, cy, d / 2, k.size, k.filled);
    if (!editing && !tt::isFull(k)) {
      std::snprintf(say, sizeof say, "Fill a slice of %s", name);
      ui::hotspot(x + in, y + bh / 2 - d / 2, d, d, T_TICK, i * 2 + 1, say, d / 2, false);
    }
    left = x + in + d + ui::GUTTER;
  }
  const int cw = x + bw - in - left;
  // On a short band a track closes up, to keep its boxes tall enough to read.
  const bool tight = !clock && bh < 170;
  const int head = y + (tight ? 6 : in);
  // Editing a track, its name is on its key and the top is for putting it right.
  const bool adjusting = editing && !clock;
  if (!adjusting) ui::text(left, head, cw, ui::lh_body, name, DSN_FONT_BODY, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  // A track's state goes on the name's line, which leaves its boxes room.
  if (clock)
    ui::text(left, y + in + ui::lh_body, cw, ui::lh_small, status, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0);
  else if (!adjusting)
    ui::text(left, head + (ui::lh_body - ui::lh_small) / 2, cw, ui::lh_small, status, DSN_FONT_SMALL, DSN_ALIGN_RIGHT,
             0);
  char report[160];
  int n = std::snprintf(report, sizeof report, "%s\n%s", clock ? "clock" : "track", name);
  n = ui::add_prop(report, n, sizeof report, "status", status);
  char filled[16];
  std::snprintf(filled, sizeof filled, "%d", k.filled);
  n = ui::add_prop(report, n, sizeof report, clock ? "slices" : "ticks", filled);
  if (!clock) {
    std::snprintf(filled, sizeof filled, "%d", k.length);
    ui::add_prop(report, n, sizeof report, "length", filled);
  }
  ui::describe(x, y, bw, bh, report);
  if (!clock) {
    int top = head + ui::lh_body;
    if (adjusting) {
      // A box either way, then the length between its own two keys.
      const int sw = ui::bar_h, lw = ui::text_w("Length 10", DSN_FONT_SMALL, DSN_TEXT_BOLD) + 8;
      int kw = (cw - 2 * sw - lw - 2 * ui::GAP) / 2;
      if (kw > 160) kw = 160;
      static const char* const kKeys[2] = {"- Box", "+ Box"};
      static const char* const kSay[2] = {"Take a box from %s", "Add a box to %s"};
      static const char* const kLength[2] = {"Shorten %s", "Lengthen %s"};
      const bool can = tt::canStretch(k);
      for (int c = 0; c < 2; ++c) {
        std::snprintf(say, sizeof say, kSay[c], name);
        ui::key(left + c * (kw + ui::GAP), head, kw, ui::bar_h, kKeys[c], nullptr, T_ADJUST, i * 4 + c, false, say);
      }
      for (int c = 0; c < 2; ++c) {
        std::snprintf(say, sizeof say, kLength[c], name);
        ui::key(c ? left + cw - sw : left + cw - 2 * sw - lw, head, sw, ui::bar_h, c ? "+" : "-", nullptr, T_LENGTH,
                i * 2 + c, false, say, can);
      }
      std::snprintf(say, sizeof say, "Length %d", k.length);
      ui::text(left + cw - sw - lw, head + (ui::bar_h - ui::lh_small) / 2, lw, ui::lh_small, say, DSN_FONT_SMALL,
               DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
      top = head + ui::bar_h + 4;
    } else {
      note_of(k, say, sizeof say);
      ui::text(left, top, cw, ui::lh_small, say, DSN_FONT_SMALL,
               k.result != tt::Progress::None ? DSN_ALIGN_RIGHT : DSN_ALIGN_LEFT, 0);
      // A shorter track with a rank says where its Roll went.
      if (!tt::isPlain(k) && !tt::hasRoll(k))
        ui::text(left, top, cw, ui::lh_small, "No Roll under 10", DSN_FONT_SMALL, DSN_ALIGN_RIGHT, 0);
      top += ui::lh_small;
    }
    top += tight ? 3 : 6;
    int boxes_h = keys_y - (tight ? 7 : 10) - top;
    if (boxes_h > 40) boxes_h = 40;
    if (boxes_h >= 12) track_boxes(left, top, cw, boxes_h, k.filled, k.length);
  }
  // The keys along the bottom of the band.
  if (editing) {
    const int kx = x + in, kw = bw - 2 * in;
    const int xw = ui::bar_h, nw = (kw - xw - 2 * ui::GAP) / 2;
    std::snprintf(say, sizeof say, "Rename %s", name);
    ui::key(kx, keys_y, nw, ui::bar_h, name, nullptr, T_NAME, i, false, say);
    std::snprintf(say, sizeof say, "Size of %s: %s", name, size);
    ui::key(kx + nw + ui::GAP, keys_y, nw, ui::bar_h, size, nullptr, T_SIZE, i, false, say);
    std::snprintf(say, sizeof say, "Remove %s", name);
    ui::key(kx + kw - xw, keys_y, xw, ui::bar_h, "X", nullptr, T_REMOVE, i, false, say);
    return;
  }
  if (clock) {
    const int mw = ui::bar_h + 16;
    std::snprintf(say, sizeof say, "Take a slice from %s", name);
    ui::key(left, keys_y, mw, ui::bar_h, "-", nullptr, T_TICK, i * 2, false, say);
    std::snprintf(say, sizeof say, "Fill a slice of %s", name);
    if (!tt::isFull(k))
      ui::key(left + mw + ui::GAP, keys_y, cw - mw - ui::GAP, ui::bar_h, "+ Slice", nullptr, T_TICK, i * 2 + 1, false,
              say);
    else
      ui::text(left + mw + ui::GAP, keys_y + (ui::bar_h - ui::lh_body) / 2, cw - mw - ui::GAP, ui::lh_body, "Full",
               DSN_FONT_BODY, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
    return;
  }
  // A tick either way, Mark and, with a rank and all ten boxes, Roll.
  const int kw = (cw - 3 * ui::GAP) * 3 / 13;
  std::snprintf(say, sizeof say, "Take a tick from %s", name);
  ui::key(left, keys_y, kw, ui::bar_h, "- Tick", nullptr, T_ADJUST, i * 4 + 2, false, say);
  std::snprintf(say, sizeof say, "Add a tick to %s", name);
  ui::key(left + kw + ui::GAP, keys_y, kw, ui::bar_h, "+ Tick", nullptr, T_ADJUST, i * 4 + 3, false, say);
  char mark[20];
  const bool rolls = tt::hasRoll(k);
  const int at = left + 2 * (kw + ui::GAP);
  std::snprintf(mark, sizeof mark, "Mark +%d", tt::stepCount(static_cast<tt::Rank>(k.size)));
  std::snprintf(say, sizeof say, "Mark %s on %s", step, name);
  ui::key(at, keys_y, left + cw - (rolls ? kw + ui::GAP : 0) - at, ui::bar_h, mark, nullptr, T_TICK, i * 2 + 1, false,
          say);
  if (!rolls) return;
  std::snprintf(say, sizeof say, "Progress roll for %s", name);
  ui::key(left + cw - kw, keys_y, kw, ui::bar_h, "Roll", nullptr, T_ROLL, i, false, say, tt::canRoll(k));
}

void paint() {
  char detail[16];
  std::snprintf(detail, sizeof detail, "%d of %d", trackers.n, tt::kTrackers);
  ui::bar("Clocks", detail);
  const char* edit = editing ? "Done" : "Edit";
  const int ew = ui::capsule_w(edit);
  ui::capsule(ui::bar_right() - ew, 8, ew, ui::bar_h, edit, T_EDIT, 0, false, trackers.n > 0 || editing,
              editing ? "Done Editing" : "Edit");

  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER;
  const int top = ui::content_top();
  const bool room = trackers.n < tt::kTrackers;
  const int bottom = room ? ui::line_y() - ui::GUTTER : ui::h - ui::hint_h - ui::GUTTER;
  // Two columns on a wide screen, one on a tall one.
  const int cols = ui::w > ui::h && ui::w >= 640 && trackers.n > 1 ? 2 : 1;
  const int rows = trackers.n ? (trackers.n + cols - 1) / cols : 1;
  const int bw = (width - (cols - 1) * ui::GAP) / cols;
  int bh = (bottom - top - (rows - 1) * ui::GAP) / rows;
  const int most = 5 * ui::bar_h;
  if (bh > most) bh = most;
  for (int i = 0; i < trackers.n; ++i)
    band(i, left + (i % cols) * (bw + ui::GAP), top + (i / cols) * (bh + ui::GAP), bw, bh);
  if (!trackers.n)
    ui::text(left, top + ui::lh_body, width, ui::lh_body, "Add a clock or a track.", DSN_FONT_BODY, DSN_ALIGN_CENTER,
             0);

  if (room) {
    const int y = ui::line_y();
    static const char* const kAdd[3] = {"+ Clock", "+ Track", "+ Vow"};
    static const char* const kSay[3] = {"Add a Clock", "Add a plain Track, 1 box a mark",
                                        "Add an Ironsworn Track, by rank"};
    const int cw = (width - 2 * ui::GAP) / 3 > 240 ? 240 : (width - 2 * ui::GAP) / 3;
    const int x = (ui::w - 3 * cw - 2 * ui::GAP) / 2;
    for (int c = 0; c < 3; ++c)
      ui::capsule(x + c * (cw + ui::GAP), y, cw, ui::bar_h, kAdd[c], T_ADD, c, false, true, kSay[c]);
  }
}

void start(int& kind, int& index) {
  // The first band's main move, or adding one when there is none.
  if (editing)
    kind = T_EDIT, index = 0;
  else if (trackers.n)
    kind = T_TICK, index = 1;
  else
    kind = T_ADD, index = 0;
}

const char* confirm(int kind) {
  static const char* const kSay[] = {"Edit", "Press", "Roll", "Rename", "Size", "Remove", "Add", "Press", "Press"};
  return kind < 9 ? kSay[kind] : "";
}

void press(const ui::Target& t) {
  switch (t.kind) {
    case T_EDIT:
      editing = !editing;
      ui::refocus();
      return;
    case T_TICK:
      tt::tickTracker(trackers, t.index / 2, t.index % 2 ? 1 : -1);
      break;
    case T_ROLL:
      tt::progressRoll(trackers, rng, t.index);
      break;
    case T_NAME:
      tt::cycleName(trackers, t.index);
      break;
    case T_SIZE:
      tt::cycleSize(trackers, t.index);
      break;
    case T_REMOVE:
      tt::removeTracker(trackers, t.index);
      if (!trackers.n) editing = false;
      ui::refocus();
      break;
    case T_ADD:
      tt::addTracker(trackers, t.index ? tt::TrackKind::Track : tt::TrackKind::Clock,
                     t.index == 2 ? tt::Rank::Dangerous : tt::Rank::Plain);
      break;
    case T_ADJUST: {
      constexpr int8_t kBy[4] = {-4, 4, -1, 1};
      tt::adjustTrack(trackers, t.index / 4, kBy[t.index % 4]);
      break;
    }
    case T_LENGTH:
      tt::stretchTrack(trackers, t.index / 2, t.index % 2 ? 1 : -1);
      break;
  }
  save();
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
      if (in == ui::Input::Back) {
        return 0;  // as in Dice: Back leaves, from anywhere
      } else {
        press(t);
      }
    }
    ui::frame(screen);
  }
}
