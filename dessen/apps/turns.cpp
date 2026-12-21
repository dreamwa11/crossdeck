// Turns: an initiative order, CrossDeck's storytelling tool. Everyone in the
// fight or the scene has an initiative; a card says whose turn it is and who
// comes next, over the list, highest first. Next Turn passes the turn on and
// counts the rounds. The rules are CrossDeck's own TurnsCore.cpp, compiled in
// unchanged.
//
// Tapping someone opens a screen of their own, to change their initiative,
// name or state. Buttons, as in Dice: Prev/Next move between the controls,
// Confirm presses, Back leaves (from a person, back to the list). Saved in the
// app's own folder.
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
  T_DONE,
  T_ADD,
  T_NEW,
  T_CLEAR,
  T_PREV,
  T_NEXT,
  T_KINDS
};

turns::Turns order;
int picked = -1;  // the one whose screen is open, or -1
bool just_added;  // they are new, so Add is the likely next press
int armed = -1;   // T_NEW or T_CLEAR, pressed once: both ask twice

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
  if (turns::add(order, name, 10, &at)) picked = at, just_added = true;
}

// ---- the screen ----------------------------------------------------------------------

// Whether the screen has the shape for two columns.
bool wide() { return ui::w > ui::h; }

void row(int i, int x, int y, int rw, int rh) {
  const turns::Entry& e = order.e[i];
  const bool now = i == order.current;
  const int font = rh >= ui::lh_body + 2 ? DSN_FONT_BODY : DSN_FONT_SMALL;
  const int lh = font == DSN_FONT_BODY ? ui::lh_body : ui::lh_small;
  char init[8];
  std::snprintf(init, sizeof init, "%d", e.init);
  // Whose turn it is: solid, and tagged.
  dsn_fill_round(x, y, rw, rh, now ? DSN_BLACK : DSN_WHITE, 10, DSN_CORNERS_ALL);
  dsn_stroke(x, y, rw, rh, DSN_BLACK, 2, 10, DSN_CORNERS_ALL);
  const int inv = now ? DSN_TEXT_INVERTED : 0;
  const int iw = ui::text_w("-99", font, DSN_TEXT_BOLD) + ui::GUTTER;
  ui::text(x, y + (rh - lh) / 2, iw, lh, init, font, DSN_ALIGN_CENTER, DSN_TEXT_BOLD | inv);
  dsn_fill(x + iw, y + 6, 2, rh - 12, now ? DSN_WHITE : DSN_BLACK);
  const int nx = x + iw + 12;
  int nw = x + rw - 12 - nx;
  const char* tag = e.out ? "OUT" : now ? "NOW" : nullptr;
  if (tag) {
    const int tw = ui::text_w(tag, DSN_FONT_SMALL, DSN_TEXT_BOLD) + 12;
    const int th = ui::lh_small + 2, tx = x + rw - 10 - tw, ty = y + (rh - th) / 2;
    if (now) dsn_fill_round(tx, ty, tw, th, DSN_WHITE, 5, DSN_CORNERS_ALL);
    ui::text(tx, ty + 1, tw, ui::lh_small, tag, DSN_FONT_SMALL, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
    nw -= tw + ui::GAP;
  }
  const int style = e.out ? 0 : DSN_TEXT_BOLD;
  const int nf = ui::fit_font(e.name, nw, style, font, DSN_FONT_SMALL), nh = nf == font ? lh : ui::lh_small;
  ui::text(nx, y + (rh - nh) / 2, nw, nh, e.name, nf, DSN_ALIGN_LEFT, style | inv);
  if (e.out) {
    const int tw = ui::text_w(e.name, nf, 0);
    dsn_fill(nx, y + rh / 2, tw < nw ? tw : nw, 2, now ? DSN_WHITE : DSN_BLACK);
  }
  ui::add_target(x, y, rw, rh, T_PICK, i);
  ui::ring_if_focused(10);
  char report[96];
  int n = std::snprintf(report, sizeof report, "button\n%s", e.name);
  n = ui::add_prop(report, n, sizeof report, "initiative", init);
  if (now) n = ui::add_prop(report, n, sizeof report, "turn", "yes");
  if (e.out) ui::add_prop(report, n, sizeof report, "out", "yes");
  ui::describe(x, y, rw, rh, report);
}

// Nobody yet: what to do, in three steps.
void paint_empty() {
  ui::bar("Turns");
  static const char* const kSteps[] = {"Add everyone in the fight.",
                                       "Give each an initiative, or roll a d20. The highest goes first.",
                                       "Press Start. Next Turn moves to the next one."};
  const int disc = ui::lh_body + 14, left = ui::GUTTER, tx = left + disc + ui::GUTTER;
  const int width = ui::w - ui::GUTTER - tx, line = ui::line_y();
  int y = ui::content_top();
  const int step = (line - ui::GUTTER - y) / 3 < disc * 2 ? (line - ui::GUTTER - y) / 3 : disc * 2 + 8;
  for (int i = 0; i < 3; ++i) {
    char n[4];
    std::snprintf(n, sizeof n, "%d", i + 1);
    const int lines = ui::lines_for(kSteps[i], DSN_FONT_BODY, 0, width), text_h = lines * ui::lh_body;
    const int h = text_h > disc ? text_h : disc;
    dsn_fill_round(left, y + (h - disc) / 2, disc, disc, DSN_BLACK, disc / 2, DSN_CORNERS_ALL);
    ui::text(left, y + (h - ui::lh_body) / 2, disc, ui::lh_body, n, DSN_FONT_BODY, DSN_ALIGN_CENTER,
             DSN_TEXT_BOLD | DSN_TEXT_INVERTED);
    ui::paragraph(tx, y + (h - text_h) / 2, width, kSteps[i], DSN_FONT_BODY, 0, 4);
    y += h + ui::GAP > step ? h + ui::GAP : step;
  }
  const int bw = ui::w - 2 * ui::GUTTER > 400 ? 400 : ui::w - 2 * ui::GUTTER;
  ui::capsule((ui::w - bw) / 2, line, bw, ui::bar_h, "+ Add Someone", T_ADD, 0, true);
}

// Whose turn it is and who comes after, or who will start. Returns its height.
int card(int x, int y, int cw) {
  const bool started = order.current >= 0;
  bool new_round = false;
  const int up = turns::upNext(order, &new_round);
  char big[40], then[64];
  if (started)
    std::snprintf(big, sizeof big, "%s", order.e[order.current].name);
  else
    std::snprintf(big, sizeof big, order.n == 1 ? "1 person" : "%d people", order.n);
  if (up < 0)
    std::snprintf(then, sizeof then, "Everyone is out");
  else if (!started)
    std::snprintf(then, sizeof then, "%s goes first", order.e[up].name);
  else if (new_round)
    std::snprintf(then, sizeof then, "Then %s, round %d", order.e[up].name, order.round + 1);
  else
    std::snprintf(then, sizeof then, "Then %s", order.e[up].name);
  const int in = 12, h = 2 * in + ui::lh_small + ui::lh_title + ui::lh_body + 4, tw = cw - 2 * in - 8;
  dsn_stroke(x, y, cw, h, DSN_BLACK, 2, 14, DSN_CORNERS_ALL);
  const char* label = started ? "NOW" : "READY";
  int ty = y + in;
  ui::text(x + in + 4, ty, tw, ui::lh_small, label, DSN_FONT_SMALL, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  ty += ui::lh_small + 2;
  const int font = ui::fit_font(big, tw, DSN_TEXT_BOLD, DSN_FONT_TITLE, DSN_FONT_BODY);
  const int lh = font == DSN_FONT_TITLE ? ui::lh_title : ui::lh_body;
  ui::text(x + in + 4, ty + (ui::lh_title - lh) / 2, tw, lh, big, font, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  ty += ui::lh_title + 2;
  ui::text(x + in + 4, ty, tw, ui::lh_body, then, ui::fit_font(then, tw, 0, DSN_FONT_BODY, DSN_FONT_SMALL),
           DSN_ALIGN_LEFT, 0);
  char report[96];
  int n = std::snprintf(report, sizeof report, "status\nturn");
  n = ui::add_prop(report, n, sizeof report, started ? "now" : "ready", big);
  if (up >= 0) ui::add_prop(report, n, sizeof report, "next", order.e[up].name);
  ui::describe(x, y, cw, h, report);
  return h;
}

// The list's own keys, each as wide as its words ask. In a narrow column they
// stack instead.
void list_keys(int x, int y, int width, bool stack) {
  const char* labels[3];
  const char* says[3];
  int kinds[3], n = 0;
  if (order.n < turns::kMaxEntries) labels[n] = "+ Add", says[n] = "Add Someone", kinds[n++] = T_ADD;
  if (order.current >= 0)
    labels[n] = "Restart", says[n] = armed == T_NEW ? "Restart: sure?" : "Restart: round 1, everyone in",
    kinds[n++] = T_NEW;
  labels[n] = "Remove All", says[n] = armed == T_CLEAR ? "Remove All: sure?" : "Remove All", kinds[n++] = T_CLEAR;
  int pad = width - (n - 1) * ui::GAP;
  for (int i = 0; i < n; ++i) pad -= ui::text_w(labels[i], DSN_FONT_BODY, DSN_TEXT_BOLD);
  const int end = x + width;
  for (int i = 0; i < n; ++i) {
    const bool sure = armed == kinds[i];
    const int kw = stack ? width : i == n - 1 ? end - x : ui::text_w(labels[i], DSN_FONT_BODY, DSN_TEXT_BOLD) + pad / n;
    ui::key(x, y, kw, ui::bar_h, sure ? "Sure?" : labels[i], nullptr, kinds[i], 0, sure, says[i]);
    if (stack)
      y += ui::bar_h + ui::GAP;
    else
      x += kw + ui::GAP;
  }
}

void paint_list() {
  const bool started = order.current >= 0;
  char round[24];
  std::snprintf(round, sizeof round, "Round %d", order.round);
  ui::bar("Turns");
  if (started) {
    const int rw = ui::text_w(round, DSN_FONT_BODY, DSN_TEXT_BOLD);
    ui::text(ui::bar_right() - rw, 8 + (ui::bar_h - ui::lh_body) / 2, rw, ui::lh_body, round, DSN_FONT_BODY,
             DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
    ui::describe(ui::bar_right() - rw, 8, rw, ui::bar_h, "status\nround");
  }

  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER;
  const int top = ui::content_top(), line = ui::line_y();
  // Upright: the card, the list, its keys. Wide: the card and the keys in a
  // column of their own, beside the list.
  int lx = left, lw = width, y = top, bottom = line - ui::GUTTER;
  int keys_x = left, keys_y = bottom - ui::bar_h, keys_w = width;
  bool stack = false;
  if (wide()) {
    const int cw = width * 2 / 5;
    const int used = card(left, top, cw);
    keys_w = cw;
    lx = left + cw + ui::GUTTER, lw = width - cw - ui::GUTTER;
    // One row of keys when they fit beside each other in their own size.
    const int need = ui::text_w("+ AddRestartRemove All", DSN_FONT_BODY, DSN_TEXT_BOLD) + 3 * 16 + 2 * ui::GAP;
    const int nkeys = (order.n < turns::kMaxEntries) + started + 1;
    stack = need > cw && bottom - (top + used + ui::GAP) >= nkeys * (ui::bar_h + ui::GAP) - ui::GAP;
    keys_y = stack ? bottom - nkeys * (ui::bar_h + ui::GAP) + ui::GAP : bottom - ui::bar_h;
  } else {
    y += card(left, top, width) + ui::GAP + 4;
    bottom = keys_y - ui::GUTTER;
  }

  // What the numbers are, and that a name is a button.
  ui::text(lx, y, lw, ui::lh_small, "INITIATIVE", DSN_FONT_SMALL, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  ui::text(lx, y, lw, ui::lh_small, ui::has_touch ? "TAP A NAME TO CHANGE IT" : "PICK A NAME TO CHANGE IT",
           DSN_FONT_SMALL, DSN_ALIGN_RIGHT, 0);
  y += ui::lh_small + 6;

  // One column, or two when one would make the rows too thin to read or tap.
  const int room = bottom - y, best = ui::bar_h + 8, least = ui::lh_body + 2;
  int cols = 1, per_col = order.n, gap = ui::GAP;
  if ((room + 4) / order.n - 4 < least && lw >= 400) cols = 2, per_col = (order.n + 1) / 2;
  int rh = (room + gap) / per_col - gap;
  if (rh < least + 4) gap = 4, rh = (room + gap) / per_col - gap;
  if (rh > best) rh = best;
  const int cw = (lw - (cols - 1) * ui::GAP) / cols;
  for (int i = 0; i < order.n; ++i) row(i, lx + (i / per_col) * (cw + ui::GAP), y + (i % per_col) * (rh + gap), cw, rh);

  list_keys(keys_x, keys_y, keys_w, stack);

  // The line: Start, or the turn before and the next one. ("Previous", not
  // "Back": Back is the button that leaves.)
  if (!started) {
    const int bw = width > 400 ? 400 : width;
    ui::capsule((ui::w - bw) / 2, line, bw, ui::bar_h, "Start", T_NEXT, 0, true, turns::upNext(order) >= 0);
    return;
  }
  const int bw = ui::capsule_w("Previous"), nw = width - bw - ui::GAP > 360 ? 360 : width - bw - ui::GAP;
  const int bx = (ui::w - bw - ui::GAP - nw) / 2;
  ui::capsule(bx, line, bw, ui::bar_h, "Previous", T_PREV, 0, false, true, "Back a Turn");
  ui::capsule(bx + bw + ui::GAP, line, nw, ui::bar_h, "Next Turn", T_NEXT, 0, true);
}

// One person: their initiative, large, and everything that can change.
void paint_person() {
  const turns::Entry& e = order.e[picked];
  ui::bar(e.name, nullptr, true);
  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER, line = ui::line_y();
  const int cw = wide() ? (width - 2 * ui::GUTTER) / 2 : width;
  int y = ui::content_top();
  char init[8];
  std::snprintf(init, sizeof init, "%d", e.init);
  ui::section(left, y, cw, "INITIATIVE");
  y += ui::lh_small + 6;
  const int step = ui::bar_h * 2;
  ui::key(left, y, step, step, "-", nullptr, T_MINUS, 0, false, "Lower Initiative");
  ui::text(left + step, y + (step - ui::lh_title) / 2, cw - 2 * step, ui::lh_title, init, DSN_FONT_TITLE,
           DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
  char report[48];
  const int n = std::snprintf(report, sizeof report, "status\ninitiative");
  ui::add_prop(report, n, sizeof report, "value", init);
  ui::describe(left + step, y, cw - 2 * step, step, report);
  ui::key(left + cw - step, y, step, step, "+", nullptr, T_PLUS, 0, false, "Raise Initiative");
  y += step + ui::GAP;
  ui::key(left, y, cw, ui::bar_h, "Roll a d20", nullptr, T_ROLL, 0, false, "Roll a d20");
  y += ui::bar_h + 2 * ui::GUTTER;
  int x = left;
  if (wide()) x = left + cw + 2 * ui::GUTTER, y = ui::content_top() + ui::lh_small + 6;
  ui::key(x, y, cw, ui::bar_h, "Rename", nullptr, T_NAME, 0, false, "Rename");
  y += ui::bar_h + ui::GAP;
  const char* out = e.out ? "Back in the Fight" : "Out of the Fight";
  ui::key(x, y, cw, ui::bar_h, out, nullptr, T_OUT, 0, false, out);
  y += ui::bar_h + 4;
  if (!e.out)
    ui::text(x, y, cw, ui::lh_small, "Skipped until you bring them back in.", DSN_FONT_SMALL, DSN_ALIGN_CENTER, 0);
  y += ui::lh_small + ui::GAP;
  ui::key(x, y, cw, ui::bar_h, "Remove from the List", nullptr, T_REMOVE, 0, false, "Remove from the List");
  const int bw = width > 400 ? 400 : width;
  ui::capsule((ui::w - bw) / 2, line, bw, ui::bar_h, "Done", T_DONE, 0, true);
}

void paint() {
  if (picked >= order.n) picked = -1;
  if (picked >= 0)
    paint_person();
  else if (order.n)
    paint_list();
  else
    paint_empty();
}

void start(int& kind, int& index) {
  index = 0;
  if (picked >= 0)
    kind = T_PLUS;
  else if (order.n && !(just_added && order.n < turns::kMaxEntries))
    kind = T_NEXT;
  else
    kind = T_ADD;
}

const char* confirm(int kind) {
  static const char* const kSay[T_KINDS] = {"Change", "Lower", "Raise",   "Roll",   "Rename", "Change", "Remove",
                                            "Done",   "Add",   "Restart", "Remove", "Back",   "Next"};
  if (kind == T_NEXT && order.current < 0) return "Start";
  return kind < T_KINDS ? kSay[kind] : "Back";
}

// A person's screen closed: the list, its focus where the next press is likely.
void close_person() {
  picked = -1;
  ui::refocus();
}

void press(const ui::Target& t) {
  if (t.kind != armed) armed = -1;
  const bool has = picked >= 0 && picked < order.n;
  switch (t.kind) {
    case T_PICK:
      picked = t.index;
      just_added = false;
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
      close_person();
      break;
    case T_DONE:
    case ui::BACK:
      close_person();
      return;
    case T_ADD:
      ask_name(-1);
      ui::refocus();
      break;
    case T_NEW:
    case T_CLEAR:
      if (armed != t.kind) {
        armed = t.kind;
        return;
      }
      armed = -1;
      just_added = false;
      if (t.kind == T_NEW)
        turns::restart(order);
      else
        turns::clear(order);
      ui::refocus();
      break;
    case T_PREV:
      turns::previous(order);
      if (order.current < 0) ui::refocus();
      break;
    case T_NEXT:
      just_added = false;
      turns::next(order);
      break;
  }
  save();
}

}  // namespace

int main() {
  ui::init();
  load();
  ui::Screen screen = {paint, start, confirm, "Exit"};
  ui::frame(screen);
  for (;;) {
    ui::Input in;
    ui::Target t;
    const ui::Got got = ui::next_input(in, t);
    if (got == ui::Got::Nothing) continue;
    if (got == ui::Got::Input) {
      if (in == ui::Input::Back) {
        if (picked < 0) return 0;  // as in Dice: Back leaves
        close_person();
      } else {
        press(t);
      }
    }
    screen.back = picked >= 0 ? "Back" : "Exit";
    ui::frame(screen);
  }
}
