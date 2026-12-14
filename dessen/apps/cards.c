// Cards: a deck of playing cards on the table. Draw turns over the next card,
// the last five drawn stay in a strip under it, Shuffle gathers everything
// back, and Jokers puts the two jokers in or takes them out (reshuffling, as
// the deck changes size). A port of CrossDeck's Tabletop Cards.
//
// Touch: tap a button. Buttons: Prev/Next move between Draw, Shuffle and
// Jokers, Confirm presses the one ringed, Back leaves. The deck is saved in
// the app's own folder after every change, so it is where you left it.
#include "cards_core.h"
#include "dessen.h"

#define GUTTER 16
#define GAP 8

enum { ACT_DRAW, ACT_SHUFFLE, ACT_JOKERS, ACT_COUNT };

static cards_deck deck;
static int w, h, hint_h, has_buttons;
static int lh_small, lh_body, lh_title, bar_h;
static int focus = ACT_DRAW;
static int act_x[ACT_COUNT], act_y[ACT_COUNT], act_w[ACT_COUNT], act_h[ACT_COUNT];

static char save_path[160];
static int save_len;  // 0: nowhere to save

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

static void circle(int cx, int cy, int r, int color) {
  if (r < 1) r = 1;
  dsn_fill_round(cx - r, cy - r, 2 * r, 2 * r, color, r > 255 ? 255 : r, DSN_CORNERS_ALL);
}

// ---- saving ------------------------------------------------------------------

static void save(void) {
  if (!save_len) return;
  uint8_t buf[CARDS_SAVE_BYTES];
  const int n = cards_save(&deck, buf, sizeof buf);
  if (n) dsn_fs_write(save_path, save_len, buf, n);
}

static void load_or_start(void) {
  int n = dsn_fs_app_dir(save_path, sizeof save_path - 10);
  if (n > 0 && n < (int)sizeof save_path - 10) {
    char* p = save_path + n;
    p = put_str(p, "/deck.bin");
    save_len = (int)(p - save_path);
    uint8_t buf[CARDS_SAVE_BYTES + 1];
    const int got = dsn_fs_read(save_path, save_len, buf, sizeof buf);
    if (got > 0 && cards_load(&deck, buf, got)) return;
  }
  cards_start(&deck, dsn_random());
  save();
}

// ---- suits -------------------------------------------------------------------
//
// Each suit fills an s x s box centred on (cx, cy). Black suits are solid ink;
// red ones are an ink edge around paper, the same shape drawn again inside in
// white, so the two colours read apart on one bit. Too small for an edge,
// red is the grey.

// Two lobes of radius r centred on row `y`, r either side of cx, and a tip 3r
// beyond them (dir 1: below, a heart; -1: above, a spade). The sides run along
// the lobes' tangents, which touch them at (+-1.8r, 0.6r) from their centres,
// so the outline flows into the curves. `in` insets it evenly: the lobes
// shrink about their centres and the tip moves in 5/3 px per px.
static void lobes(int cx, int y, int r, int dir, int in, int color) {
  const int ri = r - in;
  if (ri < 1) return;
  const int tip = y + dir * (3 * r - in * 5 / 3);
  const int px = r + ri * 4 / 5, py = y + dir * (ri * 3 / 5);
  circle(cx - r, y, ri, color);
  circle(cx + r, y, ri, color);
  dsn_triangle(cx, tip, cx + px, py, cx + r, y, color);
  dsn_triangle(cx, tip, cx + r, y, cx - r, y, color);
  dsn_triangle(cx, tip, cx - r, y, cx - px, py, color);
}

// `in` shrinks the shape by that many pixels all round, about its own centres
// rather than its box's, so an edge drawn as shape-minus-inset is even.
static void suit_shape(int suit, int cx, int cy, int s, int in, int color) {
  const int half = s / 2;
  if (suit == 2) {  // diamond
    const int dx = s * 38 / 100 - in * 3 / 2, dy = half - in * 2;
    dsn_triangle(cx, cy - dy, cx + dx, cy, cx - dx, cy, color);
    dsn_triangle(cx, cy + dy, cx + dx, cy, cx - dx, cy, color);
  } else if (suit == 1) {  // heart: lobes on top, tip down
    lobes(cx, cy - half + s / 4, s / 4, 1, in, color);
  } else if (suit == 0) {  // spade: lobes below, tip up, on a stem
    const int r = s / 5, row = cy - half + 3 * r;
    lobes(cx, row, r, -1, in, color);
    if (!in) dsn_triangle(cx, row, cx - s * 16 / 100, cy + half, cx + s * 16 / 100, cy + half, color);
  } else {  // club
    const int r = s * 21 / 100, low = cy + s * 2 / 100;
    circle(cx, cy - half + r, r, color);
    circle(cx - r * 115 / 100, low, r, color);
    circle(cx + r * 115 / 100, low, r, color);
    circle(cx, low - r / 2, r * 2 / 3, color);
    dsn_triangle(cx, low, cx - s * 16 / 100, cy + half, cx + s * 16 / 100, cy + half, color);
  }
}

