// Dice: a pool of up to twelve dice rolled together. Tap a kind to add one,
// tap a die in the tray to take it away, Roll for the total; the rolls before it
// read underneath, and Log has the last fifty, each die and its face. With the
// total off each kind is shown by itself, for games that set one kind against
// another. A port of CrossDeck's Tabletop Dice, in its
// artwork and its number faces.
//
// Touch: tap. Buttons: Prev/Next move between the kinds, the dice in the
// tray, Log, Total, Clear and Roll; Confirm presses; Back leaves, from the log
// back to the dice first. Saved in the app's own folder.
#include "dessen.h"
#include "dice_art.h"
#include "dice_core.h"

#define GUTTER 16
#define GAP 8
#define MAX_TARGETS (DICE_KINDS + DICE_MAX + 4)

enum { T_KIND, T_DIE, T_CLEAR, T_ROLL, T_TOTAL, T_LOG, T_BACK, T_WIPE, T_TURN };

typedef struct {
  int16_t x, y, w, h;
  uint8_t kind, index;
} target;

static dice_pool pool;
static uint8_t apart;  // 1: each kind by itself, no total
static dice_log past;
static int in_log, page, pages;
static int w, h, hint_h, has_buttons;
static int lh_small, lh_body, lh_title, bar_h;
static target targets[MAX_TARGETS];
static int ntargets, focus = -1;  // -1: on Roll, or the log's one key

static char save_path[160];
static int save_len;
static char apart_path[160];
static int apart_len;
static char log_path[160];
static int log_len;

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

// The control in focus, by what it does: keys come and go before it.
static int on_kind = T_ROLL, on_index;

