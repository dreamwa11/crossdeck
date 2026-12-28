#pragma once
// What every C++ app here draws with: text that wraps, capsules and keys that
// are tap targets and focus stops, the bar along the top, and the loop that
// turns taps and buttons into presses. One copy, so the apps look and behave
// alike: Dessen's screen standards (a bar `line_height(BODY) + 16` tall from
// 8 px down, a rule under it, one solid primary button, targets at least the
// bar's height) are kept here rather than in each app.
//
// The focus is kept by what a target does (its kind and index), not by where
// it is in the list, so it stays put when a key appears or goes.
#include <cctype>
#include <cstdio>
#include <cstring>

#include "dessen.h"

namespace ui {

constexpr int GUTTER = 16;
constexpr int GAP = 8;
constexpr int MAX_TARGETS = 64;
constexpr int MAX_LINES = 24;
constexpr int BACK = 250;  // the kind of the bar's back arrow

struct Target {
  int16_t x, y, w, h;
  uint8_t kind, index;
  bool focusable;  // false: tap only, skipped by Previous and Next
};

inline int w, h, hint_h, has_buttons, has_touch;
inline int lh_small, lh_body, lh_title, bar_h;
inline Target targets[MAX_TARGETS];
inline int ntargets, focus = -1;  // -1: wherever the screen says it starts
inline int want_kind = -1, want_index;

inline void init() {
  dsn_device_info info;
  std::memset(&info, 0, sizeof info);
  dsn_device(&info, sizeof info);
  w = dsn_screen_width();
  h = dsn_screen_height();
  hint_h = info.hint_height;
  has_buttons = info.has_buttons;
  has_touch = info.has_touch;
  lh_small = dsn_line_height(DSN_FONT_SMALL);
  lh_body = dsn_line_height(DSN_FONT_BODY);
  lh_title = dsn_line_height(DSN_FONT_TITLE);
  bar_h = lh_body + 16;
}

// The top of the content under the bar, and the y of a line of buttons along
// the bottom (above the button hints, if the board shows any).
inline int content_top() { return 8 + bar_h + GAP + GUTTER; }
inline int line_y() { return h - hint_h - GUTTER - bar_h; }

// ---- text ----------------------------------------------------------------------

inline int text_w(const char* s, int font, int flags) {
  return static_cast<int>(dsn_measure_text(s, static_cast<int>(std::strlen(s)), font, flags) >> 16);
}

inline void text(int x, int y, int bw, int bh, const char* s, int font, int align, int flags) {
  dsn_text_box(x, y, bw, bh, s, static_cast<int>(std::strlen(s)), font, align, 1, flags);
}

inline void describe(int x, int y, int bw, int bh, const char* report) {
  dsn_describe(x, y, bw, bh, report, static_cast<int>(std::strlen(report)));
}

// A report's `key=value` line, the value cut to what a report may hold and
// never inside a character; nothing for an empty value.
inline int add_prop(char* report, int n, int size, const char* key, const char* value) {
  if (!value[0]) return n;
  int len = static_cast<int>(std::strlen(value));
  if (len > DSN_DESCRIBE_VALUE_MAX) {
    len = DSN_DESCRIBE_VALUE_MAX;
    while (len > 0 && (static_cast<unsigned char>(value[len]) & 0xC0) == 0x80) --len;
  }
  const int more = std::snprintf(report + n, size - n, "\n%s=%.*s", key, len, value);
  return more > 0 && more < size - n ? n + more : n;
}

// CrossDeck labels things in capitals; here they are in Title Case. A word in
// `keep` (space-separated, such as "NPC") stays as it is.
inline void title_case(const char* in, char* out, int size, const char* keep = "") {
  int n = 0;
  bool start = true;
  while (*in && n + 1 < size) {
    const char c = *in;
    const bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    if (start && letter && *keep) {
      int len = 0;
      while ((in[len] >= 'A' && in[len] <= 'Z') || (in[len] >= 'a' && in[len] <= 'z')) ++len;
      for (const char* k = keep; *k;) {
        int kl = 0;
        while (k[kl] && k[kl] != ' ') ++kl;
        if (kl == len && std::strncmp(k, in, len) == 0) {
          for (int i = 0; i < len && n + 1 < size; ++i) out[n++] = in[i];
          in += len;
          start = false;
          goto next;
        }
        k += kl;
        while (*k == ' ') ++k;
      }
    }
    out[n++] = static_cast<char>(!letter ? c : start ? std::toupper(c) : std::tolower(c));
    start = !letter && c != '\'';
    ++in;
  next:;
  }
  out[n] = 0;
}

// Greedy word wrap into at most `max` lines of `width`. Returns the number of
// lines it needs (which may be more than `max`); `starts`/`lens` hold the
// first `max`. Breaks only at spaces and newlines, so a multi-byte character
// is never cut.
inline int wrap(const char* s, int font, int flags, int width, int max, int* starts, int* lens) {
  const int n = static_cast<int>(std::strlen(s));
  int lines = 0, i = 0;
  while (i < n) {
    while (i < n && s[i] == ' ') ++i;
    if (i >= n) break;
    if (s[i] == '\n') {
      if (lines < max) starts[lines] = i, lens[lines] = 0;
      ++lines, ++i;
      continue;
    }
    int end = i, fit = -1;
    while (end <= n) {
      int next = end;
      while (next < n && s[next] != ' ' && s[next] != '\n') ++next;
      const int len = next - i;
      if (len > 0 && static_cast<int>(dsn_measure_text(s + i, len, font, flags) >> 16) > width && fit >= 0) break;
      fit = next;
      if (next >= n || s[next] == '\n') break;
      end = next + 1;
    }
    if (lines < max) starts[lines] = i, lens[lines] = fit - i;
    ++lines;
    i = fit;
    if (i < n && s[i] == '\n') ++i;
  }
  return lines;
}

inline int lines_for(const char* s, int font, int flags, int width) {
  int starts[1], lens[1];
  return wrap(s, font, flags, width, 0, starts, lens);
}

// Wrapped text, at most `max` lines from the top left, aligned within
// `width`; an ellipsis where it is cut. Returns the height used.
inline int paragraph(int x, int y, int width, const char* s, int font, int flags, int max, int align = DSN_ALIGN_LEFT) {
  static int starts[MAX_LINES], lens[MAX_LINES];
  if (max > MAX_LINES) max = MAX_LINES;
  if (max < 1) return 0;
  const int need = wrap(s, font, flags, width, max, starts, lens);
  const int shown = need < max ? need : max;
  const int lh = dsn_line_height(font);
  for (int l = 0; l < shown; ++l) {
    if (l == shown - 1 && need > shown) {
      char cut[200];
      std::snprintf(cut, sizeof cut, "%.*s...", lens[l] > 180 ? 180 : lens[l], s + starts[l]);
      text(x, y + l * lh, width, lh, cut, font, align, flags);
    } else {
      dsn_text_box(x, y + l * lh, width, lh, s + starts[l], lens[l], font, align, 1, flags);
    }
  }
  return shown * lh;
}

// The biggest of the fonts given that `s` fits in `width` on one line; the
// last one when none does.
inline int fit_font(const char* s, int width, int flags, int a, int b, int c = -1) {
  if (text_w(s, a, flags) <= width) return a;
  if (c < 0 || text_w(s, b, flags) <= width) return b;
  return c;
}

// A number up to 4294967295 (a saved seed), read without a long overflowing:
// a long is 32 bits here, so strtol would clamp anything past 2^31.
inline bool read_u32(const char*& p, uint32_t& out) {
  while (*p == ' ') ++p;
  if (*p < '0' || *p > '9') return false;
  uint64_t v = 0;
  for (int n = 0; *p >= '0' && *p <= '9'; ++p, ++n) {
    if (n == 10) return false;
    v = v * 10 + static_cast<uint64_t>(*p - '0');
  }
  if (v > 0xFFFFFFFFu) return false;
  out = static_cast<uint32_t>(v);
  return true;
}

// ---- targets ---------------------------------------------------------------------

inline void add_target(int x, int y, int bw, int bh, int kind, int index, bool focusable = true) {
  if (ntargets == MAX_TARGETS) return;
  Target* t = &targets[ntargets++];
  t->x = static_cast<int16_t>(x), t->y = static_cast<int16_t>(y);
  t->w = static_cast<int16_t>(bw), t->h = static_cast<int16_t>(bh);
  t->kind = static_cast<uint8_t>(kind), t->index = static_cast<uint8_t>(index);
  t->focusable = focusable;
  if (focusable && kind == want_kind && index == want_index) focus = ntargets - 1;
}

// The focus ring, round the target just added, when it has the focus.
inline void ring_if_focused(int radius) {
  const Target* t = &targets[ntargets - 1];
  if (has_buttons && ntargets - 1 == focus)
    dsn_stroke(t->x - 4, t->y - 4, t->w + 8, t->h + 8, DSN_BLACK, 2, radius + 4, DSN_CORNERS_ALL);
}

inline int capsule_w(const char* label) {
  const int tw = text_w(label, DSN_FONT_BODY, DSN_TEXT_BOLD) + 2 * GUTTER;
  return tw < bar_h ? bar_h : tw;
}

// A capsule: outlined, solid when primary, grey when it can do nothing.
// `say` is what it reports, when the label alone does not say it.
inline void capsule(int x, int y, int bw, int bh, const char* label, int kind, int index, bool primary,
                    bool enabled = true, const char* say = nullptr) {
  const int r = bh / 2;
  if (enabled) add_target(x, y, bw, bh, kind, index);
  if (primary && enabled) {
    dsn_fill_round(x, y, bw, bh, DSN_BLACK, r, DSN_CORNERS_ALL);
  } else {
    dsn_fill_round(x, y, bw, bh, DSN_WHITE, r, DSN_CORNERS_ALL);
    dsn_stroke(x, y, bw, bh, enabled ? DSN_BLACK : DSN_LIGHT_GRAY, 2, r, DSN_CORNERS_ALL);
  }
  const int font = fit_font(label, bw - 12, DSN_TEXT_BOLD, DSN_FONT_BODY, DSN_FONT_SMALL);
  const int lh = font == DSN_FONT_BODY ? lh_body : lh_small;
  text(x + 4, y + (bh - lh) / 2, bw - 8, lh, label, font, DSN_ALIGN_CENTER,
       DSN_TEXT_BOLD | (primary && enabled ? DSN_TEXT_INVERTED : 0));
  if (enabled) ring_if_focused(r);
  char report[128];
  std::snprintf(report, sizeof report, "button\n%s%s%s", say ? say : label, primary ? "\nstyle=prominent" : "",
                enabled ? "" : "\nstate=disabled");
  describe(x, y, bw, bh, report);
}

// A key on a grid: a rounded box, solid when `on`, with one line or two, its
// edge grey when it can do nothing.
inline void key(int x, int y, int bw, int bh, const char* top, const char* bottom, int kind, int index, bool on,
                const char* say, bool enabled = true) {
  if (enabled) add_target(x, y, bw, bh, kind, index);
  dsn_fill_round(x, y, bw, bh, on ? DSN_BLACK : DSN_WHITE, 10, DSN_CORNERS_ALL);
  dsn_stroke(x, y, bw, bh, enabled ? DSN_BLACK : DSN_LIGHT_GRAY, 2, 10, DSN_CORNERS_ALL);
  const int inv = on ? DSN_TEXT_INVERTED : 0;
  if (bottom) {
    const int y0 = y + (bh - lh_small - lh_body) / 2;
    text(x + 2, y0, bw - 4, lh_small, top, DSN_FONT_SMALL, DSN_ALIGN_CENTER, inv);
    text(x + 2, y0 + lh_small, bw - 4, lh_body, bottom, DSN_FONT_BODY, DSN_ALIGN_CENTER, DSN_TEXT_BOLD | inv);
  } else {
    const int font = fit_font(top, bw - 8, DSN_TEXT_BOLD, DSN_FONT_BODY, DSN_FONT_SMALL);
    const int lh = font == DSN_FONT_BODY ? lh_body : lh_small;
    text(x + 2, y + (bh - lh) / 2, bw - 4, lh, top, font, DSN_ALIGN_CENTER, DSN_TEXT_BOLD | inv);
  }
  if (enabled) ring_if_focused(10);
  char report[96];
  std::snprintf(report, sizeof report, "button\n%s%s", say,
                !enabled ? "\nstate=disabled"
                : on     ? "\nstate=selected"
                         : "");
  describe(x, y, bw, bh, report);
}

// Widths for a row of `n` keys that has `total` to share: the same for all,
// except that a key whose name needs more takes it from those with room to
// spare. A firmware's own fonts can be wider than the desktop runner's.
inline int key_need(const char* top) { return text_w(top, DSN_FONT_SMALL, 0) + 8; }
inline void share(int total, int n, const int* need, int* out) {
  const int each = total / n;
  int over = 0, spare = 0;
  for (int i = 0; i < n; ++i) (need[i] > each ? over : spare) += need[i] > each ? need[i] - each : each - need[i];
  for (int i = 0; i < n; ++i)
    out[i] = over == 0 || over > spare ? each
             : need[i] > each          ? need[i]
                                       : each - (over * (each - need[i]) + spare - 1) / spare;
}

// A plain tap target with no drawing of its own (a picture that does
// something when tapped). Not a focus stop when a key beside it does the same.
inline void hotspot(int x, int y, int bw, int bh, int kind, int index, const char* say, int radius = 10,
                    bool focusable = true) {
  add_target(x, y, bw, bh, kind, index, focusable);
  if (focusable) ring_if_focused(radius);
  char report[96];
  std::snprintf(report, sizeof report, "button\n%s", say);
  describe(x, y, bw, bh, report);
}

inline void section(int x, int y, int bw, const char* label) {
  text(x, y, bw, lh_small, label, DSN_FONT_SMALL, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
}

// The bar: a back arrow on a pushed screen, the label, a detail beside it in
// plain weight, and a rule under it. What goes on its right is the caller's,
// from `bar_right()` leftwards.
inline void bar(const char* label, const char* detail = nullptr, bool back = false) {
  const int top = 8;
  int x = GUTTER;
  if (back) {
    add_target(GUTTER - 4, top, bar_h, bar_h, BACK, 0);
    const int cx = GUTTER + bar_h / 2 - 6, cy = top + bar_h / 2, s = bar_h / 5;
    dsn_line(cx + s / 2, cy - s, cx - s / 2, cy, 3, DSN_BLACK);
    dsn_line(cx - s / 2, cy, cx + s / 2, cy + s, 3, DSN_BLACK);
    ring_if_focused(bar_h / 2);
    describe(GUTTER - 4, top, bar_h, bar_h, "button\nBack");
    x += bar_h;
  }
  const int lw = text_w(label, DSN_FONT_BODY, DSN_TEXT_BOLD);
  text(x, top + (bar_h - lh_body) / 2, lw, lh_body, label, DSN_FONT_BODY, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  if (detail && detail[0])
    text(x + lw + GAP, top + (bar_h - lh_body) / 2, w / 3, lh_body, detail, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0);
  dsn_line(0, top + bar_h + GAP, w - 1, top + bar_h + GAP, 2, DSN_BLACK);
}
inline int bar_right() { return w - GUTTER; }

// ---- the frame and the loop ----------------------------------------------------------

struct Screen {
  void (*paint)();                       // draws everything, adding targets
  void (*start)(int& kind, int& index);  // where the focus starts
  const char* (*confirm)(int kind);      // what Confirm does on a target of this kind
  const char* back;                      // what Back does: "Exit" or "Back"
};

inline void paint_once(const Screen& s) {
  dsn_clear();
  ntargets = 0;
  s.paint();
}

// Draws the screen with the focus where it was (by what it does), or where
// the screen starts it, or on the last target when what it was on has gone.
inline void frame(const Screen& s) {
  if (focus >= 0 && focus < ntargets) {
    want_kind = targets[focus].kind, want_index = targets[focus].index;
  } else {
    s.start(want_kind, want_index);
  }
  focus = -1;
  paint_once(s);
  if (focus < 0 && ntargets) {
    s.start(want_kind, want_index);
    paint_once(s);
    if (focus < 0) {
      int last = ntargets - 1;
      while (last > 0 && !targets[last].focusable) --last;
      want_kind = targets[last].kind, want_index = targets[last].index;
      paint_once(s);
    }
  }
  char hints[64];
  std::snprintf(hints, sizeof hints, "%s\n%s\nPrevious\nNext", s.back,
                ntargets && focus >= 0 ? s.confirm(targets[focus].kind) : "");
  dsn_button_hints(hints, static_cast<int>(std::strlen(hints)));
  dsn_refresh();
}

// Drops the focus, so the next frame starts it where the screen says.
inline void refocus() { focus = -1; }

inline int hit(int x, int y) {
  for (int i = ntargets - 1; i >= 0; --i)
    if (x >= targets[i].x && x < targets[i].x + targets[i].w && y >= targets[i].y && y < targets[i].y + targets[i].h)
      return i;
  return -1;
}

// What the loop hands an app: a target pressed (tap or Confirm), Back, or a
// long press on a target.
enum class Input { Press, Back, Hold };

enum class Got { Nothing, Moved, Input };

// Waits for one event: Nothing for one to ignore (a tap on nothing, a
// swipe), Moved when Previous or Next moved the focus (redraw), Input when
// `in` and `t` say what to do.
inline Got next_input(Input& in, Target& t) {
  const int e = dsn_wait_event(), type = DSN_EV_TYPE(e);
  if (type == DSN_EV_BACK) {
    in = Input::Back;
    return Got::Input;
  }
  if ((type == DSN_EV_PREV || type == DSN_EV_NEXT) && ntargets) {
    const int step = type == DSN_EV_PREV ? ntargets - 1 : 1;
    int f = focus < 0 ? 0 : focus;
    for (int tries = 0; tries < ntargets; ++tries) {
      f = (f + step) % ntargets;
      if (targets[f].focusable) break;
    }
    focus = f;
    return Got::Moved;
  }
  if (type == DSN_EV_CONFIRM && ntargets && focus >= 0) {
    in = Input::Press, t = targets[focus];
    return Got::Input;
  }
  if (type == DSN_EV_TAP || type == DSN_EV_LONG_PRESS) {
    const int i = hit(DSN_EV_X(e), DSN_EV_Y(e));
    if (i < 0) return Got::Nothing;
    in = type == DSN_EV_TAP ? Input::Press : Input::Hold, t = targets[i];
    return Got::Input;
  }
  return Got::Nothing;
}

}  // namespace ui
