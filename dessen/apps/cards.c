// Cards: a deck of playing cards on the table. Draw turns over the next card,
// the last five drawn stay in a strip under it, Shuffle gathers everything
// back, and Jokers puts the two jokers in or takes them out (reshuffling, as
// the deck changes size). A port of CrossDeck's Tabletop Cards.
//
// Touch: tap a button. Buttons: Prev/Next move between Draw, Shuffle and
// Jokers, Confirm presses the one ringed, Back leaves. The deck is saved in
// the app's own folder after every change, so it is where you left it.
#include "cards_art.h"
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

// ---- the art ---------------------------------------------------------------
//
// CrossDeck's own Tabletop artwork (cards_art.h, generated from
// src/apps_local/tabletop/TabletopArt.h), laid out as CrossDeck lays out a
// card: a 236 x 330 frame, the back's pattern 6px inside it, the rank and a
// 40px suit in two corners, a 96px suit in the middle. A card k times that
// size draws the art k times over, so it stays sharp; a card smaller than it
// shrinks the art to fit.

#define CARD_W 236
#define CARD_H 330

typedef struct {
  const uint8_t* bits;
  int w, h;
} art;

static art suit_art(int suit, int size) {
  static const art big[4] = {{art_spades_96, ART_SPADES_96_W, ART_SPADES_96_H},
                             {art_hearts_96, ART_HEARTS_96_W, ART_HEARTS_96_H},
                             {art_diamonds_96, ART_DIAMONDS_96_W, ART_DIAMONDS_96_H},
                             {art_clubs_96, ART_CLUBS_96_W, ART_CLUBS_96_H}};
  static const art mid[4] = {{art_spades_40, ART_SPADES_40_W, ART_SPADES_40_H},
                             {art_hearts_40, ART_HEARTS_40_W, ART_HEARTS_40_H},
                             {art_diamonds_40, ART_DIAMONDS_40_W, ART_DIAMONDS_40_H},
                             {art_clubs_40, ART_CLUBS_40_W, ART_CLUBS_40_H}};
  static const art small[4] = {{art_spades_24, ART_SPADES_24_W, ART_SPADES_24_H},
                               {art_hearts_24, ART_HEARTS_24_W, ART_HEARTS_24_H},
                               {art_diamonds_24, ART_DIAMONDS_24_W, ART_DIAMONDS_24_H},
                               {art_clubs_24, ART_CLUBS_24_W, ART_CLUBS_24_H}};
  suit &= 3;
  return size >= 96 ? big[suit] : size >= 40 ? mid[suit] : small[suit];
}

// The art drawn into a box: at its own size when the box is that size,
// scaled to it otherwise.
static void put_art(art a, int x, int y, int bw, int bh) {
  dsn_bitmap(x, y, bw, bh, a.bits, (a.w + 7) / 8 * a.h, a.w, a.h, DSN_BITMAP_MASK,
             bw == a.w && bh == a.h ? DSN_BITMAP_CENTER : DSN_BITMAP_STRETCH, DSN_BLACK, 0);
}

// The largest suit art no bigger than `room`, centred on (cx, cy), drawn at
// `scale` (in 1/16ths) of its size.
static void suit_at(int suit, int cx, int cy, int size, int scale16) {
  const art a = suit_art(suit, size);
  const int w = a.w * scale16 / 16, h = a.h * scale16 / 16;
  put_art(a, cx - w / 2, cy - h / 2, w, h);
}

static void card_frame(int x, int y, int cw, int ch, int edge) {
  const int r = cw * 12 / CARD_W < 4 ? 4 : cw * 12 / CARD_W;
  dsn_fill_round(x, y, cw, ch, DSN_WHITE, r, DSN_CORNERS_ALL);
  dsn_stroke(x, y, cw, ch, DSN_BLACK, edge, r, DSN_CORNERS_ALL);
}

