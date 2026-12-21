// My Tables: roll on your own tables, from plain .txt files. "## Weather"
// starts a table, "01-05 A broken fence" is a result on a range of numbers, a
// line without a number is as likely as the next, and "# a note" is never
// shown. CrossDeck keeps this in its Oracle; beside the Oracle's own tables it
// would not fit Dessen's 64 KB, so here it is an app of its own. The rules are
// CrossDeck's own MyTables.cpp, compiled in unchanged.
//
// The files are the .txt files in /tables on the card, the folder CrossDeck
// reads; where there is no such folder, the app's own. Either way, an empty
// one gets an example that explains the format.
//
// Touch: tap a table to roll on it. Buttons, as in Dice: Prev/Next move
// between the controls, Confirm presses; Back leaves, from the log or the
// list of mistakes back to the tables first.
#include <cstdio>
#include <cstring>

#include "folder.h"
#include "ui.h"
// clang-format off
#include "../../src/apps_local/tabletop/MyTables.h"
// clang-format on

namespace mt = mytables;

namespace {

static_assert(folder::MAX_FILES == mt::kMaxFiles && folder::NAME_BYTES == mt::kFileNameBytes);

enum Kind : uint8_t { T_TABLE, T_CHECK, T_PAGE, T_AGAIN, T_LOG, T_CLEAR, T_TURN, T_KINDS };
enum class On : uint8_t { Tables, Log, Check };

mt::Library lib;
mt::Log rolls;
mt::Reader reader;
On on = On::Tables;
int page = -1;    // of the tables; -1 for the one with the table rolled last
int turned;       // the log's or the mistakes' page
int leaves;       // how many of those there are
int latest = -1;  // the table rolled last, or -1
bool failed;      // a table's file could not be read

// ---- files -------------------------------------------------------------------------

struct Path {
  char path[256];
  int len;
};

int read_piece(void* ctx, uint32_t at, char* out, int size) {
  const Path* p = static_cast<const Path*>(ctx);
  return dsn_fs_read_at(p->path, p->len, at, out, size);
}

void read_tables() {
  folder::scan("/tables", mt::kExampleName, mt::kExampleFile);
  mt::clear(lib);
  Path p;
  for (int i = 0; i < folder::nfiles; ++i) {
    p.len = folder::path_of(folder::files[i], p.path, sizeof p.path);
    reader.scan({&p, read_piece}, folder::files[i], lib);
  }
}

char save_path[200];
int save_len;
char save_buf[mt::kLogBytes];

// The log, and before it which table was last: "file<tab>table".
void save() {
  if (!save_len) return;
  int n = 0;
  if (latest >= 0)
    n = std::snprintf(save_buf, sizeof save_buf, "%s\t%s\n", lib.file[lib.table[latest].file], lib.table[latest].name);
  else
    n = std::snprintf(save_buf, sizeof save_buf, "\t\n");
  const int more = mt::serialize(rolls, save_buf + n, static_cast<int>(sizeof save_buf) - n);
  if (more > 0) dsn_fs_write(save_path, save_len, save_buf, n + more);
}

void load() {
  if (!save_len) return;
  const int got = dsn_fs_read(save_path, save_len, save_buf, sizeof save_buf - 1);
  if (got <= 0) return;
  save_buf[got] = 0;
  char* nl = std::strchr(save_buf, '\n');
  char* tab = std::strchr(save_buf, '\t');
  if (!nl || !tab || tab > nl) return;
  *tab = *nl = 0;
  latest = mt::find(lib, save_buf, tab + 1);
  mt::parse(nl + 1, rolls);
}

int die(void*, int n) { return static_cast<int>(dsn_random() % static_cast<unsigned>(n)); }

void roll_on(int i) {
  if (i < 0 || i >= lib.tables) return;
  const mt::TableInfo& t = lib.table[i];
  Path p;
  p.len = folder::path_of(lib.file[t.file], p.path, sizeof p.path);
  static mt::Roll r;
  failed = !reader.look({&p, read_piece}, t, mt::rollNumber(t, die, nullptr), r);
  if (failed) return;
  mt::add(rolls, r);
  latest = i;
  save();
}

// ---- the last roll -------------------------------------------------------------------

int font_h(int font) {
  return font == DSN_FONT_TITLE ? ui::lh_title : font == DSN_FONT_BODY ? ui::lh_body : ui::lh_small;
}

int text_h(const char* s, int font, int style, int width) {
  return s[0] ? ui::lines_for(s, font, style, width) * font_h(font) : 0;
}

// Its table, the first sentence as large as leaves room for the rest, the
// rest, and the dice.
void card(int x, int y, int cw, int ch) {
  dsn_stroke(x, y, cw, ch, DSN_BLACK, 2, 14, DSN_CORNERS_ALL);
  const int in = x + ui::GUTTER, iw = cw - 2 * ui::GUTTER;
  if (failed || !rolls.len) {
    const char* say = failed            ? "This table's file could not be read. Is the card still in?"
                      : lib.tables      ? "Pick a table to roll on it."
                      : folder::on_card ? "Put .txt files in /tables on the card."
                                        : "Put .txt files in this app's folder.";
    const int hh = text_h(say, DSN_FONT_BODY, 0, iw);
    ui::paragraph(in, y + (ch - hh) / 2, iw, say, DSN_FONT_BODY, 0, 4, DSN_ALIGN_CENTER);
    ui::describe(x, y, cw, ch, failed ? "status\nunreadable" : "roll\nnone");
    return;
  }
  const mt::Roll& last = rolls.roll[rolls.len - 1];
  static char t[mt::kTextBytes], b[mt::kTextBytes];
  char m[48];
  mt::title(last, t, sizeof t);
  mt::body(last, b, sizeof b);
  mt::meta(last, m, sizeof m);
  ui::text(in, y + 10, iw, ui::lh_small, last.table, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0);
  ui::text(in, y + ch - 10 - ui::lh_small, iw, ui::lh_small, m, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0);
  const int top = y + 12 + ui::lh_small, room = y + ch - 12 - ui::lh_small - top;
  static constexpr int kTry[][2] = {{DSN_FONT_TITLE, DSN_FONT_BODY},
                                    {DSN_FONT_TITLE, DSN_FONT_SMALL},
                                    {DSN_FONT_BODY, DSN_FONT_BODY},
                                    {DSN_FONT_BODY, DSN_FONT_SMALL},
                                    {DSN_FONT_SMALL, DSN_FONT_SMALL}};
  int tf = DSN_FONT_SMALL, bf = DSN_FONT_SMALL;
  for (const auto& pair : kTry)
    if (text_h(t, pair[0], DSN_TEXT_BOLD, iw) + text_h(b, pair[1], 0, iw) <= room) {
      tf = pair[0], bf = pair[1];
      break;
    }
  int cy = top + ui::paragraph(in, top, iw, t, tf, DSN_TEXT_BOLD, room / font_h(tf));
  if (b[0]) ui::paragraph(in, cy, iw, b, bf, 0, (top + room - cy) / font_h(bf));
  char report[DSN_DESCRIBE_MAX];
  int n = std::snprintf(report, sizeof report, "roll\n%s", last.table);
  n = ui::add_prop(report, n, sizeof report, "title", t);
  n = ui::add_prop(report, n, sizeof report, "body", b);
  ui::add_prop(report, n, sizeof report, "meta", m);
  ui::describe(x, y, cw, ch, report);
}

// ---- the tables ----------------------------------------------------------------------

int row_h() { return ui::bar_h; }

void row(int x, int y, int rw, const char* left, const char* right, int kind, int index, bool black) {
  const int rh = row_h(), inv = black ? DSN_TEXT_INVERTED : 0;
  ui::add_target(x, y, rw, rh, kind, index);
  dsn_fill_round(x, y, rw, rh, black ? DSN_BLACK : DSN_WHITE, 10, DSN_CORNERS_ALL);
  dsn_stroke(x, y, rw, rh, DSN_BLACK, 2, 10, DSN_CORNERS_ALL);
  const int dw = ui::text_w(right, DSN_FONT_BODY, 0);
  ui::text(x + rw - 14 - dw, y + (rh - ui::lh_body) / 2, dw + 2, ui::lh_body, right, DSN_FONT_BODY, DSN_ALIGN_LEFT,
           inv);
  const int nw = rw - 28 - dw - 12;
  const int font = ui::fit_font(left, nw, DSN_TEXT_BOLD, DSN_FONT_BODY, DSN_FONT_SMALL), lh = font_h(font);
  ui::text(x + 14, y + (rh - lh) / 2, nw, lh, left, font, DSN_ALIGN_LEFT, DSN_TEXT_BOLD | inv);
  ui::ring_if_focused(10);
  char report[120];
  const int n = std::snprintf(report, sizeof report, "button\n%s%s", left, black ? "\nstate=selected" : "");
  if (kind == T_TABLE) ui::add_prop(report, n, sizeof report, "die", right);
  ui::describe(x, y, rw, rh, report);
}

// Lays the tables out from `top` to `bottom` by file, a heading over each
// file's and again at the top of a page; draws page `want`. Returns how many
// pages there are, with `last_page` the one with the table rolled last.
int lay_tables(int x, int top, int rw, int bottom, int want, int* last_page) {
  int at = 0, y = top, file = -1;
  *last_page = 0;
  if (lib.problems) {
    if (at == want) {
      char say[48];
      std::snprintf(say, sizeof say, lib.problems == 1 ? "1 thing to check" : "%d things to check", lib.problems);
      row(x, y, rw, say, ">", T_CHECK, 0, false);
    }
    y += row_h() + ui::GAP;
  }
  for (int i = 0; i < lib.tables; ++i) {
    const mt::TableInfo& t = lib.table[i];
    const int head = t.file != file ? ui::lh_small + 4 : 0;
    if (y + head + row_h() > bottom && y > top) ++at, y = top, file = -1;
    if (t.file != file) {
      file = t.file;
      if (at == want) {
        char name[mt::kFileNameBytes];
        folder::shown(lib.file[file], name, sizeof name);
        ui::section(x, y, rw, name);
        const int nw = ui::text_w(name, DSN_FONT_SMALL, DSN_TEXT_BOLD) + 12;
        if (nw < rw) dsn_line(x + nw, y + ui::lh_small / 2, x + rw - 1, y + ui::lh_small / 2, 2, DSN_BLACK);
      }
      y += ui::lh_small + 4;
    }
    if (i == latest) *last_page = at;
    if (at == want) {
      char d[8];
      mt::dieName(t, d, sizeof d);
      row(x, y, rw, t.name, d, T_TABLE, i, i == latest);
    }
    y += row_h() + ui::GAP;
  }
  return at + 1;
}

void paint_tables() {
  ui::bar("My Tables");
  const int lw = ui::capsule_w("Log");
  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER, top = ui::content_top(), line = ui::line_y();
  const int bottom = line - ui::GUTTER;
  ui::capsule(ui::bar_right() - lw, 8, lw, ui::bar_h, "Log", T_LOG, 0, false, rolls.len > 0, "Open the Log");
  // The card over the list, or beside it on a wide screen.
  int lx = left, ly = top, rw = width;
  if (ui::w > ui::h) {
    const int cw = (width - ui::GUTTER) * 9 / 20;
    card(left, top, cw, bottom - top);
    lx = left + cw + ui::GUTTER, rw = width - cw - ui::GUTTER;
  } else {
    int ch = 2 * ui::lh_small + ui::lh_title + 3 * ui::lh_body + 24;
    const int most = (bottom - top) * 2 / 5;
    if (ch > most) ch = most;
    card(left, top, width, ch);
    ly = top + ch + ui::GUTTER;
  }
  int last_page = 0;
  const int pages = lay_tables(lx, ly, rw, bottom, -1, &last_page);
  if (page < 0) page = last_page;
  if (page >= pages) page = 0;
  lay_tables(lx, ly, rw, bottom, page, &last_page);

  // The line: the next page, when there is one, and the last table again.
  char next[24];
  std::snprintf(next, sizeof next, "Page %d/%d", page + 1, pages);
  const int pw = pages > 1 ? ui::capsule_w(next) : 0, gap = pages > 1 ? ui::GAP : 0;
  const int aw = width - pw - gap > 360 ? 360 : width - pw - gap;
  const int x = (ui::w - pw - gap - aw) / 2;
  if (pages > 1) ui::capsule(x, line, pw, ui::bar_h, next, T_PAGE, 0, false, true, "Next Page");
  ui::capsule(x + pw + gap, line, aw, ui::bar_h, "Again", T_AGAIN, 0, true, latest >= 0, "Roll Again");
}

// ---- the log, and what to check ----------------------------------------------------------

// One entry: its head, then the words under it. Returns its height.
int entry(int i, bool draw, int x, int y, int width) {
  static char t[mt::kTextBytes], b[mt::kTextBytes];
  char head[160], m[48];
  t[0] = b[0] = m[0] = 0;
  if (on == On::Log) {
    const mt::Roll& r = rolls.roll[rolls.len - 1 - i];
    mt::title(r, t, sizeof t);
    mt::body(r, b, sizeof b);
    mt::meta(r, m, sizeof m);
    // The table and what it said on one line when they fit.
    const int n = std::snprintf(head, sizeof head, "%s: %s", r.table, t);
    if (n < static_cast<int>(sizeof head) && ui::text_w(head, DSN_FONT_BODY, DSN_TEXT_BOLD) <= width)
      t[0] = 0;
    else
      std::snprintf(head, sizeof head, "%s", r.table);
  } else {
    mt::where(lib, lib.problem[i], head, sizeof head);
    mt::explain(lib.problem[i], b, sizeof b);
  }
  int hh = ui::lh_body;
  if (draw)
    ui::text(x, y, width, ui::lh_body, head, ui::fit_font(head, width, DSN_TEXT_BOLD, DSN_FONT_BODY, DSN_FONT_SMALL),
             DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  const char* const under[] = {t, b, m};
  for (const char* s : under) {
    if (!s[0]) continue;
    if (draw) ui::paragraph(x, y + hh, width, s, DSN_FONT_SMALL, 0, ui::MAX_LINES);
    hh += text_h(s, DSN_FONT_SMALL, 0, width);
  }
  if (draw) {
    char report[DSN_DESCRIBE_MAX];
    const int n = std::snprintf(report, sizeof report, "entry\n%s", head);
    ui::add_prop(report, n, sizeof report, "says", b[0] ? b : m);
    ui::describe(x, y, width, hh, report);
  }
  return hh + ui::GUTTER;
}

void paint_entries() {
  const bool log = on == On::Log;
  const int all = log ? rolls.len : lib.problems;
  const int kept = all < mt::kMaxProblems || log ? all : mt::kMaxProblems;
  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER, line = ui::line_y();
  const int foot_y = line - ui::GAP - ui::lh_small, top = ui::content_top(), room = foot_y - ui::GAP - top;
  // As many whole entries as fit a page.
  static uint8_t starts[mt::kMaxProblems + mt::kLog + 1];
  int pages = 0;
  for (int i = 0, used = room; i < kept; ++i) {
    const int eh = entry(i, false, 0, 0, width);
    if (used + eh > room) starts[pages++] = static_cast<uint8_t>(i), used = 0;
    used += eh;
  }
  starts[pages] = static_cast<uint8_t>(kept);
  leaves = pages;
  const int shown = pages ? turned % pages : 0;
  char detail[24];
  if (pages > 1)
    std::snprintf(detail, sizeof detail, "%d/%d", shown + 1, pages);
  else
    std::snprintf(detail, sizeof detail, "%d", all);
  ui::bar(log ? "Log" : "Check Files", detail, true);
  if (log) {
    const int cw = ui::capsule_w("Clear");
    ui::capsule(ui::bar_right() - cw, 8, cw, ui::bar_h, "Clear", T_CLEAR, 0, false, all > 0, "Clear the Log");
  }
  if (!all)
    ui::text(left, top + room / 2 - ui::lh_body, width, ui::lh_body, "Nothing rolled yet.", DSN_FONT_BODY,
             DSN_ALIGN_CENTER, 0);
  int y = top;
  for (int i = pages ? starts[shown] : 0; i < (pages ? starts[shown + 1] : 0); ++i) {
    y += entry(i, true, left, y, width);
    dsn_line(left, y - ui::GUTTER / 2, left + width - 1, y - ui::GUTTER / 2, 1, DSN_LIGHT_GRAY);
  }
  if (!log) {
    char foot[80];
    if (all > kept)
      std::snprintf(foot, sizeof foot, "And %d more. Everything else still rolls.", all - kept);
    else
      std::snprintf(foot, sizeof foot, "Everything else in these files still rolls.");
    ui::text(left, foot_y, width, ui::lh_small, foot, DSN_FONT_SMALL, DSN_ALIGN_CENTER, 0);
  }
  const int pw = width > 360 ? 360 : width;
  if (pages > 1)
    ui::capsule((ui::w - pw) / 2, line, pw, ui::bar_h, shown + 1 < pages ? "Next Page" : "First Page", T_TURN, 0, true);
  else
    ui::capsule((ui::w - pw) / 2, line, pw, ui::bar_h, "Done", T_TURN, 0, true);
}

// ---- events ----------------------------------------------------------------------------

void paint() { on == On::Tables ? paint_tables() : paint_entries(); }

void start(int& kind, int& index) {
  index = 0;
  if (on != On::Tables)
    kind = T_TURN;
  else if (latest >= 0)
    kind = T_AGAIN;
  else
    kind = T_TABLE;
}

const char* confirm(int kind) {
  static const char* const kSay[T_KINDS] = {"Roll", "Check", "Turn", "Again", "Log", "Clear", "Turn"};
  if (kind == T_TURN && leaves < 2) return "Done";
  return kind < T_KINDS ? kSay[kind] : "Back";
}

void go(On next) {
  on = next;
  turned = 0;
  ui::refocus();
}

void press(const ui::Target& t) {
  switch (t.kind) {
    case T_TABLE:
      roll_on(t.index);
      break;
    case T_AGAIN:
      page = -1;
      roll_on(latest);
      break;
    case T_PAGE:
      ++page;
      break;
    case T_CHECK:
      go(On::Check);
      break;
    case T_LOG:
      go(On::Log);
      break;
    case T_CLEAR:
      rolls.len = 0;
      save();
      go(On::Log);
      break;
    case T_TURN:
      // The one key at the bottom: the next page, or Done when there is one.
      if (leaves > 1)
        ++turned;
      else
        go(On::Tables);
      break;
    default:  // the bar's back arrow
      go(On::Tables);
  }
}

}  // namespace

int main() {
  ui::init();
  if (folder::find_app_dir()) save_len = std::snprintf(save_path, sizeof save_path, "%s/rolls.txt", folder::app_dir);
  read_tables();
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
        if (on == On::Tables) return 0;
        go(On::Tables);
      } else {
        press(t);
      }
    }
    screen.back = on == On::Tables ? "Exit" : "Back";
    ui::frame(screen);
  }
}