static void ring_if_focused(int radius) {
  const target* t = &targets[ntargets - 1];
  if (has_buttons && t->kind == on_kind && t->index == on_index)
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

static void save_log(void) {
  if (log_len) dsn_fs_write(log_path, log_len, &past, sizeof past);
}

static void load_rest(int dir_len) {
  for (int i = 0; i < dir_len; ++i) apart_path[i] = log_path[i] = save_path[i];
  apart_len = (int)(put_str(apart_path + dir_len, "/apart.bin") - apart_path);
  log_len = (int)(put_str(log_path + dir_len, "/log.bin") - log_path);
  // Its first byte: before the log, the earlier rolls followed it.
  uint8_t on;
  if (dsn_fs_read_at(apart_path, apart_len, 0, &on, 1) == 1 && on == 1) apart = 1;
  if (dsn_fs_read(log_path, log_len, &past, sizeof past) != (int)sizeof past || !dice_log_ok(&past)) past.len = 0;
}

static void load_or_start(void) {
  int n = dsn_fs_app_dir(save_path, sizeof save_path - 12);
  if (n > 0 && n < (int)sizeof save_path - 12) {
    load_rest(n);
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

// One roll of the log: its total large, then the dice it was over what each one
// came up, or beside it on a wide screen. Without totals the faces lead.
static int row_h(void) {
  const int two = lh_body + lh_small, one = w > h ? lh_body : two > lh_title ? two : lh_title;
  return one + GAP;
}

static void left_text(int x, int y, int bw, const char* s, int bold) {
  const int small = text_w(s, DSN_FONT_BODY, bold ? DSN_TEXT_BOLD : 0) > bw;
  text(x, y + (small ? (lh_body - lh_small) / 2 : 0), bw, small ? lh_small : lh_body, s,
       small ? DSN_FONT_SMALL : DSN_FONT_BODY, DSN_ALIGN_LEFT, bold ? DSN_TEXT_BOLD : 0);
}

static void roll_row(const dice_entry* e, int x, int y, int bw, int rule) {
  static dice_pool d;
  char f[56], faces[DICE_GROUP_BYTES], total[8];
  dice_of(e, &d);
  dice_formula(&d, f, sizeof f);
  dice_grouped(&d, faces, sizeof faces);
  *put_num(total, (unsigned)dice_total(&d)) = 0;
  const int rh = row_h() - GAP, wide = w > h;
  int tx = x;
  if (!apart) {
    const int font = wide ? DSN_FONT_BODY : DSN_FONT_TITLE, lh = wide ? lh_body : lh_title;
    const int tw = text_w("1200", font, DSN_TEXT_BOLD) + GAP;
    text(x, y + (rh - lh) / 2, tw, lh, total, font, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
    tx += tw;
  }
  const int room = x + bw - tx;
  if (wide) {
    // Side by side: the faces, then the dice they are.
    const int half = room / 2;
    left_text(tx, y, half - GAP, faces, 1);
    left_text(tx + half, y, room - half, f, 0);
  } else {
    left_text(tx, y, room, faces, 1);
    text(tx, y + lh_body, room, lh_small, f, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0);
  }
  if (rule) dsn_line(x, y + rh + GAP / 2, x + bw - 1, y + rh + GAP / 2, 1, DSN_LIGHT_GRAY);
  char report[160], *p = put_str(put_str(report, "roll\n"), f);
  p = put_str(put_str(p, "\nfaces="), faces);
  if (!apart) p = put_str(put_str(p, "\ntotal="), total);
  *p = 0;
  describe(x, y, bw, rh, report);
}

static void draw_dice(void) {
  const int left = GUTTER, right = w - GUTTER, top = 8;

  // The bar.
  const int cw = capsule_w("Clear");
  const int cx = right - cw;
  const int gw = capsule_w("Log");
  const char* total_label = apart ? "Total Off" : "Total On";
  const int tw = capsule_w(total_label), tx = cx - GAP - tw, gx = tx - GAP - gw;
  const int label_w = text_w("Dice", DSN_FONT_BODY, DSN_TEXT_BOLD);
  text(left, top + (bar_h - lh_body) / 2, label_w, lh_body, "Dice", DSN_FONT_BODY, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  char detail[16], *p = put_num(detail, pool.count);
  p = put_str(p, pool.count == 1 ? " die" : " dice");
  *p = 0;
  // The badges count them too, so it goes when the bar is narrow.
  const int room = gx - GAP - left - label_w - GAP;
  if (text_w(detail, DSN_FONT_BODY, 0) <= room)
    text(left + label_w + GAP, top + (bar_h - lh_body) / 2, room, lh_body, detail, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0);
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

  // The rolls before, newest first, over the line: the tray leaves room for one,
  // and more go in what it does not use.
  const int newest = past.len - 1 - dice_shown(&past, &pool);
  const int row = row_h();
  const int earlier_y = roll_y - GAP - row;

  // The total and what made it.
  const int result_y = kinds_y + kind_h + GUTTER;
  const art_glyph* zero = glyph(art_toybox_44, ART_TOYBOX_44_GLYPHS, '0');
  const int total_h = (zero ? zero->top : lh_title) + 16;
  char f[56];
  dice_formula(&pool, f, sizeof f);
  if (pool.count == 0) {
    text(left, result_y, right - left, lh_title, "Pick Some Dice", DSN_FONT_TITLE, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
    text(left, result_y + lh_title, right - left, lh_body, "Tap a die above to add it.", DSN_FONT_BODY,
         DSN_ALIGN_CENTER, 0);
  } else if (pool.rolled && apart) {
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
  if (pool.count && !(pool.rolled && apart)) {
    text(left, sub_y, right - left, lh_body, pool.rolled ? f : "Tap Roll.", DSN_FONT_BODY, DSN_ALIGN_CENTER, 0);
  }

  // The tray: each die in CrossDeck's large art with its face; tap one to
  // take it away. Four to a row, as large as the room allows, up to 96px.
  const int tray_top = sub_y + lh_body + GUTTER;
  const int tray_bottom = (newest >= 0 ? earlier_y : roll_y) - GAP;
  int tray_end = tray_top - GUTTER;
  if (pool.count) {
    const int per_row = pool.count < 4 ? pool.count : (w > h ? 6 : 4);
    const int rows = (pool.count + per_row - 1) / per_row;
    int s = (tray_bottom - tray_top - (rows - 1) * GAP) / rows;
    const int across = (right - left - (per_row - 1) * GAP) / per_row;
    if (s > across) s = across;
    if (s > 96) s = 96;
    tray_end = tray_top + rows * (s + GAP) - GAP;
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

  if (newest >= 0) {
    int n = (roll_y - GAP - tray_end - GAP) / row;
    if (n < 1) n = 1;
    if (n > newest + 1) n = newest + 1;
    const int first = tray_end + GAP + n * row <= roll_y - GAP ? tray_end + GAP : earlier_y;
    for (int i = 0; i < n; ++i) roll_row(&past.roll[newest - i], left, first + i * row, right - left, i + 1 < n);
  }

  capsule(gx, top, gw, bar_h, "Log", T_LOG, 0, past.len > 0);
  capsule(tx, top, tw, bar_h, total_label, T_TOTAL, 0, 1);
  capsule(cx, top, cw, bar_h, "Clear", T_CLEAR, 0, pool.count > 0);
  capsule((w - pw) / 2, roll_y, pw, bar_h, "Roll", T_ROLL, 1, pool.count > 0);

}

// Every roll kept, a page at a time.
static void draw_log(void) {
  const int left = GUTTER, right = w - GUTTER, top = 8;
  add_target(left - 4, top, bar_h, bar_h, T_BACK, 0);
  const int ax = left + bar_h / 2 - 6, ay = top + bar_h / 2, a = bar_h / 5;
  dsn_line(ax + a / 2, ay - a, ax - a / 2, ay, 3, DSN_BLACK);
  dsn_line(ax - a / 2, ay, ax + a / 2, ay + a, 3, DSN_BLACK);
  ring_if_focused(bar_h / 2);
  describe(left - 4, top, bar_h, bar_h, "button\nBack");
  const int cw = capsule_w("Clear"), rule_y = top + bar_h + GAP;
  const int label_w = text_w("Dice Log", DSN_FONT_BODY, DSN_TEXT_BOLD);
  text(left + bar_h, top + (bar_h - lh_body) / 2, label_w, lh_body, "Dice Log", DSN_FONT_BODY, DSN_ALIGN_LEFT,
       DSN_TEXT_BOLD);
  dsn_line(0, rule_y, w - 1, rule_y, 2, DSN_BLACK);

  const int list_y = rule_y + GUTTER, turn_y = h - hint_h - GUTTER - bar_h;
  int fit = (turn_y - GAP - list_y) / row_h();
  if (fit < 1) fit = 1;
  pages = (past.len + fit - 1) / fit;
  if (page >= pages) page = 0;
  char detail[16], *p = detail;
  if (pages > 1) p = put_str(put_num(p, (unsigned)page + 1), "/"), p = put_num(p, (unsigned)pages);
  else p = put_num(p, past.len);
  *p = 0;
  text(left + bar_h + label_w + GAP, top + (bar_h - lh_body) / 2, 80, lh_body, detail, DSN_FONT_BODY, DSN_ALIGN_LEFT,
       0);
  if (!past.len)
    text(left, list_y + (turn_y - list_y) / 2 - lh_body, right - left, lh_body, "Nothing rolled yet.", DSN_FONT_BODY,
         DSN_ALIGN_CENTER, 0);
  for (int i = 0; i < fit; ++i) {
    const int at = past.len - 1 - page * fit - i;
    if (at < 0) break;
    roll_row(&past.roll[at], left, list_y + i * row_h(), right - left, i + 1 < fit && at > 0);
  }
  capsule(right - cw, top, cw, bar_h, "Clear", T_WIPE, 0, past.len > 0);
  const int pw = right - left > 360 ? 360 : right - left;
  capsule((w - pw) / 2, turn_y, pw, bar_h, pages < 2 ? "Done" : page + 1 < pages ? "Next Page" : "First Page", T_TURN,
          1, 1);
}

static void draw(void) {
  // Focus stays on its control while that is there to press.
  if (focus < 0) {
    on_kind = in_log ? T_TURN : T_ROLL, on_index = 0;
  } else if (focus < ntargets) {
    on_kind = targets[focus].kind, on_index = targets[focus].index;
  }
  if (!in_log) {
    if (on_kind == T_DIE && on_index >= pool.count) on_index = pool.count - 1;
    if (!pool.count && (on_kind == T_DIE || on_kind == T_CLEAR || on_kind == T_ROLL)) on_kind = T_TOTAL, on_index = 0;
  }
  dsn_clear();
  ntargets = 0;
  if (in_log)
    draw_log();
  else
    draw_dice();

  focus = ntargets - 1;
  for (int i = 0; i < ntargets; ++i)
    if (targets[i].kind == on_kind && targets[i].index == on_index) focus = i;
  static const char* const say[9] = {"Add", "Remove", "Clear", "Roll", "Change", "Log", "Back", "Clear", "Turn"};
  char hints[48], *p = put_str(hints, in_log ? "Back\n" : "Exit\n");
  const int kind = ntargets ? targets[focus].kind : T_ROLL;
  p = put_str(p, !ntargets ? "" : kind == T_TURN && pages < 2 ? "Done" : say[kind]);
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
    apart = !apart, save_apart();
  else if (t->kind == T_LOG)
    in_log = 1, page = 0, focus = -1;
  else if (t->kind == T_BACK || (t->kind == T_TURN && pages < 2))
    in_log = 0, focus = -1;
  else if (t->kind == T_TURN)
    page = (page + 1) % pages;
  else if (t->kind == T_WIPE)
    past.len = 0, page = 0, focus = -1, save_log();
  else if (t->kind == T_CLEAR)
    dice_clear(&pool);
  else
    dice_roll(&pool), dice_keep(&past, &pool), save_log();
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
    if (type == DSN_EV_BACK) {
      if (!in_log) return 0;
      in_log = 0, focus = -1;
      draw();
      continue;
    }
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
