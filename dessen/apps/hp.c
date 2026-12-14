// Hit Points: one counter, two or three (you and up to two foes). Each is a
// band with -1 and -5 on the left, +1 and +5 on the right, its name above the
// number (tap it to rename) and its starting value below (tap it for the next
// usual one). With one counter, the line under them reads its latest changes.
// A port of CrossDeck's Tabletop Hit Points, in CrossDeck's own number faces.
//
// Touch: tap. Buttons: Prev/Next move between everything that can be pressed,
// Confirm presses it, Back leaves. Saved in the app's own folder.
#include "dessen.h"
#include "hp_art.h"
#include "hp_core.h"

#define GUTTER 16
#define GAP 8
#define MAX_TARGETS 24

enum { T_ADD, T_NAME, T_START, T_RESET_ONE, T_COUNTERS, T_RESET };

typedef struct {
  int16_t x, y, w, h;
  uint8_t kind, which;
  int8_t delta;
  const char* label;  // what the key hint calls it
} target;

static hp_state hp;
static int w, h, hint_h, has_buttons;
static int lh_small, lh_body, bar_h;
static target targets[MAX_TARGETS];
static int ntargets, focus;

static char save_path[160];
static int save_len;

// ---- small helpers (no libc) ---------------------------------------------------

static int str_len(const char* s) {
  int n = 0;
  while (s[n]) ++n;
  return n;
}

static char* put_str(char* p, const char* s) {
  while (*s) *p++ = *s++;
  return p;
}

static char* put_int(char* p, int v) {
  char tmp[8];
  int len = 0;
  unsigned u = (unsigned)(v < 0 ? -v : v);
  if (v < 0) *p++ = '-';
  do tmp[len++] = (char)('0' + u % 10);
  while (u /= 10);
  while (len) *p++ = tmp[--len];
  return p;
}

static int text_w(const char* s, int font, int flags) {
  return (int)(dsn_measure_text(s, str_len(s), font, flags) >> 16);
}

static void text(int x, int y, int bw, int bh, const char* s, int font, int align, int flags) {
  dsn_text_box(x, y, bw, bh, s, str_len(s), font, align, 1, flags);
}

static void describe(int x, int y, int bw, int bh, const char* report) {
  dsn_describe(x, y, bw, bh, report, str_len(report));
}

static void add_target(int x, int y, int bw, int bh, int kind, int which, int delta, const char* label) {
  if (ntargets == MAX_TARGETS) return;
  target* t = &targets[ntargets++];
  t->x = (int16_t)x, t->y = (int16_t)y, t->w = (int16_t)bw, t->h = (int16_t)bh;
  t->kind = (uint8_t)kind, t->which = (uint8_t)which, t->delta = (int8_t)delta, t->label = label;
}

// A ring round whatever the buttons path has in focus: the target just added.
static void ring_if_focused(int radius) {
  const target* t = &targets[ntargets - 1];
  if (has_buttons && ntargets - 1 == focus)
    dsn_stroke(t->x - 4, t->y - 4, t->w + 8, t->h + 8, DSN_BLACK, 2, radius + 4, DSN_CORNERS_ALL);
}

// ---- CrossDeck's number faces ---------------------------------------------------
//
// hp_art.h holds the digits, minus and plus of CrossDeck's toybox faces
// (Rubik): toybox_64 is its Huge, toybox_44 its Large, toybox_30 its Display.

typedef struct {
  const art_glyph* glyphs;
  int count;
  int cap;  // how far a digit rises above the baseline
} face;

static const art_glyph* glyph(face f, char c) {
  for (int i = 0; i < f.count; ++i)
    if (f.glyphs[i].ch == c) return &f.glyphs[i];
  return 0;
}

static int run_w16(face f, const char* s) {
  int adv = 0;
  for (; *s; ++s) {
    const art_glyph* g = glyph(f, *s);
    if (g) adv += g->advance16;
  }
  return adv;
}

// Draws `s` centred in the box, at `scale16`/16 of the face's size.
static void glyph_run(face f, const char* s, int x, int y, int bw, int bh, int scale16, int color) {
  const int width = run_w16(f, s) * scale16 / 256;
  const int cap = f.cap * scale16 / 16;
  int pen16 = (x + (bw - width) / 2) * 16;
  const int base = y + (bh + cap) / 2;
  for (; *s; ++s) {
    const art_glyph* g = glyph(f, *s);
    if (!g) continue;
    const int gw = g->w * scale16 / 16, gh = g->h * scale16 / 16;
    const int gx = pen16 / 16 + g->left * scale16 / 16, gy = base - g->top * scale16 / 16;
    dsn_bitmap(gx, gy, gw < 1 ? 1 : gw, gh < 1 ? 1 : gh, g->bits, (g->w + 7) / 8 * g->h, g->w, g->h, DSN_BITMAP_MASK,
               scale16 == 16 ? DSN_BITMAP_CENTER : DSN_BITMAP_STRETCH, color, 0);
    pen16 += g->advance16 * scale16 / 16;
  }
}

