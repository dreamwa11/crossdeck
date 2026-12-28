// Dice: a pool of up to twelve dice rolled together. Tap a kind to add one,
// tap a die in the tray to take it away, Roll for the total; the rolls before it
// read underneath, and Log has the last fifty, each die and its face. With the
// total off each kind is shown by itself, for games that set one kind against
// another. More has the dice that are not on the row: dF, d66 and any other
// size. A port of CrossDeck's Tabletop Dice, in its artwork and its number
// faces.
//
// Touch: tap. Buttons: Prev/Next move between the kinds, the dice in the
// tray, Log, Total, Clear and Roll; Confirm presses; Back leaves, from the log
// or More back to the dice first. Saved in the app's own folder.
#include "dessen.h"
#include "dice_art.h"
#include "dice_core.h"

#define GUTTER 16
#define GAP 8
#define MAX_TARGETS (DICE_KINDS + DICE_MAX + 5)

enum { T_KIND, T_DIE, T_CLEAR, T_ROLL, T_TOTAL, T_LOG, T_BACK, T_WIPE, T_TURN, T_MORE, T_QUICK, T_SIZE, T_OWN };

typedef struct {
  int16_t x, y, w, h;
  uint8_t kind, index;
} target;

static dice_pool pool;
static uint8_t apart;  // 1: each kind by itself, no total
static dice_log past;
static int in_log, in_more, page, pages;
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
  // A square for the two read off six-sided dice, a circle for any size without
  // a shape of its own.
  kind = kind < DICE_KINDS ? kind : dice_adds(kind) ? 6 : 1;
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

#define SPACE16 160  // CrossDeck's faces came without a space

