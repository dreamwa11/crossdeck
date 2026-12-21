// Dice: a pool of up to twelve dice rolled together. Tap a kind to add one,
// tap a die in the tray to take it away, Roll for the total; the six totals
// before it read underneath. With the total off each kind is shown by itself,
// for games that set one kind against another. A port of CrossDeck's Tabletop Dice, in its
// artwork and its number faces.
//
// Touch: tap. Buttons: Prev/Next move between the kinds, the dice in the
// tray, Total, Clear and Roll; Confirm presses; Back leaves. Saved in the app's own
// folder.
#include "dessen.h"
#include "dice_art.h"
#include "dice_core.h"

#define GUTTER 16
#define GAP 8
#define MAX_TARGETS (DICE_KINDS + DICE_MAX + 3)

enum { T_KIND, T_DIE, T_CLEAR, T_ROLL, T_TOTAL };

typedef struct {
  int16_t x, y, w, h;
  uint8_t kind, index;
} target;

static dice_pool pool;
static dice_apart apart;
static int w, h, hint_h, has_buttons;
static int lh_small, lh_body, lh_title, bar_h;
static target targets[MAX_TARGETS];
static int ntargets, focus = -1;  // -1: on Roll, wherever it lands

static char save_path[160];
static int save_len;
static char apart_path[160];
static int apart_len;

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

