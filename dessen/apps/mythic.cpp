// Mythic: Mythic Game Master Emulator Second Edition as an oracle for solo
// play. The Fate Chart at its nine odds, scenes that go as expected or do not,
// random events, the 47 Meaning Tables, and the Threads and Characters lists.
// By Tana Pigeon, Word Mill Games, CC BY-NC 4.0, www.wordmillgames.com. This
// app is unofficial, and like the text it carries it may not be sold: see
// ../src/apps_local/tabletop/mythic/LICENSE.md.
//
// CrossDeck keeps this in its Oracle; the two together would not fit Dessen's
// 64 KB, so here it is an app of its own. The rules are CrossDeck's own
// Mythic.cpp, compiled in unchanged. The Meaning Tables' words are read from
// mythic.dat in the app's folder, one at a time.
//
// Touch: tap the odds to ask. Buttons, as in Dice: Prev/Next move between the
// controls, Confirm presses; Back leaves, from any other screen back first.
#include <cstdio>
#include <cstring>

#include "ui.h"
// clang-format off
#include "../../src/apps_local/tabletop/Mythic.h"
// clang-format on

namespace my = mythic;

namespace {

enum Kind : uint8_t {
  T_ASK,
  T_CHAOS,
  T_SCENE,
  T_EVENT,
  T_WORDS,
  T_LISTS,
  T_AGAIN,
  T_LOG,
  T_TABLE,
  T_PAGE,
  T_LINE,
  T_OTHER,
  T_ROLL,
  T_ADD,
  T_WIPE,
  T_RENAME,
  T_COPY,
  T_REMOVE,
  T_CLEAR,
  T_TURN,
  T_KINDS
};
enum class On : uint8_t { Oracle, Words, Lists, Line, Log };

my::State state;
On on = On::Oracle;
int page;       // of the tables or the lists
int pages = 1;  // how many of those there are
int turned;     // the log's page
int leaves;     // how many of those there are
my::List list = my::List::Threads;
int picked = -1;  // a line of the list, from 0
bool sure;        // asked whether to clear the list
my::Added said = my::Added::Yes;

char save_path[200], dat_path[200];
int save_len, dat_len;
bool no_words;  // mythic.dat is missing
char save_buf[my::kSaveBytes];

// ---- files ---------------------------------------------------------------------------

void save() {
  const int n = save_len ? my::serialize(state, save_buf, sizeof save_buf) : -1;
  if (n > 0) dsn_fs_write(save_path, save_len, save_buf, n);
}

void load() {
  const int n = dsn_fs_app_dir(save_path, sizeof save_path - 12);
  if (n <= 0 || n >= static_cast<int>(sizeof save_path) - 12) {
    no_words = true;
    return;
  }
  std::memcpy(dat_path, save_path, n);
  std::memcpy(dat_path + n, "/mythic.dat", 12);
  dat_len = n + 11;
  std::memcpy(save_path + n, "/mythic.txt", 12);
  save_len = n + 11;
  char first;
  no_words = dsn_fs_read_at(dat_path, dat_len, 0, &first, 1) != 1;
  const int got = dsn_fs_read(save_path, save_len, save_buf, sizeof save_buf - 1);
  if (got <= 0) return;
  save_buf[got] = 0;
  my::parse(save_buf, state);
}

int die(void*, int n) { return static_cast<int>(dsn_random() % static_cast<unsigned>(n)); }
constexpr my::Dice dice{nullptr, die};

// ---- the oracle --------------------------------------------------------------------------

int font_h(int font) {
  return font == DSN_FONT_TITLE ? ui::lh_title : font == DSN_FONT_BODY ? ui::lh_body : ui::lh_small;
}

// One line, in the largest of the fonts from `font` down that it fits.
// Returns its height.
int one_line(int x, int y, int bw, const char* s, int font, int flags) {
  if (!s[0]) return 0;
  const int down = font == DSN_FONT_TITLE ? ui::fit_font(s, bw, flags, DSN_FONT_TITLE, DSN_FONT_BODY, DSN_FONT_SMALL)
                                          : ui::fit_font(s, bw, flags, font, DSN_FONT_SMALL);
  ui::text(x, y, bw, font_h(down), s, down, DSN_ALIGN_LEFT, flags);
  return font_h(down);
}

// The newest roll: what it was, what it said large, the event under a rule,
// and the dice.
void card(int x, int y, int cw, int ch) {
  dsn_stroke(x, y, cw, ch, DSN_BLACK, 2, 14, DSN_CORNERS_ALL);
  const int in = x + ui::GUTTER, iw = cw - 2 * ui::GUTTER;
  const my::Reading* r = my::newest(state);
  if (no_words || !r) {
    const char* say = no_words ? "The words of the Meaning Tables are missing. Copy mythic.dat into this app's folder."
                               : "Pick the odds to ask, or test your next scene.";
    const int hh = ui::lines_for(say, DSN_FONT_BODY, 0, iw) * ui::lh_body;
    ui::paragraph(in, y + (ch - hh) / 2, iw, say, DSN_FONT_BODY, 0, 5, DSN_ALIGN_CENTER);
    ui::describe(x, y, cw, ch, no_words ? "status\nmissing mythic.dat" : "reading\nnone");
    return;
  }
  char said_[48], tag[48], t[64], b[160], f[64], w[80], m[96], d[48];
  my::heading(*r, said_, sizeof said_);
  ui::title_case(said_, tag, sizeof tag);
  my::title(*r, t, sizeof t);
  my::body(*r, b, sizeof b);
  my::focus(*r, f, sizeof f);
  my::who(*r, w, sizeof w);
  my::meaning(*r, m, sizeof m);
  my::meta(*r, d, sizeof d);
  const int foot = y + ch - 10 - ui::lh_small;
  ui::text(in, foot, iw, ui::lh_small, d, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0);
  ui::text(in, y + 10, iw, ui::lh_small, tag, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0);
  int cy = y + 12 + ui::lh_small;
  cy += one_line(in, cy, iw, t, DSN_FONT_TITLE, DSN_TEXT_BOLD) + 4;
  if (b[0]) {
    const int font = ui::lines_for(b, DSN_FONT_BODY, 0, iw) * ui::lh_body <= foot - cy ? DSN_FONT_BODY : DSN_FONT_SMALL;
    ui::paragraph(in, cy, iw, b, font, 0, (foot - cy) / font_h(font));
  }
  // The event's lines: all at the body's size when they fit, else smaller.
  const int count = (f[0] ? 1 : 0) + (w[0] ? 1 : 0) + (m[0] ? 1 : 0);
  if (f[0]) {
    dsn_line(in, cy, in + iw - 1, cy, 2, DSN_BLACK);
    cy += 6;
  }
  const int font = count * ui::lh_body <= foot - cy ? DSN_FONT_BODY : DSN_FONT_SMALL;
  cy += one_line(in, cy, iw, f, font, 0);
  cy += one_line(in, cy, iw, w, font, 0);
  one_line(in, cy, iw, m, font, DSN_TEXT_BOLD);
  char report[DSN_DESCRIBE_MAX];
  int n = std::snprintf(report, sizeof report, "reading\n%s", t);
  n = ui::add_prop(report, n, sizeof report, "kind", tag);
  n = ui::add_prop(report, n, sizeof report, "body", b);
  n = ui::add_prop(report, n, sizeof report, "event", f);
  n = ui::add_prop(report, n, sizeof report, "who", w);
  n = ui::add_prop(report, n, sizeof report, "words", m);
  ui::add_prop(report, n, sizeof report, "meta", d);
  ui::describe(x, y, cw, ch, report);
}

void chaos(int x, int y, int cw) {
  const int bw = ui::bar_h + ui::GUTTER;
  char say[24];
  ui::capsule(x, y, bw, ui::bar_h, "-", T_CHAOS, 0, false, state.chaos > 1, "Chaos Down");
  std::snprintf(say, sizeof say, "Chaos %d", state.chaos);
  ui::text(x + bw, y + (ui::bar_h - ui::lh_body) / 2, cw - 2 * bw, ui::lh_body, say, DSN_FONT_BODY, DSN_ALIGN_CENTER,
           DSN_TEXT_BOLD);
  char report[40];
  std::snprintf(report, sizeof report, "counter\nChaos\nvalue=%d", state.chaos);
  ui::describe(x + bw, y, cw - 2 * bw, ui::bar_h, report);
  ui::capsule(x + cw - bw, y, bw, ui::bar_h, "+", T_CHAOS, 1, false, state.chaos < my::kMaxChaos, "Chaos Up");
}

int odd_h() { return ui::lh_small + ui::lh_body + 8; }
int controls_h() { return 3 * odd_h() + 3 * ui::GAP + ui::bar_h; }

void controls(int x, int y, int cw) {
  static constexpr const char* kKey[my::kOdds] = {"Certain",  "Nearly Certain", "Very Likely",    "Likely",    "50/50",
                                                  "Unlikely", "Very Unlikely",  "Nearly Imposs.", "Impossible"};
  const int kh = odd_h();
  int need[3] = {}, kw[3];
  for (int i = 0; i < my::kOdds; ++i) {
    const int n = ui::key_need(kKey[i]);
    if (n > need[i % 3]) need[i % 3] = n;
  }
  ui::share(cw - 2 * ui::GAP, 3, need, kw);
  const int kx[3] = {x, x + kw[0] + ui::GAP, x + kw[0] + kw[1] + 2 * ui::GAP};
  const my::Reading* r = my::newest(state);
  for (int i = 0; i < my::kOdds; ++i) {
    char pct[16], say[48];
    std::snprintf(pct, sizeof pct, "%d%%", my::chanceOf(i, state.chaos));
    std::snprintf(say, sizeof say, "Ask %s %s", my::oddsName(i), pct);
    const bool last = r && r->kind == static_cast<uint8_t>(my::Kind::Ask) && r->what == i;
    ui::key(kx[i % 3], y + i / 3 * (kh + ui::GAP), kw[i % 3], kh, kKey[i], pct, T_ASK, i, last, say);
  }
  y += 3 * (kh + ui::GAP);
  static constexpr const char* kTool[4] = {"Scene", "Event", "Words", "Lists"};
  static constexpr const char* kSay[4] = {"Test the Scene", "Roll an Event", "Open the Words", "Open the Lists"};
  const int tw = (cw - 3 * ui::GAP) / 4;
  for (int i = 0; i < 4; ++i)
    ui::key(x + i * (tw + ui::GAP), y, tw, ui::bar_h, kTool[i], nullptr, T_SCENE + i, 0, false, kSay[i]);
}

void paint_oracle() {
  ui::bar("Mythic");
  const int gw = ui::capsule_w("Log");
  ui::capsule(ui::bar_right() - gw, 8, gw, ui::bar_h, "Log", T_LOG, 0, false, true, "Open the Log");
  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER, top = ui::content_top(), line = ui::line_y();
  const int bottom = line - ui::GUTTER;
  // The card and the chaos over the odds, or beside them on a wide screen.
  if (ui::w > ui::h) {
    const int cw = (width - ui::GUTTER) * 9 / 20, rw = width - cw - ui::GUTTER;
    card(left, top, cw, bottom - top - ui::bar_h - ui::GAP);
    chaos(left, bottom - ui::bar_h, cw);
    controls(left + cw + ui::GUTTER, top + (bottom - top - controls_h()) / 2, rw);
  } else {
    const int cy = bottom - controls_h(), hy = cy - ui::GAP - ui::bar_h;
    card(left, top, width, hy - ui::GAP - top);
    chaos(left, hy, width);
    controls(left, cy, width);
  }
  const int aw = width > 360 ? 360 : width;
  ui::capsule((ui::w - aw) / 2, line, aw, ui::bar_h, "Again", T_AGAIN, 0, true, my::newest(state) != nullptr,
              "Roll Again");
}

// ---- the Meaning Tables ------------------------------------------------------------------

void pager(int x, int y) {
  char label[24];
  std::snprintf(label, sizeof label, "Page %d/%d", page + 1, pages);
  ui::capsule(x, y, ui::capsule_w(label), ui::bar_h, label, T_PAGE, 0, false, true, "Next Page");
}

void paint_words() {
  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER, top = ui::content_top(), line = ui::line_y();
  const int cols = ui::w > ui::h ? 3 : 2, kh = ui::bar_h, kw = (width - (cols - 1) * ui::GAP) / cols;
  const int rows = (line - ui::GUTTER - top + ui::GAP) / (kh + ui::GAP), most = rows * cols;
  pages = (my::kTables + most - 1) / most;
  if (page >= pages) page = 0;
  ui::bar("Words", nullptr, true);
  for (int i = 0; i < most && page * most + i < my::kTables; ++i) {
    char name[32], say[48];
    const int table = page * most + i;
    my::tableKey(table, name, sizeof name);
    std::snprintf(say, sizeof say, "Words from %s", my::tableName(table));
    ui::key(left + i % cols * (kw + ui::GAP), top + i / cols * (kh + ui::GAP), kw, kh, name, nullptr, T_TABLE, table,
            false, say);
  }
  const int pw = width > 360 ? 360 : width;
  char next[24];
  std::snprintf(next, sizeof next, "Page %d/%d", page + 1, pages);
  ui::capsule((ui::w - pw) / 2, line, pw, ui::bar_h, next, T_PAGE, 0, true, pages > 1, "Next Page");
}

// ---- the lists -----------------------------------------------------------------------------

const char* line_at(int i) { return state.list[static_cast<int>(list)][i]; }
my::List other() { return list == my::List::Threads ? my::List::Characters : my::List::Threads; }

void say_added(int y) {
  if (said != my::Added::Full && said != my::Added::Thrice) return;
  const char* why =
      said == my::Added::Full ? "All 25 lines are taken." : "It is on the list three times, the most there can be.";
  ui::text(ui::GUTTER, y, ui::w - 2 * ui::GUTTER, ui::lh_small, why, DSN_FONT_SMALL, DSN_ALIGN_CENTER, 0);
  char report[96];
  std::snprintf(report, sizeof report, "status\n%s", why);
  ui::describe(ui::GUTTER, y, ui::w - 2 * ui::GUTTER, ui::lh_small, report);
}

void paint_lists() {
  char detail[8], tab[24];
  const int used = my::count(state, list);
  std::snprintf(detail, sizeof detail, "%d", used);
  ui::bar(my::listName(list), detail, true);
  std::snprintf(tab, sizeof tab, "%s %d", my::listName(other()), my::count(state, other()));
  const int ow = ui::capsule_w(tab);
  ui::capsule(ui::bar_right() - ow, 8, ow, ui::bar_h, tab, T_OTHER, 0, false);
  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER, top = ui::content_top(), line = ui::line_y();
  const bool note = said == my::Added::Full || said == my::Added::Thrice;
  // Whole sections of five, as many as fit.
  const int rh = ui::bar_h, step = rh + ui::GAP;
  int rows = (line - ui::GAP - top) / step / my::kSection * my::kSection;
  if (rows < my::kSection) rows = my::kSection;
  if (rows > my::kLines) rows = my::kLines;
  pages = (my::kLines + rows - 1) / rows;
  if (page >= pages) page = 0;
  const int nw = ui::text_w("25", DSN_FONT_SMALL, 0) + ui::GAP;
  for (int i = 0; i < rows && page * rows + i < my::kLines; ++i) {
    const int at = page * rows + i, y = top + i * step, x = left + nw, bw = width - nw;
    char no[8], report[96];
    std::snprintf(no, sizeof no, "%d", at + 1);
    ui::text(left, y + (rh - ui::lh_small) / 2, nw, ui::lh_small, no, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0);
    ui::add_target(x, y, bw, rh, T_LINE, at);
    const char* name = line_at(at);
    if (name[0]) {
      dsn_stroke(x, y, bw, rh, DSN_BLACK, 2, 10, DSN_CORNERS_ALL);
      const int font = ui::fit_font(name, bw - 28, DSN_TEXT_BOLD, DSN_FONT_BODY, DSN_FONT_SMALL), lh = font_h(font);
      ui::text(x + 14, y + (rh - lh) / 2, bw - 28, lh, name, font, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
      std::snprintf(report, sizeof report, "button\n%s\nline=%d", name, at + 1);
    } else {
      dsn_line(x, y + rh - 2, x + bw - 1, y + rh - 2, 2, DSN_BLACK);
      std::snprintf(report, sizeof report, "button\nEmpty Line %d", at + 1);
    }
    ui::ring_if_focused(10);
    ui::describe(x, y, bw, rh, report);
  }
  if (note) say_added(line - ui::lh_small - 2);
  int x = left;
  pager(x, line);
  char label[24];
  std::snprintf(label, sizeof label, "Page %d/%d", page + 1, pages);
  x += ui::capsule_w(label) + ui::GAP;
  const int rw = ui::capsule_w("Roll"), cw = ui::capsule_w("Clear");
  ui::capsule(x, line, rw, ui::bar_h, "Roll", T_ROLL, 0, false, used > 0, "Roll on the List");
  x += rw + ui::GAP;
  ui::capsule(x, line, cw, ui::bar_h, sure ? "Sure?" : "Clear", T_WIPE, 0, false, used > 0,
              sure ? "Sure?" : "Clear the List");
  x += cw + ui::GAP;
  const int aw = left + width - x > 360 ? 360 : left + width - x;
  ui::capsule(x, line, aw, ui::bar_h, "Add", T_ADD, 0, true);
}

// One name of the list, on a screen of its own as a person has in Turns.
void paint_line() {
  char detail[16];
  std::snprintf(detail, sizeof detail, "%d", picked + 1);
  ui::bar(list == my::List::Threads ? "Thread" : "Character", detail, true);
  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER, line = ui::line_y();
  int y = ui::content_top();
  y += ui::paragraph(left, y, width, line_at(picked), DSN_FONT_TITLE, DSN_TEXT_BOLD, 2) + ui::GUTTER;
  const int bw = width > 360 ? 360 : width, x = (ui::w - bw) / 2;
  ui::capsule(x, y, bw, ui::bar_h, "Rename", T_RENAME, 0, false);
  y += ui::bar_h + ui::GAP;
  ui::capsule(x, y, bw, ui::bar_h, "Copy", T_COPY, 0, false, true, "Add It Once More");
  y += ui::bar_h + ui::GAP;
  ui::capsule(x, y, bw, ui::bar_h, "Remove", T_REMOVE, 0, false);
  y += ui::bar_h + ui::GAP;
  if (y + 2 * ui::lh_small <= line - ui::GAP)
    ui::paragraph(left, y, width, "A name on more lines comes up more often. Three at most.", DSN_FONT_SMALL, 0, 2,
                  DSN_ALIGN_CENTER);
  say_added(line - ui::lh_small - 2);
  ui::capsule(x, line, bw, ui::bar_h, "Done", ui::BACK, 1, true);
}

// The keyboard: a new name for the list, or for the line picked.
void ask_name(bool fresh) {
  char name[my::kNameBytes * 3];
  const char* prompt = !fresh ? "New Name" : list == my::List::Threads ? "New Thread" : "New Character";
  const int n = dsn_text_input(prompt, static_cast<int>(std::strlen(prompt)), name, sizeof name - 1);
  if (n < 0) return;  // cancelled
  name[n] = 0;
  if (fresh)
    said = my::add(state, list, name);
  else
    my::rename(state, list, picked, name);
  save();
}

// ---- the log -------------------------------------------------------------------------------

// One entry: what it was and said, then the rest. Returns its height.
int entry(const my::Reading& r, bool draw, int x, int y, int width) {
  static char head[128], under[320];
  char tag[48], t[64], kind[48], m[48];
  my::heading(r, tag, sizeof tag);
  ui::title_case(tag, kind, sizeof kind);
  my::title(r, t, sizeof t);
  my::detail(r, under, sizeof under);
  my::meta(r, m, sizeof m);
  std::snprintf(head, sizeof head, "%s  %s", kind, t);
  int hh = ui::lh_body;
  if (draw) one_line(x, y, width, head, DSN_FONT_BODY, DSN_TEXT_BOLD);
  const char* const both[] = {under, m};
  for (const char* s : both) {
    if (!s[0]) continue;
    if (draw) ui::paragraph(x, y + hh, width, s, DSN_FONT_SMALL, 0, 6);
    hh += ui::lines_for(s, DSN_FONT_SMALL, 0, width) * ui::lh_small;
  }
  if (draw) {
    char report[DSN_DESCRIBE_MAX];
    const int n = std::snprintf(report, sizeof report, "entry\n%s", head);
    ui::add_prop(report, n, sizeof report, "says", under);
    ui::describe(x, y, width, hh, report);
  }
  return hh + ui::GUTTER;
}

void paint_log() {
  static const char* const kCredit[] = {"Mythic Game Master Emulator Second Edition",
                                        "by Tana Pigeon, Word Mill Games, CC BY-NC 4.0",
                                        "www.wordmillgames.com. This app is unofficial."};
  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER, line = ui::line_y(), top = ui::content_top();
  // Three lines, or run on where one would not fit.
  static char credit[180];
  std::snprintf(credit, sizeof credit, "%s\n%s\n%s", kCredit[0], kCredit[1], kCredit[2]);
  if (ui::lines_for(credit, DSN_FONT_SMALL, 0, width) > 3)
    std::snprintf(credit, sizeof credit, "%s %s. %s", kCredit[0], kCredit[1], kCredit[2]);
  const int credit_lines = ui::lines_for(credit, DSN_FONT_SMALL, 0, width);
  const int foot = line - ui::GAP - credit_lines * ui::lh_small, room = foot - ui::GAP - top;
  static uint8_t starts[my::kLog + 1];
  int n = 0;
  for (int i = 0, used = room; i < state.len; ++i) {
    const int eh = entry(state.log[state.len - 1 - i], false, 0, 0, width);
    if (used + eh > room && (used > 0 || n == 0)) starts[n++] = static_cast<uint8_t>(i), used = 0;
    used += eh;
  }
  starts[n] = state.len;
  leaves = n;
  const int shown = n ? turned % n : 0;
  char detail[24];
  if (n > 1)
    std::snprintf(detail, sizeof detail, "%d/%d", shown + 1, n);
  else
    std::snprintf(detail, sizeof detail, "%d", state.len);
  ui::bar("Log", detail, true);
  const int cw = ui::capsule_w("Clear");
  ui::capsule(ui::bar_right() - cw, 8, cw, ui::bar_h, "Clear", T_CLEAR, 0, false, state.len > 0, "Clear the Log");
  if (!state.len)
    ui::text(left, top + room / 2 - ui::lh_body, width, ui::lh_body, "Nothing asked yet.", DSN_FONT_BODY,
             DSN_ALIGN_CENTER, 0);
  int y = top;
  for (int i = n ? starts[shown] : 0; i < (n ? starts[shown + 1] : 0); ++i) {
    y += entry(state.log[state.len - 1 - i], true, left, y, width);
    dsn_line(left, y - ui::GUTTER / 2, left + width - 1, y - ui::GUTTER / 2, 1, DSN_LIGHT_GRAY);
  }
  ui::paragraph(left, foot, width, credit, DSN_FONT_SMALL, 0, credit_lines, DSN_ALIGN_CENTER);
  const int pw = width > 360 ? 360 : width;
  ui::capsule((ui::w - pw) / 2, line, pw, ui::bar_h,
              n < 2           ? "Done"
              : shown + 1 < n ? "Next Page"
                              : "First Page",
              T_TURN, 0, true);
}

// ---- events ----------------------------------------------------------------------------------

void paint() {
  switch (on) {
    case On::Words:
      return paint_words();
    case On::Lists:
      return paint_lists();
    case On::Line:
      return paint_line();
    case On::Log:
      return paint_log();
    default:
      return paint_oracle();
  }
}

void start(int& kind, int& index) {
  index = 0;
  switch (on) {
    case On::Words:
      kind = T_PAGE;
      break;
    case On::Lists:
      kind = T_ADD;
      break;
    case On::Line:
      kind = T_RENAME;
      break;
    case On::Log:
      kind = T_TURN;
      break;
    default:
      kind = T_ASK, index = my::kEvenOdds;
  }
}

const char* confirm(int kind) {
  static const char* const kSay[T_KINDS] = {"Ask",   "Change", "Test", "Roll",   "Open",   "Open", "Again",
                                            "Log",   "Roll",   "Page", "Open",   "Switch", "Roll", "Add",
                                            "Clear", "Rename", "Copy", "Remove", "Clear",  "Turn"};
  if (kind == T_TURN && leaves < 2) return "Done";
  return kind < T_KINDS ? kSay[kind] : "Back";
}

void go(On next) {
  on = next;
  ui::refocus();
}

void back() {
  said = my::Added::Yes;
  sure = false;
  go(on == On::Line ? On::Lists : On::Oracle);
}

void press(const ui::Target& t) {
  const bool was_sure = sure;
  sure = false;
  said = my::Added::Yes;
  // Without its words every roll would come out blank.
  const bool rolls =
      t.kind == T_ASK || t.kind == T_SCENE || t.kind == T_EVENT || t.kind == T_TABLE || t.kind == T_AGAIN;
  if (no_words && rolls) return;
  switch (t.kind) {
    case T_ASK:
      my::ask(state, dice, t.index);
      break;
    case T_CHAOS:
      my::stepChaos(state, t.index == 1);
      break;
    case T_SCENE:
      my::scene(state, dice);
      break;
    case T_EVENT:
      my::event(state, dice);
      break;
    case T_TABLE:
      my::words(state, dice, t.index);
      go(On::Oracle);
      break;
    case T_AGAIN:
      my::again(state, dice);
      break;
    case T_ROLL:
      if (my::pickLine(state, dice, list)) go(On::Oracle);
      break;
    case T_WORDS:
      page = 0;
      return go(On::Words);
    case T_LISTS:
      page = 0;
      return go(On::Lists);
    case T_LOG:
      turned = 0;
      return go(On::Log);
    case T_PAGE:
      page = (page + 1) % pages;
      return;
    case T_OTHER:
      list = other();
      page = 0;
      return;
    case T_LINE:
      if (!line_at(t.index)[0]) return ask_name(true);
      picked = t.index;
      return go(On::Line);
    case T_ADD: {
      ask_name(true);
      return;
    }
    case T_WIPE:
      if (!was_sure) {
        sure = true;
        return;
      }
      my::clearList(state, list);
      page = 0;
      break;
    case T_RENAME:
      return ask_name(false);
    case T_COPY: {
      char name[my::kNameBytes];
      std::memcpy(name, line_at(picked), sizeof name);
      said = my::add(state, list, name);
      if (said == my::Added::Yes) go(On::Lists);
      break;
    }
    case T_REMOVE:
      my::remove(state, list, picked);
      go(On::Lists);
      break;
    case T_CLEAR:
      state.len = 0;
      turned = 0;
      break;
    case T_TURN:
      // The one key at the bottom: the next page, or Done when there is one.
      if (leaves > 1)
        ++turned;
      else
        go(On::Oracle);
      return;
    default:  // the bar's back arrow, and Done
      return back();
  }
  save();
}

}  // namespace

// The word a d100 lands on, from mythic.dat: a table of 16-bit offsets, a
// hundred to a list, then the words (tools_local/gen_mythic.py --words).
namespace mythic::text {
const char* word(int column, int roll) {
  constexpr uint32_t kWordsAt = 49 * 100 * 2;
  static char ring[4][24];
  static int next;
  char* out = ring[next];
  next = (next + 1) % 4;
  out[0] = 0;
  uint8_t at[2];
  if (dsn_fs_read_at(dat_path, dat_len, (static_cast<uint32_t>(column) * 100 + roll - 1) * 2, at, 2) != 2) return out;
  const int got = dsn_fs_read_at(dat_path, dat_len, kWordsAt + at[0] + at[1] * 256u, out, sizeof ring[0] - 1);
  out[got > 0 ? got : 0] = 0;
  return out;
}
}  // namespace mythic::text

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
        if (on == On::Oracle) return 0;
        back();
      } else {
        press(t);
      }
    }
    screen.back = on == On::Oracle ? "Exit" : "Back";
    ui::frame(screen);
  }
}
