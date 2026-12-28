// Oracle: ask a yes-or-no question at the odds you think it has, or roll on a
// table for a spark, a person, a place or a twist. CrossDeck's Tabletop
// Oracle, with all five of its genres: Fantasy, Sci-Fi and Mystery on the
// Ironsworn tables, the One Page Solo Engine, and Recluse; its first key
// chooses among them, and which of them show at all. The tables and the
// rules are CrossDeck's own source, compiled in unchanged.
//
// Touch: tap. Buttons: Prev/Next move between the controls, Confirm presses,
// Back leaves (from the log, back to the oracle). Saved in the app's own
// folder.
//
// C++ without a C++ library: ./include stands in for the few headers the
// oracle code includes, and ./libc/dsn_libc.c for the functions behind them.
// The tables' text (53 KB) is read from oracle.dat in the app's folder, a row
// at a time, so the app fits in 64 KB and runs on boards without PSRAM.
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "dessen.h"
#include "ui.h"
// clang-format off
#include "../../src/apps_local/tabletop/TabletopCore.h"
#include "../../src/apps_local/tabletop/TabletopEngines.h"
#include "../../src/apps_local/tabletop/TabletopOracle.h"
// clang-format on

namespace tt = tabletop;

namespace {

constexpr int GUTTER = 16;
constexpr int GAP = 8;
constexpr int MAX_TARGETS = 40;
constexpr int SAVE_MAX = 3200;
constexpr int MAX_LINES = 24;

enum Kind : uint8_t { T_GENRE, T_ASK, T_ROLL, T_LOG, T_AGAIN, T_BACK, T_CLEAR, T_PAGE, T_PICK, T_SHOW };

struct Target {
  int16_t x, y, w, h;
  uint8_t kind, index;
};

// The nine Ironsworn tables, in CrossDeck's order on the grid.
constexpr tt::Kind kTables[] = {tt::Kind::Spark, tt::Kind::Detail, tt::Kind::Twist,  tt::Kind::Person, tt::Kind::Place,
                                tt::Kind::Clue,  tt::Kind::Danger, tt::Kind::Chance, tt::Kind::Fight};
constexpr int kTableCount = sizeof kTables / sizeof kTables[0];

tt::Oracle oracle;
tt::Rng rng;
bool on_log;
bool on_pick;    // choosing the oracle
uint8_t hidden;  // a bit for each genre taken out of the oracle
int log_page;

int w, h, hint_h, has_buttons;
int lh_small, lh_body, lh_title, bar_h;
Target targets[MAX_TARGETS];
int ntargets, focus = -1;  // -1: wherever the screen says it starts
// What the focus is on, kept by what it does rather than where it is in the
// list, so that it stays put when a key appears or goes (Again, Clear).
int want_kind = -1, want_index;

char save_path[160];
int save_len;
char save_buf[SAVE_MAX];

// ---- text ----------------------------------------------------------------------

int text_w(const char* s, int font, int flags) {
  return static_cast<int>(dsn_measure_text(s, static_cast<int>(std::strlen(s)), font, flags) >> 16);
}

void text(int x, int y, int bw, int bh, const char* s, int font, int align, int flags) {
  dsn_text_box(x, y, bw, bh, s, static_cast<int>(std::strlen(s)), font, align, 1, flags);
}

void describe(int x, int y, int bw, int bh, const char* report) {
  dsn_describe(x, y, bw, bh, report, static_cast<int>(std::strlen(report)));
}

// CrossDeck labels its chips in capitals; here they are in Title Case.
void title_case(const char* in, char* out, int size) {
  int n = 0;
  bool start = true;
  const bool acronym = std::strcmp(in, "NPC") == 0;
  for (; *in && n + 1 < size; ++in) {
    const char c = *in;
    const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    out[n++] = static_cast<char>(acronym || !letter ? c : start ? std::toupper(c) : std::tolower(c));
    start = !letter && c != '\'';
  }
  out[n] = 0;
}

// Greedy word wrap into at most `max` lines of `width`. Returns the number of
// lines it needs (which may be more than `max`); `starts`/`lens` hold the
// first `max`. Breaks only at spaces, so a multi-byte character is never cut.
int wrap(const char* s, int font, int flags, int width, int max, int* starts, int* lens) {
  const int n = static_cast<int>(std::strlen(s));
  int lines = 0, i = 0;
  while (i < n) {
    while (i < n && s[i] == ' ') ++i;
    if (i >= n) break;
    int end = i, fit = -1;
    while (end <= n) {
      int next = end;
      while (next < n && s[next] != ' ') ++next;
      const int len = next - i;
      if (len > 0 && static_cast<int>(dsn_measure_text(s + i, len, font, flags) >> 16) > width && fit >= 0) break;
      fit = next;
      if (next >= n) break;
      end = next + 1;
    }
    if (lines < max) starts[lines] = i, lens[lines] = fit - i;
    ++lines;
    i = fit;
  }
  return lines;
}

// Wrapped text at most `max` lines, top-left; an ellipsis where it is cut.
// Returns the height used.
int paragraph(int x, int y, int width, const char* s, int font, int flags, int max) {
  static int starts[MAX_LINES], lens[MAX_LINES];
  if (max > MAX_LINES) max = MAX_LINES;
  const int need = wrap(s, font, flags, width, max, starts, lens);
  const int shown = need < max ? need : max;
  const int lh = dsn_line_height(font);
  for (int l = 0; l < shown; ++l) {
    if (l == shown - 1 && need > shown) {
      char cut[200];
      std::snprintf(cut, sizeof cut, "%.*s...", lens[l] > 180 ? 180 : lens[l], s + starts[l]);
      text(x, y + l * lh, width, lh, cut, font, DSN_ALIGN_LEFT, flags);
    } else {
      dsn_text_box(x, y + l * lh, width, lh, s + starts[l], lens[l], font, DSN_ALIGN_LEFT, 1, flags);
    }
  }
  return shown * lh;
}

int lines_for(const char* s, int font, int flags, int width) {
  static int starts[1], lens[1];
  return wrap(s, font, flags, width, 0, starts, lens);
}

// A report's `key=value` line, the value cut to what a report may hold and
// never inside a character; nothing for an empty value.
int add_prop(char* report, int n, int size, const char* key, const char* value) {
  if (!value[0]) return n;
  int len = static_cast<int>(std::strlen(value));
  if (len > DSN_DESCRIBE_VALUE_MAX) {
    len = DSN_DESCRIBE_VALUE_MAX;
    while (len > 0 && (static_cast<unsigned char>(value[len]) & 0xC0) == 0x80) --len;
  }
  const int more = std::snprintf(report + n, size - n, "\n%s=%.*s", key, len, value);
  return more > 0 && more < size - n ? n + more : n;
}

// ---- targets ---------------------------------------------------------------------

void add_target(int x, int y, int bw, int bh, int kind, int index) {
  if (ntargets == MAX_TARGETS) return;
  Target* t = &targets[ntargets++];
  t->x = static_cast<int16_t>(x), t->y = static_cast<int16_t>(y);
  t->w = static_cast<int16_t>(bw), t->h = static_cast<int16_t>(bh);
  t->kind = static_cast<uint8_t>(kind), t->index = static_cast<uint8_t>(index);
  if (kind == want_kind && index == want_index) focus = ntargets - 1;
}

void ring_if_focused(int radius) {
  const Target* t = &targets[ntargets - 1];
  if (has_buttons && ntargets - 1 == focus)
    dsn_stroke(t->x - 4, t->y - 4, t->w + 8, t->h + 8, DSN_BLACK, 2, radius + 4, DSN_CORNERS_ALL);
}

int capsule_w(const char* label) {
  const int tw = text_w(label, DSN_FONT_BODY, DSN_TEXT_BOLD) + 2 * GUTTER;
  return tw < bar_h ? bar_h : tw;
}

// A capsule: outlined, solid when primary, grey when it can do nothing.
void capsule(int x, int y, int bw, int bh, const char* label, int kind, int index, bool primary, bool enabled,
             const char* say = nullptr) {
  const int r = bh / 2;
  if (enabled) add_target(x, y, bw, bh, kind, index);
  if (primary && enabled) {
    dsn_fill_round(x, y, bw, bh, DSN_BLACK, r, DSN_CORNERS_ALL);
  } else {
    dsn_fill_round(x, y, bw, bh, DSN_WHITE, r, DSN_CORNERS_ALL);
    dsn_stroke(x, y, bw, bh, enabled ? DSN_BLACK : DSN_LIGHT_GRAY, 2, r, DSN_CORNERS_ALL);
  }
  text(x, y + (bh - lh_body) / 2, bw, lh_body, label, DSN_FONT_BODY, DSN_ALIGN_CENTER,
       DSN_TEXT_BOLD | (primary && enabled ? DSN_TEXT_INVERTED : 0));
  if (enabled) ring_if_focused(r);
  char report[96];
  std::snprintf(report, sizeof report, "button\n%s%s%s", say ? say : label, primary ? "\nstyle=prominent" : "",
                enabled ? "" : "\nstate=disabled");
  describe(x, y, bw, bh, report);
}

// A key on the grid: a rounded box, solid when it is what was last asked.
void key(int x, int y, int bw, int bh, const char* top, const char* bottom, int kind, int index, bool on,
         const char* say) {
  add_target(x, y, bw, bh, kind, index);
  dsn_fill_round(x, y, bw, bh, on ? DSN_BLACK : DSN_WHITE, 10, DSN_CORNERS_ALL);
  dsn_stroke(x, y, bw, bh, DSN_BLACK, 2, 10, DSN_CORNERS_ALL);
  const int inv = on ? DSN_TEXT_INVERTED : 0;
  if (bottom) {
    const int y0 = y + (bh - lh_small - lh_body) / 2;
    text(x + 2, y0, bw - 4, lh_small, top, DSN_FONT_SMALL, DSN_ALIGN_CENTER, inv);
    text(x + 2, y0 + lh_small, bw - 4, lh_body, bottom, DSN_FONT_BODY, DSN_ALIGN_CENTER, DSN_TEXT_BOLD | inv);
  } else {
    const int font = text_w(top, DSN_FONT_BODY, DSN_TEXT_BOLD) <= bw - 8 ? DSN_FONT_BODY : DSN_FONT_SMALL;
    const int lh = font == DSN_FONT_BODY ? lh_body : lh_small;
    text(x + 2, y + (bh - lh) / 2, bw - 4, lh, top, font, DSN_ALIGN_CENTER, DSN_TEXT_BOLD | inv);
  }
  ring_if_focused(10);
  char report[64];
  std::snprintf(report, sizeof report, "button\n%s%s", say, on ? "\nstate=selected" : "");
  describe(x, y, bw, bh, report);
}

void section(int x, int y, int bw, const char* label) {
  text(x, y, bw, lh_small, label, DSN_FONT_SMALL, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
}

// ---- saving --------------------------------------------------------------------

constexpr char kMagic[] = "DSN-ORACLE 1";

// Which oracles are hidden, by name, in a file of its own beside the save:
// "hidden scifi recluse".
constexpr const char* kWord[tt::kGenres] = {"fantasy", "scifi", "mystery", "onepage", "recluse"};
char hidden_path[160];
int hidden_len;

void save_hidden() {
  if (!hidden_len) return;
  char out[64];
  int n = std::snprintf(out, sizeof out, "hidden");
  for (int i = 0; i < tt::kGenres; ++i)
    if (hidden >> i & 1) n += std::snprintf(out + n, sizeof out - n, " %s", kWord[i]);
  dsn_fs_write(hidden_path, hidden_len, out, n);
}

// The one in use may have been hidden: the next that shows, then.
void use_visible() {
  int g = static_cast<int>(oracle.genre);
  while (hidden >> g & 1) g = (g + 1) % tt::kGenres;
  oracle.genre = static_cast<tt::Genre>(g);
}

bool holds(const char* text, const char* word) {
  const size_t n = std::strlen(word);
  for (; *text; ++text)
    if (!std::strncmp(text, word, n)) return true;
  return false;
}

void load_hidden(const char* folder, int folder_len) {
  hidden_len = std::snprintf(hidden_path, sizeof hidden_path, "%.*s/oracles.txt", folder_len, folder);
  if (hidden_len >= static_cast<int>(sizeof hidden_path)) hidden_len = 0;
  char in[64];
  const int got = hidden_len ? dsn_fs_read(hidden_path, hidden_len, in, sizeof in - 1) : 0;
  if (got <= 0) return;
  in[got] = 0;
  for (int i = 0; i < tt::kGenres; ++i)
    if (holds(in, kWord[i])) hidden = static_cast<uint8_t>(hidden | 1 << i);
  if (hidden == (1 << tt::kGenres) - 1) hidden = 0;
}

void save() {
  if (!save_len) return;
  int n = std::snprintf(save_buf, sizeof save_buf, "%s %u\n", kMagic, static_cast<unsigned>(rng.s));
  const int more = tt::serializeOracle(oracle, save_buf + n, static_cast<int>(sizeof save_buf) - n);
  if (more < 0) return;
  dsn_fs_write(save_path, save_len, save_buf, n + more);
}

bool load() {
  const int got = dsn_fs_read(save_path, save_len, save_buf, sizeof save_buf - 1);
  if (got <= 0) return false;
  save_buf[got] = 0;
  const int m = static_cast<int>(sizeof kMagic) - 1;
  if (std::strncmp(save_buf, kMagic, m) != 0) return false;
  const char* p = save_buf + m;
  uint32_t s;
  if (!ui::read_u32(p, s)) return false;
  tt::Oracle o;
  if (!tt::parseOracle(p, o)) return false;
  oracle = o;
  rng.seed(s);
  return true;
}

char dat_path[160];
int dat_len;

void load_or_start() {
  const int n = dsn_fs_app_dir(save_path, sizeof save_path - 12);
  if (n > 0 && n < static_cast<int>(sizeof save_path) - 12) {
    std::memcpy(dat_path, save_path, n);
    std::memcpy(dat_path + n, "/oracle.dat", 12);
    dat_len = n + 11;
    std::memcpy(save_path + n, "/oracle.txt", 12);
    save_len = n + 11;
    load_hidden(save_path, n);
    if (load()) {
      use_visible();
      return;
    }
  }
  rng.seed(dsn_random());
  save();
}

// ---- the oracle ------------------------------------------------------------------

bool onepage() { return oracle.genre == tt::Genre::OnePage; }
bool recluse() { return oracle.genre == tt::Genre::Recluse; }
const tt::Reading* last() { return oracle.len ? &oracle.log[oracle.len - 1] : nullptr; }

const char* kind_of(const tt::Reading& r) {
  return tt::isEngine(static_cast<tt::Genre>(r.genre)) ? tt::engineKindName(r)
                                                       : tt::kindName(static_cast<tt::Kind>(r.kind));
}

void read_out(const tt::Reading& r, char* t, int ts, char* b, int bs, char* m, int ms) {
  tt::title(r, t, ts);
  tt::body(r, b, bs);
  tt::meta(r, m, ms);
}

// The newest reading, in a card: its kind, its answer, what it says and how
// it was rolled. Returns nothing; draws inside the box.
void reading_card(int x, int y, int bw, int bh) {
  dsn_fill_round(x, y, bw, bh, DSN_WHITE, 14, DSN_CORNERS_ALL);
  dsn_stroke(x, y, bw, bh, DSN_BLACK, 2, 14, DSN_CORNERS_ALL);
  const int in = x + GUTTER, iw = bw - 2 * GUTTER;
  const tt::Reading* r = last();
  if (!r) {
    const char* hint = "Ask a question, or roll on a table.";
    const int lines = lines_for(hint, DSN_FONT_BODY, 0, iw);
    const int ph = (lines < 3 ? lines : 3) * lh_body;
    const int top = y + (bh - ph) / 2;
    char line[64];
    // Centred, line by line.
    int starts[3], lens[3];
    const int got = wrap(hint, DSN_FONT_BODY, 0, iw, 3, starts, lens);
    for (int l = 0; l < got && l < 3; ++l) {
      std::snprintf(line, sizeof line, "%.*s", lens[l], hint + starts[l]);
      text(in, top + l * lh_body, iw, lh_body, line, DSN_FONT_BODY, DSN_ALIGN_CENTER, 0);
    }
    describe(x, y, bw, bh, "reading\nnone");
    return;
  }
  static char t[64], b[256], m[64];
  read_out(*r, t, sizeof t, b, sizeof b, m, sizeof m);
  int cy = y + 12;
  const bool engine = tt::isEngine(static_cast<tt::Genre>(r->genre));
  char tag[24];
  if (tt::named(*r) || (engine && r->kind != 0)) {
    title_case(kind_of(*r), tag, sizeof tag);
    text(in, cy, iw, lh_small, tag, DSN_FONT_SMALL, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
    cy += lh_small + 4;
  } else {
    tag[0] = 0;
  }
  const int bottom = y + bh - 10 - (m[0] ? lh_small + 4 : 0);
  const int title_lines = (bottom - cy) / lh_title >= 2 ? 2 : 1;
  cy += paragraph(in, cy, iw, t, DSN_FONT_TITLE, DSN_TEXT_BOLD, title_lines) + 6;
  if (b[0] && bottom - cy >= lh_small) {
    // The body at the body size if it fits, else smaller, else cut.
    int font = DSN_FONT_BODY, lh = lh_body;
    if (lines_for(b, font, 0, iw) * lh > bottom - cy) font = DSN_FONT_SMALL, lh = lh_small;
    paragraph(in, cy, iw, b, font, 0, (bottom - cy) / lh);
  }
  if (m[0]) text(in, y + bh - 10 - lh_small, iw, lh_small, m, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0);
  char report[DSN_DESCRIBE_MAX];
  int n = std::snprintf(report, sizeof report, "reading\n%s", t);
  n = add_prop(report, n, sizeof report, "kind", tag);
  n = add_prop(report, n, sizeof report, "body", b);
  add_prop(report, n, sizeof report, "meta", m);
  describe(x, y, bw, bh, report);
}

// How tall the ask-and-roll controls are for a column `cw` wide.
int ask_h() { return lh_small + lh_body + 12 > bar_h ? lh_small + lh_body + 12 : bar_h; }

int controls_h_at(int cols) {
  int hh = lh_small + 4 + ask_h();
  if (recluse()) {
    hh += GAP + 4 * lh_small;
  } else {
    const int kinds = onepage() ? tt::kOpseKinds - 2 : kTableCount;
    const int rows = (kinds + cols - 1) / cols;
    hh += GUTTER + lh_small + 4 + rows * bar_h + (rows - 1) * GAP;
  }
  return hh;
}

// Three tables to a row, or more where the column is wide or short: the One
// Page engine's twelve go four to a row when three rows of four is what fits.
int roll_cols_for(int cw, int room) {
  const int kinds = onepage() ? tt::kOpseKinds - 2 : kTableCount;
  if (cw >= 640) return onepage() ? 4 : kinds <= 9 ? 3 : 4;
  if (onepage() && controls_h_at(3) > room) return 4;
  return 3;
}

int roll_cols_now = 3;
int roll_cols(int) { return roll_cols_now; }
int controls_h(int) { return controls_h_at(roll_cols_now); }

void controls(int x, int y, int cw) {
  const tt::Reading* r = last();
  section(x, y, cw, "Ask");
  y += lh_small + 4;
  const int kh = ask_h();
  char top[24], say[64];
  if (onepage() || recluse()) {
    const int n = onepage() ? tt::kOpseOdds + 1 : tt::kRecluseOdds;
    const int kw = (cw - (n - 1) * GAP) / n;
    const uint8_t g = static_cast<uint8_t>(oracle.genre);
    for (int i = 0; i < n; ++i) {
      const bool how = onepage() && i == tt::kOpseOdds;
      bool on = false;
      if (r && r->genre == g) {
        if (onepage())
          on = how ? r->kind == static_cast<uint8_t>(tt::Opse::How) : r->kind == 0 && r->odds == i;
        else
          on = r->odds == i;
      }
      title_case(how ? "HOW" : onepage() ? tt::opseOddsName(i) : tt::recluseOddsName(i), top, sizeof top);
      std::snprintf(say, sizeof say, how ? "How" : "Ask %s", top);
      key(x + i * (kw + GAP), y, kw, kh, top, nullptr, T_ASK, i, on, say);
    }
  } else {
    int need[tt::kOddsKinds], kw[tt::kOddsKinds], kx = x;
    for (int i = 0; i < tt::kOddsKinds; ++i) {
      title_case(tt::oddsShort(static_cast<tt::Odds>(i)), top, sizeof top);
      need[i] = ui::key_need(top);
    }
    ui::share(cw - (tt::kOddsKinds - 1) * GAP, tt::kOddsKinds, need, kw);
    for (int i = 0; i < tt::kOddsKinds; ++i) {
      const tt::Odds odds = static_cast<tt::Odds>(i);
      const bool on = r && r->genre == static_cast<uint8_t>(oracle.genre) &&
                      r->kind == static_cast<uint8_t>(tt::Kind::Ask) && r->odds == i;
      char pct[8];
      std::snprintf(pct, sizeof pct, "%d%%", tt::chanceOf(odds));
      title_case(tt::oddsShort(odds), top, sizeof top);
      std::snprintf(say, sizeof say, "Ask %s %s", tt::oddsName(odds), pct);
      key(kx, y, kw[i], kh, top, pct, T_ASK, i, on, say);
      kx += kw[i] + GAP;
    }
  }
  y += kh;
  if (recluse()) {
    paragraph(x, y + GAP, cw,
              "White over black is yes, black over white is no. Both 4 or more: and. Both 3 or less: but. Equal "
              "dice: the question is wrong.",
              DSN_FONT_SMALL, 0, 4);
    return;
  }
  y += GUTTER;
  section(x, y, cw, "Roll");
  y += lh_small + 4;
  const int cols = roll_cols(cw);
  const int kw = (cw - (cols - 1) * GAP) / cols;
  const int first = onepage() ? static_cast<int>(tt::Opse::Scene) : 0;
  const int count = onepage() ? tt::kOpseKinds - first : kTableCount;
  for (int i = 0; i < count; ++i) {
    const int value = onepage() ? first + i : static_cast<int>(kTables[i]);
    const char* name = onepage() ? tt::opseKindName(static_cast<tt::Opse>(value)) : tt::kindName(kTables[i]);
    title_case(name, top, sizeof top);
    std::snprintf(say, sizeof say, "Roll %s", top);
    key(x + (i % cols) * (kw + GAP), y + (i / cols) * (bar_h + GAP), kw, bar_h, top, nullptr, T_ROLL, value, false,
        say);
  }
}

void bar(const char* label, const char* detail, bool back) {
  const int top = 8, left = GUTTER;
  int x = left;
  if (back) {
    // The back arrow, a square as tall as the bar.
    add_target(left - 4, top, bar_h, bar_h, T_BACK, 0);
    const int cx = left + bar_h / 2 - 6, cy = top + bar_h / 2, s = bar_h / 5;
    dsn_line(cx + s / 2, cy - s, cx - s / 2, cy, 3, DSN_BLACK);
    dsn_line(cx - s / 2, cy, cx + s / 2, cy + s, 3, DSN_BLACK);
    ring_if_focused(bar_h / 2);
    describe(left - 4, top, bar_h, bar_h, "button\nBack");
    x += bar_h;
  }
  const int lw = text_w(label, DSN_FONT_BODY, DSN_TEXT_BOLD);
  text(x, top + (bar_h - lh_body) / 2, lw, lh_body, label, DSN_FONT_BODY, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  if (detail && detail[0])
    text(x + lw + GAP, top + (bar_h - lh_body) / 2, w / 3, lh_body, detail, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0);
  dsn_line(0, top + bar_h + GAP, w - 1, top + bar_h + GAP, 2, DSN_BLACK);
}

void draw_oracle() {
  const int left = GUTTER, right = w - GUTTER, top = 8;
  bar("Oracle", nullptr, false);
  char genre[24], say[48];
  title_case(tt::genreName(oracle.genre), genre, sizeof genre);
  std::snprintf(say, sizeof say, "Genre %s", genre);
  const int gw = capsule_w(genre);
  capsule(right - gw, top, gw, bar_h, genre, T_GENRE, 0, false, true, say);

  const int content_top = top + bar_h + GAP + GUTTER;
  const int line_y = h - hint_h - GUTTER - bar_h;
  const int content_bottom = line_y - GUTTER;
  const bool wide = w > h && w >= 640;

  // The line: the log, and the last question again.
  const int lw = capsule_w("Log"), aw = right - left - lw - GAP > 360 ? 360 : right - left - lw - GAP;
  const int lx = (w - lw - GAP - aw) / 2;
  capsule(lx, line_y, lw, bar_h, "Log", T_LOG, 0, false, true, "Open the Log");
  capsule(lx + lw + GAP, line_y, aw, bar_h, "Again", T_AGAIN, 0, true, oracle.len > 0, "Ask Again");

  // The card, then the controls: under it on a tall screen, beside it on a
  // wide one. What room is left under the card shows the readings before.
  int card_x = left, card_w = right - left, ctl_x = left, ctl_w = right - left;
  int card_bottom;
  if (wide) {
    card_w = (right - left - GUTTER) * 9 / 20;
    ctl_x = left + card_w + GUTTER;
    ctl_w = right - ctl_x;
    card_bottom = content_bottom;
    roll_cols_now = roll_cols_for(ctl_w, content_bottom - content_top);
  } else {
    roll_cols_now = roll_cols_for(ctl_w, content_bottom - content_top - 6 * lh_body);
    card_bottom = content_bottom - controls_h(ctl_w) - GUTTER;
  }
  int earlier = oracle.len > 1 ? (oracle.len - 1 < 2 ? oracle.len - 1 : 2) : 0;
  const int earlier_h = lh_small + 4 + earlier * lh_body;
  int card_h = card_bottom - content_top - (earlier ? earlier_h + GAP : 0);
  if (card_h < 4 * lh_body) earlier = 0, card_h = card_bottom - content_top;
  reading_card(card_x, content_top, card_w, card_h);
  if (earlier) {
    const int ey = content_top + card_h + GAP;
    section(card_x, ey, card_w, "Before");
    for (int i = 0; i < earlier; ++i) {
      char line[128];
      tt::brief(oracle.log[oracle.len - 2 - i], line, sizeof line);
      const int font = text_w(line, DSN_FONT_BODY, 0) <= card_w ? DSN_FONT_BODY : DSN_FONT_SMALL;
      text(card_x, ey + lh_small + 4 + i * lh_body, card_w, lh_body, line, font, DSN_ALIGN_LEFT, 0);
    }
    char report[24];
    std::snprintf(report, sizeof report, "list\nBefore\ncount=%d", earlier);
    describe(card_x, ey, card_w, earlier_h, report);
  }
  const int ctl_h = controls_h(ctl_w);
  int ctl_y = wide ? content_top + (content_bottom - content_top - ctl_h) / 2 : content_bottom - ctl_h;
  if (ctl_y < content_top) ctl_y = content_top;
  controls(ctl_x, ctl_y, ctl_w);
}

// ---- the log ----------------------------------------------------------------------

int entry_h(const tt::Reading& r, int width, bool draw, int x, int y) {
  static char t[64], b[256], m[64];
  read_out(r, t, sizeof t, b, sizeof b, m, sizeof m);
  char head[112];
  char tag[24];
  title_case(kind_of(r), tag, sizeof tag);
  if (tt::isEngine(static_cast<tt::Genre>(r.genre)) || tt::named(r) || r.kind == static_cast<uint8_t>(tt::Kind::Ask))
    std::snprintf(head, sizeof head, "%s  %s", tag, t);
  else
    std::snprintf(head, sizeof head, "%s", t);
  int hh = lh_body;
  if (draw) text(x, y, width, lh_body, head, DSN_FONT_BODY, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  if (b[0]) {
    const int lines = lines_for(b, DSN_FONT_SMALL, 0, width);
    const int shown = lines < 6 ? lines : 6;
    if (draw) paragraph(x, y + hh, width, b, DSN_FONT_SMALL, 0, shown);
    hh += shown * lh_small;
  }
  if (m[0]) {
    if (draw) text(x, y + hh, width, lh_small, m, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0);
    hh += lh_small;
  }
  if (draw) {
    char report[200];
    std::snprintf(report, sizeof report, "entry\n%s", head);
    describe(x, y, width, hh, report);
  }
  return hh + GUTTER;
}

void draw_log() {
  const int left = GUTTER, right = w - GUTTER, top = 8, width = right - left;
  const int line_y = h - hint_h - GUTTER - bar_h;
  // CC BY asks for the credit where the tables are used, all of it.
  const char* credit = onepage()   ? "One Page Solo Engine by Karl Hendricks, CC BY-SA 4.0"
                       : recluse() ? "Recluse by Graven Utterance, CC BY 4.0"
                                   : "Oracle tables: Ironsworn by Shawn Tomkin, CC BY 4.0";
  const int credit_lines = lines_for(credit, DSN_FONT_SMALL, 0, width);
  const int credit_y = line_y - GAP - credit_lines * lh_small;
  const int list_top = top + bar_h + GAP + GUTTER;
  const int room = credit_y - GAP - list_top;

  // Newest first, as many whole entries as fit a page.
  static int starts[tt::kOracleLog + 1];
  int pages = 0;
  for (int i = 0, used = room; i < oracle.len; ++i) {
    const int eh = entry_h(oracle.log[oracle.len - 1 - i], width, false, 0, 0);
    if (used + eh > room && (used > 0 || pages == 0)) starts[pages++] = i, used = 0;
    used += eh;
  }
  starts[pages] = oracle.len;
  const int shown = pages ? log_page % pages : 0;
  char detail[24];
  if (pages > 1)
    std::snprintf(detail, sizeof detail, "%d/%d", shown + 1, pages);
  else
    std::snprintf(detail, sizeof detail, "%d", oracle.len);
  bar("Log", detail, true);
  const int cw = capsule_w("Clear");
  capsule(right - cw, top, cw, bar_h, "Clear", T_CLEAR, 0, false, oracle.len > 0, "Clear the Log");

  if (!oracle.len)
    text(left, list_top + room / 2 - lh_body, width, lh_body, "Nothing asked yet.", DSN_FONT_BODY, DSN_ALIGN_CENTER, 0);
  int y = list_top;
  for (int i = pages ? starts[shown] : 0; i < (pages ? starts[shown + 1] : 0); ++i) {
    const int eh = entry_h(oracle.log[oracle.len - 1 - i], width, true, left, y);
    dsn_line(left, y + eh - GUTTER / 2, right, y + eh - GUTTER / 2, 1, DSN_LIGHT_GRAY);
    y += eh;
  }
  ui::paragraph(left, credit_y, width, credit, DSN_FONT_SMALL, 0, credit_lines, DSN_ALIGN_CENTER);

  const int pw = width > 360 ? 360 : width;
  if (pages > 1)
    capsule((w - pw) / 2, line_y, pw, bar_h, shown + 1 < pages ? "Next Page" : "First Page", T_PAGE, 0, true, true);
  else
    capsule((w - pw) / 2, line_y, pw, bar_h, "Done", T_BACK, 1, true, true);
}

// ---- which oracle -----------------------------------------------------------------

void draw_pick() {
  static constexpr const char* kAbout[tt::kGenres][2] = {{"Fantasy", "Ironsworn and Delve"},
                                                         {"Sci-Fi", "Starforged"},
                                                         {"Mystery", "Small-town mystery"},
                                                         {"One Page Solo Engine", "A whole GM on one page"},
                                                         {"Recluse", "White die against black die"}};
  bar("Oracles", nullptr, true);
  const int left = GUTTER, width = w - 2 * GUTTER, top = 8 + bar_h + GAP + GUTTER;
  const int line_y = h - hint_h - GUTTER - bar_h;
  const char* note = "Pick a name to use it. Off takes it out of the oracle; its log stays.";
  const int note_h = lines_for(note, DSN_FONT_SMALL, 0, width) * lh_small;
  const int best = lh_body + lh_small + 20;
  int rh = (line_y - GUTTER - note_h - GAP - top) / tt::kGenres - GAP;
  if (rh > best) rh = best;
  const bool two = rh >= lh_body + lh_small + 4;
  const int kw = capsule_w("Off") + GUTTER, nw = width - kw - GAP;
  int y = top;
  for (int i = 0; i < tt::kGenres; ++i, y += rh + GAP) {
    const bool now = i == static_cast<int>(oracle.genre), on = !(hidden >> i & 1);
    add_target(left, y, nw, rh, T_PICK, i);
    dsn_fill_round(left, y, nw, rh, DSN_WHITE, 10, DSN_CORNERS_ALL);
    dsn_stroke(left, y, nw, rh, DSN_BLACK, now ? 4 : 2, 10, DSN_CORNERS_ALL);
    const int ty = y + (rh - lh_body - (two ? lh_small : 0)) / 2;
    text(left + GUTTER, ty, nw - 2 * GUTTER, lh_body, kAbout[i][0], DSN_FONT_BODY, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
    if (two)
      text(left + GUTTER, ty + lh_body, nw - 2 * GUTTER, lh_small, kAbout[i][1], DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0);
    ring_if_focused(10);
    char say[64];
    std::snprintf(say, sizeof say, "button\nUse %s%s", kAbout[i][0], now ? "\nstate=selected" : "");
    describe(left, y, nw, rh, say);
    std::snprintf(say, sizeof say, on ? "Hide %s" : "Show %s", kAbout[i][0]);
    key(left + nw + GAP, y, kw, rh, on ? "On" : "Off", nullptr, T_SHOW, i, on, say);
  }
  paragraph(left, y + GAP, width, note, DSN_FONT_SMALL, 0, 3);
  const int pw = width > 360 ? 360 : width;
  capsule((w - pw) / 2, line_y, pw, bar_h, "Done", T_BACK, 1, true, true);
}

// ---- events ----------------------------------------------------------------------

void draw_screen() {
  dsn_clear();
  ntargets = 0;
  if (on_pick)
    draw_pick();
  else if (on_log)
    draw_log();
  else
    draw_oracle();
}

void draw() {
  if (focus >= 0 && focus < ntargets) {
    want_kind = targets[focus].kind, want_index = targets[focus].index;
  } else if (on_pick) {
    want_kind = T_PICK, want_index = static_cast<int>(oracle.genre);
  } else if (on_log) {
    want_kind = T_PAGE, want_index = 0;
  } else {
    // The oracle starts on the even-odds question.
    want_kind = T_ASK, want_index = onepage() || recluse() ? 1 : static_cast<int>(tt::Odds::Even);
  }
  focus = -1;
  draw_screen();
  if (focus < 0 && ntargets) {
    // What it was on has gone: the loud key at the bottom, drawn again with
    // the ring on it.
    want_kind = -1;
    for (int i = 0; i < ntargets; ++i)
      if (targets[i].kind == T_AGAIN || targets[i].kind == T_PAGE || (targets[i].kind == T_BACK && i > 0)) focus = i;
    if (focus < 0) focus = ntargets - 1;
    want_kind = targets[focus].kind, want_index = targets[focus].index;
    focus = -1;
    draw_screen();
  }
  static const char* const kSay[] = {"Choose", "Ask", "Roll", "Log",  "Again",
                                     "Back",   "Clear", "Next", "Use", "Change"};
  char hints[48];
  std::snprintf(hints, sizeof hints, "%s\n%s\nPrevious\nNext", on_log || on_pick ? "Back" : "Exit",
                ntargets && focus >= 0 ? kSay[targets[focus].kind] : "");
  dsn_button_hints(hints, static_cast<int>(std::strlen(hints)));
  dsn_refresh();
}

void again() {
  if (!oracle.len) return;
  const tt::Reading r = oracle.log[oracle.len - 1];
  const tt::Genre g = static_cast<tt::Genre>(r.genre);
  if (g == tt::Genre::OnePage) {
    tt::consultOpse(oracle, rng, static_cast<tt::Opse>(r.kind), r.odds);
  } else if (g == tt::Genre::Recluse) {
    tt::consultRecluse(oracle, rng, r.odds);
  } else {
    // From the genre it was asked in, whatever the genre is now.
    const tt::Genre now = oracle.genre;
    const tt::Odds odds = oracle.odds;
    oracle.genre = g;
    oracle.odds = static_cast<tt::Odds>(r.odds);
    tt::consult(oracle, rng, static_cast<tt::Kind>(r.kind));
    oracle.genre = now;
    oracle.odds = odds;
  }
}

// Returns false to leave the app.
bool press(const Target& t) {
  switch (t.kind) {
    case T_GENRE:
      on_pick = true, focus = -1;
      return true;
    case T_PICK:
      hidden = static_cast<uint8_t>(hidden & ~(1 << t.index));
      oracle.genre = static_cast<tt::Genre>(t.index);
      on_pick = false, focus = -1;
      save_hidden();
      break;
    case T_SHOW: {
      // The last one showing stays.
      const uint8_t next = static_cast<uint8_t>(hidden ^ 1 << t.index);
      if (next == (1 << tt::kGenres) - 1) return true;
      hidden = next;
      use_visible();
      save_hidden();
      break;
    }
    case T_ASK:
      if (onepage())
        tt::consultOpse(oracle, rng, t.index == tt::kOpseOdds ? tt::Opse::How : tt::Opse::Ask, t.index);
      else if (recluse())
        tt::consultRecluse(oracle, rng, t.index);
      else
        oracle.odds = static_cast<tt::Odds>(t.index), tt::consult(oracle, rng, tt::Kind::Ask);
      break;
    case T_ROLL:
      if (onepage())
        tt::consultOpse(oracle, rng, static_cast<tt::Opse>(t.index), 1);
      else
        tt::consult(oracle, rng, static_cast<tt::Kind>(t.index));
      break;
    case T_AGAIN:
      again();
      break;
    case T_LOG:
      on_log = true, log_page = 0, focus = -1;
      return true;
    case T_BACK:
      on_log = on_pick = false, focus = -1;
      return true;
    case T_CLEAR:
      oracle.len = 0, log_page = 0, focus = -1;
      break;
    case T_PAGE:
      ++log_page;
      return true;
  }
  save();
  return true;
}

}  // namespace

int oracle_text_read(uint32_t offset, void* out, int n) {
  return dat_len ? dsn_fs_read_at(dat_path, dat_len, offset, out, n) : -1;
}

namespace {
// Whether oracle.dat is there and is the one this app was built with.
bool tables_ok() {
  char magic[8];
  return oracle_text_read(0, magic, 8) == 8 && std::memcmp(magic, "DSNORT1", 8) == 0;
}

// Without its tables the oracle has nothing to say: it says so and waits for
// Back.
int missing_tables() {
  dsn_clear();
  ui::init();
  ui::bar("Oracle");
  ui::paragraph(ui::GUTTER, ui::content_top() + ui::lh_body, ui::w - 2 * ui::GUTTER,
                "The oracle's tables are missing. Copy oracle.dat into this app's folder on the card, beside app.bin.",
                DSN_FONT_BODY, 0, 6, DSN_ALIGN_CENTER);
  ui::describe(0, 0, ui::w, ui::h, "status\nmissing oracle.dat");
  dsn_button_hints("Exit\n\n\n", 4);
  dsn_refresh();
  for (;;)
    if (DSN_EV_TYPE(dsn_wait_event()) == DSN_EV_BACK) return 0;
}
}  // namespace

int main() {
  dsn_device_info info;
  std::memset(&info, 0, sizeof info);
  dsn_device(&info, sizeof info);
  w = dsn_screen_width();
  h = dsn_screen_height();
  hint_h = info.hint_height;
  has_buttons = info.has_buttons;
  lh_small = dsn_line_height(DSN_FONT_SMALL);
  lh_body = dsn_line_height(DSN_FONT_BODY);
  lh_title = dsn_line_height(DSN_FONT_TITLE);
  bar_h = lh_body + 16;

  load_or_start();
  if (!tables_ok()) return missing_tables();
  draw();
  for (;;) {
    const int e = dsn_wait_event(), type = DSN_EV_TYPE(e);
    if (type == DSN_EV_BACK) {
      if (!on_log && !on_pick) return 0;
      on_log = on_pick = false, focus = -1;
    } else if (type == DSN_EV_PREV && ntargets) {
      focus = (focus + ntargets - 1) % ntargets;
    } else if (type == DSN_EV_NEXT && ntargets) {
      focus = (focus + 1) % ntargets;
    } else if (type == DSN_EV_CONFIRM && ntargets) {
      press(targets[focus]);
    } else if (type == DSN_EV_TAP) {
      const int x = DSN_EV_X(e), y = DSN_EV_Y(e);
      int hit = -1;
      for (int i = 0; i < ntargets && hit < 0; ++i)
        if (x >= targets[i].x && x < targets[i].x + targets[i].w && y >= targets[i].y &&
            y < targets[i].y + targets[i].h)
          hit = i;
      if (hit < 0) continue;
      press(targets[hit]);
    } else {
      continue;
    }
    draw();
  }
}