// `s` centred in the box, its digits from one of CrossDeck's faces, at
// scale16/16 of the face's size.
static void glyph_run(const art_glyph* set, int count, const char* s, int x, int y, int bw, int bh, int scale16) {
  int adv = 0;
  for (const char* c = s; *c; ++c) {
    const art_glyph* g = glyph(set, count, *c);
    adv += g ? g->advance16 : *c == ' ' ? SPACE16 : 0;
  }
  const art_glyph* zero = glyph(set, count, '0');
  const int cap = (zero ? zero->top : 0) * scale16 / 16;
  int pen16 = (x + (bw - adv * scale16 / 256) / 2) * 16;
  const int base = y + (bh + cap) / 2;
  for (; *s; ++s) {
    const art_glyph* g = glyph(set, count, *s);
    if (!g) {
      if (*s == ' ') pen16 += SPACE16 * scale16 / 16;
      continue;
    }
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

static void load_log(void) {
  static uint8_t old[DICE_OLD_LOG];
  const int got = dsn_fs_read(log_path, log_len, &past, sizeof past);
  if (got == (int)sizeof old) {
    dsn_fs_read(log_path, log_len, old, sizeof old);
    dice_log_old(&past, old);
  }
  if ((got != (int)sizeof past && got != (int)sizeof old) || !dice_log_ok(&past)) past.len = 0;
}

static void load_rest(int dir_len) {
  for (int i = 0; i < dir_len; ++i) apart_path[i] = log_path[i] = save_path[i];
  apart_len = (int)(put_str(apart_path + dir_len, "/apart.bin") - apart_path);
  log_len = (int)(put_str(log_path + dir_len, "/log.bin") - log_path);
  // Its first byte: before the log, the earlier rolls followed it.
  uint8_t on;
  if (dsn_fs_read_at(apart_path, apart_len, 0, &on, 1) == 1 && on == 1) apart = 1;
  load_log();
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

// A line, or as small as it goes over several.
// `s` as it is when it fits in `width`, or without the spaces round each
// `sep` and with "1d6" as "d6", which is how a long roll is written by hand.
static const char* shorter(const char* s, char sep, int font, int flags, int width) {
  static char out[DICE_GROUP_BYTES > DICE_FORMULA_BYTES ? DICE_GROUP_BYTES : DICE_FORMULA_BYTES];
  if (text_w(s, font, flags) <= width) return s;
  int n = 0;
  for (int i = 0; s[i]; ++i) {
    if (s[i] == ' ' && (s[i + 1] == sep || (n && out[n - 1] == sep))) continue;
    if (s[i] == '1' && s[i + 1] == 'd' && (!n || out[n - 1] == sep)) continue;
    out[n++] = s[i];
  }
  out[n] = 0;
  return out;
}

static void line_or_more(int x, int y, int bw, int bh, const char* s, int font, int lines) {
  static const int fonts[] = {DSN_FONT_TITLE, DSN_FONT_BODY, DSN_FONT_SMALL};
  int i = font == DSN_FONT_TITLE ? 0 : 1;
  const int bold = i == 0 ? DSN_TEXT_BOLD : 0;
  while (i < 2 && text_w(s, fonts[i], bold) > bw) ++i;
  const int lh = i == 0 ? lh_title : i == 1 ? lh_body : lh_small;
  if (text_w(s, fonts[i], bold) <= bw)
    text(x, y + (bh - lh) / 2, bw, lh, s, fonts[i], DSN_ALIGN_CENTER, bold);
  else
    dsn_text_box(x, y, bw, lh_small * lines, s, str_len(s), DSN_FONT_SMALL, DSN_ALIGN_CENTER, lines, bold);
}

// A roll in its parts (dice_groups), each one's values over its name, a rule
// between them, as large as the row lets them be. `size` 0 is CrossDeck's
// number face, then Dessen's own.
static int number_w(int size, const char* s) {
  if (size) return text_w(s, size == 1 ? DSN_FONT_TITLE : size == 2 ? DSN_FONT_BODY : DSN_FONT_SMALL, DSN_TEXT_BOLD);
  int adv = 0;
  for (; *s; ++s) {
    const art_glyph* g = glyph(art_toybox_44, ART_TOYBOX_44_GLYPHS, *s);
    adv += g ? g->advance16 : *s == ' ' ? SPACE16 : 0;
  }
  return adv / 16;
}

// A part's name; `plain` dice in short for the ones that add up.
static void group_label(int i, int plain, char* out, int size) {
  if (plain && i == 0)
    *put_str(put_num(out, (unsigned)plain), " dice") = 0;
  else
    dice_group_name(&pool, !apart, i, out, size);
}

static void draw_groups(int x, int y, int bw, int bh) {
  static char value[DICE_GROUP_BYTES], name[DICE_FORMULA_BYTES];
  const int totals = !apart, parts = dice_groups(&pool, totals);
  int size = 0, gap = 0, all = bw + 1, brief = 0, small = 0, plain = 0;
  int wide[DICE_MAX];
  for (int i = 0; i < pool.count; ++i) plain += dice_adds(pool.pick[i]);
  // At each size the names in full, then small, then "9 dice" for the total's.
  for (int step = 0; step < 12 && all > bw; ++step) {
    size = step / 3, brief = step % 3 == 2, small = step % 3 == 1 || size == 3;
    if (brief && !(totals && plain)) continue;
    gap = size == 0 ? 44 : size == 1 ? 32 : 20;
    all = gap * (parts - 1);
    for (int i = 0; i < parts; ++i) {
      dice_group_value(&pool, totals, i, "  ", value, sizeof value);
      group_label(i, brief ? plain : 0, name, sizeof name);
      const int nw = text_w(name, small ? DSN_FONT_SMALL : DSN_FONT_BODY, 0);
      wide[i] = number_w(size, value) + 2;
      if (nw > wide[i]) wide[i] = nw;
      all += wide[i];
    }
  }
  if (all > bw) {
    // Too many kinds for a row: as a sentence.
    static char said[DICE_GROUP_BYTES + DICE_FORMULA_BYTES + DICE_MAX * 6];
    char* p = said;
    for (int i = 0; i < parts; ++i) {
      dice_group_value(&pool, totals, i, " ", value, sizeof value);
      dice_group_name(&pool, totals, i, name, sizeof name);
      if (i) p = put_str(p, ",  ");
      p = put_str(put_str(put_str(p, name), " = "), value);
    }
    *p = 0;
    const int lines = (bh + lh_body) / lh_small;
    dsn_text_box(x, y, bw, lines * lh_small, said, str_len(said), DSN_FONT_SMALL, DSN_ALIGN_CENTER, lines,
                 DSN_TEXT_BOLD);
    return;
  }
  const int font = size == 1 ? DSN_FONT_TITLE : size == 2 ? DSN_FONT_BODY : DSN_FONT_SMALL;
  const int lh = size == 1 ? lh_title : size == 2 ? lh_body : lh_small;
  int gx = x + (bw - all) / 2;
  for (int i = 0; i < parts; ++i) {
    if (i) {
      dsn_line(gx + gap / 2, y + 8, gx + gap / 2, y + bh + lh_body - 4, 2, DSN_LIGHT_GRAY);
      gx += gap;
    }
    dice_group_value(&pool, totals, i, "  ", value, sizeof value);
    group_label(i, brief ? plain : 0, name, sizeof name);
    if (size)
      text(gx - 2, y + (bh - lh) / 2, wide[i] + 4, lh, value, font, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
    else
      glyph_run(art_toybox_44, ART_TOYBOX_44_GLYPHS, value, gx, y, wide[i], bh, 16);
    text(gx - 2, y + bh, wide[i] + 4, small ? lh_small : lh_body, name, small ? DSN_FONT_SMALL : DSN_FONT_BODY,
         DSN_ALIGN_CENTER, 0);
    gx += wide[i];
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
  static char f[DICE_FORMULA_BYTES], faces[DICE_GROUP_BYTES], total[DICE_GROUP_BYTES];
  dice_of(e, &d);
  dice_formula(&d, f, sizeof f);
  dice_grouped(&d, faces, sizeof faces);
  dice_result(&d, 1, total, sizeof total);
  const int rh = row_h() - GAP, wide = w > h;
  int tx = x;
  if (!apart) {
    // A total in parts, "9 | +2 | 35", may take up to half the row.
    int font = wide ? DSN_FONT_BODY : DSN_FONT_TITLE, tw = text_w("1200", font, DSN_TEXT_BOLD) + GAP;
    if (text_w(total, font, DSN_TEXT_BOLD) + GAP > tw) {
      font = DSN_FONT_BODY;
      if (text_w(total, font, DSN_TEXT_BOLD) + GAP > bw / 2) font = DSN_FONT_SMALL;
      const int need = text_w(total, font, DSN_TEXT_BOLD) + GUTTER;
      if (need > tw) tw = need < bw / 2 ? need : bw / 2;
    }
    const int lh = font == DSN_FONT_TITLE ? lh_title : font == DSN_FONT_BODY ? lh_body : lh_small;
    text(x, y + (rh - lh) / 2, tw - GAP / 2, lh, total, font, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
    tx += tw;
  }
  const int room = x + bw - tx;
  if (wide) {
    // Side by side: the faces, then the dice they are.
    const int half = room / 2;
    left_text(tx, y, half - GAP, shorter(faces, '|', DSN_FONT_SMALL, DSN_TEXT_BOLD, half - GAP), 1);
    left_text(tx + half, y, room - half, shorter(f, '+', DSN_FONT_SMALL, 0, room - half), 0);
  } else {
    left_text(tx, y, room, shorter(faces, '|', DSN_FONT_SMALL, DSN_TEXT_BOLD, room), 1);
    text(tx, y + lh_body, room, lh_small, shorter(f, '+', DSN_FONT_SMALL, 0, room), DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0);
  }
  if (rule) dsn_line(x, y + rh + GAP / 2, x + bw - 1, y + rh + GAP / 2, 1, DSN_LIGHT_GRAY);
  static char report[2 * DICE_GROUP_BYTES + DICE_FORMULA_BYTES + 32];
  char* p = put_str(put_str(report, "roll\n"), f);
  p = put_str(put_str(p, "\nfaces="), faces);
  if (!apart) p = put_str(put_str(p, "\ntotal="), total);
  *p = 0;
  describe(x, y, bw, rh, report);
}

// How many of a kind are in the pool, on the corner of its key.
static void badge(int right, int y, int count) {
  if (!count) return;
  const int b = lh_small + 4;
  char n[4];
  *put_num(n, (unsigned)count) = 0;
  dsn_fill_round(right - b + 6, y - 8, b, b, DSN_BLACK, b / 2, DSN_CORNERS_ALL);
  text(right - b + 6, y - 8 + (b - lh_small) / 2, b, lh_small, n, DSN_FONT_SMALL, DSN_ALIGN_CENTER,
       DSN_TEXT_BOLD | DSN_TEXT_INVERTED);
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
  const int keys = DICE_KINDS + 1;
  // Closer together, in plain weight and with a shorter word where "more" would
  // not fit its key.
  const char* more_label = "more";
  int kgap = GAP, bold = DSN_TEXT_BOLD;
  int cell = (right - left - (keys - 1) * kgap) / keys;
  if (text_w(more_label, DSN_FONT_SMALL, bold) > cell - 4) {
    kgap = GAP / 2, bold = 0, more_label = "any";
    cell = (right - left - (keys - 1) * kgap) / keys;
  }
  if (cell > 96) cell = 96;
  const int pic = cell - 2 >= 48 ? 48 : cell - 2;
  const int kind_h = pic + 6 + lh_small + 4;
  const int row_w = keys * cell + (keys - 1) * kgap;
  int others = 0;
  for (int i = 0; i < pool.count; ++i) others += pool.pick[i] >= DICE_KINDS;
  for (int k = 0; k < keys; ++k) {
    const int x = (w - row_w) / 2 + k * (cell + kgap), more = k == DICE_KINDS;
    char name[DICE_NAME_BYTES];
    dice_name(k, name);
    add_target(x, kinds_y, cell, kind_h, more ? T_MORE : T_KIND, more ? 0 : k);
    dsn_fill_round(x, kinds_y, cell, kind_h, DSN_WHITE, 10, DSN_CORNERS_ALL);
    dsn_stroke(x, kinds_y, cell, kind_h, DSN_BLACK, 2, 10, DSN_CORNERS_ALL);
    if (more)
      text(x, kinds_y + 6 + (pic - lh_title) / 2, cell, lh_title, "+", DSN_FONT_TITLE, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
    else
      put_die(k, x + (cell - pic) / 2, kinds_y + 6, pic);
    text(x, kinds_y + 6 + pic, cell, lh_small, more ? more_label : name, DSN_FONT_SMALL, DSN_ALIGN_CENTER, bold);
    const int c = more ? others : dice_count_of(&pool, k);
    badge(x + cell, kinds_y, c);
    ring_if_focused(10);
    char report[48];
    p = more ? put_str(report, "button\nMore Dice") : put_str(put_str(report, "button\nAdd "), name);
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
  static char f[DICE_FORMULA_BYTES];
  dice_formula(&pool, f, sizeof f);
  // More than one thing to say: each part over its name.
  const int split = apart || dice_groups(&pool, 1) > 1;
  if (pool.count == 0) {
    text(left, result_y, right - left, lh_title, "Pick Some Dice", DSN_FONT_TITLE, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
    text(left, result_y + lh_title, right - left, lh_body, "Tap a die above to add it.", DSN_FONT_BODY,
         DSN_ALIGN_CENTER, 0);
  } else if (pool.rolled && split) {
    draw_groups(left, result_y, right - left, total_h);
    char report[16 + DICE_GROUP_BYTES];
    p = put_str(report, apart ? "dice\n" : "total\n");
    p += dice_result(&pool, !apart, p, DICE_GROUP_BYTES);
    *p = 0;
    describe(left, result_y, right - left, total_h + lh_body, report);
  } else if (pool.rolled) {
    char total[DICE_GROUP_BYTES];
    dice_result(&pool, 1, total, sizeof total);
    if (number_w(0, total) <= right - left)
      glyph_run(art_toybox_44, ART_TOYBOX_44_GLYPHS, total, left, result_y, right - left, total_h, 16);
    else
      line_or_more(left, result_y, right - left, total_h, total, DSN_FONT_TITLE, 2);
    char report[16 + DICE_GROUP_BYTES];
    p = put_str(report, "total\n");
    p = put_str(p, total);
    *p = 0;
    describe(left, result_y, right - left, total_h, report);
  } else {
    line_or_more(left, result_y, right - left, total_h, shorter(f, '+', DSN_FONT_SMALL, DSN_TEXT_BOLD, right - left),
                 DSN_FONT_TITLE, total_h / lh_small);
    describe(left, result_y, right - left, total_h, f);
  }
  const int sub_y = result_y + total_h;
  if (pool.count && !(pool.rolled && split))
    line_or_more(left, sub_y, right - left, lh_body,
                 pool.rolled ? shorter(f, '+', DSN_FONT_SMALL, 0, right - left) : "Tap Roll.", DSN_FONT_BODY, 1);

  // The tray: each die in CrossDeck's large art with its face; tap one to
  // take it away. Four to a row, or all in one on a wide screen, as
  // large as the room allows, up to 96px.
  const int tray_top = sub_y + lh_body + GUTTER;
  const int tray_bottom = (newest >= 0 ? earlier_y : roll_y) - GAP;
  int tray_end = tray_top - GUTTER;
  if (pool.count) {
    const int per_row = pool.count < 4 ? pool.count : (w > h ? DICE_MAX : 4);
    const int rows = (pool.count + per_row - 1) / per_row;
    // A shape says which of the row's dice it is; the others have a word below.
    const int under = others ? lh_small : 0;
    int s = (tray_bottom - tray_top - (rows - 1) * GAP) / rows - under;
    const int across = (right - left - (per_row - 1) * GAP) / per_row;
    if (s > across) s = across;
    if (s > 96) s = 96;
    tray_end = tray_top + rows * (s + under + GAP) - GAP;
    for (int i = 0; i < pool.count; ++i) {
      const int row = i / per_row, col = i % per_row;
      const int in_row = pool.count - row * per_row < per_row ? pool.count - row * per_row : per_row;
      const int x = (w - (in_row * s + (in_row - 1) * GAP)) / 2 + col * (s + GAP);
      const int y = tray_top + row * (s + under + GAP);
      add_target(x, y, s, s, T_DIE, i);
      put_die(pool.pick[i], x, y, s);
      char v[DICE_NAME_BYTES] = "?", name[DICE_NAME_BYTES];
      if (pool.rolled) dice_face(pool.pick[i], pool.value[i], v);
      dice_name(pool.pick[i], name);
      if (pool.pick[i] >= DICE_KINDS)
        text(x - GAP / 2, y + s, s + GAP, lh_small, name, DSN_FONT_SMALL, DSN_ALIGN_CENTER, 0);
      // The d4's middle sits low and narrow: its number lower down, as in
      // CrossDeck.
      const int drop = pool.pick[i] == 0 ? 11 * s / 96 : 0;
      glyph_run(art_toybox_20, ART_TOYBOX_20_GLYPHS, v, x, y + drop, s, s, s >= 72 ? 16 : 16 * s / 96 + 4);
      ring_if_focused(8);
      char report[40];
      p = put_str(report, "die\n");
      p = put_str(p, name);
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

// The arrow back to the dice, in the bar, and the title beside it. Returns where
// the title ends.
static int bar_back(const char* title) {
  const int left = GUTTER, top = 8;
  add_target(left - 4, top, bar_h, bar_h, T_BACK, 0);
  const int ax = left + bar_h / 2 - 6, ay = top + bar_h / 2, a = bar_h / 5;
  dsn_line(ax + a / 2, ay - a, ax - a / 2, ay, 3, DSN_BLACK);
  dsn_line(ax - a / 2, ay, ax + a / 2, ay + a, 3, DSN_BLACK);
  ring_if_focused(bar_h / 2);
  describe(left - 4, top, bar_h, bar_h, "button\nBack");
  const int rule_y = top + bar_h + GAP, label_w = text_w(title, DSN_FONT_BODY, DSN_TEXT_BOLD);
  text(left + bar_h, top + (bar_h - lh_body) / 2, label_w, lh_body, title, DSN_FONT_BODY, DSN_ALIGN_LEFT,
       DSN_TEXT_BOLD);
  dsn_line(0, rule_y, w - 1, rule_y, 2, DSN_BLACK);
  return left + bar_h + label_w + GAP;
}

// The dice that are not on the row: a press adds one.
static const uint16_t kQuick[8] = {DICE_SIZED + 2,  DICE_SIZED + 3,  DICE_SIZED + 5, DICE_SIZED + 7,
                                   DICE_SIZED + 24, DICE_SIZED + 30, DICE_FATE,      DICE_D66};
static const int16_t kBy[6] = {-100, -10, -1, 1, 10, 100};

// A key: a word, and under it what it is, if that needs saying.
static void key(int x, int y, int bw, int bh, const char* label, const char* under, int kind, int index,
                const char* say, int count) {
  add_target(x, y, bw, bh, kind, index);
  dsn_fill_round(x, y, bw, bh, DSN_WHITE, 10, DSN_CORNERS_ALL);
  dsn_stroke(x, y, bw, bh, DSN_BLACK, 2, 10, DSN_CORNERS_ALL);
  const int all = lh_body + (under ? lh_small : 0);
  text(x, y + (bh - all) / 2, bw, lh_body, label, DSN_FONT_BODY, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
  if (under) text(x, y + (bh - all) / 2 + lh_body, bw, lh_small, under, DSN_FONT_SMALL, DSN_ALIGN_CENTER, 0);
  badge(x + bw, y, count);
  ring_if_focused(10);
  char report[64], *p = put_str(put_str(report, "button\n"), say);
  if (kind == T_QUICK) p = put_num(put_str(p, "\ncount="), (unsigned)count);
  *p = 0;
  describe(x, y, bw, bh, report);
}

static void draw_more(void) {
  const int left = GUTTER, right = w - GUTTER, top = 8, bw = right - left, wide = w > h;
  const int title_end = bar_back("More Dice"), cw = capsule_w("Clear");
  char detail[16], *p = put_str(put_num(detail, pool.count), pool.count == DICE_MAX ? " dice, full" : " dice");
  *p = 0;
  if (text_w(detail, DSN_FONT_BODY, 0) <= right - cw - GAP - title_end)
    text(title_end, top + (bar_h - lh_body) / 2, right - cw - GAP - title_end, lh_body, detail, DSN_FONT_BODY,
         DSN_ALIGN_LEFT, 0);

  static char f[DICE_FORMULA_BYTES];
  dice_formula(&pool, f, sizeof f);
  int y = top + bar_h + GAP + (wide ? GAP : GUTTER);
  line_or_more(left, y, bw, lh_body, pool.count ? shorter(f, '+', DSN_FONT_SMALL, 0, bw) : "The tray is empty.", DSN_FONT_BODY, 1);
  y += lh_body + (wide ? GAP : GUTTER);

  // Four to a row, or all eight on a wide screen.
  const int across = wide ? 8 : 4, kw = (bw - (across - 1) * GAP) / across, kh = lh_body + lh_small + 16;
  for (int i = 0; i < 8; ++i) {
    char name[DICE_NAME_BYTES], say[24];
    dice_name(kQuick[i], name);
    *put_str(put_str(say, "Add "), name) = 0;
    key(left + i % across * (kw + GAP), y + i / across * (kh + GUTTER), kw, kh, name,
        i == 0   ? "a coin"
        : i == 6 ? "-, 0 or +"
        : i == 7 ? "11 to 66"
                 : 0,
        T_QUICK, i, say, dice_count_of(&pool, kQuick[i]));
  }
  y += 8 / across * (kh + GUTTER);

  // Any other size: the number between its keys on a wide screen, over them on
  // a tall one.
  text(left, y, bw, lh_small, "Any other die, d2 to d1000", DSN_FONT_SMALL, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  y += lh_small + GAP;
  char name[DICE_NAME_BYTES], say[24];
  dice_name(dice_kind(pool.size), name);
  const int nw = wide ? bw / 4 : bw, sw = ((wide ? bw - nw - 2 * GAP : bw) - (wide ? 4 : 5) * GAP) / 6;
  text(left + (bw - nw) / 2, y + (wide ? (bar_h - lh_title) / 2 : 0), nw, lh_title, name, DSN_FONT_TITLE,
       DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
  char report[40];
  *put_str(put_str(report, "size\n"), name) = 0;
  describe(left + (bw - nw) / 2, y, nw, lh_title, report);
  if (!wide) y += lh_title + GAP;
  for (int i = 0; i < 6; ++i) {
    char label[8];
    p = put_num(put_str(label, kBy[i] < 0 ? "-" : "+"), (unsigned)(kBy[i] < 0 ? -kBy[i] : kBy[i]));
    *p = 0;
    *put_str(put_str(say, "Size "), label) = 0;
    key(wide && i > 2 ? right - (6 - i) * sw - (5 - i) * GAP : left + i * (sw + GAP), y, sw, bar_h, label, 0, T_SIZE, i,
        say, 0);
  }
  y += bar_h + (wide ? GAP : GUTTER);
  const int pw = bw > 360 ? 360 : bw;
  *put_str(put_str(say, "Add "), name) = 0;
  capsule((w - pw) / 2, y, pw, bar_h, say, T_OWN, 0, pool.count < DICE_MAX);

  capsule(right - cw, top, cw, bar_h, "Clear", T_CLEAR, 0, pool.count > 0);
  capsule((w - pw) / 2, h - hint_h - GUTTER - bar_h, pw, bar_h, "Done", T_TURN, 1, 1);
}

// Every roll kept, a page at a time.
static void draw_log(void) {
  const int left = GUTTER, right = w - GUTTER, top = 8;
  const int title_end = bar_back("Dice Log"), cw = capsule_w("Clear"), rule_y = top + bar_h + GAP;

  const int list_y = rule_y + GUTTER, turn_y = h - hint_h - GUTTER - bar_h;
  int fit = (turn_y - GAP - list_y) / row_h();
  if (fit < 1) fit = 1;
  pages = (past.len + fit - 1) / fit;
  if (page >= pages) page = 0;
  char detail[16], *p = detail;
  if (pages > 1)
    p = put_str(put_num(p, (unsigned)page + 1), "/"), p = put_num(p, (unsigned)pages);
  else
    p = put_num(p, past.len);
  *p = 0;
  text(title_end, top + (bar_h - lh_body) / 2, 80, lh_body, detail, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0);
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
  capsule((w - pw) / 2, turn_y, pw, bar_h,
          pages < 2          ? "Done"
          : page + 1 < pages ? "Next Page"
                             : "First Page",
          T_TURN, 1, 1);
}

static void draw(void) {
  // Focus stays on its control while that is there to press.
  if (focus < 0) {
    on_kind = in_log ? T_TURN : in_more ? T_QUICK : T_ROLL, on_index = 0;
  } else if (focus < ntargets) {
    on_kind = targets[focus].kind, on_index = targets[focus].index;
  }
  if (in_more) {
    if (!pool.count && on_kind == T_CLEAR) on_kind = T_QUICK, on_index = 0;
    if (pool.count == DICE_MAX && on_kind == T_OWN) on_kind = T_TURN;
  } else if (!in_log) {
    if (on_kind == T_DIE && on_index >= pool.count) on_index = pool.count - 1;
    if (!pool.count && (on_kind == T_DIE || on_kind == T_CLEAR || on_kind == T_ROLL)) on_kind = T_TOTAL, on_index = 0;
  }
  dsn_clear();
  ntargets = 0;
  if (in_log)
    draw_log();
  else if (in_more)
    draw_more();
  else
    draw_dice();

  focus = ntargets - 1;
  for (int i = 0; i < ntargets; ++i)
    if (targets[i].kind == on_kind && targets[i].index == on_index) focus = i;
  static const char* const say[13] = {"Add",   "Remove", "Clear", "Roll", "Change", "Log", "Back",
                                      "Clear", "Turn",   "More",  "Add",  "Change", "Add"};
  char hints[48], *p = put_str(hints, in_log || in_more ? "Back\n" : "Exit\n");
  const int kind = ntargets ? targets[focus].kind : T_ROLL;
  p = put_str(p, !ntargets ? "" : kind == T_TURN && (in_more || pages < 2) ? "Done" : say[kind]);
  p = put_str(p, "\nPrevious\nNext");
  dsn_button_hints(hints, (int)(p - hints));
  dsn_refresh();
}

static void press(const target* t) {
  if (t->kind == T_KIND)
    dice_add(&pool, t->index);
  else if (t->kind == T_QUICK)
    dice_add(&pool, kQuick[t->index]);
  else if (t->kind == T_OWN)
    dice_add(&pool, dice_kind(pool.size));
  else if (t->kind == T_SIZE)
    dice_resize(&pool, kBy[t->index]);
  else if (t->kind == T_MORE)
    in_more = 1, focus = -1;
  else if (t->kind == T_DIE)
    dice_remove(&pool, t->index);
  else if (t->kind == T_TOTAL)
    apart = !apart, save_apart();
  else if (t->kind == T_LOG)
    in_log = 1, page = 0, focus = -1;
  else if (t->kind == T_BACK || (t->kind == T_TURN && (in_more || pages < 2)))
    in_log = in_more = 0, focus = -1;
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
      if (!in_log && !in_more) return 0;
      in_log = in_more = 0, focus = -1;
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
