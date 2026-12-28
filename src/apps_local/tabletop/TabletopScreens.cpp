#include "TabletopScreens.h"

#include <FreeInkUIIcon.h>
#include <InflateStream.h>
#include <Logging.h>
#include <Memory.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "TabletopArt.h"
#include "TabletopRws.h"

namespace tabletopui {

namespace {

namespace mt = mytables;
namespace my = mythic;
namespace tt = tabletop;

const fui::Paint kBlack = fui::Paint::solid(fui::Color::Black);
const fui::Paint kWhite = fui::Paint::solid(fui::Color::White);
const fui::Paint kGrey = fui::Paint::dither(fui::Color::DarkGray);
constexpr fui::FontId kTextSlot = 3;
constexpr int kButtonsY = 732;
FontBinder* gFonts = nullptr;

// The reader's own faces, for letters the cuts have not got: ubuntu_8,
// rubik_12 and notosans_18, as in lib/EpdFont/builtinFonts.
constexpr toybox::CutMetrics kWideTileCut{19, 16, 12};
constexpr toybox::CutMetrics kWideButtonCut{30, 24, 18};
constexpr toybox::CutMetrics kWideUiCut{51, 41, 27};

const toybox::CutMetrics& cutOf(const Face f) {
  switch (f) {
    case Face::Tile:
      return toybox::kTileCut;
    case Face::Button:
      return toybox::kButtonCut;
    case Face::Ui:
      return toybox::kUiCut;
    case Face::Display:
      return toybox::kDisplayCut;
    case Face::Large:
      return toybox::kLargeCut;
    case Face::WideTile:
      return kWideTileCut;
    case Face::WideButton:
      return kWideButtonCut;
    case Face::WideUi:
      return kWideUiCut;
    case Face::Huge:
    default:
      return toybox::kHugeCut;
  }
}

// The face for these words: `f`, or its wide stand-in when a letter is outside
// the Rubik cuts, which hold plain English only.
Face faceFor(const char* text, const Face f) {
  for (const char* c = text; *c; ++c)
    if (static_cast<unsigned char>(*c) >= 0x80)
      return f == Face::Tile ? Face::WideTile : f == Face::Button ? Face::WideButton : Face::WideUi;
  return f;
}

fui::TextStyle face(const Face f, const fui::TextAlign align = fui::TextAlign::Center, const bool paper = false) {
  if (gFonts) gFonts->bind(kTextSlot, f);
  fui::TextStyle t;
  t.font = kTextSlot;
  t.align = align;
  if (paper) t.color = fui::Color::White;
  return t;
}

fui::Rect rect(const int x, const int y, const int w, const int h) {
  return fui::makeRect(static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(w),
                       static_cast<int16_t>(h));
}

void say(toybox::Screen& screen, const fui::Rect& box, const char* text, const Face wanted,
         const fui::TextAlign align = fui::TextAlign::Center, const bool paper = false) {
  const Face f = faceFor(text, wanted);
  screen.target().text(toybox::inkCentred(box, cutOf(f)), text, face(f, align, paper));
}

// Grey words on paper: black type with every other pixel knocked back to
// white. The renderer has no dithered text, and a checkerboard over the ink
// is what a grey glyph would be anyway. `box` must hold nothing but the words.
void sayGrey(toybox::Screen& screen, const fui::Rect& box, const char* text, const Face f) {
  say(screen, box, text, f);
  for (int y = box.y; y < box.bottom(); ++y) {
    for (int x = box.x + (y & 1); x < box.right(); x += 2) screen.target().fill(rect(x, y, 1, 1), kWhite);
  }
}

int widthOf(toybox::Screen& screen, const char* text, const Face f) {
  const fui::TextStyle t = face(faceFor(text, f));
  return screen.target().measureText(t.font, text, t).width;
}

// The largest of `faces` the text fits in, falling back to the last.
Face fit(toybox::Screen& screen, const char* text, const int width, std::initializer_list<Face> faces) {
  Face last = Face::Tile;
  for (const Face f : faces) {
    last = f;
    if (widthOf(screen, text, f) <= width) return f;
  }
  return last;
}

// Centred lines, up to `lines`.
void prose(toybox::Screen& screen, const fui::Rect& box, const char* text, const Face f, const uint8_t lines) {
  fui::TextStyle t = face(f);
  t.maxLines = lines;
  screen.target().text(box, text, t);
}

void icon(toybox::Screen& screen, const fui::Rect& box, const freeink::Icon& art, const bool paper = false) {
  screen.target().bitmap(box, fui::bitmapFromIcon(art), fui::BitmapMode::Center, paper ? kWhite : kBlack);
}

void iconAt(toybox::Screen& screen, const int cx, const int y, const freeink::Icon& art) {
  icon(screen, rect(cx - art.w / 2, y, art.w, art.h), art);
}

fui::ButtonProps pill(const char* label, const fui::ActionId action, const bool solid = true, const int value = 0) {
  fui::ButtonProps b;
  b.label = label;
  b.action = action;
  b.value = static_cast<int16_t>(value);
  b.radius = 10;
  if (!solid) b.styles = toybox::rowStyles();
  return b;
}

// A tappable region drawn by hand afterwards.
void hotspot(toybox::Screen& screen, const fui::Rect& r, const fui::ActionId action, const int value = 0) {
  fui::ButtonProps b;
  b.label = "";
  b.action = action;
  b.value = static_cast<int16_t>(value);
  b.styles = toybox::rowStyles();
  b.radius = 10;
  screen.button(b, r);
}

void header(toybox::Screen& screen, const char* title, const char* right) {
  fui::HeaderProps h;
  h.title = title;
  h.rightLabel = right;
  h.subtitleText = fui::TextStyle{};
  h.subtitleText.font = toybox::kUiFont;
  h.subtitleText.color = fui::Color::White;
  h.subtitleText.align = fui::TextAlign::Right;
  h.borderEdges = fui::EdgesNone;
  toybox::absoluteChrome(screen);
  toybox::headerBand(screen, h);
}

// A chip that is on (black) or off (outlined).
void chip(toybox::Screen& screen, const fui::Rect& r, const char* label, const bool on, const fui::ActionId action,
          const int value = 0) {
  hotspot(screen, r, action, value);
  screen.target().fill(r, on ? kBlack : kWhite, 10);
  screen.target().stroke(r, kBlack, 2, 10);
  say(screen, r, label, Face::Button, fui::TextAlign::Center, on);
}

// The same with nothing to do now: grey, and no tap.
void chipOff(toybox::Screen& screen, const fui::Rect& r, const char* label) {
  screen.target().fill(r, kWhite, 10);
  screen.target().stroke(r, kGrey, 2, 10);
  sayGrey(screen, rect(r.x + 4, r.y + 4, r.width - 8, r.height - 8), label, Face::Button);
}

// Back, then two pills sharing the rest of the row; the last is the loud one.
void bottomBar(toybox::Screen& screen, const char* middle, const fui::ActionId middleAction, const char* last,
               const fui::ActionId lastAction, const bool lastEnabled, const int middleValue = 0,
               const int lastValue = 0) {
  const int16_t w = screen.device().width;
  const fui::Rect back = rect(toybox::kMargin, kButtonsY, 64, toybox::kPillHeight);
  hotspot(screen, back, ActionBack);
  screen.target().fill(back, kWhite, 10);
  screen.target().stroke(back, kBlack, 2, 10);
  // A chevron, drawn: two short bars meeting at a point.
  const int cx = back.x + back.width / 2;
  const int cy = back.y + back.height / 2;
  for (int i = 0; i < 12; ++i) {
    screen.target().fill(rect(cx - 6 + i, cy - i - 1, 4, 3), kBlack);
    screen.target().fill(rect(cx - 6 + i, cy + i - 1, 4, 3), kBlack);
  }
  const int x = back.right() + toybox::kGutter;
  const int room = w - toybox::kMargin - x;
  const int half = (room - toybox::kGutter) / 2;
  screen.button(pill(middle, middleAction, false, middleValue), rect(x, kButtonsY, half, toybox::kPillHeight));
  const fui::Rect loud =
      rect(x + half + toybox::kGutter, kButtonsY, room - half - toybox::kGutter, toybox::kPillHeight);
  if (lastEnabled) {
    screen.button(pill(last, lastAction, true, lastValue), loud);
  } else {
    screen.target().stroke(loud, kGrey, 2, 10);
    say(screen, loud, last, Face::Ui);
  }
}

// ---- playing cards ------------------------------------------------------------

const freeink::Icon& playingSuitArt(const int suit, const int size) {
  const bool big = size >= 96;
  const bool mid = size >= 40 && !big;
  switch (suit & 3) {
    case 0:
      return big ? icon_tt_spades_96 : mid ? icon_tt_spades_40 : icon_tt_spades_24;
    case 1:
      return big ? icon_tt_hearts_96 : mid ? icon_tt_hearts_40 : icon_tt_hearts_24;
    case 2:
      return big ? icon_tt_diamonds_96 : mid ? icon_tt_diamonds_40 : icon_tt_diamonds_24;
    default:
      return big ? icon_tt_clubs_96 : mid ? icon_tt_clubs_40 : icon_tt_clubs_24;
  }
}

void cardFrame(toybox::Screen& screen, const fui::Rect& r, const int edge = 3) {
  screen.target().fill(r, kWhite, 12);
  screen.target().stroke(r, kBlack, edge, 12);
}

// A card back: one of The Pale Motel's three patterns, picked when the deck
// was shuffled, inside the card's frame.
struct BackArt {
  uint8_t back;
  const freeink::Icon* art;
};
const BackArt kBackArt[] = {
    {0, &icon_tt_back0_224x318}, {0, &icon_tt_back0_70x104},  {1, &icon_tt_back1_224x318},
    {1, &icon_tt_back1_70x104},  {2, &icon_tt_back2_224x348},
};

void cardBack(toybox::Screen& screen, const fui::Rect& r, const int back) {
  cardFrame(screen, r);
  const fui::Rect field = rect(r.x + 6, r.y + 6, r.width - 12, r.height - 12);
  for (const BackArt& b : kBackArt) {
    if (b.back == back && b.art->w == field.width && b.art->h == field.height) {
      icon(screen, field, *b.art);
      return;
    }
  }
}

void bigPlaying(toybox::Screen& screen, const fui::Rect& r, const uint8_t id) {
  cardFrame(screen, r);
  if (tt::isJoker(id)) {
    say(screen, rect(r.x, r.y + 14, r.width, 40), "JOKER", Face::Ui);
    iconAt(screen, r.x + r.width / 2, r.y + 54 + (r.height - 54 - 220) / 2, icon_tt_joker_220);
    return;
  }
  const char* rank = tt::rankShort(tt::playingRank(id));
  const int suit = tt::playingSuit(id);
  // Corners: the rank over a small suit, top left and bottom right.
  say(screen, rect(r.x + 10, r.y + 10, 60, 44), rank, Face::Display);
  iconAt(screen, r.x + 40, r.y + 58, playingSuitArt(suit, 40));
  say(screen, rect(r.right() - 70, r.bottom() - 54, 60, 44), rank, Face::Display);
  iconAt(screen, r.right() - 40, r.bottom() - 98, playingSuitArt(suit, 40));
  iconAt(screen, r.x + r.width / 2, r.y + (r.height - 96) / 2, playingSuitArt(suit, 96));
}

void miniPlaying(toybox::Screen& screen, const fui::Rect& r, const uint8_t id) {
  cardFrame(screen, r, 2);
  if (tt::isJoker(id)) {
    say(screen, rect(r.x, r.y + 6, r.width, 26), "JK", Face::Button);
    iconAt(screen, r.x + r.width / 2, r.bottom() - 52, icon_tt_joker_40);
    return;
  }
  say(screen, rect(r.x + 4, r.y + 8, r.width - 8, 28), tt::rankShort(tt::playingRank(id)), Face::Ui);
  iconAt(screen, r.x + r.width / 2, r.bottom() - 52, playingSuitArt(tt::playingSuit(id), 40));
}

// ---- tarot ----------------------------------------------------------------------

// A tarot card: Pamela Colman Smith's drawing, inflated from flash into a
// buffer for the one draw, and turned there when the card came up reversed.
// The drawing carries its own number and title, as the printed card does.
void drawRws(toybox::Screen& screen, const int x, const int y, const tabletopart::Packed& p, const bool turned) {
  const int stride = (p.w + 7) / 8;
  const size_t bytes = static_cast<size_t>(stride) * p.h;
  auto ink = makeUniqueNoThrow<uint8_t[]>(bytes);
  auto bits = makeUniqueNoThrow<uint8_t[]>(bytes);
  if (!ink || !bits) {
    LOG_ERR("TABLETOP", "OOM: %d bytes for a card", static_cast<int>(bytes * 2));
    return;
  }
  InflateStream inflate;
  if (!inflate.init(false)) {
    LOG_ERR("TABLETOP", "OOM: inflate state");
    return;
  }
  inflate.setSource(p.data, p.size);
  inflate.setZlibWrapped();
  if (!inflate.read(ink.get(), bytes)) {
    LOG_ERR("TABLETOP", "Card art did not inflate");
    return;
  }
  // freeink::Icon is 1 for paper, MSB first; the packed art is 1 for ink.
  if (!turned) {
    for (size_t i = 0; i < bytes; ++i) bits[i] = static_cast<uint8_t>(~ink[i]);
  } else {
    std::memset(bits.get(), 0xFF, bytes);
    for (int yy = 0; yy < p.h; ++yy) {
      const uint8_t* row = ink.get() + yy * stride;
      uint8_t* out = bits.get() + (p.h - 1 - yy) * stride;
      for (int xx = 0; xx < p.w; ++xx) {
        if (row[xx >> 3] & (0x80 >> (xx & 7))) {
          const int tx = p.w - 1 - xx;
          out[tx >> 3] = static_cast<uint8_t>(out[tx >> 3] & ~(0x80 >> (tx & 7)));
        }
      }
    }
  }
  const freeink::Icon art = {static_cast<uint16_t>(p.w), static_cast<uint16_t>(p.h), static_cast<uint16_t>(p.h / 2),
                             bits.get()};
  icon(screen, rect(x, y, p.w, p.h), art);
}

// A minor's suit, for the strip of earlier draws.
const freeink::Icon& tarotSuitArt(const int suit) {
  switch (suit & 3) {
    case 0:
      return icon_tt_wands_40;
    case 1:
      return icon_tt_cups_40;
    case 2:
      return icon_tt_swords_40;
    default:
      return icon_tt_pentacles_40;
  }
}

// A tarot card at full size (one card) or spread size, all 78 drawn.
void tarotCard(toybox::Screen& screen, const fui::Rect& r, const tt::Drawn& d, const bool big) {
  cardFrame(screen, r);
  const tabletopart::Packed& p = (big ? tabletopart::kRws_big : tabletopart::kRws_spread)[d.id];
  drawRws(screen, r.x + (r.width - p.w) / 2, r.y + (r.height - p.h) / 2, p, d.reversed);
}

void miniTarot(toybox::Screen& screen, const fui::Rect& r, const tt::Drawn& d) {
  cardFrame(screen, r, 2);
  if (tt::isMajor(d.id)) {
    say(screen, rect(r.x + 2, r.y + 8, r.width - 4, 28), tt::roman(d.id),
        fit(screen, tt::roman(d.id), r.width - 8, {Face::Ui, Face::Button}));
    char name[32];
    tt::cardName(d.id, true, name, sizeof(name));
    const char* shortName = std::strncmp(name, "THE ", 4) == 0 ? name + 4 : name;
    prose(screen, rect(r.x + 3, r.y + 40, r.width - 6, 44), shortName, Face::Tile, 3);
  } else {
    say(screen, rect(r.x + 2, r.y + 4, r.width - 4, 22), tt::rankWord(tt::tarotRank(d.id)), Face::Tile);
    iconAt(screen, r.x + r.width / 2, r.y + 30, tarotSuitArt(tt::tarotSuit(d.id)));
  }
  if (d.reversed) say(screen, rect(r.x + 2, r.bottom() - 26, r.width - 4, 22), "REV", Face::Tile);
}

// The strip of earlier draws, newest on the left.
void earlier(toybox::Screen& screen, const tt::Deck& deck, const bool tarot, const int top) {
  if (deck.historyLen == 0) return;
  const int16_t w = screen.device().width;
  say(screen, rect(toybox::kMargin, top, w - 2 * toybox::kMargin, 22), "EARLIER", Face::Tile, fui::TextAlign::Left);
  screen.target().fill(rect(toybox::kMargin + 76, top + 10, w - 2 * toybox::kMargin - 76, 2), kBlack);
  constexpr int kW = 76;
  const int h = tarot ? 112 : 106;
  for (int i = 0; i < deck.historyLen; ++i) {
    const tt::Drawn& d = deck.history[deck.historyLen - 1 - i];
    const fui::Rect r = rect(toybox::kMargin + 10 + i * (kW + 12), top + 30, kW, h);
    if (tarot) {
      miniTarot(screen, r, d);
    } else {
      miniPlaying(screen, r, d.id);
    }
  }
}

// ---- dice -------------------------------------------------------------------------

const freeink::Icon& dieArt(const int kind, const bool big) {
  switch (kind) {
    case 0:
      return big ? icon_tt_d4_96 : icon_tt_d4_48;
    case 1:
      return big ? icon_tt_d6_96 : icon_tt_d6_48;
    case 2:
      return big ? icon_tt_d8_96 : icon_tt_d8_48;
    case 3:
      return big ? icon_tt_d10_96 : icon_tt_d10_48;
    case 4:
      return big ? icon_tt_d12_96 : icon_tt_d12_48;
    case 5:
      return big ? icon_tt_d20_96 : icon_tt_d20_48;
    default:
      return big ? icon_tt_d100_96 : icon_tt_d100_48;
  }
}

const char* const kDieNames[tt::kDieKinds] = {"d4", "d6", "d8", "d10", "d12", "d20", "d100"};

// A die with a number in it: a square for the two read off six-sided dice, a
// circle for any size without a shape of its own.
void die(toybox::Screen& screen, const int x, const int y, const int kind, const char* text) {
  const bool sixes = kind >= tt::kDieKinds && !tt::addsUp(static_cast<tt::Die>(kind));
  const freeink::Icon& art = dieArt(sixes ? 1 : kind, true);
  icon(screen, rect(x, y, art.w, art.h), art);
  // The triangle's middle sits low and narrow: a smaller number, lower down.
  const int drop = kind == 0 ? 11 : 0;
  say(screen, rect(x, y + drop, art.w, art.h), text, fit(screen, text, 66, {Face::Ui, Face::Button}));
}

// The genre under the Oracle's name, the two engines included.
const char* genreTile(const tt::Genre genre) {
  static constexpr const char* kGenreTile[tt::kGenres] = {"Fantasy", "Sci-fi", "Mystery", "One Page", "Recluse"};
  return kGenreTile[static_cast<int>(genre) % tt::kGenres];
}

// Under the Oracle's door: what it last said, and which oracle.
void oracleStatus(const tt::Oracle& o, const mt::Options& options, char* line, const size_t lineSize, char* sub,
                  const size_t subSize) {
  if (options.mine) {
    std::snprintf(line, lineSize, "%s", options.table[0] ? options.table : "Pick a table");
    std::snprintf(sub, subSize, "My tables");
    return;
  }
  if (options.mythic) {
    std::snprintf(line, lineSize, "Mythic GME 2e");
    std::snprintf(sub, subSize, "Solo engine");
    return;
  }
  if (o.len) {
    tt::title(o.log[o.len - 1], line, static_cast<int>(lineSize));
  } else {
    std::snprintf(line, lineSize, "Ask a question");
  }
  std::snprintf(sub, subSize, "%s", genreTile(o.genre));
}

// Under the dice: the last roll, added up or by kind.
void diceStatus(const tt::Dice& d, const mt::Options& options, char* line, const size_t lineSize) {
  if (!d.rolled) {
    std::snprintf(line, lineSize, "%s", d.count ? "Ready to roll" : "No dice picked");
  } else if (options.total) {
    char last[tt::kFacesBytes];
    tt::result(d, true, last, sizeof(last));
    std::snprintf(line, lineSize, "Last roll: %s", last);
  } else {
    tt::grouped(d, line, static_cast<int>(lineSize));
  }
}

}  // namespace

void useFonts(FontBinder* binder) { gFonts = binder; }

// ---- menu ---------------------------------------------------------------------------

// What a tool's door says about it: a line and, for some, a second one.
void status(const tt::Table& t, const mt::Options& options, const Screen tool, char* line, const size_t lineSize,
            char* sub, const size_t subSize) {
  line[0] = '\0';
  sub[0] = '\0';
  switch (tool) {
    case Screen::Cards:
      std::snprintf(line, lineSize, "%d of %d left", t.cards.left, t.cards.size);
      std::snprintf(sub, subSize, "%s", t.jokers ? "With jokers" : "No jokers");
      break;
    case Screen::Tarot:
      std::snprintf(line, lineSize, "%d of %d left", t.tarot.left, t.tarot.size);
      std::snprintf(sub, subSize, "%s", t.spread ? "Three-card spread" : "One at a time");
      break;
    case Screen::Dice: {
      const tt::Dice& d = t.dice;
      tt::formula(d, sub, static_cast<int>(subSize));
      diceStatus(d, options, line, lineSize);
      break;
    }
    case Screen::Oracle:
    case Screen::OracleLog:
      oracleStatus(t.oracle, options, line, lineSize, sub, subSize);
      break;
    case Screen::HitPoints: {
      const tt::HitPoints& h = t.hp;
      if (h.shown == 3) {
        std::snprintf(line, lineSize, "%d / %d / %d", h.value[0], h.value[1], h.value[2]);
      } else if (h.shown == 2) {
        std::snprintf(line, lineSize, "%d / %d", h.value[0], h.value[1]);
      } else {
        std::snprintf(line, lineSize, "%d", h.value[0]);
      }
      break;
    }
    case Screen::Clocks: {
      const tt::Trackers& k = t.trackers;
      if (k.n == 0) {
        std::snprintf(line, lineSize, "none yet");
      } else {
        int full = 0;
        for (int i = 0; i < k.n; ++i) full += tt::isFull(k.item[i]) ? 1 : 0;
        std::snprintf(line, lineSize, full ? "%d, %d full" : "%d running", k.n, full);
      }
      break;
    }
    default:
      break;
  }
}

void buildMenu(toybox::Screen& screen, const tt::Table& t, const mt::Options& options) {
  header(screen, "TABLETOP", nullptr);
  const int16_t w = screen.device().width;
  constexpr int kGap = 12;
  // Four doors, then a band for hit points across the bottom.
  constexpr int kTileH = 286;
  const int tw = (w - 2 * toybox::kMargin - kGap) / 2;
  char line[40];
  char sub[40];
  for (int i = 0; i < 4; ++i) {
    const fui::Rect r = rect(toybox::kMargin + (i % 2) * (tw + kGap), 90 + (i / 2) * (kTileH + kGap), tw, kTileH);
    hotspot(screen, r, ActionOpen, i + 1);
    screen.target().fill(r, kWhite, 14);
    screen.target().stroke(r, kBlack, 2, 14);
    const int cx = r.x + r.width / 2;
    const char* title = i == 0 ? "CARDS" : i == 1 ? "TAROT" : i == 2 ? "DICE" : "ORACLE";
    line[0] = sub[0] = '\0';
    if (i == 0) {
      // Two cards, one behind the other.
      cardBack(screen, rect(cx - 60, r.y + 26, 82, 116), t.cards.back);
      cardFrame(screen, rect(cx - 22, r.y + 50, 82, 116));
      say(screen, rect(cx - 16, r.y + 58, 30, 26), "A", Face::Ui);
      iconAt(screen, cx + 19, r.y + 98, icon_tt_spades_40);
      std::snprintf(line, sizeof(line), "%d of %d left", t.cards.left, t.cards.size);
      std::snprintf(sub, sizeof(sub), "%s", t.jokers ? "With jokers" : "No jokers");
    } else if (i == 1) {
      const tabletopart::Packed& fool = tabletopart::kRws_menu[0];
      const fui::Rect c = rect(cx - 54, r.y + 8, 108, 168);
      cardFrame(screen, c);
      drawRws(screen, c.x + (c.width - fool.w) / 2, c.y + (c.height - fool.h) / 2, fool, false);
      std::snprintf(line, sizeof(line), "%d of %d left", t.tarot.left, t.tarot.size);
      std::snprintf(sub, sizeof(sub), "%s", t.spread ? "Three-card spread" : "One at a time");
    } else if (i == 2) {
      die(screen, cx - 74, r.y + 30, 5, "20");
      icon(screen, rect(cx + 22, r.y + 112, 48, 48), icon_tt_d6_48);
      say(screen, rect(cx + 22, r.y + 112, 48, 48), "6", Face::Ui);
      const tt::Dice& d = t.dice;
      tt::formula(d, sub, sizeof(sub));
      diceStatus(d, options, line, sizeof(line));
    } else {
      iconAt(screen, cx, r.y + 38, icon_tt_crystal_ball_120);
      oracleStatus(t.oracle, options, line, sizeof(line), sub, sizeof(sub));
    }
    say(screen, rect(r.x + 8, r.y + kTileH - 106, r.width - 16, 44), title, Face::Display);
    say(screen, rect(r.x + 8, r.y + kTileH - 62, r.width - 16, 28), line,
        fit(screen, line, r.width - 16, {Face::Ui, Face::Button, Face::Tile}));
    say(screen, rect(r.x + 8, r.y + kTileH - 34, r.width - 16, 24), sub,
        fit(screen, sub, r.width - 16, {Face::Button, Face::Tile}));
  }
  // Two bands under the doors: hit points, and clocks and tracks.
  const int bandY = 90 + 2 * (kTileH + kGap);
  const int bandW = (w - 2 * toybox::kMargin - kGap) / 2;
  const fui::Rect hpBand = rect(toybox::kMargin, bandY, bandW, 88);
  const fui::Rect ckBand = rect(w - toybox::kMargin - bandW, bandY, bandW, 88);
  hotspot(screen, hpBand, ActionOpen, static_cast<int>(Screen::HitPoints));
  hotspot(screen, ckBand, ActionOpen, static_cast<int>(Screen::Clocks));
  for (const fui::Rect& band : {hpBand, ckBand}) {
    screen.target().fill(band, kWhite, 14);
    screen.target().stroke(band, kBlack, 2, 14);
  }
  const tt::HitPoints& h = t.hp;
  if (h.shown == 3) {
    std::snprintf(line, sizeof(line), "%d / %d / %d", h.value[0], h.value[1], h.value[2]);
  } else if (h.shown == 2) {
    std::snprintf(line, sizeof(line), "%d / %d", h.value[0], h.value[1]);
  } else {
    std::snprintf(line, sizeof(line), "%d", h.value[0]);
  }
  say(screen, rect(hpBand.x, hpBand.y + 8, hpBand.width, 30), "HIT POINTS", Face::Button);
  say(screen, rect(hpBand.x + 8, hpBand.y + 36, hpBand.width - 16, 44), line,
      fit(screen, line, hpBand.width - 16, {Face::Display, Face::Ui}));
  say(screen, rect(ckBand.x, ckBand.y + 8, ckBand.width, 30), "CLOCKS", Face::Button);
  const tt::Trackers& k = t.trackers;
  if (k.n == 0) {
    std::snprintf(line, sizeof(line), "none yet");
  } else {
    int full = 0;
    for (int i = 0; i < k.n; ++i) full += tt::isFull(k.item[i]) ? 1 : 0;
    std::snprintf(line, sizeof(line), full ? "%d, %d full" : "%d running", k.n, full);
  }
  say(screen, rect(ckBand.x + 8, ckBand.y + 36, ckBand.width - 16, 44), line,
      fit(screen, line, ckBand.width - 16, {Face::Display, Face::Ui, Face::Button}));
}

// ---- cards ---------------------------------------------------------------------------

void buildCards(toybox::Screen& screen, const tt::Table& t) {
  const tt::Deck& deck = t.cards;
  char right[17];
  std::snprintf(right, sizeof(right), "%d LEFT", deck.left);
  header(screen, "CARDS", right);
  const int16_t w = screen.device().width;
  char line[40];
  std::snprintf(line, sizeof(line), "DECK OF %d", deck.size);
  say(screen, rect(toybox::kMargin, 96, 200, 44), line, Face::Button, fui::TextAlign::Left);
  chip(screen, rect(w - toybox::kMargin - 190, 96, 190, 44), t.jokers ? "JOKERS ON" : "JOKERS OFF", t.jokers,
       ActionJokers);

  const fui::Rect card = rect((w - 236) / 2, 156, 236, 330);
  if (deck.shown) {
    bigPlaying(screen, card, deck.current[0].id);
    tt::cardName(deck.current[0].id, false, line, sizeof(line));
    say(screen, rect(0, card.bottom() + 8, w, 30), line, Face::Button);
  } else {
    cardBack(screen, card, deck.back);
    say(screen, rect(0, card.bottom() + 8, w, 30), deck.left ? "Shuffled. Tap DRAW." : "The deck is empty.",
        Face::Button);
  }
  earlier(screen, deck, false, 540);
  bottomBar(screen, "SHUFFLE", ActionShuffle, deck.left ? "DRAW" : "EMPTY", ActionDraw, deck.left > 0);
}

// ---- tarot ---------------------------------------------------------------------------

void buildTarot(toybox::Screen& screen, const tt::Table& t) {
  const tt::Deck& deck = t.tarot;
  char right[17];
  std::snprintf(right, sizeof(right), "%d LEFT", deck.left);
  header(screen, "TAROT", right);
  const int16_t w = screen.device().width;
  const int m = toybox::kMargin;
  chip(screen, rect(m, 96, 84, 44), "ONE", !t.spread, ActionSpread, 0);
  chip(screen, rect(m + 92, 96, 96, 44), "THREE", t.spread, ActionSpread, 1);
  // Which arcana the deck holds, a tap stepping through all, major and minor.
  const char* arcana = t.arcana == tt::Arcana::Major ? "MAJOR" : t.arcana == tt::Arcana::Minor ? "MINOR" : "ALL";
  chip(screen, rect(m + 196, 96, 104, 44), arcana, t.arcana != tt::Arcana::All, ActionArcana);
  chip(screen, rect(w - m - 140, 96, 140, 44), "REVERSED", t.reversals, ActionReversals);

  if (deck.shown == 0) {
    const fui::Rect card = rect((w - 236) / 2, 156, 236, 360);
    cardBack(screen, card, deck.back);
    say(screen, rect(0, card.bottom() + 6, w, 30), deck.left ? "Shuffled. Tap DRAW." : "The deck is empty.",
        Face::Button);
  } else if (deck.shown == 1) {
    // The card, its name under it.
    const tt::Drawn& d = deck.current[0];
    const fui::Rect card = rect((w - 236) / 2, 156, 236, 360);
    tarotCard(screen, card, d, true);
    char name[32];
    tt::cardName(d.id, true, name, sizeof(name));
    char line[48];
    std::snprintf(line, sizeof(line), d.reversed ? "%s, REVERSED" : "%s", name);
    say(screen, rect(m, card.bottom() + 6, w - 2 * m, 30), line,
        fit(screen, line, w - 2 * m, {Face::Button, Face::Tile}));
  } else {
    const char* const places[3] = {"PAST", "PRESENT", "FUTURE"};
    constexpr int kW = 140;
    constexpr int kH = 226;
    const int gap = (w - 3 * kW - 2 * m) / 2;
    // The place heads each card, its name under it, REVERSED last; all of it
    // centred between the chips and the earlier cards' strip.
    constexpr int kBlockH = 32 + kH + 6 + 40 + 2 + 22;
    const int top = 148 + (552 - 148 - kBlockH) / 2 + 32;
    for (int i = 0; i < deck.shown; ++i) {
      const tt::Drawn& d = deck.current[i];
      const int x = m + i * (kW + gap);
      sayGrey(screen, rect(x, top - 32, kW, 26), places[i], Face::Button);
      const fui::Rect card = rect(x, top, kW, kH);
      tarotCard(screen, card, d, false);
      char name[32];
      tt::cardName(d.id, true, name, sizeof(name));
      prose(screen, rect(x, card.bottom() + 6, kW, 40), name, Face::Tile, 2);
      if (d.reversed) say(screen, rect(x, card.bottom() + 48, kW, 22), "REVERSED", Face::Tile);
    }
  }
  earlier(screen, deck, true, 556);
  const int want = t.spread ? 3 : 1;
  const char* label = deck.left >= want ? (t.spread ? "DRAW 3" : "DRAW") : deck.left ? "DRAW" : "EMPTY";
  bottomBar(screen, "SHUFFLE", ActionShuffle, label, ActionDraw, deck.left > 0);
}

// ---- dice ----------------------------------------------------------------------------

namespace {

// Paper on the black band, so it reads as a switch.
void headerChip(toybox::Screen& screen, const char* label, const fui::ActionId action) {
  const int w = widthOf(screen, label, Face::Button) + 36;
  const fui::Rect r = rect(screen.device().width - toybox::kMargin - w, 16, w, 44);
  hotspot(screen, r, action);
  screen.target().fill(r, kWhite, 10);
  say(screen, r, label, Face::Button);
}

// On one line if it fits, or as small as it goes over several.
void lineOrProse(toybox::Screen& screen, const fui::Rect& r, const char* text, std::initializer_list<Face> faces,
                 const int lines) {
  const Face f = fit(screen, text, r.width, faces);
  if (widthOf(screen, text, f) <= r.width)
    say(screen, r, text, f);
  else
    prose(screen, rect(r.x, r.y, r.width, 22 * lines), text, Face::Tile, static_cast<uint8_t>(lines));
}

// A roll in its parts (tt::groups), each one's values over its name, a rule
// between them, as large as the row lets them be.
void diceGroups(toybox::Screen& screen, const tt::Dice& d, const bool totals) {
  constexpr Face kFaces[] = {Face::Large, Face::Display, Face::Ui, Face::Button, Face::Tile};
  const int room = screen.device().width - 2 * toybox::kMargin;
  const int parts = tt::groups(d, totals);
  char value[tt::kFacesBytes];
  char name[tt::kFormulaBytes];
  int wide[tt::kMaxDice];
  Face f = Face::Tile;
  Face nameFace = Face::Tile;
  int gap = 0;
  int all = room + 1;
  // At each size the names in full, then small, then "9 dice" for the total's.
  bool brief = false;
  const auto nameOf = [&](const int i) {
    if (brief && i == 0) {
      int n = 0;
      for (int k = 0; k < d.count; ++k) n += tt::addsUp(static_cast<tt::Die>(d.pick[k])) ? 1 : 0;
      std::snprintf(name, sizeof(name), "%d dice", n);
    } else {
      tt::groupName(d, totals, i, name, sizeof(name));
    }
  };
  bool plain = false;
  for (int i = 0; i < d.count; ++i) plain = plain || tt::addsUp(static_cast<tt::Die>(d.pick[i]));
  for (int step = 0; step < 15 && all > room; ++step) {
    f = kFaces[step / 3];
    brief = step % 3 == 2;
    if (brief && !(totals && plain)) continue;
    gap = f == Face::Large || f == Face::Display ? 40 : f == Face::Tile ? 14 : 24;
    nameFace = step % 3 == 1 || f == Face::Tile ? Face::Tile : Face::Button;
    all = gap * (parts - 1);
    for (int i = 0; i < parts; ++i) {
      tt::groupValue(d, totals, i, "  ", value, sizeof(value));
      nameOf(i);
      const int nameW = widthOf(screen, name, nameFace);
      wide[i] = widthOf(screen, value, f);
      if (nameW > wide[i]) wide[i] = nameW;
      all += wide[i];
    }
  }
  if (all > room) {
    // Too many kinds for a row: as a sentence.
    char text[tt::kFacesBytes + tt::kFormulaBytes];
    int used = 0;
    for (int i = 0; i < parts && used < static_cast<int>(sizeof(text)); ++i) {
      tt::groupValue(d, totals, i, " ", value, sizeof(value));
      tt::groupName(d, totals, i, name, sizeof(name));
      used += std::snprintf(text + used, sizeof(text) - used, "%s%s = %s", i ? ",  " : "", name, value);
    }
    prose(screen, rect(toybox::kMargin, 204, room, 88), text, Face::Tile, 4);
    return;
  }
  int x = (screen.device().width - all) / 2;
  for (int i = 0; i < parts; ++i) {
    if (i) {
      screen.target().fill(rect(x + gap / 2 - 1, 206, 2, 82), kGrey);
      x += gap;
    }
    tt::groupValue(d, totals, i, "  ", value, sizeof(value));
    nameOf(i);
    say(screen, rect(x, 196, wide[i], 70), value, f);
    say(screen, rect(x, 266, wide[i], 26), name, nameFace);
    x += wide[i];
  }
}

// One roll of the log: its total large, then the dice it was over what each
// came up. Without totals the faces are what is large.
constexpr int kRollH = 62;
void diceRow(toybox::Screen& screen, const dicelog::Roll& r, const int x, const int y, const int width,
             const bool totals) {
  const tt::Dice d = dicelog::dice(r);
  char f[tt::kFormulaBytes];
  char faces[tt::kFacesBytes];
  char total[tt::kFacesBytes];
  tt::formula(d, f, sizeof(f));
  tt::grouped(d, faces, sizeof(faces));
  tt::result(d, true, total, sizeof(total));
  // A total in parts, "9 | +2 | 35", may take up to half the row.
  int totalW = widthOf(screen, total, Face::Button) + 12;
  totalW = totalW < 100 ? 100 : totalW > width / 2 ? width / 2 : totalW;
  // Every kind at once is too wide with the spaces in.
  if (widthOf(screen, f, Face::Tile) > width - (totals ? totalW : 0)) {
    char* to = f;
    for (const char* c = f; *c; ++c)
      if (*c != ' ') *to++ = *c;
    *to = '\0';
  }
  const auto left = [&](const int at, const int top, const int w, const int h, const char* text,
                        std::initializer_list<Face> sizes) {
    say(screen, rect(at, top, w, h), text, fit(screen, text, w, sizes), fui::TextAlign::Left);
  };
  if (totals) {
    left(x, y, totalW - 8, 54, total, {Face::Display, Face::Ui, Face::Button, Face::Tile});
    left(x + totalW, y + 2, width - totalW, 24, f, {Face::Button, Face::Tile});
    left(x + totalW, y + 27, width - totalW, 26, faces, {Face::Button, Face::Tile});
  } else {
    left(x, y, width, 34, faces, {Face::Ui, Face::Button, Face::Tile});
    left(x, y + 33, width, 22, f, {Face::Tile});
  }
}

// How many dice of a kind are in the tray, on the corner of its key.
void countDot(toybox::Screen& screen, const fui::Rect& cell, const int count) {
  if (!count) return;
  char n[12];
  std::snprintf(n, sizeof(n), "%d", count);
  const fui::Rect dot = rect(cell.right() - 20, cell.y - 8, 28, 28);
  screen.target().fill(dot, kBlack, 14);
  say(screen, dot, n, Face::Tile, fui::TextAlign::Center, true);
}

int countOf(const tt::Dice& d, const int kind) {
  int n = 0;
  for (int i = 0; i < d.count; ++i) n += d.pick[i] == kind ? 1 : 0;
  return n;
}

}  // namespace

void buildDice(toybox::Screen& screen, const tt::Table& t, const mt::Options& options, const dicelog::Log& log) {
  const tt::Dice& d = t.dice;
  header(screen, "DICE", nullptr);
  headerChip(screen, options.total ? "TOTAL ON" : "TOTAL OFF", ActionTotal);
  const int16_t w = screen.device().width;
  const int m = toybox::kMargin;

  // The kinds: tap to add one. The last key has the rest.
  constexpr int kCellW = 50;
  int more = d.count;
  for (int k = 0; k <= tt::kDieKinds; ++k) {
    const fui::Rect cell = rect(m + k * (w - 2 * m - kCellW) / tt::kDieKinds, 96, kCellW, 86);
    const bool last = k == tt::kDieKinds;
    hotspot(screen, cell, last ? ActionDiceMore : ActionAddDie, last ? 0 : k);
    screen.target().fill(cell, kWhite, 10);
    screen.target().stroke(cell, kBlack, 2, 10);
    if (last)
      say(screen, rect(cell.x, cell.y + 4, kCellW, 50), "+", Face::Display);
    else
      icon(screen, rect(cell.x + (kCellW - 48) / 2, cell.y + 6, 48, 48), dieArt(k, false));
    say(screen, rect(cell.x, cell.y + 56, kCellW, 26), last ? "more" : kDieNames[k], Face::Tile);
    const int count = last ? more : countOf(d, k);
    more -= count;
    countDot(screen, cell, count);
  }

  // The total and what made it.
  const int room = w - 2 * m;
  char f[tt::kFormulaBytes];
  tt::formula(d, f, sizeof(f));
  if (d.count == 0) {
    say(screen, rect(0, 204, w, 60), "Pick some dice", Face::Display);
    say(screen, rect(0, 266, w, 26), "Tap a die above to add it", Face::Button);
  } else if (d.rolled && (!options.total || tt::groups(d, true) > 1)) {
    diceGroups(screen, d, options.total);
  } else if (d.rolled) {
    char line[tt::kFacesBytes];
    tt::result(d, true, line, sizeof(line));
    say(screen, rect(m, 196, room, 70), line,
        fit(screen, line, room, {Face::Large, Face::Display, Face::Ui, Face::Button}));
    lineOrProse(screen, rect(m, 266, room, 26), f, {Face::Button, Face::Tile}, 2);
  } else {
    lineOrProse(screen, rect(m, 204, room, 60), f, {Face::Display, Face::Ui, Face::Button, Face::Tile}, 3);
    say(screen, rect(0, 268, w, 26), "Tap ROLL", Face::Button);
  }

  // The tray: tap a die to take it away.
  constexpr int kDie = 96;
  constexpr int kStep = 16;
  for (int i = 0; i < d.count; ++i) {
    const int row = i / 4;
    const int col = i % 4;
    const int inRow = (d.count - row * 4) < 4 ? d.count - row * 4 : 4;
    const int rowW = inRow * kDie + (inRow - 1) * kStep;
    const int x = (w - rowW) / 2 + col * (kDie + kStep);
    const int y = 306 + row * (kDie + kStep);
    hotspot(screen, rect(x, y, kDie, kDie), ActionRemoveDie, i);
    screen.target().fill(rect(x - 2, y - 2, kDie + 4, kDie + 4), kWhite);
    const auto kind = static_cast<tt::Die>(d.pick[i]);
    char v[tt::kDieNameBytes] = "?";
    if (d.rolled) tt::faceText(kind, d.value[i], v);
    die(screen, x, y, d.pick[i], v);
    // A shape says which of the row's dice it is; the others say it in words.
    if (d.pick[i] >= tt::kDieKinds) {
      tt::dieName(kind, v);
      say(screen, rect(x, y + 94, kDie, 16), v, Face::Tile);
    }
  }

  // The rolls before this one, as many as the tray leaves room for, and the way
  // to all of them. A full tray leaves one, without the word over it.
  if (log.len) {
    constexpr int kLogW = 72;
    const int rows = (d.count + 3) / 4;
    int y = 306 + rows * (kDie + kStep);
    int i = log.len - 1 - (dicelog::onTable(log, d) ? 1 : 0);
    if (rows < 3) {
      if (i >= 0) sayGrey(screen, rect(m, y, widthOf(screen, "EARLIER", Face::Tile) + 2, 22), "EARLIER", Face::Tile);
      y += 26;
    }
    chip(screen, rect(w - m - kLogW, y + 3, kLogW, 48), "LOG", false, ActionDiceLog);
    for (int width = w - 2 * m - kLogW - 12; i >= 0 && y + kRollH - 6 <= kButtonsY - 8;
         --i, y += kRollH, width = w - 2 * m) {
      diceRow(screen, log.roll[i], m, y, width, options.total);
      if (i > 0 && y + 2 * kRollH - 6 <= kButtonsY - 8) screen.target().fill(rect(m, y + 57, width, 1), kGrey);
    }
  }
  bottomBar(screen, "CLEAR", ActionClear, "ROLL", ActionRoll, d.count > 0);
}

void buildDiceMore(toybox::Screen& screen, const tt::Table& t) {
  const tt::Dice& d = t.dice;
  header(screen, "MORE DICE", nullptr);
  const int m = toybox::kMargin;
  const int room = screen.device().width - 2 * m;
  const bool full = d.count >= tt::kMaxDice;
  char f[tt::kFormulaBytes];
  tt::formula(d, f, sizeof(f));
  lineOrProse(screen, rect(m, 90, room, 34), d.count ? f : "The tray is empty", {Face::Ui, Face::Button, Face::Tile},
              2);

  struct Key {
    tt::Die die;
    const char* what;
  };
  constexpr auto sized = [](const int sides) { return static_cast<tt::Die>(tt::kSizedDie + sides); };
  constexpr Key kKeys[] = {{sized(2), "a coin"},         {sized(3), nullptr},       {sized(5), nullptr},
                           {sized(7), nullptr},          {sized(24), nullptr},      {sized(30), nullptr},
                           {tt::Die::Fate, "-, 0 or +"}, {tt::Die::D66, "11 to 66"}};
  constexpr int kGap = 12;
  const int kw = (room - 3 * kGap) / 4;
  char name[tt::kDieNameBytes];
  for (int i = 0; i < 8; ++i) {
    const Key& k = kKeys[i];
    const fui::Rect cell = rect(m + i % 4 * (kw + kGap), 144 + i / 4 * 98, kw, 84);
    hotspot(screen, cell, ActionAddDie, static_cast<int>(k.die));
    screen.target().fill(cell, kWhite, 10);
    screen.target().stroke(cell, kBlack, 2, 10);
    tt::dieName(k.die, name);
    say(screen, rect(cell.x, cell.y + (k.what ? 10 : 22), kw, 40), name, Face::Ui);
    if (k.what) say(screen, rect(cell.x, cell.y + 52, kw, 22), k.what, Face::Tile);
    countDot(screen, cell, countOf(d, static_cast<int>(k.die)));
  }

  // Any other size.
  screen.target().fill(rect(m, 350, room, 2), kBlack);
  say(screen, rect(m, 364, room, 26), "ANY OTHER DIE, d2 to d1000", Face::Tile, fui::TextAlign::Left);
  const tt::Die own = tt::dieOf(t.dieSize);
  tt::dieName(own, name);
  say(screen, rect(m, 390, room, 76), name, Face::Large);
  constexpr int kBy[] = {-100, -10, -1, 1, 10, 100};
  const int sw = (room - 5 * 8) / 6;
  char label[40];
  for (int i = 0; i < 6; ++i) {
    std::snprintf(label, sizeof(label), kBy[i] > 0 ? "+%d" : "%d", kBy[i]);
    chip(screen, rect(m + i * (sw + 8), 474, sw, 56), label, false, ActionDieSize, kBy[i]);
  }
  std::snprintf(label, sizeof(label), "ADD %s", name);
  const fui::Rect add = rect(m, 544, room, 56);
  chip(screen, add, label, !full, ActionAddDie, static_cast<int>(own));
  say(screen, rect(m, 616, room, 26),
      full ? "The tray is full: twelve dice at most." : "Tap a die to add it to the tray.", Face::Button);
  bottomBar(screen, "CLEAR", ActionClear, "DONE", ActionBack, true);
}

void buildDiceLog(toybox::Screen& screen, const dicelog::Log& log, const bool totals, const int page) {
  constexpr int kTop = 96;
  constexpr int kAPage = (kButtonsY - 8 - kTop) / kRollH;
  const int pages = (log.len + kAPage - 1) / kAPage;
  const int shown = pages ? page % pages : 0;
  char right[24];
  if (pages > 1)
    std::snprintf(right, sizeof(right), "%d/%d", shown + 1, pages);
  else
    std::snprintf(right, sizeof(right), "%d", log.len);
  header(screen, "DICE LOG", log.len ? right : nullptr);
  const int m = toybox::kMargin;
  const int width = screen.device().width - 2 * m;
  if (!log.len) prose(screen, rect(m, 300, width, 80), "Nothing rolled yet.", Face::Ui, 1);
  for (int i = 0; i < kAPage; ++i) {
    const int at = log.len - 1 - shown * kAPage - i;
    if (at < 0) break;
    diceRow(screen, log.roll[at], m, kTop + i * kRollH, width, totals);
    screen.target().fill(rect(m, kTop + i * kRollH + 57, width, 1), kGrey);
  }
  if (pages > 1) {
    // The loud key turns the page; from the last it goes back to the first.
    bottomBar(screen, "CLEAR", ActionClear, shown + 1 < pages ? "NEXT" : "FIRST", ActionLogPage, true);
  } else {
    bottomBar(screen, "CLEAR", ActionClear, "DONE", ActionBack, true);
  }
}

// ---- oracle --------------------------------------------------------------------------

namespace {

constexpr tt::Kind kTables[] = {tt::Kind::Spark, tt::Kind::Detail, tt::Kind::Twist,  tt::Kind::Person, tt::Kind::Place,
                                tt::Kind::Clue,  tt::Kind::Danger, tt::Kind::Chance, tt::Kind::Fight};
constexpr int kTableCount = sizeof(kTables) / sizeof(kTables[0]);

// A button with its label shrunk to fit.
void key(toybox::Screen& screen, const fui::Rect& r, const char* label, const bool on, const fui::ActionId action,
         const int value) {
  hotspot(screen, r, action, value);
  screen.target().fill(r, on ? kBlack : kWhite, 10);
  screen.target().stroke(r, kBlack, 2, 10);
  say(screen, r, label, fit(screen, label, r.width - 10, {Face::Button, Face::Tile}), fui::TextAlign::Center, on);
}

// A section label with a rule running to the right edge.
void label(toybox::Screen& screen, const int y, const char* text) {
  const int16_t w = screen.device().width;
  const int tw = widthOf(screen, text, Face::Tile);
  say(screen, rect(toybox::kMargin, y, tw + 4, 22), text, Face::Tile, fui::TextAlign::Left);
  screen.target().fill(rect(toybox::kMargin + tw + 12, y + 10, w - 2 * toybox::kMargin - tw - 12, 2), kBlack);
}

// The newest reading, large: its title, the sentence, the dice under it. A
// title too long for one line takes two; a sentence too long for the space
// goes down a size before it is cut.
void readingCard(toybox::Screen& screen, const fui::Rect& r, const tt::Oracle& o) {
  screen.target().fill(r, kWhite, 14);
  screen.target().stroke(r, kBlack, 2, 14);
  const fui::Rect in = rect(r.x + 16, r.y, r.width - 32, r.height);
  if (o.len == 0) {
    prose(screen, rect(in.x, r.y + r.height / 2 - 40, in.width, 80), "Ask a question, or roll on a table.", Face::Ui,
          2);
    return;
  }
  const tt::Reading& last = o.log[o.len - 1];
  char t[64];
  char b[256];
  char m[48];
  tt::title(last, t, sizeof(t));
  tt::body(last, b, sizeof(b));
  tt::meta(last, m, sizeof(m));
  const bool engine = tt::isEngine(static_cast<tt::Genre>(last.genre));
  if (tt::named(last) || (engine && last.kind != 0)) {
    const char* kind = engine ? tt::engineKindName(last) : tt::kindName(static_cast<tt::Kind>(last.kind));
    sayGrey(screen, rect(in.x, r.y + 12, widthOf(screen, kind, Face::Tile) + 2, 22), kind, Face::Tile);
  }
  auto& tg = screen.target();
  int bodyTop = r.y + 100;
  if (widthOf(screen, t, Face::Ui) <= in.width) {
    const Face tf = fit(screen, t, in.width, {Face::Large, Face::Display, Face::Ui});
    say(screen, rect(in.x, r.y + 38, in.width, 56), t, tf, fui::TextAlign::Left);
  } else {
    fui::TextStyle ts = face(Face::Ui, fui::TextAlign::Left);
    ts.maxLines = 2;
    const int th = fui::measureWrappedText(tg, t, ts, in.width).height;
    tg.text(rect(in.x, r.y + 38, in.width, th), t, ts);
    bodyTop = r.y + 38 + th + 10;
  }
  const int room = r.bottom() - (m[0] ? 34 : 10) - bodyTop;
  fui::TextStyle st = face(Face::Button, fui::TextAlign::Left);
  st.maxLines = 16;  // measure every line
  if (fui::measureWrappedText(tg, b, st, in.width).height > room) st = face(Face::Tile, fui::TextAlign::Left);
  const int lineH = tg.lineHeight(st.font);
  const int lines = lineH > 0 ? room / lineH : 1;
  st.maxLines = static_cast<uint8_t>(lines > 0 ? lines : 1);
  tg.text(rect(in.x, bodyTop, in.width, st.maxLines * lineH), b, st);
  if (m[0]) sayGrey(screen, rect(in.x, r.bottom() - 34, widthOf(screen, m, Face::Tile) + 2, 22), m, Face::Tile);
}

// One reading on one line: its brief.
void logLine(toybox::Screen& screen, const fui::Rect& r, const tt::Reading& rd, const Face f) {
  char line[128];
  tt::brief(rd, line, sizeof(line));
  // A line too long at its face goes down to the smallest before it is cut.
  fui::TextStyle st = face(widthOf(screen, line, f) <= r.width ? f : Face::Tile, fui::TextAlign::Left);
  st.maxLines = 1;
  screen.target().text(r, line, st);
}

void oddsRow(toybox::Screen& screen, const tt::Oracle& o, const int y, const int h) {
  const int16_t w = screen.device().width;
  constexpr int kGap = 8;
  const int cw = (w - 2 * toybox::kMargin - (tt::kOddsKinds - 1) * kGap) / tt::kOddsKinds;
  for (int i = 0; i < tt::kOddsKinds; ++i) {
    const tt::Odds odds = static_cast<tt::Odds>(i);
    const fui::Rect r = rect(toybox::kMargin + i * (cw + kGap), y, cw, h);
    const bool on = o.odds == odds && o.len > 0;
    hotspot(screen, r, ActionAsk, i);
    screen.target().fill(r, on ? kBlack : kWhite, 10);
    screen.target().stroke(r, kBlack, 2, 10);
    char pct[13];
    std::snprintf(pct, sizeof(pct), "%d%%", tt::chanceOf(odds));
    say(screen, rect(r.x, r.y + 4, r.width, r.height / 2), tt::oddsShort(odds), Face::Tile, fui::TextAlign::Center, on);
    say(screen, rect(r.x, r.y + r.height / 2 - 2, r.width, r.height / 2), pct, Face::Button, fui::TextAlign::Center,
        on);
  }
}

void tableGrid(toybox::Screen& screen, const int y, const int cols, const int h) {
  const int16_t w = screen.device().width;
  constexpr int kGap = 8;
  const int cw = (w - 2 * toybox::kMargin - (cols - 1) * kGap) / cols;
  for (int i = 0; i < kTableCount; ++i) {
    const fui::Rect r = rect(toybox::kMargin + (i % cols) * (cw + kGap), y + (i / cols) * (h + kGap), cw, h);
    key(screen, r, tt::kindName(kTables[i]), false, ActionConsult, static_cast<int>(kTables[i]));
  }
}

}  // namespace

void buildOracle(toybox::Screen& screen, const tt::Table& t) {
  const tt::Oracle& o = t.oracle;
  header(screen, "ORACLE", nullptr);
  const int16_t w = screen.device().width;
  const int x = toybox::kMargin;
  const int cw = w - 2 * x;
  headerChip(screen, tt::genreName(o.genre), ActionGenre);
  // The answer, then a row to ask and a grid to roll, then the last two.
  readingCard(screen, rect(x, 96, cw, 244), o);
  label(screen, 352, "ASK");
  const tt::Reading* last = o.len ? &o.log[o.len - 1] : nullptr;
  if (o.genre == tt::Genre::OnePage) {
    // Likely, even, unlikely and HOW; then its twelve tables, four rows of three.
    constexpr int kGap = 8;
    const int ow = (cw - 3 * kGap) / 4;
    for (int i = 0; i < 4; ++i) {
      const bool on = last && last->genre == static_cast<uint8_t>(tt::Genre::OnePage) &&
                      (i == 3 ? last->kind == static_cast<uint8_t>(tt::Opse::How) : last->kind == 0 && last->odds == i);
      key(screen, rect(x + i * (ow + kGap), 378, ow, 52), i == 3 ? "HOW" : tt::opseOddsName(i), on, ActionAsk, i);
    }
    label(screen, 444, "ROLL");
    const int gw3 = (cw - 2 * kGap) / 3;
    for (int k = static_cast<int>(tt::Opse::Scene); k < tt::kOpseKinds; ++k) {
      const int i = k - static_cast<int>(tt::Opse::Scene);
      key(screen, rect(x + (i % 3) * (gw3 + kGap), 470 + (i / 3) * (42 + kGap), gw3, 42),
          tt::opseKindName(static_cast<tt::Opse>(k)), false, ActionConsult, k);
    }
    bottomBar(screen, "LOG", ActionLog, "AGAIN", ActionAgain, o.len > 0);
    return;
  }
  if (o.genre == tt::Genre::Recluse) {
    // Three odds, then how to read the dice.
    constexpr int kGap = 8;
    const int ow = (cw - 2 * kGap) / 3;
    for (int i = 0; i < tt::kRecluseOdds; ++i) {
      const bool on = last && last->genre == static_cast<uint8_t>(tt::Genre::Recluse) && last->odds == i;
      key(screen, rect(x + i * (ow + kGap), 378, ow, 52), tt::recluseOddsName(i), on, ActionAsk, i);
    }
    label(screen, 444, "HOW IT READS");
    prose(screen, rect(x, 470, cw, 160),
          "White over black is yes, black over white is no. Both 4 or more: and. Both 3 or less: but. "
          "Equal dice: the question is wrong.",
          Face::Button, 5);
    for (int i = 0; i < 2 && i + 1 < o.len; ++i) {
      logLine(screen, rect(x, 643 + i * 30, cw, 30), o.log[o.len - 2 - i], Face::Button);
    }
    bottomBar(screen, "LOG", ActionLog, "AGAIN", ActionAgain, o.len > 0);
    return;
  }
  oddsRow(screen, o, 378, 52);
  label(screen, 444, "ROLL");
  tableGrid(screen, 470, 3, 46);
  // The last two, under the grid; tapping them opens the log.
  if (o.len > 1) {
    const fui::Rect last = rect(x, 638, cw, 72);
    hotspot(screen, last, ActionLog);
    screen.target().fill(last, kWhite);
  }
  for (int i = 0; i < 2 && i + 1 < o.len; ++i) {
    logLine(screen, rect(x, 643 + i * 30, cw, 30), o.log[o.len - 2 - i], Face::Button);
  }
  bottomBar(screen, "LOG", ActionLog, "AGAIN", ActionAgain, o.len > 0);
}

constexpr int kCreditY = kButtonsY - 32;

namespace {

// Left-aligned lines broken at spaces. Draws them when `draw` and returns how
// many there are, so a caller can measure first.
int wrapped(toybox::Screen& screen, const int x, const int y, const int width, const int lineH, const char* text,
            const Face f, const bool draw) {
  char line[128];
  int lines = 0;
  const char* p = text;
  while (*p) {
    // The longest run of whole words that fits; one word alone if none does.
    int len = 0;
    int fitLen = 0;
    while (true) {
      while (p[len] && p[len] != ' ') ++len;
      if (len >= static_cast<int>(sizeof(line))) break;
      std::memcpy(line, p, len);
      line[len] = '\0';
      if (fitLen && widthOf(screen, line, f) > width) break;
      fitLen = len;
      if (!p[len]) break;
      ++len;
    }
    if (fitLen == 0) fitLen = len < static_cast<int>(sizeof(line)) ? len : static_cast<int>(sizeof(line)) - 1;
    std::memcpy(line, p, fitLen);
    line[fitLen] = '\0';
    if (draw) say(screen, rect(x, y + lines * lineH, width, lineH), line, f, fui::TextAlign::Left);
    ++lines;
    p += fitLen;
    while (*p == ' ') ++p;
  }
  return lines;
}

constexpr int kLogTop = 96;
constexpr int kHeadH = 28;
constexpr int kBodyLine = 21;
constexpr int kEntryGap = 14;

// One log entry: what it is, then everything it said. Returns its height.
int logEntry(toybox::Screen& screen, const tt::Reading& rd, const int x, const int y, const int width,
             const bool draw) {
  char t[64];
  char b[256];
  char m[48];
  tt::title(rd, t, sizeof(t));
  tt::body(rd, b, sizeof(b));
  tt::meta(rd, m, sizeof(m));
  if (draw) {
    char line[96];
    if (tt::isEngine(static_cast<tt::Genre>(rd.genre))) {
      std::snprintf(line, sizeof(line), "%s  %s", tt::engineKindName(rd), t);
    } else if (tt::named(rd) || static_cast<tt::Kind>(rd.kind) == tt::Kind::Ask) {
      std::snprintf(line, sizeof(line), "%s  %s", tt::kindName(static_cast<tt::Kind>(rd.kind)), t);
    } else {
      std::snprintf(line, sizeof(line), "%s", t);
    }
    say(screen, rect(x, y, width, kHeadH), line, fit(screen, line, width, {Face::Button, Face::Tile}),
        fui::TextAlign::Left);
  }
  int lines = b[0] ? wrapped(screen, x, y + kHeadH, width, kBodyLine, b, Face::Tile, draw) : 0;
  if (m[0]) {
    if (draw)
      say(screen, rect(x, y + kHeadH + lines * kBodyLine, width, kBodyLine), m, Face::Tile, fui::TextAlign::Left);
    ++lines;
  }
  return kHeadH + lines * kBodyLine + kEntryGap;
}

}  // namespace

namespace {

// One of My tables' rolls in the log, as logEntry does a reading.
int rollEntry(toybox::Screen& screen, const mt::Roll& r, const int x, const int y, const int width, const bool draw) {
  char t[mt::kTextBytes];
  char b[mt::kTextBytes];
  char m[48];
  mt::title(r, t, sizeof(t));
  mt::body(r, b, sizeof(b));
  mt::meta(r, m, sizeof(m));
  // The table and what it said on one line when they fit; else a line for the
  // table and the words under it.
  char line[mt::kNameBytes + 80];
  const bool one = std::snprintf(line, sizeof(line), "%s: %s", r.table, t) < static_cast<int>(sizeof(line)) &&
                   widthOf(screen, line, Face::Tile) <= width;
  if (!one) std::snprintf(line, sizeof(line), "%s", r.table);
  if (draw)
    say(screen, rect(x, y, width, kHeadH), line, fit(screen, line, width, {Face::Button, Face::Tile}),
        fui::TextAlign::Left);
  int lines = 0;
  if (!one) lines += wrapped(screen, x, y + kHeadH, width, kBodyLine, t, Face::Tile, draw);
  if (b[0]) lines += wrapped(screen, x, y + kHeadH + lines * kBodyLine, width, kBodyLine, b, Face::Tile, draw);
  if (draw) say(screen, rect(x, y + kHeadH + lines * kBodyLine, width, kBodyLine), m, Face::Tile, fui::TextAlign::Left);
  return kHeadH + (lines + 1) * kBodyLine + kEntryGap;
}

// One of Mythic's.
int mythicEntry(toybox::Screen& screen, const my::Reading& r, const int x, const int y, const int width,
                const bool draw) {
  char kind[48];
  char t[64];
  char line[120];
  char under[320];
  char m[48];
  my::heading(r, kind, sizeof(kind));
  my::title(r, t, sizeof(t));
  my::detail(r, under, sizeof(under));
  my::meta(r, m, sizeof(m));
  std::snprintf(line, sizeof(line), "%s  %s", kind, t);
  if (draw)
    say(screen, rect(x, y, width, kHeadH), line, fit(screen, line, width, {Face::Button, Face::Tile}),
        fui::TextAlign::Left);
  int lines = under[0] ? wrapped(screen, x, y + kHeadH, width, kBodyLine, under, Face::Tile, draw) : 0;
  if (m[0]) {
    if (draw)
      say(screen, rect(x, y + kHeadH + lines * kBodyLine, width, kBodyLine), m, Face::Tile, fui::TextAlign::Left);
    ++lines;
  }
  return kHeadH + lines * kBodyLine + kEntryGap;
}

// Walks every oracle's readings, My tables' rolls and Mythic's together, newest
// first: one comes up once everything logged after it has.
struct LogWalk {
  const tt::Oracle& oracle;
  const mt::Log* rolls;
  const my::State* mythic;
  int readings = 0;  // how many of each have been passed
  int passed = 0;
  int mythics = 0;
  const tt::Reading* reading = nullptr;
  const mt::Roll* roll = nullptr;
  const my::Reading* myth = nullptr;
  bool next() {
    reading = nullptr;
    roll = nullptr;
    myth = nullptr;
    const int left = rolls ? rolls->len - passed : 0;
    if (mythic && mythics < mythic->len) {
      const my::Reading& r = mythic->log[mythic->len - 1 - mythics];
      if ((r.readings <= readings || readings == oracle.len) && (r.rolls <= passed || left <= 0)) {
        myth = &r;
        ++mythics;
        return true;
      }
    }
    if (left > 0) {
      const mt::Roll& r = rolls->roll[left - 1];
      if (r.newer <= readings || readings == oracle.len) {
        roll = &r;
        ++passed;
        return true;
      }
    }
    if (readings == oracle.len) return false;
    reading = &oracle.log[oracle.len - 1 - readings++];
    return true;
  }
  int entry(toybox::Screen& screen, const int x, const int y, const int width, const bool draw) const {
    if (myth) return mythicEntry(screen, *myth, x, y, width, draw);
    return roll ? rollEntry(screen, *roll, x, y, width, draw) : logEntry(screen, *reading, x, y, width, draw);
  }
};

}  // namespace

void buildOracleLog(toybox::Screen& screen, const tt::Table& t, const Mine& mine, const int page) {
  const tt::Oracle& o = t.oracle;
  const int16_t w = screen.device().width;
  const int x = toybox::kMargin;
  const int width = w - 2 * x;
  // Mythic's credit takes three lines.
  const int creditY = mine.options.mythic ? kCreditY - 40 : kCreditY;
  const int room = creditY - 8 - kLogTop;
  // Newest first, as many whole entries as fit a page.
  uint8_t starts[tt::kOracleLog + mt::kLog + my::kLog + 1] = {};
  int pages = 0;
  int count = 0;
  LogWalk measure{o, mine.log, mine.mythic};
  for (int used = room; measure.next(); ++count) {
    const int h = measure.entry(screen, x, 0, width, false);
    if (used + h > room) {
      starts[pages++] = static_cast<uint8_t>(count);
      used = 0;
    }
    used += h;
  }
  starts[pages] = static_cast<uint8_t>(count);
  const int shown = pages ? page % pages : 0;
  char right[24];
  std::snprintf(right, sizeof(right), "%d/%d", shown + 1, pages);
  header(screen, "ORACLE LOG", pages > 1 ? right : nullptr);
  if (count == 0) {
    prose(screen, rect(x + 20, 280, width - 40, 90), "Nothing yet. Ask, or roll on a table.", Face::Ui, 2);
  }
  int y = kLogTop;
  LogWalk walk{o, mine.log, mine.mythic};
  for (int i = 0; i < (pages ? starts[shown + 1] : 0) && walk.next(); ++i) {
    if (i < starts[shown]) continue;
    const int h = walk.entry(screen, x, y, width, true);
    screen.target().fill(rect(x, y + h - kEntryGap / 2, width, 1), kGrey);
    y += h;
  }
  // CC BY asks for the credit where the tables are used.
  // The credit for the tables the oracle is on.
  if (mine.options.mythic) {
    say(screen, rect(x, creditY, width, 20), "Mythic Game Master Emulator Second Edition", Face::Tile);
    say(screen, rect(x, creditY + 20, width, 20), "by Tana Pigeon, Word Mill Games, CC BY-NC 4.0", Face::Tile);
  }
  const char* credit = mine.options.mythic             ? "www.wordmillgames.com. This app is unofficial."
                       : mine.options.mine             ? "Your own tables, from /tables on the card"
                       : o.genre == tt::Genre::OnePage ? "One Page Solo Engine by Karl Hendricks, CC BY-SA 4.0"
                       : o.genre == tt::Genre::Recluse ? "Recluse by Graven Utterance, CC BY 4.0"
                                                       : "Oracle tables: Ironsworn by Shawn Tomkin, CC BY 4.0";
  say(screen, rect(x, kCreditY, width, 22), credit, Face::Tile);
  if (pages > 1) {
    // The loud key turns the page; from the last it goes back to the first.
    bottomBar(screen, "CLEAR", ActionClear, shown + 1 < pages ? "NEXT" : "FIRST", ActionLogPage, true);
  } else {
    bottomBar(screen, "CLEAR", ActionClear, "DONE", ActionBack, true);
  }
}

// ---- my tables -----------------------------------------------------------------------

namespace {

constexpr int kRowH = 48;
constexpr int kRowStep = kRowH + 8;
constexpr int kListTop = 280;
constexpr int kFileH = 26;

// The last roll: its table, the first sentence as large as leaves room for the
// rest, the rest, and the dice.
void rollCard(toybox::Screen& screen, const fui::Rect& r, const Mine& mine) {
  auto& tg = screen.target();
  tg.fill(r, kWhite, 14);
  tg.stroke(r, kBlack, 2, 14);
  const fui::Rect in = rect(r.x + 16, r.y, r.width - 32, r.height);
  if (!mine.log || mine.log->len == 0) {
    const bool any = mine.library && mine.library->tables > 0;
    prose(screen, rect(in.x, r.y + r.height / 2 - 40, in.width, 80),
          any ? "Tap a table to roll on it." : "Put .txt files in /tables on the card.", Face::Ui, 2);
    return;
  }
  const mt::Roll& last = mine.log->roll[mine.log->len - 1];
  char t[mt::kTextBytes];
  char b[mt::kTextBytes];
  char m[48];
  mt::title(last, t, sizeof(t));
  mt::body(last, b, sizeof(b));
  mt::meta(last, m, sizeof(m));
  sayGrey(screen, rect(in.x, r.y + 12, widthOf(screen, last.table, Face::Tile) + 2, 22), last.table, Face::Tile);
  const int top = r.y + 38;
  const int room = r.bottom() - 34 - top;
  const auto height = [&](const char* text, const Face f) {
    fui::TextStyle st = face(faceFor(text, f), fui::TextAlign::Left);
    st.maxLines = 16;
    return text[0] ? fui::measureWrappedText(tg, text, st, in.width).height : 0;
  };
  const char* whole = b[0] && last.text[0] ? last.text : t;
  // The first pair of faces that shows it all; the smallest, cut, if none do.
  constexpr Face kTry[][2] = {{Face::Display, Face::Button}, {Face::Display, Face::Tile},  {Face::Ui, Face::Button},
                              {Face::Ui, Face::Tile},        {Face::Button, Face::Button}, {Face::Button, Face::Tile},
                              {Face::Tile, Face::Tile}};
  Face tf = Face::Tile;
  Face bf = Face::Tile;
  for (const auto& pair : kTry) {
    // Display is for a line, not for a paragraph.
    if (pair[0] == Face::Display && widthOf(screen, t, Face::Display) > in.width) continue;
    // In one size there is no first sentence to set apart: all of it runs on.
    const int need = pair[0] == pair[1] ? height(whole, pair[0]) : height(t, pair[0]) + height(b, pair[1]);
    if (need > room) continue;
    tf = pair[0];
    bf = pair[1];
    break;
  }
  const auto draw = [&](const char* text, const Face f, const int y, const int space) {
    fui::TextStyle st = face(faceFor(text, f), fui::TextAlign::Left);
    const int lineH = tg.lineHeight(st.font);
    st.maxLines = static_cast<uint8_t>(lineH > 0 && space >= lineH ? space / lineH : 1);
    // From the top: a box taller than the words would centre them in it.
    const int tall = height(text, f);
    const int most = st.maxLines * lineH;
    tg.text(rect(in.x, y, in.width, tall < most ? tall : most), text, st);
  };
  if (tf == bf) {
    draw(whole, tf, top, room);
  } else {
    const int th = height(t, tf);
    draw(t, tf, top, room);
    if (b[0]) draw(b, bf, top + th, room - th);
  }
  sayGrey(screen, rect(in.x, r.bottom() - 34, widthOf(screen, m, Face::Tile) + 2, 22), m, Face::Tile);
}

// What is on a page of the list, top to bottom.
struct ListItem {
  enum Kind : uint8_t { Look, File, Table } kind;
  uint8_t index;
  int16_t y;
};
constexpr int kPageItems = 24;

// Lays the tables out by file, a heading over each file's and again at the top
// of a page. Fills `items` for `page` and returns how many pages there are;
// `lastPage` is set to the page with table `last`.
int layTables(const mt::Library& lib, const int bottom, const int page, const int last, ListItem* items, int& n,
              int& lastPage) {
  n = 0;
  lastPage = 0;
  int at = 0;
  int y = kListTop;
  int file = -1;
  const auto put = [&](const ListItem::Kind kind, const int index) {
    if (at == page && n < kPageItems) items[n++] = {kind, static_cast<uint8_t>(index), static_cast<int16_t>(y)};
  };
  if (lib.problems) {
    put(ListItem::Look, 0);
    y += kRowStep;
  }
  for (int i = 0; i < lib.tables; ++i) {
    const bool heading = lib.table[i].file != file;
    if (y + (heading ? kFileH : 0) + kRowH > bottom) {
      ++at;
      y = kListTop;
      file = -1;
    }
    if (lib.table[i].file != file) {
      file = lib.table[i].file;
      put(ListItem::File, file);
      y += kFileH;
    }
    put(ListItem::Table, i);
    if (i == last) lastPage = at;
    y += kRowStep;
  }
  return at + 1;
}

}  // namespace

int buildMyTables(toybox::Screen& screen, const Mine& mine, const int page) {
  header(screen, "ORACLE", nullptr);
  headerChip(screen, "MY TABLES", ActionGenre);
  const int16_t w = screen.device().width;
  const int x = toybox::kMargin;
  const int cw = w - 2 * x;
  rollCard(screen, rect(x, 96, cw, 172), mine);
  int shown = 0;
  int last = -1;
  if (mine.library) {
    const mt::Library& lib = *mine.library;
    last = mt::find(lib, mine.options.file, mine.options.table);
    ListItem items[kPageItems];
    int n = 0;
    int lastPage = 0;
    // The whole height when one page holds them, else room for the pager.
    int pages = layTables(lib, kButtonsY - 8, 0, last, items, n, lastPage);
    if (pages > 1) {
      constexpr int kPagerY = 676;
      layTables(lib, kPagerY - 6, 0, last, items, n, lastPage);
      shown = page < 0 ? lastPage : page;
      pages = layTables(lib, kPagerY - 6, shown, last, items, n, lastPage);
      if (shown >= pages) {
        shown = pages - 1;
        layTables(lib, kPagerY - 6, shown, last, items, n, lastPage);
      }
      char label[36];
      std::snprintf(label, sizeof(label), "PAGE %d OF %d", shown + 1, pages);
      key(screen, rect(x, kPagerY, 52, 46), "<", false, ActionTablePage, (shown + pages - 1) % pages);
      say(screen, rect(x + 60, kPagerY, cw - 120, 46), label, Face::Button);
      key(screen, rect(w - x - 52, kPagerY, 52, 46), ">", false, ActionTablePage, (shown + 1) % pages);
    }
    for (int i = 0; i < n; ++i) {
      const ListItem& item = items[i];
      const fui::Rect r = rect(x, item.y, cw, kRowH);
      if (item.kind == ListItem::File) {
        char name[mt::kFileNameBytes];
        mt::shownFile(lib.file[item.index], name, sizeof(name));
        label(screen, item.y, name);
        continue;
      }
      const bool on = item.kind == ListItem::Table && item.index == last;
      hotspot(screen, r, item.kind == ListItem::Table ? ActionRollTable : ActionCheckFiles, item.index);
      screen.target().fill(r, on ? kBlack : kWhite, 10);
      screen.target().stroke(r, kBlack, 2, 10);
      char right[12] = ">";
      char left[48];
      if (item.kind == ListItem::Table) {
        mt::dieName(lib.table[item.index], right, sizeof(right));
        std::snprintf(left, sizeof(left), "%s", lib.table[item.index].name);
      } else {
        std::snprintf(left, sizeof(left),
                      lib.problems == 1 ? "1 thing to check in your files" : "%d things to check in your files",
                      lib.problems);
      }
      const int rw = widthOf(screen, right, Face::Button);
      say(screen, rect(r.right() - 14 - rw, r.y, rw + 2, r.height), right, Face::Button, fui::TextAlign::Left, on);
      const int room = r.width - 28 - rw - 12;
      say(screen, rect(r.x + 14, r.y, room, r.height), left, fit(screen, left, room, {Face::Button, Face::Tile}),
          fui::TextAlign::Left, on);
    }
  }
  bottomBar(screen, "LOG", ActionLog, "AGAIN", ActionAgain, last >= 0);
  return shown;
}

// ---- Mythic ----------------------------------------------------------------------------

namespace {

// The newest roll: what it was, what it said large, the event under a rule,
// and the dice.
void mythicCard(toybox::Screen& screen, const fui::Rect& r, const my::State& s) {
  auto& tg = screen.target();
  tg.fill(r, kWhite, 14);
  tg.stroke(r, kBlack, 2, 14);
  const fui::Rect in = rect(r.x + 16, r.y, r.width - 32, r.height);
  const my::Reading* last = my::newest(s);
  if (!last) {
    prose(screen, rect(in.x, r.y + r.height / 2 - 40, in.width, 80), "Tap the odds to ask, or test your next scene.",
          Face::Ui, 2);
    return;
  }
  char text[160];
  my::heading(*last, text, sizeof(text));
  sayGrey(screen, rect(in.x, r.y + 12, widthOf(screen, text, Face::Tile) + 2, 22), text, Face::Tile);
  my::title(*last, text, sizeof(text));
  say(screen, rect(in.x, r.y + 38, in.width, 54), text,
      fit(screen, text, in.width, {Face::Large, Face::Display, Face::Ui, Face::Button, Face::Tile}),
      fui::TextAlign::Left);
  int y = r.y + 100;
  my::body(*last, text, sizeof(text));
  if (text[0]) {
    const int room = r.bottom() - 36 - y;
    Face f = Face::Button;
    fui::TextStyle st = face(f, fui::TextAlign::Left);
    st.maxLines = 16;
    int h = fui::measureWrappedText(tg, text, st, in.width).height;
    if (h > room) {
      f = Face::Tile;
      st = face(f, fui::TextAlign::Left);
      st.maxLines = 16;
      h = fui::measureWrappedText(tg, text, st, in.width).height;
    }
    tg.text(rect(in.x, y, in.width, h), text, st);
  }
  my::focus(*last, text, sizeof(text));
  if (text[0]) {
    tg.fill(rect(in.x, y, in.width, 2), kBlack);
    say(screen, rect(in.x, y + 8, in.width, 28), text, fit(screen, text, in.width, {Face::Button, Face::Tile}),
        fui::TextAlign::Left);
    y += 36;
  }
  my::who(*last, text, sizeof(text));
  if (text[0]) {
    say(screen, rect(in.x, y, in.width, 28), text, fit(screen, text, in.width, {Face::Button, Face::Tile}),
        fui::TextAlign::Left);
    y += 28;
  }
  my::meaning(*last, text, sizeof(text));
  if (text[0])
    say(screen, rect(in.x, y, in.width, 40), text, fit(screen, text, in.width, {Face::Ui, Face::Button, Face::Tile}),
        fui::TextAlign::Left);
  my::meta(*last, text, sizeof(text));
  sayGrey(screen, rect(in.x, r.bottom() - 34, widthOf(screen, text, Face::Tile) + 2, 22), text, Face::Tile);
}

constexpr const char* kOddsKey[my::kOdds] = {"CERTAIN",  "NEARLY CERT.",  "VERY LIKELY", "LIKELY",    "50/50",
                                             "UNLIKELY", "VERY UNLIKELY", "NEARLY IMP.", "IMPOSSIBLE"};

}  // namespace

void buildMythic(toybox::Screen& screen, const my::State& s) {
  header(screen, "ORACLE", nullptr);
  headerChip(screen, "MYTHIC", ActionGenre);
  const int16_t w = screen.device().width;
  const int x = toybox::kMargin;
  const int cw = w - 2 * x;
  constexpr int kGap = 8;
  mythicCard(screen, rect(x, 92, cw, 248), s);
  char text[128];
  if (s.chaos > 1) key(screen, rect(x, 350, 64, 48), "-", false, ActionMythicChaos, 0);
  if (s.chaos < my::kMaxChaos) key(screen, rect(w - x - 64, 350, 64, 48), "+", false, ActionMythicChaos, 1);
  std::snprintf(text, sizeof(text), "CHAOS %d", s.chaos);
  say(screen, rect(x + 72, 350, cw - 144, 48), text, Face::Ui);
  // The nine odds, each with its chance of a yes at this Chaos Factor.
  const my::Reading* last = my::newest(s);
  const int ow = (cw - 2 * kGap) / 3;
  for (int i = 0; i < my::kOdds; ++i) {
    const fui::Rect r = rect(x + (i % 3) * (ow + kGap), 410 + (i / 3) * 60, ow, 52);
    const bool on = last && last->kind == static_cast<uint8_t>(my::Kind::Ask) && last->what == i;
    hotspot(screen, r, ActionMythicAsk, i);
    screen.target().fill(r, on ? kBlack : kWhite, 10);
    screen.target().stroke(r, kBlack, 2, 10);
    std::snprintf(text, sizeof(text), "%d%%", my::chanceOf(i, s.chaos));
    say(screen, rect(r.x, r.y + 4, r.width, 22), kOddsKey[i], Face::Tile, fui::TextAlign::Center, on);
    say(screen, rect(r.x, r.y + 23, r.width, 26), text, Face::Button, fui::TextAlign::Center, on);
  }
  constexpr const char* kTool[4] = {"SCENE", "EVENT", "WORDS", "LISTS"};
  constexpr fui::ActionId kDo[4] = {ActionMythicScene, ActionMythicEvent, ActionMythicWords, ActionMythicLists};
  const int tw = (cw - 3 * kGap) / 4;
  for (int i = 0; i < 4; ++i) key(screen, rect(x + i * (tw + kGap), 598, tw, 52), kTool[i], false, kDo[i], 0);
  // The one before; tapping it opens the log.
  const my::Reading* before = nullptr;
  for (const my::Reading* r = s.log; r < last; ++r)
    if (r->kind != static_cast<uint8_t>(my::Kind::Chaos)) before = r;
  if (last && before) {
    const fui::Rect r = rect(x, 662, cw, 40);
    hotspot(screen, r, ActionLog);
    screen.target().fill(r, kWhite);
    my::brief(*before, text, sizeof(text));
    say(screen, r, text, fit(screen, text, cw, {Face::Button, Face::Tile}), fui::TextAlign::Left);
  }
  bottomBar(screen, "LOG", ActionLog, "AGAIN", ActionAgain, last != nullptr);
}

void buildMythicWords(toybox::Screen& screen, const int page) {
  constexpr int kAPage = 20;
  constexpr int kPages = (my::kTables + kAPage - 1) / kAPage;
  constexpr int kGap = 8;
  const int shown = page >= 0 && page < kPages ? page : 0;
  char right[24];
  std::snprintf(right, sizeof(right), "%d/%d", shown + 1, kPages);
  header(screen, "WORDS", right);
  const int x = toybox::kMargin;
  const int cw = screen.device().width - 2 * x;
  say(screen, rect(x, 88, cw, 22), "Tap a Meaning Table for two words from it.", Face::Tile, fui::TextAlign::Left);
  const int kw = (cw - kGap) / 2;
  for (int i = 0; i < kAPage && shown * kAPage + i < my::kTables; ++i) {
    const int table = shown * kAPage + i;
    char name[32];
    my::tableKey(table, name, sizeof(name));
    key(screen, rect(x + (i % 2) * (kw + kGap), 116 + (i / 2) * 60, kw, 52), name, false, ActionMythicTable, table);
  }
  bottomBar(screen, "PREV", ActionMythicWordsPage, "NEXT", ActionMythicWordsPage, true, (shown + kPages - 1) % kPages,
            (shown + 1) % kPages);
}

void buildMythicLists(toybox::Screen& screen, const my::State& s, const ListsView& v) {
  header(screen, "LISTS", nullptr);
  const int which = static_cast<int>(v.which);
  const int used = my::count(s, v.which);
  if (used) headerChip(screen, v.clearing ? "TAP TO CLEAR" : "CLEAR", ActionMythicClear);
  const int16_t w = screen.device().width;
  const int x = toybox::kMargin;
  const int cw = w - 2 * x;
  constexpr int kGap = 8;
  char text[64];
  const int tab = (cw - kGap) / 2;
  for (int k = 0; k < my::kLists; ++k) {
    std::snprintf(text, sizeof(text), "%s %d", k ? "CHARACTERS" : "THREADS", my::count(s, static_cast<my::List>(k)));
    key(screen, rect(x + k * (tab + kGap), 92, tab, 48), text, k == which, ActionMythicTab, k);
  }
  // Ten of the 25 lines, in the sections of five the dice go by.
  constexpr int kPages = (my::kLines + kLinesAPage - 1) / kLinesAPage;
  const int page = v.page >= 0 && v.page < kPages ? v.page : 0;
  for (int i = 0; i < kLinesAPage && page * kLinesAPage + i < my::kLines; ++i) {
    const int line = page * kLinesAPage + i;
    const int y = 152 + i * 47 + (i >= my::kSection ? 10 : 0);
    const fui::Rect r = rect(x + 34, y, cw - 34, 42);
    const char* name = s.list[which][line];
    std::snprintf(text, sizeof(text), "%d", line + 1);
    say(screen, rect(x, y, 30, 42), text, Face::Tile, fui::TextAlign::Left);
    hotspot(screen, r, ActionMythicLine, line);
    if (!name[0]) {
      screen.target().fill(r, kWhite);
      screen.target().fill(rect(r.x, r.bottom() - 2, r.width, 2), kBlack);
      continue;
    }
    const bool on = line == v.picked;
    screen.target().fill(r, on ? kBlack : kWhite, 8);
    screen.target().stroke(r, kBlack, 2, 8);
    say(screen, rect(r.x + 14, r.y, r.width - 28, r.height), name,
        fit(screen, name, r.width - 28, {Face::Button, Face::Tile}), fui::TextAlign::Left, on);
  }
  // What to do with the picked line, or the pages.
  constexpr int kRowY = 646;
  constexpr int kRowH = 48;
  if (v.said == my::Added::Full || v.said == my::Added::Thrice) {
    say(screen, rect(x, kRowY + kRowH, cw, 22),
        v.said == my::Added::Full ? "All 25 lines are taken." : "It is on the list three times, the most there can be.",
        Face::Tile);
  }
  if (v.picked >= 0 && v.picked < my::kLines && s.list[which][v.picked][0]) {
    constexpr const char* kLabel[3] = {"RENAME", "COPY", "REMOVE"};
    constexpr fui::ActionId kDo[3] = {ActionMythicRename, ActionMythicCopy, ActionMythicRemove};
    const int kw = (cw - 2 * kGap) / 3;
    for (int i = 0; i < 3; ++i) key(screen, rect(x + i * (kw + kGap), kRowY, kw, kRowH), kLabel[i], false, kDo[i], 0);
  } else {
    const int first = page * kLinesAPage + 1;
    const int end = first + kLinesAPage - 1;
    std::snprintf(text, sizeof(text), "LINES %d TO %d", first, end < my::kLines ? end : my::kLines);
    key(screen, rect(x, kRowY, 64, kRowH), "<", false, ActionMythicLinePage, (page + kPages - 1) % kPages);
    say(screen, rect(x + 72, kRowY, cw - 144, kRowH), text, Face::Button);
    key(screen, rect(w - x - 64, kRowY, 64, kRowH), ">", false, ActionMythicLinePage, (page + 1) % kPages);
  }
  bottomBar(screen, "ROLL", ActionMythicRoll, "ADD", ActionMythicAdd, true);
}

void buildOracles(toybox::Screen& screen, const tt::Table& t, const Mine& mine) {
  header(screen, "ORACLES", nullptr);
  const int16_t w = screen.device().width;
  const int x = toybox::kMargin;
  constexpr const char* kNames[mt::kOracles][2] = {
      {"Fantasy", "Ironsworn and Delve"},
      {"Sci-Fi", "Starforged"},
      {"Mystery", "Small-town mystery"},
      {"One Page Solo Engine", "A whole GM on one page"},
      {"Recluse", "White die against black die"},
      {"Mythic GME 2e", "Fate Chart, chaos, scenes, events"},
      {"My tables", ""},
  };
  const int now = static_cast<int>(mt::inUse(mine.options, static_cast<int>(t.oracle.genre)));
  constexpr int kH = 70;
  constexpr int kKeyW = 80;
  for (int i = 0; i < mt::kOracles; ++i) {
    const int y = 92 + i * (kH + 8);
    const fui::Rect r = rect(x, y, w - 2 * x - kKeyW - 8, kH);
    hotspot(screen, r, ActionPickOracle, i);
    screen.target().fill(r, kWhite, 10);
    screen.target().stroke(r, kBlack, i == now ? 4 : 2, 10);
    char sub[48];
    if (i == static_cast<int>(mt::Oracle::Mine)) {
      const int tables = mine.library ? mine.library->tables : 0;
      const int files = mine.library ? mine.library->files : 0;
      std::snprintf(sub, sizeof(sub), "%d table%s in %d file%s", tables, tables == 1 ? "" : "s", files,
                    files == 1 ? "" : "s");
    } else {
      std::snprintf(sub, sizeof(sub), "%s", kNames[i][1]);
    }
    say(screen, rect(r.x + 16, r.y + 4, r.width - 32, 38), kNames[i][0],
        fit(screen, kNames[i][0], r.width - 32, {Face::Ui, Face::Button}), fui::TextAlign::Left);
    say(screen, rect(r.x + 16, r.y + 41, r.width - 32, 22), sub, Face::Tile, fui::TextAlign::Left);
    const bool on = mt::shows(mine.options, static_cast<mt::Oracle>(i));
    key(screen, rect(r.right() + 8, y, kKeyW, kH), on ? "ON" : "OFF", on, ActionShowOracle, i);
  }
  prose(screen, rect(x, 646, w - 2 * x, 60),
        "Tap a name to use it. OFF takes it out of the oracle; its log stays. One stays on.", Face::Tile, 3);
  bottomBar(screen, "LOG", ActionLog, "DONE", ActionBack, true);
}

void buildCheckFiles(toybox::Screen& screen, const Mine& mine, const int page) {
  const int16_t w = screen.device().width;
  const int x = toybox::kMargin;
  const int width = w - 2 * x;
  const int count = mine.library ? mine.library->problems : 0;
  const int kept = count < mt::kMaxProblems ? count : mt::kMaxProblems;
  const int room = kCreditY - 8 - kLogTop;
  const auto entry = [&](const int i, const int y, const bool draw) {
    const mt::Problem& p = mine.library->problem[i];
    char line[120];
    char text[160];
    mt::where(*mine.library, p, line, sizeof(line));
    mt::explain(p, text, sizeof(text));
    if (draw)
      say(screen, rect(x, y, width, kHeadH), line, fit(screen, line, width, {Face::Button, Face::Tile}),
          fui::TextAlign::Left);
    return kHeadH + wrapped(screen, x, y + kHeadH, width, kBodyLine, text, Face::Tile, draw) * kBodyLine + kEntryGap;
  };
  uint8_t starts[mt::kMaxProblems + 1] = {};
  int pages = 0;
  for (int i = 0, used = room; i < kept; ++i) {
    const int h = entry(i, 0, false);
    if (used + h > room) {
      starts[pages++] = static_cast<uint8_t>(i);
      used = 0;
    }
    used += h;
  }
  starts[pages] = static_cast<uint8_t>(kept);
  const int shown = pages ? page % pages : 0;
  char right[24];
  std::snprintf(right, sizeof(right), pages > 1 ? "%d/%d" : "%d", pages > 1 ? shown + 1 : count, pages);
  header(screen, "CHECK FILES", count ? right : nullptr);
  int y = kLogTop;
  for (int i = pages ? starts[shown] : 0; i < (pages ? starts[shown + 1] : 0); ++i) {
    const int h = entry(i, y, true);
    screen.target().fill(rect(x, y + h - kEntryGap / 2, width, 1), kGrey);
    y += h;
  }
  char foot[80];
  if (count > kept) {
    std::snprintf(foot, sizeof(foot), "And %d more. Everything else still rolls.", count - kept);
  } else {
    std::snprintf(foot, sizeof(foot), "Everything else in these files still rolls.");
  }
  say(screen, rect(x, kCreditY, width, 22), foot, Face::Tile);
  if (pages > 1) {
    bottomBar(screen, "LIST", ActionBack, shown + 1 < pages ? "NEXT" : "FIRST", ActionLogPage, true);
  } else {
    bottomBar(screen, "LIST", ActionBack, "DONE", ActionBack, true);
  }
}

// ---- hit points ----------------------------------------------------------------------

namespace {

const char* const kHpNames[tt::kCounters] = {"YOU", "FOE", "FOE 2"};

void box(toybox::Screen& screen, const fui::Rect& r, const bool solid = false) {
  screen.target().fill(r, solid ? kBlack : kWhite, 12);
  screen.target().stroke(r, kBlack, 2, 12);
}

// A square-ish key with a label, tappable.
void hpKey(toybox::Screen& screen, const fui::Rect& r, const char* label, const fui::ActionId action, const int value,
           const Face f = Face::Display, const bool solid = false) {
  hotspot(screen, r, action, value);
  box(screen, r, solid);
  say(screen, r, label, f, fui::TextAlign::Center, solid);
}

int hpValue(const int which, const int delta) { return which * kHpCode + delta + 1000; }

void startChip(toybox::Screen& screen, const fui::Rect& r, const tt::HitPoints& h, const int which) {
  char s[18];
  std::snprintf(s, sizeof(s), "START %d", h.start[which]);
  chip(screen, r, s, false, ActionHpStart, which);
}

// "-3 -1 +5", newest last.
void changesLine(const tt::HitPoints& h, char* out, const int size) {
  int used = std::snprintf(out, size, "%s", h.changes ? "" : "No changes yet");
  for (int i = 0; i < h.changes && used >= 0 && used < size; ++i) {
    const int n = std::snprintf(out + used, size - used, i ? "  %+d" : "%+d", h.change[i]);
    if (n < 0) break;
    used += n;
  }
}

void bottomHp(toybox::Screen& screen, const tt::HitPoints& h) {
  static const char* const kNext[] = {"TWO", "THREE", "ONE"};
  bottomBar(screen, kNext[(h.shown - 1) % tt::kCounters], ActionHpTwo, "RESET", ActionHpReset, true);
}

}  // namespace

void buildHitPoints(toybox::Screen& screen, const tt::Table& t) {
  const tt::HitPoints& h = t.hp;
  header(screen, "HIT POINTS", nullptr);
  const int16_t w = screen.device().width;
  const int m = toybox::kMargin;
  const int n = h.shown;
  char v[16];
  char line[80];

  // Each counter a band: its name across the top, tapped to rename it, and with
  // several its own reset; -1, the number and +1 under that; then -5, the
  // starting value and +5.
  const int top = 96;
  const int bottom = n > 1 ? 700 : 600;
  const int gap = n > 2 ? 10 : 16;
  const int ph = (bottom - top - (n - 1) * gap) / n;
  for (int c = 0; c < n; ++c) {
    const fui::Rect p = rect(m, top + c * (ph + gap), w - 2 * m, ph);
    box(screen, p);
    const int sideW = 120;
    const int nameH = 40;
    const int fiveH = n > 2 ? 48 : 64;
    const int pad = 8;
    const int left = p.x + 10;
    const int right = p.right() - 10;
    const int resetW = n > 1 ? 96 : 0;
    const char* name = h.name[c][0] ? h.name[c] : kHpNames[c];
    const int nameW = right - left - resetW - (n > 1 ? 8 : 0);
    hotspot(screen, rect(left, p.y + pad, nameW, nameH), ActionHpName, c);
    screen.target().fill(rect(left, p.y + pad, nameW, nameH), kWhite, 0);  // no box round a name
    say(screen, rect(left + 2, p.y + pad, nameW - 4, nameH), name,
        fit(screen, name, nameW - 4, {Face::Ui, Face::Button, Face::Tile}),
        n > 1 ? fui::TextAlign::Left : fui::TextAlign::Center);
    if (n > 1) chip(screen, rect(right - resetW, p.y + pad, resetW, nameH), "RESET", false, ActionHpResetOne, c);

    const int keysY = p.y + pad + nameH + 6;
    const int fiveY = p.bottom() - pad - fiveH;
    const int keysH = fiveY - pad - keysY;
    const int plusX = right - sideW;
    hpKey(screen, rect(left, keysY, sideW, keysH), "-1", ActionHp, hpValue(c, -1), Face::Large, true);
    hpKey(screen, rect(plusX, keysY, sideW, keysH), "+1", ActionHp, hpValue(c, 1), Face::Large);
    hpKey(screen, rect(left, fiveY, sideW, fiveH), "-5", ActionHp, hpValue(c, -5), Face::Display, true);
    hpKey(screen, rect(plusX, fiveY, sideW, fiveH), "+5", ActionHp, hpValue(c, 5), Face::Display);
    const int mx = left + sideW + 8;
    const int mw = plusX - 8 - mx;
    std::snprintf(v, sizeof(v), "%d", h.value[c]);
    say(screen, rect(mx, keysY, mw, keysH), v, fit(screen, v, mw, {Face::Huge, Face::Large, Face::Display}));
    startChip(screen, rect(mx, fiveY + (fiveH - 44) / 2, mw, 44), h, c);
  }
  if (n == 1) {
    changesLine(h, line, sizeof(line));
    say(screen, rect(m, 620, w - 2 * m, 30), "CHANGES", Face::Button);
    say(screen, rect(m, 652, w - 2 * m, 40), line, fit(screen, line, w - 2 * m, {Face::Ui, Face::Button}));
  } else {
    say(screen, rect(m, 704, w - 2 * m, 26), "Tap a name to rename it.", Face::Tile);
  }
  bottomHp(screen, h);
}

// ---- clocks and tracks ---------------------------------------------------------------

namespace {

// A clock: a circle of slices, the filled ones solid black, each slice edge a
// spoke. Drawn a row of runs at a time.
void clockFace(toybox::Screen& screen, const int cx, const int cy, const int radius, const int slices,
               const int filled) {
  auto& t = screen.target();
  constexpr float kTau = 6.2831853f;
  const float r2 = static_cast<float>(radius) * radius;
  const float inner2 = static_cast<float>(radius - 3) * (radius - 3);
  for (int y = -radius; y <= radius; ++y) {
    int runStart = -radius;
    int runInk = -1;
    for (int x = -radius; x <= radius + 1; ++x) {
      int ink = 0;  // 0 nothing, 1 white, 2 black
      if (x <= radius) {
        const float d2 = static_cast<float>(x) * x + static_cast<float>(y) * y;
        if (d2 <= r2) {
          if (d2 >= inner2) {
            ink = 2;  // the rim
          } else {
            // Clockwise from twelve o'clock.
            float a = std::atan2(static_cast<float>(x), static_cast<float>(-y));
            if (a < 0) a += kTau;
            const float per = kTau / slices;
            const int slice = static_cast<int>(a / per);
            const float off = a - slice * per;
            const float d = std::sqrt(d2);
            const bool spoke = d * off < 1.5f || d * (per - off) < 1.5f;
            // Spokes show white across the filled slices, black across the empty.
            ink = slice < filled ? (spoke ? 1 : 2) : (spoke ? 2 : 1);
          }
        }
      }
      if (ink != runInk) {
        if (runInk > 0) {
          t.fill(rect(cx + runStart, cy + y, x - runStart, 1), runInk == 2 ? kBlack : kWhite);
        }
        runInk = ink;
        runStart = x;
      }
    }
  }
}

// A track: its boxes, the same size whatever its length, each showing its ticks as the strokes of a box -- one,
// two, three ticks as lines; four as a filled box.
void trackBoxes(toybox::Screen& screen, const fui::Rect& r, const int ticks, const int length) {
  auto& t = screen.target();
  constexpr int kGap = 4;
  const int bw = (r.width - (tt::kTrackBoxes - 1) * kGap) / tt::kTrackBoxes;
  for (int b = 0; b < length; ++b) {
    const fui::Rect box = rect(r.x + b * (bw + kGap), r.y, bw, r.height);
    const int k = ticks - b * 4;
    if (k >= 4) {
      t.fill(box, kBlack, 4);
      continue;
    }
    t.stroke(box, kBlack, 2, 4);
    if (k >= 1) {
      for (int i = 0; i < box.height - 8; ++i) {
        const int x = box.x + 4 + (box.width - 8) * i / (box.height - 8);
        t.fill(rect(x, box.y + 4 + i, 3, 1), kBlack);  // "\"
      }
    }
    if (k >= 2) {
      for (int i = 0; i < box.height - 8; ++i) {
        const int x = box.right() - 7 - (box.width - 8) * i / (box.height - 8);
        t.fill(rect(x, box.y + 4 + i, 3, 1), kBlack);  // "/"
      }
    }
    if (k >= 3) t.fill(rect(box.x + 4, box.y + box.height / 2 - 1, box.width - 8, 3), kBlack);
  }
}

const char* trackerName(const tt::Tracker& k) {
  int n = 0;
  const char* const* names = k.kind == tt::TrackKind::Clock ? tt::clockNames(n) : tt::trackNames(n);
  return names[k.name < n ? k.name : 0];
}

void sizeLabel(const tt::Tracker& k, char* out, const int size) {
  if (k.kind == tt::TrackKind::Clock) {
    std::snprintf(out, size, "SIZE %d", k.size);
  } else {
    std::snprintf(out, size, "%s", tt::rankName(static_cast<tt::Rank>(k.size)));
  }
}

// What the tracker says under its picture: how far along, or the roll.
void statusLine(const tt::Tracker& k, char* out, const int size) {
  if (k.kind == tt::TrackKind::Clock) {
    if (tt::isFull(k)) {
      std::snprintf(out, size, "FULL: IT HAPPENS");
    } else {
      std::snprintf(out, size, "%d OF %d", k.filled, k.size);
    }
    return;
  }
  if (k.result != tt::Progress::None) {
    const char* r = k.result == tt::Progress::Strong ? "STRONG HIT"
                    : k.result == tt::Progress::Weak ? "WEAK HIT"
                                                     : "MISS";
    std::snprintf(out, size, "%s", r);
    return;
  }
  const int boxes = k.filled / 4;
  const int ticks = k.filled % 4;
  const int n = std::snprintf(out, size, "%d BOX%s", boxes, boxes == 1 ? "" : "ES");
  if (ticks) std::snprintf(out + n, size - n, ", %d TICK%s", ticks, ticks == 1 ? "" : "S");
}

// Under a track's name: what a roll set against what, or what it needs, or
// what a MARK adds.
void noteLine(const tt::Tracker& k, char* out, const int size) {
  const auto rank = static_cast<tt::Rank>(k.size);
  const int boxes = k.filled / 4;
  if (k.result != tt::Progress::None)
    std::snprintf(out, size, "%d box%s vs %d and %d", boxes, boxes == 1 ? "" : "es", k.dice[0], k.dice[1]);
  else if (tt::hasRoll(k) && !tt::canRoll(k))
    std::snprintf(out, size, "ROLL needs a full box");
  else
    std::snprintf(out, size, "%s: %d %s A MARK", tt::rankName(rank), tt::stepCount(rank), tt::stepUnit(rank));
}

// Name, size and remove: what editing shows in place of the moves.
void editRow(toybox::Screen& screen, const fui::Rect& r, const tt::Tracker& k, const int i) {
  char size[24];
  sizeLabel(k, size, sizeof(size));
  const int xw = 52;
  // A track's rank gets the wider key: TROUBLESOME is the longest word here.
  const int nw = (r.width - xw - 16) / 2 - (k.kind == tt::TrackKind::Clock ? 0 : 14);
  const int sw = r.width - xw - 16 - nw;
  chip(screen, rect(r.x, r.y, nw, r.height), trackerName(k), false, ActionTrackName, i);
  chip(screen, rect(r.x + nw + 8, r.y, sw, r.height), size, false, ActionTrackSize, i);
  chip(screen, rect(r.right() - xw, r.y, xw, r.height), "X", true, ActionTrackRemove, i);
}

// A track by a box, whatever its rank, and its length.
void adjustRow(toybox::Screen& screen, const fui::Rect& r, const tt::Tracker& k, const int i) {
  constexpr int kBoxW = 82;
  constexpr int kStepW = 44;
  chip(screen, rect(r.x, r.y, kBoxW, r.height), "- BOX", false, ActionTrackAdjust, i * 4);
  chip(screen, rect(r.x + kBoxW + 8, r.y, kBoxW, r.height), "+ BOX", false, ActionTrackAdjust, i * 4 + 1);
  const fui::Rect less = rect(r.x + 2 * (kBoxW + 8), r.y, kStepW, r.height);
  const fui::Rect more = rect(r.right() - kStepW, r.y, kStepW, r.height);
  if (tt::canStretch(k)) {
    chip(screen, less, "-", false, ActionTrackLength, i * 2);
    chip(screen, more, "+", false, ActionTrackLength, i * 2 + 1);
  } else {
    chipOff(screen, less, "-");
    chipOff(screen, more, "+");
  }
  char label[24];
  std::snprintf(label, sizeof(label), "LENGTH %d", k.length);
  say(screen, rect(less.right(), r.y, more.x - less.right(), r.height), label, Face::Button);
}

// A clock: LESS and + SLICE. A track: a tick either way, MARK and, with a rank
// and all ten boxes, ROLL.
void moveRow(toybox::Screen& screen, const fui::Rect& r, const tt::Tracker& k, const int i) {
  if (k.kind == tt::TrackKind::Clock) {
    constexpr int kLessW = 64;
    chip(screen, rect(r.x, r.y, kLessW, r.height), "-", false, ActionTrackTick, i * 2);
    chip(screen, rect(r.x + kLessW + 8, r.y, r.width - kLessW - 8, r.height), tt::isFull(k) ? "FULL" : "+ SLICE", true,
         ActionTrackTick, i * 2 + 1);
    return;
  }
  constexpr int kKeyW = 90;
  chip(screen, rect(r.x, r.y, kKeyW, r.height), "- TICK", false, ActionTrackAdjust, i * 4 + 2);
  chip(screen, rect(r.x + kKeyW + 8, r.y, kKeyW, r.height), "+ TICK", false, ActionTrackAdjust, i * 4 + 3);
  char label[20];
  std::snprintf(label, sizeof(label), "MARK +%d", tt::stepCount(static_cast<tt::Rank>(k.size)));
  const int x = r.x + 2 * (kKeyW + 8);
  const fui::Rect roll = rect(r.right() - kKeyW, r.y, kKeyW, r.height);
  const int end = tt::hasRoll(k) ? roll.x - 8 : r.right();
  chip(screen, rect(x, r.y, end - x, r.height), label, true, ActionTrackTick, i * 2 + 1);
  if (tt::canRoll(k))
    chip(screen, roll, "ROLL", false, ActionTrackRoll, i);
  else if (tt::hasRoll(k))
    chipOff(screen, roll, "ROLL");
}

void addRow(toybox::Screen& screen, const fui::Rect& r) {
  constexpr const char* kLabel[3] = {"+ CLOCK", "+ TRACK", "+ VOW"};
  constexpr const char* kWhat[3] = {"4, 6 or 8 slices", "1 box a mark", "Ironsworn ranks"};
  const int kw = (r.width - 16) / 3;
  for (int i = 0; i < 3; ++i) {
    const int x = r.x + i * (kw + 8);
    chip(screen, rect(x, r.y, kw, r.height), kLabel[i], false, ActionTrackAdd, i);
    say(screen, rect(x, r.bottom() + 6, kw, 22), kWhat[i], Face::Tile);
  }
}

}  // namespace

void buildClocks(toybox::Screen& screen, const tt::Table& table, const bool editing) {
  const tt::Trackers& ks = table.trackers;
  header(screen, "CLOCKS", nullptr);
  const int16_t w = screen.device().width;
  const int m = toybox::kMargin;
  char line[48];
  char name[32];

  // A band each: the picture on the left, its name, state and moves on the right.
  constexpr int kBandH = 150;
  for (int i = 0; i < ks.n; ++i) {
    const tt::Tracker& k = ks.item[i];
    const fui::Rect b = rect(m, 92 + i * (kBandH + 10), w - 2 * m, kBandH);
    const bool clock = k.kind == tt::TrackKind::Clock;
    // The clock itself is a + SLICE: a tap target with no frame of its own.
    if (clock && !editing) {
      hotspot(screen, rect(b.x, b.y, 152, b.height), ActionTrackTick, i * 2 + 1);
      screen.target().fill(rect(b.x, b.y, 152, b.height), kWhite);
    }
    screen.target().stroke(b, kBlack, 2, 12);
    const int left = clock ? b.x + 14 + 124 + 14 : b.x + 14;
    std::snprintf(name, sizeof(name), "%s", trackerName(k));
    // Editing a track, its name is on its key and the top is for putting it right.
    if (clock || !editing)
      say(screen, rect(left, b.y + (clock ? 8 : 5), b.right() - 14 - left, 34), name, Face::Ui, fui::TextAlign::Left);
    if (clock) {
      clockFace(screen, b.x + 14 + 62, b.y + b.height / 2, 62, k.size, k.filled);
    } else {
      trackBoxes(screen, rect(b.x + 14, b.y + (editing ? 57 : 61), b.width - 28, editing ? 28 : 26), k.filled,
                 k.length);
    }
    statusLine(k, line, sizeof(line));
    if (clock) say(screen, rect(left, b.y + 42, b.right() - 14 - left, 28), line, Face::Button, fui::TextAlign::Left);
    const fui::Rect row = clock ? rect(left, b.bottom() - 58, b.right() - 14 - left, 46)
                                : rect(b.x + 14, b.bottom() - 58, b.width - 28, 46);
    if (!clock && editing) {
      adjustRow(screen, rect(b.x + 14, b.y + 8, b.width - 28, 42), k, i);
    } else if (!clock) {
      const int room = b.width - 28 - widthOf(screen, name, Face::Ui) - 12;
      const Face f = fit(screen, line, room, {Face::Button, Face::Tile});
      say(screen, rect(b.right() - 14 - room, b.y + 5, room, 34), line, f, fui::TextAlign::Right);
      noteLine(k, line, sizeof(line));
      const bool rolled = k.result != tt::Progress::None;
      const fui::Rect note = rect(left, b.y + 38, b.width - 28, 20);
      say(screen, note, line, Face::Tile, rolled ? fui::TextAlign::Right : fui::TextAlign::Left);
      // A shorter track with a rank says where its ROLL went.
      if (!tt::isPlain(k) && !tt::hasRoll(k)) say(screen, note, "no ROLL under 10", Face::Tile, fui::TextAlign::Right);
    }
    if (editing) {
      editRow(screen, row, k, i);
    } else {
      moveRow(screen, row, k, i);
    }
  }
  if (ks.n < tt::kTrackers) addRow(screen, rect(m, 92 + ks.n * (kBandH + 10), w - 2 * m, 52));

  bottomBar(screen, editing ? "DONE" : "EDIT", ActionTrackEdit, "TABLE", ActionBack, true);
}

}  // namespace tabletopui
