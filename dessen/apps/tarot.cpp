// Tarot: CrossDeck's tarot deck. One card or three (past, present, future),
// all 78 or only the majors or the minors, reversals on or off, and the last
// five draws in a strip. The deck is CrossDeck's own TabletopCore.cpp,
// compiled in unchanged; the cards are Pamela Colman Smith's 1909 drawings,
// the same line art CrossDeck draws, read from tarot.dat beside the app (a
// megabyte of pictures has no room in the app itself).
//
// Touch: tap. Buttons, as in Dice: Prev/Next move between the controls,
// Confirm presses, Back leaves. Saved in the app's own folder.
#include <cstdio>
#include <cstring>

#include "tarot_art.h"
#include "ui.h"
// clang-format off
#include "../../src/apps_local/tabletop/TabletopCore.h"
// clang-format on

namespace tt = tabletop;

namespace {

enum Kind : uint8_t { T_ONE, T_THREE, T_ARCANA, T_REVERSED, T_SHUFFLE, T_DRAW, T_KINDS };

tt::Table table;

// ---- files ------------------------------------------------------------------------

char app_dir[160];
int app_len;
char save_path[192], dat_path[192];
int save_len, dat_len;
char save_buf[4096];

void save() {
  if (!save_len) return;
  const int n = tt::serialize(table, save_buf, sizeof save_buf);
  if (n > 0) dsn_fs_write(save_path, save_len, save_buf, n);
}

void load_or_start() {
  app_len = dsn_fs_app_dir(app_dir, sizeof app_dir - 1);
  if (app_len > 0) {
    app_dir[app_len] = 0;
    save_len = std::snprintf(save_path, sizeof save_path, "%s/tarot.txt", app_dir);
    dat_len = std::snprintf(dat_path, sizeof dat_path, "%s/tarot.dat", app_dir);
    const int got = dsn_fs_read(save_path, save_len, save_buf, sizeof save_buf - 1);
    if (got > 0) {
      save_buf[got] = 0;
      tt::Table t;
      if (tt::parse(save_buf, t)) {
        table = t;
        return;
      }
    }
  }
  tt::start(table, dsn_random());
  save();
}

uint32_t u32(const uint8_t* b) {
  return b[0] | static_cast<uint32_t>(b[1]) << 8 | static_cast<uint32_t>(b[2]) << 16 |
         static_cast<uint32_t>(b[3]) << 24;
}

bool art_ok() {
  uint8_t head[12];
  return dat_len && dsn_fs_read_at(dat_path, dat_len, 0, head, 12) == 12 && !std::memcmp(head, "DSNTAR1", 8) &&
         head[8] == 78 && head[10] == 2;
}

// A card's drawing, `big` or spread size, centred in the frame, turned when
// reversed. Read from tarot.dat into one buffer for the one draw.
uint8_t art[(209 + 7) / 8 * 348];
void card_art(int fx, int fy, int fw, int fh, uint8_t id, bool big, bool reversed) {
  uint8_t entry[8];
  const unsigned at = 12 + 8 * ((big ? 0 : 78) + id);
  if (dsn_fs_read_at(dat_path, dat_len, at, entry, 8) != 8) return;
  const int aw = entry[4] | entry[5] << 8, ah = entry[6] | entry[7] << 8;
  const int bytes = (aw + 7) / 8 * ah;
  if (bytes > static_cast<int>(sizeof art)) return;
  if (dsn_fs_read_at(dat_path, dat_len, u32(entry), art, bytes) != bytes) return;
  dsn_bitmap(fx + (fw - aw) / 2, fy + (fh - ah) / 2, aw, ah, art, bytes, aw, ah, DSN_BITMAP_MASK, DSN_BITMAP_CENTER,
             DSN_BLACK, reversed ? 2 : 0);
}

// ---- words ------------------------------------------------------------------------

// "ACE OF CUPS" reads "Ace of Cups", "THE HIGH PRIESTESS" "The High Priestess".
void name_of(uint8_t id, char* out, int size) {
  char upper[40];
  tt::cardName(id, true, upper, sizeof upper);
  ui::title_case(upper, out, size);
  for (char* p = out; p[0] && p[1] && p[2] && p[3]; ++p)
    if (p[0] == ' ' && p[1] == 'O' && p[2] == 'f' && p[3] == ' ') p[1] = 'o';
}

// ---- the screen ----------------------------------------------------------------------

void frame_at(int x, int y, int fw, int fh) {
  dsn_fill_round(x, y, fw, fh, DSN_WHITE, 12, DSN_CORNERS_ALL);
  dsn_stroke(x, y, fw, fh, DSN_BLACK, 2, 12, DSN_CORNERS_ALL);
}

void card(int x, int y, int fw, int fh, const tt::Drawn& d, bool big) {
  frame_at(x, y, fw, fh);
  card_art(x, y, fw, fh, d.id, big, d.reversed);
  char name[40], report[80];
  name_of(d.id, name, sizeof name);
  std::snprintf(report, sizeof report, "tarot\n%s%s", name, d.reversed ? "\nreversed=yes" : "");
  ui::describe(x, y, fw, fh, report);
}

// The strip of earlier draws, newest on the left: a numeral and a name for
// a major, a rank and its suit for a minor.
int strip_h() { return ui::lh_small + 4 + 112; }
void strip(int top) {
  const tt::Deck& deck = table.tarot;
  if (!deck.historyLen) return;
  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER;
  ui::section(left, top, width, "Earlier");
  const int kh = 112;
  int x = left;
  for (int i = 0; i < deck.historyLen; ++i) {
    const tt::Drawn& d = deck.history[deck.historyLen - 1 - i];
    const int y = top + ui::lh_small + 4;
    char name[40];
    name_of(d.id, name, sizeof name);
    const char* shortn = std::strncmp(name, "The ", 4) == 0 ? name + 4 : name;
    // A little wider for a major whose longest word asks for it.
    int kw = 76;
    if (tt::isMajor(d.id)) {
      char word[24];
      for (const char* s = shortn; *s;) {
        int n = 0;
        for (; *s && *s != ' '; ++s)
          if (n + 1 < static_cast<int>(sizeof word)) word[n++] = *s;
        while (*s == ' ') ++s;
        word[n] = 0;
        const int need = ui::text_w(word, DSN_FONT_SMALL, 0) + 12;
        if (need > kw) kw = need;
      }
    }
    if (x + kw > ui::w - ui::GUTTER) break;
    frame_at(x, y, kw, kh);
    if (tt::isMajor(d.id)) {
      ui::text(x + 2, y + 8, kw - 4, ui::lh_body, tt::roman(d.id), DSN_FONT_BODY, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
      ui::paragraph(x + 4, y + 12 + ui::lh_body, kw - 8, shortn, DSN_FONT_SMALL, 0, 3, DSN_ALIGN_CENTER);
    } else {
      char rank[12];
      ui::title_case(tt::rankWord(tt::tarotRank(d.id)), rank, sizeof rank);
      ui::text(x + 2, y + 6, kw - 4, ui::lh_small, rank, DSN_FONT_SMALL, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
      static const uint8_t* const kSuit[4] = {art_wands_40, art_cups_40, art_swords_40, art_pentacles_40};
      dsn_bitmap(x + (kw - 40) / 2, y + 12 + ui::lh_small, 40, 40, kSuit[tt::tarotSuit(d.id) & 3], 200, 40, 40,
                 DSN_BITMAP_MASK, DSN_BITMAP_CENTER, DSN_BLACK, 0);
    }
    if (d.reversed)
      ui::text(x + 2, y + kh - 6 - ui::lh_small, kw - 4, ui::lh_small, "Rev", DSN_FONT_SMALL, DSN_ALIGN_CENTER, 0);
    char report[64];
    std::snprintf(report, sizeof report, "earlier\n%s%s", name, d.reversed ? "\nreversed=yes" : "");
    ui::describe(x, y, kw, kh, report);
    x += kw + 12;
  }
}

void paint() {
  const tt::Deck& deck = table.tarot;
  char left_s[16];
  std::snprintf(left_s, sizeof left_s, "%d left", deck.left);
  ui::bar("Tarot", left_s);

  // The settings, a row of keys under the bar.
  const int left = ui::GUTTER, width = ui::w - 2 * ui::GUTTER;
  int y = ui::content_top();
  const char* arcana = table.arcana == tt::Arcana::Major   ? "Majors"
                       : table.arcana == tt::Arcana::Minor ? "Minors"
                                                           : "All 78";
  char say_arc[40];
  std::snprintf(say_arc, sizeof say_arc, "Arcana: %s", arcana);
  // One and Three as wide as their words; the arcana and reversals share the rest.
  const int nw = ui::text_w("Three", DSN_FONT_BODY, DSN_TEXT_BOLD) + 2 * ui::GUTTER;
  const int rest = (width - 2 * nw - 3 * ui::GAP) / 2;
  int kx = left;
  ui::key(kx, y, nw, ui::bar_h, "One", nullptr, T_ONE, 0, !table.spread, "One Card");
  kx += nw + ui::GAP;
  ui::key(kx, y, nw, ui::bar_h, "Three", nullptr, T_THREE, 0, table.spread, "Three Cards");
  kx += nw + ui::GAP;
  ui::key(kx, y, rest, ui::bar_h, arcana, nullptr, T_ARCANA, 0, false, say_arc);
  kx += rest + ui::GAP;
  ui::key(kx, y, rest, ui::bar_h, "Reversed", nullptr, T_REVERSED, 0, table.reversals,
          table.reversals ? "Reversals On" : "Reversals Off");
  y += ui::bar_h + ui::GUTTER;

  // The line: shuffle, and draw.
  const int line = ui::line_y();
  const int want = table.spread ? tt::kSpread : 1;
  const char* label = deck.left >= want ? (table.spread ? "Draw 3" : "Draw") : deck.left ? "Draw" : "Empty";
  const int sw = ui::capsule_w("Shuffle"), dw = width - sw - ui::GAP > 360 ? 360 : width - sw - ui::GAP;
  const int lx = (ui::w - sw - ui::GAP - dw) / 2;
  ui::capsule(lx, line, sw, ui::bar_h, "Shuffle", T_SHUFFLE, 0, false, true, "Shuffle the Deck");
  ui::capsule(lx + sw + ui::GAP, line, dw, ui::bar_h, label, T_DRAW, 0, true, deck.left > 0,
              table.spread ? "Draw Three" : "Draw a Card");

  // The strip of earlier draws, when there is room for it and a card.
  int bottom = line - ui::GUTTER;
  const int need = deck.shown > 1 ? ui::lh_small + 4 + 226 + 6 + 2 * ui::lh_small + ui::lh_small
                                  : 213 + 12 + ui::lh_body + 8;
  if (deck.historyLen && bottom - strip_h() - ui::GUTTER - y >= need) {
    strip(bottom - strip_h());
    bottom -= strip_h() + ui::GUTTER;
  }

  const int room = bottom - y;
  if (deck.shown == 0) {
    // The back, or that the deck is empty.
    const bool fits = room >= 360 + 8 + ui::lh_body;
    const int fw = fits ? 236 : 140, fh = fits ? 360 : 226;
    const int top = y + (room - fh - 8 - ui::lh_body) / 2;
    frame_at((ui::w - fw) / 2, top, fw, fh);
    dsn_bitmap((ui::w - fw) / 2 + 6, top + 6, fw - 12, fh - 12, art_back2_224x348, sizeof art_back2_224x348,
               ART_BACK2_224X348_W, ART_BACK2_224X348_H, DSN_BITMAP_MASK, fits ? DSN_BITMAP_CENTER : DSN_BITMAP_STRETCH,
               DSN_BLACK, 0);
    ui::describe((ui::w - fw) / 2, top, fw, fh, "tarot\nback");
    ui::text(left, top + fh + 8, width, ui::lh_body, deck.left ? "Shuffled. Tap Draw." : "The deck is empty.",
             DSN_FONT_BODY, DSN_ALIGN_CENTER, 0);
  } else if (deck.shown == 1) {
    // One card, its name under it; the big drawing when there is room.
    const tt::Drawn& d = deck.current[0];
    const bool big = room >= 360 + 8 + ui::lh_body;
    const int fw = big ? 236 : 140, fh = big ? 360 : 226;
    const int top = y + (room - fh - 8 - ui::lh_body) / 2;
    card((ui::w - fw) / 2, top, fw, fh, d, big);
    char name[40], line_s[56];
    name_of(d.id, name, sizeof name);
    std::snprintf(line_s, sizeof line_s, d.reversed ? "%s, Reversed" : "%s", name);
    ui::text(left, top + fh + 8, width, ui::lh_body, line_s,
             ui::fit_font(line_s, width, DSN_TEXT_BOLD, DSN_FONT_BODY, DSN_FONT_SMALL), DSN_ALIGN_CENTER,
             DSN_TEXT_BOLD);
  } else {
    // Three: the place heads each card, its name under it, Reversed last.
    static const char* const kPlaces[3] = {"Past", "Present", "Future"};
    const int cw = 140, ch = 226;
    const int gap = (width - 3 * cw) / 2 > 96 ? 96 : (width - 3 * cw) / 2;
    const int x0 = (ui::w - 3 * cw - 2 * gap) / 2;
    // The place over each card, its name on two lines and Reversed under
    // them where there is room; on a short screen one line under each card,
    // the place and the name together.
    const bool roomy = room >= ui::lh_small + 4 + ch + 6 + 3 * ui::lh_small;
    const int block = roomy ? ui::lh_small + 4 + ch + 6 + 3 * ui::lh_small : ch + 4 + ui::lh_small;
    int top = y + (room - block) / 2;
    if (top < y) top = y;
    for (int i = 0; i < deck.shown; ++i) {
      const tt::Drawn& d = deck.current[i];
      const int x = x0 + i * (cw + gap);
      if (roomy) ui::text(x, top, cw, ui::lh_small, kPlaces[i], DSN_FONT_SMALL, DSN_ALIGN_CENTER, DSN_TEXT_BOLD);
      const int cy = roomy ? top + ui::lh_small + 4 : top;
      card(x, cy, cw, ch, d, false);
      char name[40];
      name_of(d.id, name, sizeof name);
      if (roomy) {
        const int used = ui::paragraph(x, cy + ch + 6, cw, name, DSN_FONT_SMALL, DSN_TEXT_BOLD, 2, DSN_ALIGN_CENTER);
        if (d.reversed)
          ui::text(x, cy + ch + 6 + used, cw, ui::lh_small, "Reversed", DSN_FONT_SMALL, DSN_ALIGN_CENTER, 0);
      } else {
        char line_s[64];
        std::snprintf(line_s, sizeof line_s, d.reversed ? "%s: %s, Rev" : "%s: %s", kPlaces[i], name);
        // As wide as the card and most of the gap beside it.
        ui::paragraph(x - (gap - 8) / 2, cy + ch + 4, cw + gap - 8, line_s, DSN_FONT_SMALL, DSN_TEXT_BOLD, 1,
                      DSN_ALIGN_CENTER);
      }
    }
  }
}

void start(int& kind, int& index) { kind = T_DRAW, index = 0; }

const char* confirm(int kind) {
  static const char* const kSay[T_KINDS] = {"One", "Three", "Arcana", "Reversed", "Shuffle", "Draw"};
  return kind < T_KINDS ? kSay[kind] : "";
}

void press(const ui::Target& t) {
  switch (t.kind) {
    case T_ONE:
    case T_THREE:
      table.spread = t.kind == T_THREE;
      break;
    case T_ARCANA:
      table.arcana = static_cast<tt::Arcana>((static_cast<int>(table.arcana) + 1) % static_cast<int>(tt::Arcana::Count));
      // The deck changes, so it is gathered and shuffled.
      tt::shuffle(table, table.tarot, true);
      break;
    case T_REVERSED:
      table.reversals = !table.reversals;
      break;
    case T_SHUFFLE:
      tt::shuffle(table, table.tarot, true);
      break;
    case T_DRAW:
      tt::draw(table, table.tarot, table.spread ? tt::kSpread : 1, true);
      break;
  }
  save();
}

int missing_art() {
  ui::bar("Tarot");
  ui::paragraph(ui::GUTTER, ui::content_top() + ui::lh_body, ui::w - 2 * ui::GUTTER,
                "The cards' pictures are missing. Copy tarot.dat into this app's folder on the card, beside app.bin.",
                DSN_FONT_BODY, 0, 6, DSN_ALIGN_CENTER);
  ui::describe(0, 0, ui::w, ui::h, "status\nmissing tarot.dat");
  dsn_button_hints("Exit\n\n\n", 4);
  dsn_refresh();
  for (;;)
    if (DSN_EV_TYPE(dsn_wait_event()) == DSN_EV_BACK) return 0;
}

}  // namespace

int main() {
  ui::init();
  load_or_start();
  if (!art_ok()) return missing_art();
  const ui::Screen screen = {paint, start, confirm, "Exit"};
  ui::frame(screen);
  for (;;) {
    ui::Input in;
    ui::Target t;
    const ui::Got got = ui::next_input(in, t);
    if (got == ui::Got::Nothing) continue;
    if (got == ui::Got::Input) {
      if (in == ui::Input::Back) return 0;
      press(t);
    }
    ui::frame(screen);
  }
}