static void suit(int s_id, int cx, int cy, int s) {
  const int red = s_id == 1 || s_id == 2;
  if (!red) {
    suit_shape(s_id, cx, cy, s, 0, DSN_BLACK);
    return;
  }
  if (s < 18) {
    suit_shape(s_id, cx, cy, s, 0, DSN_DARK_GRAY);
    return;
  }
  const int edge = s / 14 < 2 ? 2 : s / 14;
  suit_shape(s_id, cx, cy, s, 0, DSN_BLACK);
  suit_shape(s_id, cx, cy, s, edge, DSN_WHITE);
}

// A six-pointed star for the jokers: two triangles.
static void star(int cx, int cy, int s, int color) {
  const int half = s / 2, dx = s * 43 / 100, q = s / 4;
  dsn_triangle(cx, cy - half, cx + dx, cy + q, cx - dx, cy + q, color);
  dsn_triangle(cx, cy + half, cx + dx, cy - q, cx - dx, cy - q, color);
}

// ---- cards -------------------------------------------------------------------

static int card_radius(int cw) { return cw / 10 < 3 ? 3 : cw / 10; }

static void card_face(int x, int y, int cw, int ch, uint8_t id, int big) {
  const int r = card_radius(cw);
  dsn_fill_round(x, y, cw, ch, DSN_WHITE, r, DSN_CORNERS_ALL);
  dsn_stroke(x, y, cw, ch, DSN_BLACK, 2, r, DSN_CORNERS_ALL);
  const int font = big ? DSN_FONT_TITLE : DSN_FONT_SMALL;
  const int lh = big ? lh_title : lh_small;
  const int pad = cw / 12 < 4 ? 4 : cw / 12;
  if (cards_is_joker(id)) {
    // The star alone; its name is under the card.
    star(x + cw / 2, y + ch / 2, cw * (big ? 45 : 60) / 100, DSN_BLACK);
    return;
  }
  const char* rank = cards_rank_short(cards_rank(id));
  const int s_id = cards_suit(id);
  // Room for the full face (ranks in two corners, a small suit under the top
  // one, a big suit between them)? A card too short for that, in landscape on
  // a small panel, gets the compact face: one rank, one large suit.
  const int cornerW = text_w("10", DSN_FONT_TITLE, DSN_TEXT_BOLD) + 2;
  const int small = lh * 6 / 10;
  const int tall = ch - 2 * (pad / 2 + lh + small) - 2 * GAP;
  const int wide = cw - 2 * (pad + cornerW) - 2 * GAP;
  int mid = cw * 45 / 100;
  if (mid > tall) mid = tall;
  if (mid > wide && wide > tall) mid = wide;
  if (big && mid >= lh * 3 / 2) {
    text(x + pad, y + pad / 2, cornerW, lh, rank, font, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
    suit(s_id, x + pad + cornerW / 2, y + pad / 2 + lh + small / 2, small);
    text(x + cw - pad - cornerW, y + ch - pad / 2 - lh, cornerW, lh, rank, font, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
    suit(s_id, x + cw / 2, y + ch / 2, mid);
  } else if (big) {
    text(x + pad, y + pad / 2, cornerW, lh, rank, font, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
    int s = ch - 2 * (pad / 2 + lh);
    if (s > cw * 6 / 10) s = cw * 6 / 10;
    suit(s_id, x + cw / 2, y + pad / 2 + lh + (ch - pad / 2 - lh) / 2 - pad / 2, s);
  } else {
    // A strip card: the rank over its suit.
    const int s = cw * 5 / 10;
    const int block = lh + s + 2;
    const int top = y + (ch - block) / 2;
    text(x, top, cw, lh, rank, font, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
    suit(s_id, x + cw / 2, top + lh + 2 + s / 2, s);
  }
}

// The back: an ink edge, then a paper inset holding the deck's pattern in thin
// ink lines, cut to the inset.
static void card_back(int x, int y, int cw, int ch) {
  const int r = card_radius(cw);
  dsn_fill_round(x, y, cw, ch, DSN_WHITE, r, DSN_CORNERS_ALL);
  dsn_stroke(x, y, cw, ch, DSN_BLACK, 2, r, DSN_CORNERS_ALL);
  const int in = cw / 10 < 6 ? 6 : cw / 10;
  const int ix = x + in, iy = y + in, iw = cw - 2 * in, ih = ch - 2 * in;
  dsn_stroke(ix, iy, iw, ih, DSN_BLACK, 1, 0, 0);
  dsn_set_clip(ix + 1, iy + 1, iw - 2, ih - 2);
  const int step = iw / 6 < 8 ? 8 : iw / 6;
  if (deck.back == 0) {
    // Diamonds: two sets of diagonals.
    for (int k = -ih; k < iw + ih; k += step) {
      dsn_line(ix + k, iy, ix + k + ih, iy + ih, 1, DSN_BLACK);
      dsn_line(ix + k, iy + ih, ix + k + ih, iy, 1, DSN_BLACK);
    }
  } else {
    // Chevrons: rows of V.
    for (int row = iy - step; row < iy + ih + step; row += step / 2 + 2)
      for (int col = ix - step; col < ix + iw + step; col += step) {
        dsn_line(col, row, col + step / 2, row + step / 2, 2, DSN_BLACK);
        dsn_line(col + step / 2, row + step / 2, col + step, row, 2, DSN_BLACK);
      }
  }
  dsn_set_clip(0, 0, -1, -1);
}

// ---- buttons -----------------------------------------------------------------

// An outlined capsule (or solid, for the one primary button), with a ring
// round it when the buttons path has it in focus.
static void capsule(int act, int x, int y, int bw, int bh, const char* label, int primary, int on) {
  act_x[act] = x, act_y[act] = y, act_w[act] = bw, act_h[act] = bh;
  const int r = bh / 2;
  if (primary) {
    dsn_fill_round(x, y, bw, bh, DSN_BLACK, r, DSN_CORNERS_ALL);
  } else {
    dsn_fill_round(x, y, bw, bh, DSN_WHITE, r, DSN_CORNERS_ALL);
    dsn_stroke(x, y, bw, bh, DSN_BLACK, 2, r, DSN_CORNERS_ALL);
  }
  int tx = x, tw = bw;
  if (act == ACT_JOKERS) {
    // The setting's state on the button itself: a box, solid when on.
    const int box = lh_body * 45 / 100;
    const int bx = x + bh / 3, by = y + (bh - box) / 2;
    if (on)
      dsn_fill(bx, by, box, box, DSN_BLACK);
    else
      dsn_stroke(bx, by, box, box, DSN_BLACK, 2, 0, 0);
    tx = bx + box;
    tw = x + bw - tx;
  }
  text(tx, y + (bh - lh_body) / 2, tw, lh_body, label, DSN_FONT_BODY, DSN_ALIGN_CENTER,
       DSN_TEXT_BOLD | (primary ? DSN_TEXT_INVERTED : 0));
  if (has_buttons && act == focus) dsn_stroke(x - 4, y - 4, bw + 8, bh + 8, DSN_BLACK, 2, r + 4, DSN_CORNERS_ALL);

  char report[64], *p = report;
  p = put_str(p, act == ACT_JOKERS ? "toggle\n" : "button\n");
  p = put_str(p, label);
  if (act == ACT_JOKERS) p = put_str(p, on ? "\nstate=on" : "\nstate=off");
  if (primary) p = put_str(p, "\nstyle=prominent");
  *p = 0;
  describe(x, y, bw, bh, report);
}

static int capsule_w(const char* label, int with_box) {
  int tw = text_w(label, DSN_FONT_BODY, DSN_TEXT_BOLD) + 2 * GUTTER;
  if (with_box) tw += lh_body * 45 / 100 + bar_h / 3 - GUTTER / 2;
  return tw < bar_h ? bar_h : tw;
}

// ---- the screen --------------------------------------------------------------

static void draw(void) {
  dsn_clear();
  const int left = GUTTER, right = w - GUTTER, top = 8;

  // The bar: where you are on the left, what you can do on the right.
  const int shw = capsule_w("Shuffle", 0), jkw = capsule_w("Jokers", 1);
  const int jx = right - jkw, sx = jx - GAP - shw;
  capsule(ACT_SHUFFLE, sx, top, shw, bar_h, "Shuffle", 0, 0);
  capsule(ACT_JOKERS, jx, top, jkw, bar_h, "Jokers", 0, deck.jokers);
  const int label_w = text_w("Cards", DSN_FONT_BODY, DSN_TEXT_BOLD);
  text(left, top + (bar_h - lh_body) / 2, label_w, lh_body, "Cards", DSN_FONT_BODY, DSN_ALIGN_LEFT, DSN_TEXT_BOLD);
  char detail[16], *p = detail;
  p = put_num(p, deck.left);
  p = put_str(p, " left");
  *p = 0;
  const int dx = left + label_w + GAP;
  if (sx - GAP - dx >= text_w(detail, DSN_FONT_BODY, 0))
    text(dx, top + (bar_h - lh_body) / 2, sx - GAP - dx, lh_body, detail, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0);
  const int rule_y = top + bar_h + GAP;
  dsn_line(0, rule_y, w - 1, rule_y, 2, DSN_BLACK);

  // The line: the one next step. Draw while there are cards, Shuffle after.
  const int bottom = h - hint_h - GUTTER;
  const int line_y = bottom - bar_h;
  const int pw = w - 2 * GUTTER > 360 ? 360 : w - 2 * GUTTER;
  if (deck.left) {
    capsule(ACT_DRAW, (w - pw) / 2, line_y, pw, bar_h, "Draw", 1, 0);
  } else {
    // An empty deck: the primary button shuffles, and Shuffle in the bar
    // does the same.
    capsule(ACT_DRAW, (w - pw) / 2, line_y, pw, bar_h, "Shuffle", 1, 0);
  }

  // The strip of earlier draws, newest on the right, over the line.
  const int content_top = rule_y + GUTTER;
  int strip_h = (line_y - content_top) / 5;
  if (strip_h > 2 * lh_title) strip_h = 2 * lh_title;
  const int strip_w = strip_h * 5 / 7;
  const int strip_y = line_y - GUTTER - strip_h;
  const int show_strip = strip_w >= lh_small + 4;
  if (show_strip) {
    const int total = CARDS_HISTORY * strip_w + (CARDS_HISTORY - 1) * GAP;
    const int sx0 = (w - total) / 2;
    for (int i = 0; i < CARDS_HISTORY; ++i) {
      const int x = sx0 + i * (strip_w + GAP);
      const int k = i - (CARDS_HISTORY - deck.history_len);  // right-aligned
      if (k >= 0) {
        card_face(x, strip_y, strip_w, strip_h, deck.history[k], 0);
      } else {
        // An empty place: a thin grey outline.
        dsn_stroke(x, strip_y, strip_w, strip_h, DSN_LIGHT_GRAY, 1, card_radius(strip_w), DSN_CORNERS_ALL);
      }
    }
  }

  // The card, as large as the space between the rule and the strip allows,
  // with its name under it.
  const int name_h = lh_body;
  const int avail_bottom = (show_strip ? strip_y : line_y) - GUTTER - name_h - GAP;
  int ch = avail_bottom - content_top;
  int cw = ch * 5 / 7;
  if (cw > w - 2 * GUTTER) {
    cw = w - 2 * GUTTER;
    ch = cw * 7 / 5;
  }
  const int cx = (w - cw) / 2, cy = content_top + (avail_bottom - content_top - ch) / 2;
  char name[32];
  if (deck.current == CARDS_NONE) {
    card_back(cx, cy, cw, ch);
    describe(cx, cy, cw, ch, "card\nface down");
    p = put_num(name, deck.size);
    p = put_str(p, " cards, shuffled.");
    *p = 0;
  } else {
    card_face(cx, cy, cw, ch, deck.current, 1);
    cards_name(deck.current, name, sizeof name);
    char report[48];
    p = put_str(report, "card\n");
    p = put_str(p, name);
    *p = 0;
    describe(cx, cy, cw, ch, report);
    if (!deck.left) {
      p = put_str(name + str_len(name), ". The deck is empty.");
      *p = 0;
    }
  }
  text(GUTTER, cy + ch + GAP, w - 2 * GUTTER, name_h, name, DSN_FONT_BODY, DSN_ALIGN_CENTER, 0);

  // Hints over the keys, where the board shows them.
  char hints[64];
  p = put_str(hints, "Exit\n");
  p = put_str(p, focus == ACT_DRAW ? (deck.left ? "Draw" : "Shuffle") : focus == ACT_SHUFFLE ? "Shuffle" : "Jokers");
  p = put_str(p, "\nPrevious\nNext");
  dsn_button_hints(hints, (int)(p - hints));
  dsn_refresh();
}

static void act(int a) {
  if (a == ACT_DRAW) {
    if (deck.left)
      cards_draw(&deck);
    else
      cards_shuffle(&deck);
  } else if (a == ACT_SHUFFLE) {
    cards_shuffle(&deck);
  } else if (a == ACT_JOKERS) {
    cards_toggle_jokers(&deck);
  }
  save();
}

static int hit(int x, int y) {
  // Each button's target grows to the bar's height at least, 4px round it.
  for (int a = 0; a < ACT_COUNT; ++a)
    if (x >= act_x[a] - 4 && x < act_x[a] + act_w[a] + 4 && y >= act_y[a] - 4 && y < act_y[a] + act_h[a] + 4) return a;
  return -1;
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
    if (type == DSN_EV_PREV) {
      focus = (focus + ACT_COUNT - 1) % ACT_COUNT;
    } else if (type == DSN_EV_NEXT) {
      focus = (focus + 1) % ACT_COUNT;
    } else if (type == DSN_EV_CONFIRM) {
      act(focus);
    } else if (type == DSN_EV_TAP) {
      const int a = hit(DSN_EV_X(e), DSN_EV_Y(e));
      if (a < 0) continue;
      act(a);
    } else {
      continue;
    }
    draw();
  }
}