// x, y, cw, ch: the card. Its size is CARD_W x CARD_H times scale16/16.
static void card_face(int x, int y, int cw, int ch, uint8_t id) {
  const int k = cw * 16 / CARD_W;  // the scale, in 1/16ths
  card_frame(x, y, cw, ch, 3 * k / 16 < 2 ? 2 : 3 * k / 16);
  if (cards_is_joker(id)) {
    const int jw = ART_JOKER_220_W * k / 16, jh = ART_JOKER_220_H * k / 16;
    const art a = {art_joker_220, ART_JOKER_220_W, ART_JOKER_220_H};
    put_art(a, x + (cw - jw) / 2, y + (ch - jh) / 2, jw, jh);
    return;
  }
  const char* rank = cards_rank_short(cards_rank(id));
  const int suit = cards_suit(id);
  // CrossDeck's places, scaled: the rank in a 60 x 44 box 10px in from the
  // top left, its 40px suit centred at (40, 58) from there; the same from the
  // bottom right; the 96px suit in the middle.
  const int bw = 60 * k / 16, bh = lh_title > 44 * k / 16 ? lh_title : 44 * k / 16;
  const int in = 10 * k / 16;
  text(x + in, y + in, bw, bh, rank, DSN_FONT_TITLE, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
  text(x + cw - in - bw, y + ch - in - bh, bw, bh, rank, DSN_FONT_TITLE, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
  const int corner = k >= 16 ? 40 : 24;  // below full size, the 24px suit, unscaled
  const int cs = k >= 16 ? k : 16;
  suit_at(suit, x + 40 * k / 16, y + in + bh + 20 * k / 16, corner, cs);
  suit_at(suit, x + cw - 40 * k / 16, y + ch - in - bh - 20 * k / 16, corner, cs);
  suit_at(suit, x + cw / 2, y + ch / 2, k >= 12 ? 96 : 40, k >= 12 ? k : 16);
}

// A card in the strip: the rank over a suit.
static void card_mini(int x, int y, int cw, int ch, uint8_t id) {
  card_frame(x, y, cw, ch, 2);
  const int s = cw >= 52 ? 40 : 24;
  if (cards_is_joker(id)) {
    const art a = {art_joker_40, ART_JOKER_40_W, ART_JOKER_40_H};
    const int js = s;
    put_art(a, x + (cw - js) / 2, y + (ch - js) / 2, js, js);
    return;
  }
  const int block = lh_small + 2 + s;
  const int top = y + (ch - block) / 2;
  text(x, top, cw, lh_small, cards_rank_short(cards_rank(id)), DSN_FONT_SMALL, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
  suit_at(cards_suit(id), x + cw / 2, top + lh_small + 2 + s / 2, s, 16);
}

// The back: the deck's pattern, The Pale Motel's diamonds or chevrons, 6px
// inside the frame (scaled with the card).
static void card_back(int x, int y, int cw, int ch) {
  const int k = cw * 16 / CARD_W;
  card_frame(x, y, cw, ch, 3 * k / 16 < 2 ? 2 : 3 * k / 16);
  const int in = 6 * k / 16 < 3 ? 3 : 6 * k / 16;
  const art a = deck.back ? (art){art_back1_224x318, ART_BACK1_224X318_W, ART_BACK1_224X318_H}
                          : (art){art_back0_224x318, ART_BACK0_224X318_W, ART_BACK0_224X318_H};
  put_art(a, x + in, y + in, cw - 2 * in, ch - 2 * in);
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
  const int strip_w = strip_h * 70 / 104;  // the shape of CrossDeck's small cards
  const int strip_y = line_y - GUTTER - strip_h;
  const int show_strip = strip_w >= lh_small + 4;
  if (show_strip) {
    const int total = CARDS_HISTORY * strip_w + (CARDS_HISTORY - 1) * GAP;
    const int sx0 = (w - total) / 2;
    for (int i = 0; i < CARDS_HISTORY; ++i) {
      const int x = sx0 + i * (strip_w + GAP);
      const int k = i - (CARDS_HISTORY - deck.history_len);  // right-aligned
      if (k >= 0) {
        card_mini(x, strip_y, strip_w, strip_h, deck.history[k]);
      } else {
        // An empty place: a thin grey outline.
        dsn_stroke(x, strip_y, strip_w, strip_h, DSN_LIGHT_GRAY, 1, 6, DSN_CORNERS_ALL);
      }
    }
  }

  // The card, as large as the space between the rule and the strip allows,
  // with its name under it.
  const int name_h = lh_body;
  const int avail_bottom = (show_strip ? strip_y : line_y) - GUTTER - name_h - GAP;
  // CrossDeck's card size in whole steps where it fits, so the art is drawn
  // at 1x, 2x...; shrunk to fit where it does not.
  const int aw = w - 2 * GUTTER, ah = avail_bottom - content_top;
  int k16 = aw * 16 / CARD_W < ah * 16 / CARD_H ? aw * 16 / CARD_W : ah * 16 / CARD_H;
  if (k16 >= 16) k16 = k16 / 16 * 16;
  const int cw = CARD_W * k16 / 16, ch = CARD_H * k16 / 16;
  const int cx = (w - cw) / 2, cy = content_top + (avail_bottom - content_top - ch) / 2;
  char name[32];
  if (deck.current == CARDS_NONE) {
    card_back(cx, cy, cw, ch);
    describe(cx, cy, cw, ch, "card\nface down");
    p = put_num(name, deck.size);
    p = put_str(p, " cards, shuffled.");
    *p = 0;
  } else {
    card_face(cx, cy, cw, ch, deck.current);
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