static face make_face(const art_glyph* glyphs, int count, char cap_from) {
  face f = {glyphs, count, 0};
  const art_glyph* g = glyph(f, cap_from);
  f.cap = g ? g->top : 1;
  return f;
}
static face huge(void) { return make_face(art_toybox_64, ART_TOYBOX_64_GLYPHS, '0'); }
static face large(void) { return make_face(art_toybox_44, ART_TOYBOX_44_GLYPHS, '0'); }
static face display(void) { return make_face(art_toybox_30, ART_TOYBOX_30_GLYPHS, '5'); }

// The largest of Huge and Large (CrossDeck's two), at a whole multiple
// where the box has room, that fits; shrunk below Large's own size only when
// even that does not fit.
static void big_number(const char* s, int x, int y, int bw, int bh) {
  const face faces[2] = {huge(), large()};
  for (int i = 0; i < 2; ++i) {
    const int width = run_w16(faces[i], s) / 16, cap = faces[i].cap;
    if (width <= bw && cap <= bh) {
      int k = bw / (width ? width : 1);
      if (bh / cap < k) k = bh / cap;
      if (k > 3) k = 3;
      glyph_run(faces[i], s, x, y, bw, bh, 16 * k, DSN_BLACK);
      return;
    }
  }
  const face f = faces[1];
  const int width = run_w16(f, s) / 16;
  int k16 = bw * 16 / (width ? width : 1);
  if (bh * 16 / f.cap < k16) k16 = bh * 16 / f.cap;
  glyph_run(f, s, x, y, bw, bh, k16 < 4 ? 4 : k16, DSN_BLACK);
}

// ---- saving --------------------------------------------------------------------

static void save(void) {
  if (!save_len) return;
  uint8_t buf[HP_SAVE_BYTES];
  const int n = hp_save(&hp, buf, sizeof buf);
  if (n) dsn_fs_write(save_path, save_len, buf, n);
}

static void load_or_start(void) {
  hp_init(&hp);
  int n = dsn_fs_app_dir(save_path, sizeof save_path - 10);
  if (n > 0 && n < (int)sizeof save_path - 10) {
    char* p = save_path + n;
    p = put_str(p, "/hp.bin");
    save_len = (int)(p - save_path);
    uint8_t buf[HP_SAVE_BYTES + 1];
    const int got = dsn_fs_read(save_path, save_len, buf, sizeof buf);
    if (got > 0 && hp_load(&hp, buf, got)) return;
  }
  save();
}

// ---- drawing -------------------------------------------------------------------

static int capsule_w(const char* label) {
  const int tw = text_w(label, DSN_FONT_BODY, DSN_TEXT_BOLD) + 2 * GUTTER;
  return tw < bar_h ? bar_h : tw;
}

static void capsule_said(int x, int y, int bw, int bh, const char* label, const char* said, int kind, int which,
                         const char* hint);
static void capsule(int x, int y, int bw, int bh, const char* label, int kind, int which, const char* hint) {
  capsule_said(x, y, bw, bh, label, label, kind, which, hint);
}