static char* put_num(char* p, unsigned n) {
  char tmp[10];
  int len = 0;
  do tmp[len++] = (char)('0' + n % 10);
  while (n /= 10);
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

static void add_target(int x, int y, int bw, int bh, int kind, int index) {
  if (ntargets == MAX_TARGETS) return;
  target* t = &targets[ntargets++];
  t->x = (int16_t)x, t->y = (int16_t)y, t->w = (int16_t)bw, t->h = (int16_t)bh;
  t->kind = (uint8_t)kind, t->index = (uint8_t)index;
}

static void ring_if_focused(int radius) {
  const target* t = &targets[ntargets - 1];
  if (has_buttons && (ntargets - 1 == focus || (focus < 0 && t->kind == T_ROLL)))
    dsn_stroke(t->x - 4, t->y - 4, t->w + 8, t->h + 8, DSN_BLACK, 2, radius + 4, DSN_CORNERS_ALL);
}

// ---- CrossDeck's art and faces ----------------------------------------------------

typedef struct {
  const uint8_t* bits;
  int size;
} die_art;

static die_art die_picture(int kind, int big) {
  static const die_art large[DICE_KINDS] = {{art_d4_96, 96},  {art_d6_96, 96},  {art_d8_96, 96},  {art_d10_96, 96},
                                            {art_d12_96, 96}, {art_d20_96, 96}, {art_d100_96, 96}};
  static const die_art small[DICE_KINDS] = {{art_d4_48, 48},  {art_d6_48, 48},  {art_d8_48, 48},  {art_d10_48, 48},
                                            {art_d12_48, 48}, {art_d20_48, 48}, {art_d100_48, 48}};
  kind = kind >= 0 && kind < DICE_KINDS ? kind : 1;
  return big ? large[kind] : small[kind];
}

// The picture in an s x s box: its own size if s is, scaled otherwise.
static void put_die(int kind, int x, int y, int s) {
  const die_art a = die_picture(kind, s >= 72);
  dsn_bitmap(x, y, s, s, a.bits, (a.size + 7) / 8 * a.size, a.size, a.size, DSN_BITMAP_MASK,
             s == a.size ? DSN_BITMAP_CENTER : DSN_BITMAP_STRETCH, DSN_BLACK, 0);
}

static const art_glyph* glyph(const art_glyph* set, int count, char c) {
  for (int i = 0; i < count; ++i)
    if (set[i].ch == c) return &set[i];
  return 0;
}

// `s` centred in the box, its digits from one of CrossDeck's faces, at
// scale16/16 of the face's size.
static void glyph_run(const art_glyph* set, int count, const char* s, int x, int y, int bw, int bh, int scale16) {
  int adv = 0;
  for (const char* c = s; *c; ++c) {
    const art_glyph* g = glyph(set, count, *c);
    if (g) adv += g->advance16;
  }
  const art_glyph* zero = glyph(set, count, '0');
  const int cap = (zero ? zero->top : 0) * scale16 / 16;
  int pen16 = (x + (bw - adv * scale16 / 256) / 2) * 16;
  const int base = y + (bh + cap) / 2;
  for (; *s; ++s) {
    const art_glyph* g = glyph(set, count, *s);
    if (!g) continue;
    const int gw = g->w * scale16 / 16, gh = g->h * scale16 / 16;
    dsn_bitmap(pen16 / 16 + g->left * scale16 / 16, base - g->top * scale16 / 16, gw < 1 ? 1 : gw, gh < 1 ? 1 : gh,
               g->bits, (g->w + 7) / 8 * g->h, g->w, g->h, DSN_BITMAP_MASK,
               scale16 == 16 ? DSN_BITMAP_CENTER : DSN_BITMAP_STRETCH, DSN_BLACK, 0);
    pen16 += g->advance16 * scale16 / 16;
  }
}

// ---- saving --------------------------------------------------------------------

static void save(void) {
  if (!save_len) return;
  uint8_t buf[DICE_SAVE_BYTES];
  const int n = dice_save(&pool, buf, sizeof buf);
  if (n) dsn_fs_write(save_path, save_len, buf, n);
}

static void save_apart(void) {
  if (apart_len) dsn_fs_write(apart_path, apart_len, &apart, sizeof apart);
}

static void load_apart(int dir_len) {
  for (int i = 0; i < dir_len; ++i) apart_path[i] = save_path[i];
  apart_len = (int)(put_str(apart_path + dir_len, "/apart.bin") - apart_path);
  static dice_apart got;
  if (dsn_fs_read(apart_path, apart_len, &got, sizeof got) == (int)sizeof got && dice_apart_ok(&got)) apart = got;
}

static void load_or_start(void) {
  int n = dsn_fs_app_dir(save_path, sizeof save_path - 12);
  if (n > 0 && n < (int)sizeof save_path - 12) {
    load_apart(n);
    char* p = save_path + n;
    p = put_str(p, "/dice.bin");
    save_len = (int)(p - save_path);
    uint8_t buf[DICE_SAVE_BYTES + 1];
    const int got = dsn_fs_read(save_path, save_len, buf, sizeof buf);
    if (got > 0 && dice_load(&pool, buf, got)) return;
  }
  dice_start(&pool, dsn_random());
  save();
}

// ---- drawing -------------------------------------------------------------------

static int capsule_w(const char* label) {
  const int tw = text_w(label, DSN_FONT_BODY, DSN_TEXT_BOLD) + 2 * GUTTER;
  return tw < bar_h ? bar_h : tw;
}

// A capsule: outlined, solid when primary, grey when it can do nothing.
static void capsule(int x, int y, int bw, int bh, const char* label, int kind, int primary, int enabled) {
  const int r = bh / 2;
  if (enabled) add_target(x, y, bw, bh, kind, 0);
  if (primary && enabled) {
    dsn_fill_round(x, y, bw, bh, DSN_BLACK, r, DSN_CORNERS_ALL);
  } else {
    dsn_fill_round(x, y, bw, bh, DSN_WHITE, r, DSN_CORNERS_ALL);
    dsn_stroke(x, y, bw, bh, enabled ? DSN_BLACK : DSN_LIGHT_GRAY, 2, r, DSN_CORNERS_ALL);
  }
  text(x, y + (bh - lh_body) / 2, bw, lh_body, label, DSN_FONT_BODY, DSN_ALIGN_CENTER,
       DSN_TEXT_BOLD | (primary && enabled ? DSN_TEXT_INVERTED : 0));
  if (enabled) ring_if_focused(r);
  char report[64], *p = put_str(report, "button\n");
  p = put_str(p, label);
  if (primary) p = put_str(p, "\nstyle=prominent");
  if (!enabled) p = put_str(p, "\nstate=disabled");
  *p = 0;
  describe(x, y, bw, bh, report);
}

// The dice by kind: each kind's values over its name, a rule between kinds, as
// large as the row lets them be. `size` 0 is CrossDeck's number face, then
// Dessen's own.
static int number_w(int size, const char* s) {
  if (size) return text_w(s, size == 1 ? DSN_FONT_TITLE : size == 2 ? DSN_FONT_BODY : DSN_FONT_SMALL, DSN_TEXT_BOLD);
  int adv = 0;
  for (; *s; ++s) {
    const art_glyph* g = glyph(art_toybox_44, ART_TOYBOX_44_GLYPHS, *s);
    if (g) adv += g->advance16;
  }
  return adv / 16;
}

static void draw_groups(int x, int y, int bw, int bh) {
  char num[4], name[8];
  int size = 0, gap = 0, space = 0, all = 0;
  int wide[DICE_KINDS];
  for (size = 0; size < 4; ++size) {
    gap = size == 0 ? 44 : size == 1 ? 32 : 20;
    space = size == 0 ? 20 : size == 1 ? 14 : 8;
    all = 0;
    for (int k = 0; k < DICE_KINDS; ++k) {
      wide[k] = 0;
      for (int i = 0; i < pool.count; ++i) {
        if (pool.pick[i] != k) continue;
        *put_num(num, pool.value[i]) = 0;
        wide[k] += (wide[k] ? space : 0) + number_w(size, num);
      }
      if (!wide[k]) continue;
      const int c = dice_count_of(&pool, k);
      char* p = name;
      if (c > 1) p = put_num(p, (unsigned)c);
      *put_str(p, dice_name(k)) = 0;
      const int nw = text_w(name, size == 3 ? DSN_FONT_SMALL : DSN_FONT_BODY, 0);
      if (nw > wide[k]) wide[k] = nw;
      all += (all ? gap : 0) + wide[k];
    }
    if (all <= bw || size == 3) break;
  }
  int gx = x + (bw - all) / 2, first = 1;
  for (int k = 0; k < DICE_KINDS; ++k) {
    if (!wide[k]) continue;
    if (!first) {
      dsn_line(gx + gap / 2, y + 8, gx + gap / 2, y + bh + lh_body - 4, 2, DSN_LIGHT_GRAY);
      gx += gap;
    }
    first = 0;
    int sum = 0;
    for (int pass = 0; pass < 2; ++pass) {
      int nx = gx + (wide[k] - sum) / 2, any = 0;
      for (int i = 0; i < pool.count; ++i) {
        if (pool.pick[i] != k) continue;
        *put_num(num, pool.value[i]) = 0;
        const int nw = number_w(size, num);
        if (any) nx += space, sum += pass ? 0 : space;
        any = 1;
        if (!pass) {
          sum += nw;
          continue;
        }
        const int font = size == 1 ? DSN_FONT_TITLE : size == 2 ? DSN_FONT_BODY : DSN_FONT_SMALL;
        const int lh = size == 1 ? lh_title : size == 2 ? lh_body : lh_small;
        if (size)
          text(nx, y + (bh - lh) / 2, nw + 2, lh, num, font, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
        else
          glyph_run(art_toybox_44, ART_TOYBOX_44_GLYPHS, num, nx, y, nw, bh, 16);
        nx += nw;
      }
    }
    const int c = dice_count_of(&pool, k);
    char* p = name;
    if (c > 1) p = put_num(p, (unsigned)c);
    *put_str(p, dice_name(k)) = 0;
    const int lh = size == 3 ? lh_small : lh_body;
    text(gx - 2, y + bh, wide[k] + 4, lh, name, size == 3 ? DSN_FONT_SMALL : DSN_FONT_BODY, DSN_ALIGN_CENTER, 0);
    gx += wide[k];
  }
}

static void draw(void) {
  dsn_clear();
  ntargets = 0;
  const int left = GUTTER, right = w - GUTTER, top = 8;

  // The bar.
  const int cw = capsule_w("Clear");
  const int cx = right - cw;
  const char* total_label = apart.apart ? "Total Off" : "Total On";
  const int tw = capsule_w(total_label), tx = cx - GAP - tw;
  const int label_w = text_w("Dice", DSN_FONT_BODY, DSN_TEXT_BOLD);
  text(left, top + (bar_h - lh_body) / 2, label_w, lh_body, "Dice", DSN_FONT_BODY, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  char detail[16], *p = put_num(detail, pool.count);
  p = put_str(p, pool.count == 1 ? " die" : " dice");
  *p = 0;
  text(left + label_w + GAP, top + (bar_h - lh_body) / 2, tx - GAP - left - label_w - GAP, lh_body, detail,
       DSN_FONT_BODY, DSN_ALIGN_LEFT, 0);
  const int rule_y = top + bar_h + GAP;
  dsn_line(0, rule_y, w - 1, rule_y, 2, DSN_BLACK);

  // The kinds, in CrossDeck's small art: tap one to add it. A badge counts
  // what is in the pool.
  const int kinds_y = rule_y + GUTTER;
  int cell = (right - left - (DICE_KINDS - 1) * GAP) / DICE_KINDS;
  if (cell > 96) cell = 96;
  const int pic = cell - 10 >= 48 ? 48 : cell - 10;
  const int kind_h = pic + 6 + lh_small + 4;
  const int row_w = DICE_KINDS * cell + (DICE_KINDS - 1) * GAP;
  for (int k = 0; k < DICE_KINDS; ++k) {
    const int x = (w - row_w) / 2 + k * (cell + GAP);
    add_target(x, kinds_y, cell, kind_h, T_KIND, k);
    dsn_fill_round(x, kinds_y, cell, kind_h, DSN_WHITE, 10, DSN_CORNERS_ALL);
    dsn_stroke(x, kinds_y, cell, kind_h, DSN_BLACK, 2, 10, DSN_CORNERS_ALL);
    put_die(k, x + (cell - pic) / 2, kinds_y + 6, pic);
    text(x, kinds_y + 6 + pic, cell, lh_small, dice_name(k), DSN_FONT_SMALL, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
    const int c = dice_count_of(&pool, k);
    if (c) {
      const int b = lh_small + 4;
      char n[4];
      *put_num(n, (unsigned)c) = 0;
      dsn_fill_round(x + cell - b + 6, kinds_y - 8, b, b, DSN_BLACK, b / 2, DSN_CORNERS_ALL);
      text(x + cell - b + 6, kinds_y - 8 + (b - lh_small) / 2, b, lh_small, n, DSN_FONT_SMALL, DSN_ALIGN_CENTER,
           DSN_TEXT_BOLD | DSN_TEXT_INVERTED);
    }
    ring_if_focused(10);
    char report[48];
    p = put_str(report, "button\nAdd ");
    p = put_str(p, dice_name(k));
    p = put_str(p, "\ncount=");
    p = put_num(p, (unsigned)c);
    *p = 0;
    describe(x, kinds_y, cell, kind_h, report);
  }

  // The line: Roll, the one next step.
  const int bottom = h - hint_h - GUTTER;
  const int roll_y = bottom - bar_h;
  const int pw = right - left > 360 ? 360 : right - left;

  // The earlier totals, newest first, over the line.
  const int earlier_y = roll_y - GAP - lh_body;
  const int before = apart.apart ? apart.len : pool.totals_len;
  if (before && apart.apart) {
    // As many as fit on a line, the newest first.
    char line[8 + DICE_HISTORY * (DICE_GROUP_BYTES + 4)];
    char* end = put_str(line, "Earlier:");
    for (int i = apart.len - 1; i >= 0; --i) {
      p = put_str(put_str(end, i == apart.len - 1 ? " " : "    "), apart.past[i]);
      *p = 0;
      if (i < apart.len - 1 && text_w(line, DSN_FONT_BODY, 0) > right - left) {
        *end = 0;
        break;
      }
      end = p;
    }
    const int small = text_w(line, DSN_FONT_BODY, 0) > right - left;
    text(left, earlier_y, right - left, lh_body, line, small ? DSN_FONT_SMALL : DSN_FONT_BODY, DSN_ALIGN_CENTER, 0);
  } else if (before) {
    char line[64];
    p = put_str(line, "Earlier:");
    for (int i = pool.totals_len - 1; i >= 0; --i) {
      p = put_str(p, " ");
      p = put_num(p, pool.totals[i]);
    }
    *p = 0;
    text(left, earlier_y, right - left, lh_body, line, DSN_FONT_BODY, DSN_ALIGN_CENTER, 0);
  }

  // The total and what made it.
  const int result_y = kinds_y + kind_h + GUTTER;
  const art_glyph* zero = glyph(art_toybox_44, ART_TOYBOX_44_GLYPHS, '0');
  const int total_h = (zero ? zero->top : lh_title) + 16;
  char f[40];
  dice_formula(&pool, f, sizeof f);
  if (pool.count == 0) {
    text(left, result_y, right - left, lh_title, "Pick Some Dice", DSN_FONT_TITLE, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
    text(left, result_y + lh_title, right - left, lh_body, "Tap a die above to add it.", DSN_FONT_BODY,
         DSN_ALIGN_CENTER, 0);
  } else if (pool.rolled && apart.apart) {
    draw_groups(left, result_y, right - left, total_h);
    char report[16 + DICE_GROUP_BYTES];
    p = put_str(report, "dice\n");
    p += dice_grouped(&pool, p, DICE_GROUP_BYTES);
    *p = 0;
    describe(left, result_y, right - left, total_h + lh_body, report);
  } else if (pool.rolled) {
    char total[8];
    *put_num(total, (unsigned)dice_total(&pool)) = 0;
    glyph_run(art_toybox_44, ART_TOYBOX_44_GLYPHS, total, left, result_y, right - left, total_h, 16);
    char report[32];
    p = put_str(report, "total\n");
    p = put_str(p, total);
    *p = 0;
    describe(left, result_y, right - left, total_h, report);
  } else {
    text(left, result_y + (total_h - lh_title) / 2, right - left, lh_title, f, DSN_FONT_TITLE, DSN_ALIGN_CENTER,
         DSN_TEXT_BOLD);
  }
  const int sub_y = result_y + total_h;
  if (pool.count && !(pool.rolled && apart.apart)) {
    text(left, sub_y, right - left, lh_body, pool.rolled ? f : "Tap Roll.", DSN_FONT_BODY, DSN_ALIGN_CENTER, 0);
  }

  // The tray: each die in CrossDeck's large art with its face; tap one to
  // take it away. Four to a row, as large as the room allows, up to 96px.
  const int tray_top = sub_y + lh_body + GUTTER;
  const int tray_bottom = (before ? earlier_y : roll_y) - GAP;
  if (pool.count) {
    const int per_row = pool.count < 4 ? pool.count : (w > h ? 6 : 4);
    const int rows = (pool.count + per_row - 1) / per_row;
    int s = (tray_bottom - tray_top - (rows - 1) * GAP) / rows;
    const int across = (right - left - (per_row - 1) * GAP) / per_row;
    if (s > across) s = across;
    if (s > 96) s = 96;
    for (int i = 0; i < pool.count; ++i) {
      const int row = i / per_row, col = i % per_row;
      const int in_row = pool.count - row * per_row < per_row ? pool.count - row * per_row : per_row;
      const int x = (w - (in_row * s + (in_row - 1) * GAP)) / 2 + col * (s + GAP);
      const int y = tray_top + row * (s + GAP);
      add_target(x, y, s, s, T_DIE, i);
      put_die(pool.pick[i], x, y, s);
      char v[4];
      if (pool.rolled)
        *put_num(v, pool.value[i]) = 0;
      else
        v[0] = '?', v[1] = 0;
      // The d4's middle sits low and narrow: its number lower down, as in
      // CrossDeck.
      const int drop = pool.pick[i] == 0 ? 11 * s / 96 : 0;
      glyph_run(art_toybox_20, ART_TOYBOX_20_GLYPHS, v, x, y + drop, s, s, s >= 72 ? 16 : 16 * s / 96 + 4);
      ring_if_focused(8);
      char report[40];
      p = put_str(report, "die\n");
      p = put_str(p, dice_name(pool.pick[i]));
      p = put_str(p, "\nface=");
      p = put_str(p, v);
      *p = 0;
      describe(x, y, s, s, report);
    }
  }

  capsule(tx, top, tw, bar_h, total_label, T_TOTAL, 0, 1);
  capsule(cx, top, cw, bar_h, "Clear", T_CLEAR, 0, pool.count > 0);
  capsule((w - pw) / 2, roll_y, pw, bar_h, "Roll", T_ROLL, 1, pool.count > 0);

  if (focus >= ntargets) focus = ntargets - 1;
  if (focus < 0) {
    for (int i = 0; i < ntargets; ++i)
      if (targets[i].kind == T_ROLL) focus = i;
    if (focus < 0) focus = ntargets - 1;  // no Roll to press: the last there is
  }
  static const char* const say[5] = {"Add", "Remove", "Clear", "Roll", "Change"};
  char hints[48];
  p = put_str(hints, "Exit\n");
  p = put_str(p, ntargets ? say[targets[focus].kind] : "");
  p = put_str(p, "\nPrevious\nNext");
  dsn_button_hints(hints, (int)(p - hints));
  dsn_refresh();
}

static void press(const target* t) {
  if (t->kind == T_KIND)
    dice_add(&pool, t->index);
  else if (t->kind == T_DIE)
    dice_remove(&pool, t->index);
  else if (t->kind == T_TOTAL)
    apart.apart = !apart.apart, save_apart();
  else if (t->kind == T_CLEAR)
    dice_clear(&pool), apart.len = 0, save_apart();
  else
    dice_keep(&apart, &pool), save_apart(), dice_roll(&pool);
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
  lh_title = dsn_line_height(DSN_FONT_TITLE);
  bar_h = lh_body + 16;

  load_or_start();
  draw();
  for (;;) {
    const int e = dsn_wait_event(), type = DSN_EV_TYPE(e);
    if (type == DSN_EV_BACK) return 0;
    if (type == DSN_EV_PREV && ntargets) {
      focus = (focus + ntargets - 1) % ntargets;
    } else if (type == DSN_EV_NEXT && ntargets) {
      focus = (focus + 1) % ntargets;
    } else if (type == DSN_EV_CONFIRM && ntargets) {
      press(&targets[focus]);
    } else if (type == DSN_EV_TAP) {
      const int x = DSN_EV_X(e), y = DSN_EV_Y(e);
      int hit = -1;
      for (int i = 0; i < ntargets && hit < 0; ++i)
        if (x >= targets[i].x && x < targets[i].x + targets[i].w && y >= targets[i].y &&
            y < targets[i].y + targets[i].h)
          hit = i;
      if (hit < 0) continue;
      press(&targets[hit]);
    } else {
      continue;
    }
    draw();
  }
}
