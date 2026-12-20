// Turns: an initiative order, CrossDeck's storytelling tool. Everyone in the
// fight or the scene has an initiative; the list stays highest first, Next
// Turn passes the turn on and counts the rounds. The rules are CrossDeck's own
// TurnsCore.cpp, compiled in unchanged.
//
// Touch: tap someone to change their initiative, name or state. Buttons, as
// in Dice: Prev/Next move between the controls, Confirm presses, Back leaves.
// Saved in the app's own folder.
#include <cstdio>
#include <cstring>

#include "ui.h"
// clang-format off
#include "../../src/apps_local/story/TurnsCore.h"
// clang-format on

namespace {

enum Kind : uint8_t {
  T_PICK,
  T_MINUS,
  T_PLUS,
  T_ROLL,
  T_NAME,
  T_OUT,
  T_REMOVE,
  T_ADD,
  T_NEW,
  T_CLEAR,
  T_PREV,
  T_NEXT,
  T_KINDS
};

turns::Turns order;
int picked = -1;  // the one whose controls show, or -1
bool clear_armed;

// ---- saving --------------------------------------------------------------------

char save_path[160];
int save_len;
char save_buf[1024];

void save() {
  if (!save_len) return;
  const int n = turns::serialize(order, save_buf, sizeof save_buf);
  if (n > 0) dsn_fs_write(save_path, save_len, save_buf, n);
}

void load() {
  const int n = dsn_fs_app_dir(save_path, sizeof save_path - 12);
  if (n <= 0 || n >= static_cast<int>(sizeof save_path) - 12) return;
  std::memcpy(save_path + n, "/turns.txt", 11);
  save_len = n + 10;
  const int got = dsn_fs_read(save_path, save_len, save_buf, sizeof save_buf - 1);
  if (got <= 0) return;
  save_buf[got] = 0;
  turns::Turns t;
  if (turns::parse(save_buf, t)) order = t;
}

// ---- moves ------------------------------------------------------------------------

void ask_name(int index) {
  char name[turns::kNameBytes * 3];
  const char prompt[] = "Who Is It?";
  const int n = dsn_text_input(prompt, sizeof prompt - 1, name, sizeof name - 1);
  if (n < 0) return;  // cancelled
  name[n] = 0;
  if (index >= 0) {
    if (n > 0) turns::rename(order, index, name);
    return;
  }
  if (!n) std::snprintf(name, sizeof name, "Person %d", order.n + 1);
  // New people start at 10; the order is set with - and + or a roll.
  int at = -1;
  if (turns::add(order, name, 10, &at)) picked = at;
}

// ---- the screen ----------------------------------------------------------------------

int row_h() { return ui::bar_h + 12; }

void row(int i, int x, int y, int rw, int rh) {
  const turns::Entry& e = order.e[i];
  const bool now = i == order.current, sel = i == picked;
  char init[8], say[64];
  std::snprintf(init, sizeof init, "%d", e.init);
  // Whose turn it is: solid. The one picked: a heavier outline.
  dsn_fill_round(x, y, rw, rh, now ? DSN_BLACK : DSN_WHITE, 10, DSN_CORNERS_ALL);
  dsn_stroke(x, y, rw, rh, DSN_BLACK, sel ? 4 : 2, 10, DSN_CORNERS_ALL);
  const int inv = now ? DSN_TEXT_INVERTED : 0;
  const int iw = ui::text_w("-99", DSN_FONT_BODY, DSN_TEXT_BOLD) + ui::GUTTER;
  ui::text(x + 8, y + (rh - ui::lh_body) / 2, iw - 8, ui::lh_body, init, DSN_FONT_BODY, DSN_ALIGN_RIGHT,
           DSN_TEXT_BOLD | inv);
  int nx = x + iw + ui::GUTTER, nw = x + rw - 12 - nx;
  if (e.out) {
    const int ow = ui::text_w("Out", DSN_FONT_SMALL, DSN_TEXT_BOLD) + 16;
    const int oy = y + (rh - ui::lh_small - 6) / 2;
    dsn_stroke(x + rw - 12 - ow, oy, ow, ui::lh_small + 6, now ? DSN_WHITE : DSN_BLACK, 2, 6, DSN_CORNERS_ALL);
    ui::text(x + rw - 12 - ow, oy + 3, ow, ui::lh_small, "Out", DSN_FONT_SMALL, DSN_ALIGN_CENTER, DSN_TEXT_BOLD | inv);
    nw -= ow + ui::GAP;
  }
  ui::text(nx, y + (rh - ui::lh_body) / 2, nw, ui::lh_body, e.name, DSN_FONT_BODY, DSN_ALIGN_LEFT,
           (e.out ? 0 : DSN_TEXT_BOLD) | inv);
  ui::add_target(x, y, rw, rh, T_PICK, i);
  ui::ring_if_focused(10);
  char report[96];
  int n = std::snprintf(report, sizeof report, "button\n%s", e.name);
  n = ui::add_prop(report, n, sizeof report, "initiative", init);
  if (now) n = ui::add_prop(report, n, sizeof report, "turn", "yes");
  if (e.out) n = ui::add_prop(report, n, sizeof report, "out", "yes");
  if (sel) ui::add_prop(report, n, sizeof report, "state", "selected");
  ui::describe(x, y, rw, rh, report);
  (void)say;
}

// A row of keys across `width`: fixed widths where given, the rest shared.
void key_row(int x, int y, int width, int n, const char* const* labels, const int* kinds, const int* fixed,
             const char* const* says) {
  int flex_total = width - (n - 1) * ui::GAP, flex_n = 0;
  for (int i = 0; i < n; ++i) fixed[i] ? flex_total -= fixed[i] : ++flex_n;
  const int flex = flex_n ? flex_total / flex_n : 0;
  for (int i = 0; i < n; ++i) {
    const int kw = fixed[i] ? fixed[i] : flex;
    ui::key(x, y, kw, ui::bar_h, labels[i], nullptr, kinds[i], picked < 0 ? 0 : picked, false, says[i]);
    x += kw + ui::GAP;
  }
}

void paint() {
  char round[24];
  std::snprintf(round, sizeof round, "Round %d", order.round);
  ui::bar("Turns", order.n ? round : nullptr);
  const char* fight = "New Fight";
  const int fw = ui::capsule_w(fight);
  ui::capsule(ui::bar_right() - fw, 8, fw, ui::bar_h, fight, T_NEW, 0, false, order.n > 0,
              "New Fight: round 1, everyone in");

  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER;
  const int top = ui::content_top();
  const int line = ui::line_y();
  const int keys_y = line - ui::GUTTER - ui::bar_h;
  const int list_bottom = keys_y - ui::GUTTER;

  // Who has the turn, over the list.
  const char* who = order.current >= 0 ? order.e[order.current].name : order.n ? "Next Turn to start" : "";
  int y = top;
  if (who[0]) {
    char now[48];
    std::snprintf(now, sizeof now, order.current >= 0 ? "Now: %s" : "%s", who);
    ui::text(left, y, width, ui::lh_body, now, DSN_FONT_BODY, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
    ui::describe(left, y, width, ui::lh_body, order.current >= 0 ? "status\nturn" : "status\nwaiting");
    y += ui::lh_body + ui::GAP;
  }
  if (!order.n) {
    ui::paragraph(left, y + ui::lh_body, width,
                  "Add everyone in the fight or the scene. The highest initiative goes first.", DSN_FONT_BODY, 0, 5,
                  DSN_ALIGN_CENTER);
  }
  // The list: one column, or two when a column would not hold everyone.
  const int room = list_bottom - y;
  int rh = row_h();
  int cols = 1;
  if (order.n * (rh + ui::GAP) - ui::GAP > room && width >= 600) cols = 2;
  const int per_col = (order.n + cols - 1) / cols;
  if (per_col && per_col * (rh + ui::GAP) - ui::GAP > room) rh = (room + ui::GAP) / per_col - ui::GAP;
  const int cw = (width - (cols - 1) * ui::GAP) / cols;
  for (int i = 0; i < order.n; ++i)
    row(i, left + (i / per_col) * (cw + ui::GAP), y + (i % per_col) * (rh + ui::GAP), cw, rh);

  // The controls for the one picked, or for the list.
  if (picked >= 0 && picked < order.n) {
    const turns::Entry& e = order.e[picked];
    char s0[48], s1[48], s2[48], s3[48], s4[48], s5[48];
    std::snprintf(s0, sizeof s0, "Lower %s's initiative", e.name);
    std::snprintf(s1, sizeof s1, "Raise %s's initiative", e.name);
    std::snprintf(s2, sizeof s2, "Roll a d20 for %s", e.name);
    std::snprintf(s3, sizeof s3, "Rename %s", e.name);
    std::snprintf(s4, sizeof s4, e.out ? "Bring %s back in" : "Put %s out", e.name);
    std::snprintf(s5, sizeof s5, "Remove %s", e.name);
    const char* labels[] = {"-", "+", "d20", "Name", e.out ? "In" : "Out", "Remove"};
    const int kinds[] = {T_MINUS, T_PLUS, T_ROLL, T_NAME, T_OUT, T_REMOVE};
    const int small = ui::bar_h + 8;
    const int fixed[] = {small, small, small + 8, 0, 0, 0};
    const char* says[] = {s0, s1, s2, s3, s4, s5};
    key_row(left, keys_y, width, 6, labels, kinds, fixed, says);
  } else {
    const char* labels[] = {"Add", clear_armed ? "Sure?" : "Clear"};
    const int kinds[] = {T_ADD, T_CLEAR};
    const int fixed[] = {0, 0};
    const char* says[] = {"Add Someone", clear_armed ? "Clear: sure?" : "Clear the List"};
    if (order.n < turns::kMaxEntries) {
      key_row(left, keys_y, width, order.n ? 2 : 1, labels, kinds, fixed, says);
    } else {
      key_row(left, keys_y, width, 1, labels + 1, kinds + 1, fixed, says + 1);
    }
  }

  // The line: the turn before, and the next one. ("Previous", not "Back":
  // Back is the button that leaves.)
  const int bw = ui::capsule_w("Previous"), nw = width - bw - ui::GAP > 360 ? 360 : width - bw - ui::GAP;
  const int lx = (ui::w - bw - ui::GAP - nw) / 2;
  ui::capsule(lx, line, bw, ui::bar_h, "Previous", T_PREV, 0, false, order.n > 0 && (order.current > 0 || order.round > 1),
              "Back a Turn");
  ui::capsule(lx + bw + ui::GAP, line, nw, ui::bar_h, "Next Turn", T_NEXT, 0, true, order.n > 0);
}

void start(int& kind, int& index) {
  if (picked >= 0)
    kind = T_PLUS, index = picked;
  else if (order.n)
    kind = T_NEXT, index = 0;
  else
    kind = T_ADD, index = 0;
}

const char* confirm(int kind) {
  static const char* const kSay[T_KINDS] = {"Pick", "Lower",     "Raise", "Roll",  "Rename", "Out",
                                            "Remove", "Add",     "New",   "Clear", "Back",   "Next"};
  return kind < T_KINDS ? kSay[kind] : "";
}

void press(const ui::Target& t) {
  if (t.kind != T_CLEAR) clear_armed = false;
  const bool has = picked >= 0 && picked < order.n;
  switch (t.kind) {
    case T_PICK:
      picked = picked == t.index ? -1 : t.index;
      ui::refocus();
      return;
    case T_MINUS:
    case T_PLUS:
      if (has) picked = turns::setInit(order, picked, order.e[picked].init + (t.kind == T_PLUS ? 1 : -1));
      break;
    case T_ROLL:
      if (has) picked = turns::setInit(order, picked, static_cast<int>(dsn_random() % 20) + 1);
      break;
    case T_NAME:
      if (has) ask_name(picked);
      break;
    case T_OUT:
      if (has) turns::toggleOut(order, picked);
      break;
    case T_REMOVE:
      if (has) turns::remove(order, picked);
      picked = -1;
      ui::refocus();
      break;
    case T_ADD:
      ask_name(-1);
      ui::refocus();
      break;
    case T_NEW:
      turns::restart(order);
      picked = -1;
      break;
    case T_CLEAR:
      if (!clear_armed) {
        clear_armed = true;
        return;
      }
      clear_armed = false;
      turns::clear(order);
      picked = -1;
      ui::refocus();
      break;
    case T_PREV:
      turns::previous(order);
      break;
    case T_NEXT:
      turns::next(order);
      break;
  }
  save();
}

}  // namespace

int main() {
  ui::init();
  load();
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