// `said` is what the button is called where the screen is read (a counter's
// own Reset says whose); `label` what it shows.
static void capsule_said(int x, int y, int bw, int bh, const char* label, const char* said, int kind, int which,
                         const char* hint) {
  add_target(x, y, bw, bh, kind, which, 0, hint);
  const int r = bh / 2;
  dsn_fill_round(x, y, bw, bh, DSN_WHITE, r, DSN_CORNERS_ALL);
  dsn_stroke(x, y, bw, bh, DSN_BLACK, 2, r, DSN_CORNERS_ALL);
  text(x, y + (bh - lh_body) / 2, bw, lh_body, label, DSN_FONT_BODY, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
  ring_if_focused(r);
  char report[64], *p = put_str(report, "button\n");
  p = put_str(p, said);
  *p = 0;
  describe(x, y, bw, bh, report);
}

// A key, as CrossDeck draws it: minus solid ink, plus outlined; its label in
// CrossDeck's Large (for 1) or Display (for 5) face.
static void key(int x, int y, int bw, int bh, int which, int delta) {
  static const char* const hints[4] = {"-1", "+1", "-5", "+5"};
  const int idx = (delta > 0) + (delta == 5 || delta == -5 ? 2 : 0);
  add_target(x, y, bw, bh, T_ADD, which, delta, hints[idx]);
  const int solid = delta < 0;
  if (solid) {
    dsn_fill_round(x, y, bw, bh, DSN_BLACK, 8, DSN_CORNERS_ALL);
  } else {
    dsn_fill_round(x, y, bw, bh, DSN_WHITE, 8, DSN_CORNERS_ALL);
    dsn_stroke(x, y, bw, bh, DSN_BLACK, 2, 8, DSN_CORNERS_ALL);
  }
  const face f = delta == 1 || delta == -1 ? large() : display();
  const int width = run_w16(f, hints[idx]) / 16;
  int k16 = 16;
  if (width > bw - 8) k16 = (bw - 8) * 16 / width;
  if (f.cap * k16 / 16 > bh - 8) k16 = (bh - 8) * 16 / f.cap;
  glyph_run(f, hints[idx], x, y, bw, bh, k16, solid ? DSN_WHITE : DSN_BLACK);
  ring_if_focused(8);
  char report[48], *p = put_str(report, "button\n");
  p = put_str(p, hints[idx]);
  p = put_str(p, which == 0 ? " You" : which == 1 ? " Foe" : " Foe 2");
  *p = 0;
  describe(x, y, bw, bh, report);
}

static void band(int c, int x, int y, int bw, int bh) {
  dsn_stroke(x, y, bw, bh, DSN_BLACK, 2, 10, DSN_CORNERS_ALL);
  const int pad = GAP;
  int side = bw / 4;
  if (side < bar_h) side = bar_h;
  if (side > 160) side = 160;
  const int lx = x + pad, rx = x + bw - pad - side;
  const int mx = lx + side + GAP, mw = rx - GAP - mx;
  // The name sits over the number, between the keys, as in CrossDeck; in a
  // band too narrow for that (three side by side on a small panel) it takes
  // a row of its own across the top.
  const int reset_w0 = hp.shown > 1 ? capsule_w("Reset") : 0;
  const int name_row = hp.shown > 1 && mw < 2 * reset_w0 + GAP;
  const int keys_top = name_row ? y + pad + bar_h + GAP : y + pad;
  const int five_h = bar_h;
  const int y5 = y + bh - pad - five_h;
  const int one_h = y5 - GAP - keys_top;
  // Keys in focus order: -1, +1, -5, +5.
  key(lx, keys_top, side, one_h, c, -1);
  key(rx, keys_top, side, one_h, c, 1);
  key(lx, y5, side, five_h, c, -5);
  key(rx, y5, side, five_h, c, 5);

  // The name (tapped to rename), with several counters its own Reset beside
  // it; the number; the start below.
  const int nx = name_row ? lx : mx, nw_all = name_row ? bw - 2 * pad : mw;
  const char* name = hp_shown_name(&hp, c);
  int reset_w = reset_w0;
  if (reset_w > nw_all / 2) reset_w = nw_all / 2;
  const int name_w = hp.shown > 1 ? nw_all - reset_w - GAP : nw_all;
  add_target(nx, y + pad, name_w, bar_h, T_NAME, c, 0, "Rename");
  text(nx, y + pad + (bar_h - lh_body) / 2, name_w, lh_body, name, DSN_FONT_BODY,
       hp.shown > 1 ? DSN_ALIGN_LEFT : DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
  ring_if_focused(6);
  {
    char report[48], *p = put_str(report, "text\n");
    p = put_str(p, name);
    p = put_str(p, "\nrole=name");
    *p = 0;
    describe(nx, y + pad, name_w, bar_h, report);
  }

  char start[24], *p = put_str(start, "Start ");
  p = put_int(p, hp.start[c]);
  *p = 0;
  capsule(mx, y5, mw, five_h, start, T_START, c, "Next Start");
  if (hp.shown > 1) {
    char said[32];
    p = put_str(said, "Reset ");
    p = put_str(p, name);
    *p = 0;
    capsule_said(nx + nw_all - reset_w, y + pad, reset_w, bar_h, "Reset", said, T_RESET_ONE, c, "Reset");
  }

  char value[8];
  p = put_int(value, hp.value[c]);
  *p = 0;
  const int ny = name_row ? keys_top : y + pad + bar_h + GAP, nh = y5 - GAP - ny;
  big_number(value, mx, ny, mw, nh);
  char report[48];
  p = put_str(report, "counter\n");
  p = put_str(p, name);
  p = put_str(p, "\nvalue=");
  p = put_int(p, hp.value[c]);
  *p = 0;
  describe(mx, ny, mw, nh, report);
}

static void draw(void) {
  dsn_clear();
  ntargets = 0;
  const int left = GUTTER, right = w - GUTTER, top = 8;

  // The bar.
  const char* more = hp.shown < HP_COUNTERS ? "Add Foe" : "One Counter";
  const int mw = capsule_w(more), rw = capsule_w("Reset");
  const int rx = right - rw, mx = rx - GAP - mw;
  text(left, top + (bar_h - lh_body) / 2, mx - GAP - left, lh_body, "Hit Points", DSN_FONT_BODY, DSN_ALIGN_LEFT,
       DSN_TEXT_BOLD);
  const int rule_y = top + bar_h + GAP;
  dsn_line(0, rule_y, w - 1, rule_y, 2, DSN_BLACK);

  // The line under the bands.
  const int bottom = h - hint_h - GUTTER;
  const int line_y = bottom - lh_body;
  char line[96];
  if (hp.shown == 1 && hp.changes) {
    char* p = put_str(line, "Changes: ");
    hp_changes_line(&hp, p, (int)(sizeof line - (p - line)));
  } else if (hp.shown == 1) {
    hp_changes_line(&hp, line, sizeof line);  // "No changes yet."
  } else {
    put_str(line, "Tap a name to rename it.")[0] = 0;
  }
  text(left, line_y, right - left, lh_body, line, DSN_FONT_BODY, DSN_ALIGN_CENTER, 0);

  // The bands: stacked, or side by side on a wide screen.
  const int ct = rule_y + GUTTER, cb = line_y - GAP;
  const int n = hp.shown;
  const int across = w > h && n > 1;
  for (int c = 0; c < n; ++c) {
    if (across) {
      const int bw = (right - left - (n - 1) * GAP) / n;
      band(c, left + c * (bw + GAP), ct, bw, cb - ct);
    } else {
      const int bh = (cb - ct - (n - 1) * GAP) / n;
      band(c, left, ct + c * (bh + GAP), right - left, bh);
    }
  }

  // The bar's actions last in the focus order, after the bands.
  capsule(mx, top, mw, bar_h, more, T_COUNTERS, 0, hp.shown < HP_COUNTERS ? "Add Foe" : "One");
  capsule(rx, top, rw, bar_h, "Reset", T_RESET, 0, "Reset All");

  if (focus >= ntargets) focus = 0;
  char hints[64], *p = put_str(hints, "Exit\n");
  p = put_str(p, targets[focus].label);
  p = put_str(p, "\nPrevious\nNext");
  dsn_button_hints(hints, (int)(p - hints));
  dsn_refresh();
}

static void rename(int which) {
  char name[HP_NAME_BYTES * 2];
  const char prompt[] = "Name This Counter";
  const int n = dsn_text_input(prompt, sizeof prompt - 1, name, sizeof name - 1);
  if (n < 0) return;  // cancelled
  hp_name(&hp, which, name, n);
}

static void press(const target* t) {
  switch (t->kind) {
    case T_ADD:
      hp_add(&hp, t->which, t->delta);
      break;
    case T_NAME:
      rename(t->which);
      break;
    case T_START:
      hp_next_start(&hp, t->which);
      break;
    case T_RESET_ONE:
      hp_reset_one(&hp, t->which);
      break;
    case T_COUNTERS:
      hp_cycle_shown(&hp);
      break;
    case T_RESET:
      hp_reset(&hp);
      break;
  }
  save();
}

int main(void) {
  dsn_device_info info;
  for (int i = 0; i < (int)sizeof info; ++i) ((char*)&info)[i] = 0;
  dsn_device(&info, sizeof info);
  w = dsn_screen_width();
  h = dsn_screen_height();
  hint_h = info.hint_height;
  has_buttons = info.has_buttons;
  lh_small = dsn_line_height(DSN_FONT_SMALL);
  lh_body = dsn_line_height(DSN_FONT_BODY);
  bar_h = lh_body + 16;

  load_or_start();
  draw();
  for (;;) {
    const int e = dsn_wait_event(), type = DSN_EV_TYPE(e);
    if (type == DSN_EV_BACK) return 0;
    if (type == DSN_EV_PREV) {
      focus = (focus + ntargets - 1) % ntargets;
    } else if (type == DSN_EV_NEXT) {
      focus = (focus + 1) % ntargets;
    } else if (type == DSN_EV_CONFIRM) {
      press(&targets[focus]);
    } else if (type == DSN_EV_TAP) {
      const int x = DSN_EV_X(e), y = DSN_EV_Y(e);
      int hit = -1;
      for (int i = 0; i < ntargets && hit < 0; ++i)
        if (x >= targets[i].x && x < targets[i].x + targets[i].w && y >= targets[i].y &&
            y < targets[i].y + targets[i].h)
          hit = i;
      if (hit < 0) continue;
      focus = hit;
      press(&targets[hit]);
    } else {
      continue;
    }
    draw();
  }
}
