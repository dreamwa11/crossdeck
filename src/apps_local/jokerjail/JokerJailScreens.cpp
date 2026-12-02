#include "JokerJailScreens.h"

#include <FreeInkUIIcon.h>

#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "JokerJailArt.h"

namespace jjui {

namespace {

const fui::Paint kBlack = fui::Paint::solid(fui::Color::Black);
const fui::Paint kWhite = fui::Paint::solid(fui::Color::White);
const fui::Paint kGrey = fui::Paint::dither(fui::Color::DarkGray);
constexpr fui::FontId kTextSlot = 3;
FontBinder* gFonts = nullptr;

// ---- geometry ----

constexpr int kW = 480;
constexpr int kM = 16;
constexpr int kTopH = 42;
constexpr int kButtonH = 52;
constexpr int kButtonsY = 800 - 8 - kButtonH;

// The table big; under it the remainder and the message, then HINT and MATCH.
constexpr int kCardW = 120;
constexpr int kCardH = 168;
constexpr int kGapX = 20;
constexpr int kGapY = 10;
constexpr int kGridY = 54;
constexpr int kGridX = (kW - 3 * kCardW - 2 * kGapX) / 2;
constexpr int kGridBottom = kGridY + 3 * kCardH + 2 * kGapY;

fui::Rect rect(const int x, const int y, const int w, const int h) {
  return fui::makeRect(static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(w),
                       static_cast<int16_t>(h));
}

// Where each place sits on the 3 by 3 table: walls on the sides, corners on
// the diagonals, the joker in the middle.
constexpr int kCell[jj::kOpen][2] = {{1, 0}, {2, 1}, {1, 2}, {0, 1}, {2, 0}, {2, 2}, {0, 2}, {0, 0}, {1, 1}};
fui::Rect placeRect(const int place) {
  return rect(kGridX + kCell[place][0] * (kCardW + kGapX), kGridY + kCell[place][1] * (kCardH + kGapY), kCardW,
              kCardH);
}

// ---- type ----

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
    case Face::Huge:
    default:
      return toybox::kHugeCut;
  }
}

fui::TextStyle face(const Face f, const fui::TextAlign align = fui::TextAlign::Center, const bool paper = false) {
  if (gFonts) gFonts->bind(kTextSlot, f);
  fui::TextStyle t;
  t.font = kTextSlot;
  t.align = align;
  if (paper) t.color = fui::Color::White;
  return t;
}

void say(toybox::Screen& screen, const fui::Rect& box, const char* text, const Face f,
         const fui::TextAlign align = fui::TextAlign::Center, const bool paper = false) {
  screen.target().text(toybox::inkCentred(box, cutOf(f)), text, face(f, align, paper));
}

int widthOf(toybox::Screen& screen, const char* text, const Face f) {
  const fui::TextStyle t = face(f);
  return screen.target().measureText(t.font, text, t).width;
}

Face fit(toybox::Screen& screen, const char* text, const int width, std::initializer_list<Face> faces) {
  Face last = Face::Tile;
  for (const Face f : faces) {
    last = f;
    if (widthOf(screen, text, f) <= width) return f;
  }
  return last;
}

// Left-aligned lines broken at spaces, drawn one by one; returns how many.
int lines(toybox::Screen& screen, const fui::Rect& box, const char* text, const Face f, const int lineH,
          const int maxLines, const fui::TextAlign align = fui::TextAlign::Left, const bool draw = true) {
  char line[128];
  int n = 0;
  const char* p = text;
  while (*p && n < maxLines) {
    int len = 0;
    int fitLen = 0;
    while (true) {
      while (p[len] && p[len] != ' ' && p[len] != '\n') ++len;
      if (len >= static_cast<int>(sizeof(line))) break;
      std::memcpy(line, p, len);
      line[len] = '\0';
      if (fitLen && widthOf(screen, line, f) > box.width) break;
      fitLen = len;
      if (!p[len] || p[len] == '\n') break;
      ++len;
    }
    if (fitLen == 0) fitLen = len < static_cast<int>(sizeof(line)) ? len : static_cast<int>(sizeof(line)) - 1;
    std::memcpy(line, p, fitLen);
    line[fitLen] = '\0';
    if (draw) say(screen, rect(box.x, box.y + n * lineH, box.width, lineH), line, f, align);
    ++n;
    p += fitLen;
    if (*p == '\n') ++p;
    while (*p == ' ') ++p;
  }
  return n;
}

// Grey type: black words with every other pixel knocked back to white.
void sayGrey(toybox::Screen& screen, const fui::Rect& box, const char* text, const Face f,
             const fui::TextAlign align = fui::TextAlign::Center) {
  say(screen, box, text, f, align);
  for (int y = box.y; y < box.y + box.height; ++y)
    for (int x = box.x + (y & 1); x < box.x + box.width; x += 2) screen.target().fill(rect(x, y, 1, 1), kWhite);
}

void icon(toybox::Screen& screen, const fui::Rect& box, const freeink::Icon& art, const bool paper = false) {
  screen.target().bitmap(box, fui::bitmapFromIcon(art), fui::BitmapMode::Center, paper ? kWhite : kBlack);
}

// ---- controls ----

// A blank tap target; what it stands for is drawn over it afterwards.
void hotspot(toybox::Screen& screen, const fui::Rect& r, const fui::ActionId action, const int value = 0) {
  fui::ButtonProps b;
  b.label = "";
  b.action = action;
  b.value = static_cast<int16_t>(value);
  b.styles = toybox::rowStyles();
  screen.button(b, r);
  screen.target().fill(r, kWhite);
}

void button(toybox::Screen& screen, const fui::Rect& r, const char* label, const fui::ActionId action,
            const bool solid = true, const int value = 0) {
  hotspot(screen, r, action, value);
  screen.target().fill(r, solid ? kBlack : kWhite, 6);
  if (!solid) screen.target().stroke(r, kBlack, 2, 6);
  say(screen, r, label, fit(screen, label, r.width - 16, {Face::Ui, Face::Button}), fui::TextAlign::Center, solid);
}

void buttonOff(toybox::Screen& screen, const fui::Rect& r, const char* label) {
  screen.target().stroke(r, kGrey, 2, 6);
  sayGrey(screen, r, label, fit(screen, label, r.width - 16, {Face::Ui, Face::Button}));
}

void dashed(toybox::Screen& screen, const fui::Rect& r, const int t = 2) {
  for (int x = r.x; x < r.x + r.width; x += 10) {
    const int w = x + 6 <= r.x + r.width ? 6 : r.x + r.width - x;
    screen.target().fill(rect(x, r.y, w, t), kBlack);
    screen.target().fill(rect(x, r.y + r.height - t, w, t), kBlack);
  }
  for (int y = r.y; y < r.y + r.height; y += 10) {
    const int h = y + 6 <= r.y + r.height ? 6 : r.y + r.height - y;
    screen.target().fill(rect(r.x, y, t, h), kBlack);
    screen.target().fill(rect(r.x + r.width - t, y, t, h), kBlack);
  }
}

// A count in a pill, black for a wall and outlined for a corner.
void pill(toybox::Screen& screen, const int cx, const int y, const char* text, const bool solid) {
  const int w = widthOf(screen, text, Face::Button) + 20;
  const fui::Rect r = rect(cx - w / 2, y, w, 26);
  screen.target().fill(r, solid ? kBlack : kWhite, 13);
  screen.target().stroke(r, kBlack, 2, 13);
  say(screen, r, text, Face::Button, fui::TextAlign::Center, solid);
}

// ---- cards ----

const freeink::Icon& suitArt(const int suit, const bool big) {
  switch (suit) {
    case 0:
      return big ? icon_jj_spades_56 : icon_jj_spades_28;
    case 1:
      return big ? icon_jj_hearts_56 : icon_jj_hearts_28;
    case 2:
      return big ? icon_jj_diamonds_56 : icon_jj_diamonds_28;
    default:
      return big ? icon_jj_clubs_56 : icon_jj_clubs_28;
  }
}

// A face-up card: the rank and a small suit in the top-left corner, a big suit
// in the middle (not on the joker, where it would hide the joker). A selected card is drawn in reverse.
void cardFace(toybox::Screen& screen, const fui::Rect& r, const uint8_t id, const bool selected,
              const bool big = true) {
  auto& t = screen.target();
  t.fill(r, selected ? kBlack : kWhite, 8);
  t.stroke(r, kBlack, selected ? 3 : 2, 8);
  const int suit = jj::suitOf(id);
  const char* rank = jj::rankShort(jj::rankOf(id));
  const Face rf = Face::Ui;
  constexpr int rh = 30;
  // The small suit stands beside the rank, so a card covered below its corner
  // still shows its colour.
  const int rw = widthOf(screen, rank, rf);
  say(screen, rect(r.x + 8, r.y + 6, rw + 4, rh), rank, rf, fui::TextAlign::Left, selected);
  icon(screen, rect(r.x + 8 + rw + 4, r.y + 7, 28, 28), suitArt(suit, false), selected);
  if (!big) return;
  const int bigTop = r.y + 8 + rh;
  icon(screen, rect(r.x, bigTop, r.width, r.y + r.height - bigTop - 4), suitArt(suit, true), selected);
}

void cardBack(toybox::Screen& screen, const fui::Rect& r) {
  auto& t = screen.target();
  t.fill(r, kWhite, 8);
  t.stroke(r, kBlack, 2, 8);
  const fui::Rect inner = rect(r.x + 6, r.y + 6, r.width - 12, r.height - 12);
  t.fill(inner, kGrey, 4);
  t.stroke(inner, kBlack, 1, 4);
}

bool isSelected(const BoardModel& m, const int place) {
  for (int k = 0; k < m.nSel; ++k)
    if (m.sel[k] == place) return true;
  return false;
}

// A wall or a corner: its top card, the face-down cards under it as edges below
// it, and how many there are.
void stackAt(toybox::Screen& screen, const BoardModel& m, const int place) {
  const jj::Game& g = *m.game;
  const fui::Rect r = placeRect(place);
  const jj::Stack& s = g.stack[place];
  const bool wall = jj::isWall(place);
  hotspot(screen, r, ActionPlace, place);
  if (s.n == 0) {
    dashed(screen, rect(r.x + 4, r.y + 4, r.width - 8, r.height - 8));
    if (wall) {
      say(screen, rect(r.x, r.y + r.height / 2 - 34, r.width, 30), "WAY", Face::Ui);
      say(screen, rect(r.x, r.y + r.height / 2 + 2, r.width, 30), "OUT", Face::Ui);
    }
    return;
  }
  cardFace(screen, r, s.card[s.n - 1], isSelected(m, place));
  const int under = s.n - 1;
  if (under > 0) {
    char n[8];
    std::snprintf(n, sizeof(n), "%d", under);
    pill(screen, r.x + r.width / 2, r.y + r.height - 14, n, wall);
  }
}

// A convex four-sided shape, filled row by row.
void fillQuad(toybox::Screen& screen, const float* xs, const float* ys, const fui::Paint& paint) {
  float top = ys[0];
  float bottom = ys[0];
  for (int i = 1; i < 4; ++i) {
    if (ys[i] < top) top = ys[i];
    if (ys[i] > bottom) bottom = ys[i];
  }
  for (int y = static_cast<int>(top); y <= static_cast<int>(bottom); ++y) {
    const float fy = static_cast<float>(y) + 0.5f;
    float lo = 1e9f;
    float hi = -1e9f;
    for (int i = 0; i < 4; ++i) {
      const int j = (i + 1) % 4;
      if ((ys[i] <= fy && ys[j] > fy) || (ys[j] <= fy && ys[i] > fy)) {
        const float x = xs[i] + (fy - ys[i]) * (xs[j] - xs[i]) / (ys[j] - ys[i]);
        if (x < lo) lo = x;
        if (x > hi) hi = x;
      }
    }
    if (hi > lo) screen.target().fill(rect(static_cast<int>(lo + 0.5f), y, static_cast<int>(hi - lo + 0.5f), 1), paint);
  }
}

// A card turned twelve degrees about its middle: the outline and paper are
// turned, the rank and suits stand upright at their turned places.
void slantedCard(toybox::Screen& screen, const float cx, const float cy, const int w, const int h, const uint8_t id,
                 const bool selected) {
  constexpr float kCos = 0.97815f;  // 12 degrees
  constexpr float kSin = 0.20791f;
  const auto at = [&](const float dx, const float dy, float& x, float& y) {
    x = cx + dx * kCos - dy * kSin;
    y = cy + dx * kSin + dy * kCos;
  };
  float xs[4];
  float ys[4];
  const float hw = w / 2.0f;
  const float hh = h / 2.0f;
  const float corners[4][2] = {{-hw, -hh}, {hw, -hh}, {hw, hh}, {-hw, hh}};
  for (int i = 0; i < 4; ++i) at(corners[i][0], corners[i][1], xs[i], ys[i]);
  fillQuad(screen, xs, ys, kBlack);
  constexpr float kEdge = 2.5f;
  const float inner[4][2] = {{-hw + kEdge, -hh + kEdge}, {hw - kEdge, -hh + kEdge}, {hw - kEdge, hh - kEdge},
                             {-hw + kEdge, hh - kEdge}};
  for (int i = 0; i < 4; ++i) at(inner[i][0], inner[i][1], xs[i], ys[i]);
  if (!selected) fillQuad(screen, xs, ys, kWhite);
  const int suit = jj::suitOf(id);
  float x;
  float y;
  const char* rank = jj::rankShort(jj::rankOf(id));
  const int rw = widthOf(screen, rank, Face::Ui);
  at(-hw + 8 + 26, -hh + 6 + 20, x, y);
  say(screen, rect(static_cast<int>(x) - 26, static_cast<int>(y) - 20, 60, 40), rank, Face::Ui,
      fui::TextAlign::Left, selected);
  at(-hw + 8 + rw + 4 + 14, -hh + 7 + 14, x, y);
  icon(screen, rect(static_cast<int>(x) - 14, static_cast<int>(y) - 14, 28, 28), suitArt(suit, false), selected);
}

// The joker, and what was put on it lying across it at a slant so the joker
// still shows, with how many there are in a pill.
void jokerAt(toybox::Screen& screen, const BoardModel& m) {
  const jj::Game& g = *m.game;
  const fui::Rect r = placeRect(jj::kJoker);
  if (!g.jokerAny) hotspot(screen, r, ActionPlace, jj::kJoker + (g.nJoker ? g.nJoker - 1 : 0));
  auto& t = screen.target();
  t.fill(r, kWhite, 8);
  t.stroke(r, kBlack, 3, 8);
  t.stroke(rect(r.x + 5, r.y + 5, r.width - 10, r.height - 10), kBlack, 1, 5);
  icon(screen, rect(r.x, r.y + 8, r.width, r.height - 40), icon_jj_joker_100);
  say(screen, rect(r.x, r.y + r.height - 36, r.width, 24), "JOKER", Face::Button);
  if (!g.nJoker) return;
  if (g.jokerAny) {
    // Overlapping down the joker, oldest at the top, each one's corner showing;
    // a tap on a card's strip picks that card.
    constexpr int kStep = 34;
    const int cw = r.width - 24;
    const int ch = r.height - 8 - (jj::kJokerMax - 1) * kStep;
    for (int k = 0; k < g.nJoker; ++k) {
      const int y = r.y + 4 + k * kStep;
      const bool top = k == g.nJoker - 1;
      hotspot(screen, rect(r.x, k ? y : r.y, r.width, top ? r.bottom() - (k ? y : r.y) : y + kStep - (k ? y : r.y)),
              ActionPlace, jj::kJoker + k);
    }
    t.fill(r, kWhite, 8);
    t.stroke(r, kBlack, 3, 8);
    t.stroke(rect(r.x + 5, r.y + 5, r.width - 10, r.height - 10), kBlack, 1, 5);
    icon(screen, rect(r.x, r.y + 8, r.width, r.height - 40), icon_jj_joker_100);
    for (int k = 0; k < g.nJoker; ++k) {
      cardFace(screen, rect(r.x + 4 + k * 10, r.y + 4 + k * kStep, cw, ch), g.joker[k],
               isSelected(m, jj::kJoker + k), false);
    }
  } else {
    slantedCard(screen, r.x + r.width / 2.0f + 22, r.y + r.height / 2.0f + 6, r.width - 40, r.height - 44,
                g.joker[g.nJoker - 1], isSelected(m, jj::kJoker + g.nJoker - 1));
  }
  char n[8];
  std::snprintf(n, sizeof(n), "%d/3", g.nJoker);
  pill(screen, r.x + r.width / 2, r.y + r.height - 14, n, true);
}

// The remainder as a card back with its count; tapping puts its top card on the joker.
void remainderAt(toybox::Screen& screen, const jj::Game& g, const fui::Rect& r) {
  if (jj::canPutOnJoker(g)) hotspot(screen, r, ActionDeck);
  if (g.nRemainder) {
    cardBack(screen, r);
  } else {
    dashed(screen, r);
  }
  char n[8];
  std::snprintf(n, sizeof(n), "%d", g.nRemainder);
  pill(screen, r.x + r.width / 2, r.y + r.height - 14, n, false);
}

// What the message under the table says: the selection's sums, or what to do.
void message(const BoardModel& m, char* out, const int size) {
  const jj::Game& g = *m.game;
  if (m.note) {
    std::snprintf(out, size, "%s", m.note);
    return;
  }
  if (m.nSel == 0) {
    uint8_t any[jj::kOpen];
    if (jj::findMatch(g, any) > 0) {
      std::snprintf(out, size, "Match black cards against red cards with the same total.");
    } else if (jj::canPutOnJoker(g)) {
      std::snprintf(out, size, "No match on the table. Put the remainder's top card on the joker%s.",
                    g.nJoker == jj::kJokerMax - 1 ? ": its last place" : "");
    } else {
      std::snprintf(out, size, "No match left.");
    }
    return;
  }
  const jj::Check c = jj::check(g, m.sel, m.nSel);
  // "Black 6 = red 4 + 2", in the order they were tapped within each colour.
  char red[48] = "";
  char black[48] = "";
  for (int k = 0; k < m.nSel; ++k) {
    const int id = jj::openCard(g, m.sel[k]);
    if (id < 0) continue;
    char* side = jj::isRed(static_cast<uint8_t>(id)) ? red : black;
    const int used = static_cast<int>(std::strlen(side));
    // An ace or a face card says what it is worth: "K (13)".
    const int v = jj::rankOf(static_cast<uint8_t>(id));
    char worth[8] = "";
    if (v == 1 || v > 10) std::snprintf(worth, sizeof(worth), " (%d)", v);
    std::snprintf(side + used, 48 - used, "%s%s%s", used ? " + " : "", jj::rankShort(v), worth);
  }
  if (c.ok) {
    std::snprintf(out, size, "Black %s = red %s = %d. Tap MATCH.", black, red, c.sumBlack);
  } else if (c.nRed == 0 || c.nBlack == 0) {
    std::snprintf(out, size, "%s %s = %d. Add cards of the other colour with the same total.", c.nRed ? "Red" : "Black",
                  c.nRed ? red : black, c.nRed ? c.sumRed : c.sumBlack);
  } else {
    std::snprintf(out, size, "Black %s = %d, red %s = %d.", black, c.sumBlack, red, c.sumRed);
  }
}

void topBar(toybox::Screen& screen) {
  auto& t = screen.target();
  const int tw = widthOf(screen, "Joker Jailbreak", Face::Ui);
  say(screen, rect(kM, 4, tw + 4, 34), "Joker Jailbreak", Face::Ui, fui::TextAlign::Left);
  // The author beside the title, in the room left before the menu.
  const int room = kW - kM - 38 - 10 - (kM + tw + 10);
  const Face sf = Face::Tile;
  if (widthOf(screen, "by roofkat", sf) <= room) {
    sayGrey(screen, rect(kM + tw + 10, 13, widthOf(screen, "by roofkat", sf) + 6, 22), "by roofkat", sf,
            fui::TextAlign::Left);
  }
  const fui::Rect burger = rect(kW - kM - 38, 2, 38, 37);
  hotspot(screen, rect(kW - 72, 0, 72, kTopH), ActionMenu);
  t.stroke(burger, kBlack, 2, 8);
  for (int k = 0; k < 3; ++k) t.fill(rect(burger.x + 10, burger.y + 11 + k * 7, 18, 2), kBlack);
  t.fill(rect(0, kTopH, kW, 2), kBlack);
}

void ending(toybox::Screen& screen, const jj::Game& g) {
  auto& t = screen.target();
  const bool won = g.over == jj::Over::Win;
  sayGrey(screen, rect(0, 60, kW, 24), "JOKER JAILBREAK", Face::Button);
  const char* title = won ? "The joker escapes!" : "Still behind bars";
  say(screen, rect(kM, 96, kW - 2 * kM, 64), title, fit(screen, title, kW - 2 * kM, {Face::Display, Face::Ui}));
  t.fill(rect(60, 176, kW - 120, 2), kBlack);
  icon(screen, rect(0, 210, kW, 110), icon_jj_joker_100);
  char line[48];
  std::snprintf(line, sizeof(line), "%d MATCHES  %s", g.matches, jj::levelName(g.level));
  say(screen, rect(0, 340, kW, 26), line, Face::Button);
  const char* body = won ? "A wall is down and nothing is left on the joker. It slips out into the night."
                         : "No card can be matched and nothing more can go on the joker.";
  lines(screen, rect(kM + 20, 390, kW - 2 * kM - 40, 120), body, Face::Button, 30, 4, fui::TextAlign::Center);
  const int half = (kW - 2 * kM - 10) / 2;
  button(screen, rect(kM, kButtonsY, half, kButtonH), "VIEW TABLE", ActionViewTable, false);
  button(screen, rect(kW - kM - half, kButtonsY, half, kButtonH), "NEW GAME", ActionNewGame);
}

struct RulesPage {
  const char* title;
  const char* body;
};
const RulesPage kRules[] = {
    {"Objective",
     "The joker is locked in the middle of the table, behind four walls. Clear any one wall and it escapes.\n\nA "
     "standard deck, jokers out."},
    {"The table",
     "Four walls of six cards stand on the joker's sides, four corners on its diagonals. The top card of each is "
     "face up. The rest of the deck is the remainder.\n\nCorners hold three cards on Easy, two on Normal and one on "
     "Hard."},
    {"Matching",
     "Tap black cards and red cards with the same total, then MATCH. A black 6 takes a red 6, or a red 4 and a red "
     "2; a black 6 and 2 take a red 5 and 3.\n\nAce is 1, Jack 11, Queen 12, King 13. The cards under the matched "
     "ones turn up."},
    {"The joker",
     "Tap the remainder to put its top card on the joker, up to three. All of them must be matched away before the "
     "joker can leave.\n\nOnly the top one can be played, or any of them if the menu's ON JOKER is set to ANY "
     "CARD.\n\nUse it when you are stuck."},
    {"Winning and losing",
     "Empty a wall with nothing on the joker and you win. Emptying a corner does not free it.\n\nYou lose when no "
     "match is left and nothing more can go on the joker.\n\nClear walls rather than corners: corners keep your "
     "options open."},
    {"Credits",
     "Joker Jailbreak is a solitaire card game by Ramon Huiskamp (roofkat), roofkat.itch.io. This is an unofficial "
     "fan version.\n\nSuits and joker: game-icons.net (Lorc, Skoll, Delapouite), CC BY 3.0."},
};
constexpr int kRulesPages = static_cast<int>(sizeof(kRules) / sizeof(kRules[0]));

}  // namespace

void useFonts(FontBinder* binder) { gFonts = binder; }

int rulesPages() { return kRulesPages; }

void buildBoard(toybox::Screen& screen, const BoardModel& m) {
  const jj::Game& g = *m.game;
  toybox::absoluteChrome(screen);
  if (m.showEnd) {
    ending(screen, g);
    return;
  }
  topBar(screen);
  for (int s = 0; s < jj::kStacks; ++s) stackAt(screen, m, s);
  char msg[160];
  message(m, msg, sizeof(msg));
  const bool ready = m.nSel && jj::check(g, m.sel, m.nSel).ok;
  // HINT is a small helper; MATCH is the move, so it takes the rest of the row.
  constexpr int kHintW = 130;
  const int matchW = kW - 2 * kM - 10 - kHintW;
  jokerAt(screen, m);
  const fui::Rect deck = rect(kM, kGridBottom + 12, 76, 106);
  remainderAt(screen, g, deck);
  // The message sits on the remainder's baseline, however many lines it takes.
  const fui::Rect box = rect(deck.right() + 14, kGridBottom + 12, kW - kM - deck.right() - 14, deck.height);
  const int n = lines(screen, box, msg, Face::Button, 27, 4, fui::TextAlign::Left, false);
  lines(screen, rect(box.x, box.bottom() - n * 27, box.width, n * 27), msg, Face::Button, 27, 4);
  button(screen, rect(kM, kButtonsY, kHintW, kButtonH), "HINT", ActionHint, false);
  if (ready) {
    button(screen, rect(kW - kM - matchW, kButtonsY, matchW, kButtonH), "MATCH", ActionMatch);
  } else {
    buttonOff(screen, rect(kW - kM - matchW, kButtonsY, matchW, kButtonH), "MATCH");
  }
}

void buildMenu(toybox::Screen& screen, const MenuModel& model) {
  auto& t = screen.target();
  toybox::absoluteChrome(screen);
  sayGrey(screen, rect(0, 56, kW, 24), "A SOLITAIRE BY ROOFKAT", Face::Button);
  say(screen, rect(0, 86, kW, 60), "JOKER", Face::Large);
  say(screen, rect(0, 146, kW, 60), "JAILBREAK", Face::Large);
  t.fill(rect(60, 226, kW - 120, 2), kBlack);
  icon(screen, rect(0, 246, kW, 110), icon_jj_joker_100);
  if (model.played) {
    char line[48];
    std::snprintf(line, sizeof(line), "%d GAME%s  %d ESCAPE%s", model.played, model.played == 1 ? "" : "S", model.won,
                  model.won == 1 ? "" : "S");
    say(screen, rect(0, 368, kW, 24), line, Face::Button);
  }
  char level[32];
  std::snprintf(level, sizeof(level), "DIFFICULTY: %s", jj::levelName(model.level));
  const char* labels[static_cast<int>(MenuRow::Count)] = {"CONTINUE", "NEW GAME", "RULES", level,
                                                          model.jokerAny ? "ON JOKER: ANY CARD" : "ON JOKER: TOP CARD"};
  int y = 800 - kM - static_cast<int>(MenuRow::Count) * (58 + 10) + 10;
  for (int i = 0; i < static_cast<int>(MenuRow::Count); ++i) {
    const fui::Rect r = rect(kM, y, kW - 2 * kM, 58);
    if (i == static_cast<int>(MenuRow::Continue) && !model.canContinue) {
      buttonOff(screen, r, labels[i]);
    } else {
      const bool loud = i == static_cast<int>(MenuRow::Continue) ||
                        (i == static_cast<int>(MenuRow::NewGame) && !model.canContinue);
      button(screen, r, labels[i], ActionMenuRow, loud, i);
    }
    y += 68;
  }
}

void buildRules(toybox::Screen& screen, const int page) {
  auto& t = screen.target();
  toybox::absoluteChrome(screen);
  const RulesPage& p = kRules[page < 0 ? 0 : page >= kRulesPages ? kRulesPages - 1 : page];
  sayGrey(screen, rect(kM, 14, 300, 20), "HOW TO PLAY", Face::Button, fui::TextAlign::Left);
  char n[16];
  std::snprintf(n, sizeof(n), "%d / %d", page + 1, kRulesPages);
  say(screen, rect(kW - kM - 100, 14, 100, 20), n, Face::Button, fui::TextAlign::Right);
  say(screen, rect(kM, 46, kW - 2 * kM, 44), p.title, Face::Display, fui::TextAlign::Left);
  t.fill(rect(kM, 96, kW - 2 * kM, 2), kBlack);
  char buf[600];
  std::snprintf(buf, sizeof(buf), "%s", p.body);
  int y = 112;
  char* para = buf;
  while (para && *para && y < 700) {
    char* next = std::strstr(para, "\n\n");
    if (next) {
      *next = '\0';
      next += 2;
    }
    const int n2 = lines(screen, rect(kM, y, kW - 2 * kM, 600), para, Face::Button, 30, 12);
    y += n2 * 30 + 18;
    para = next;
  }
  const int half = (kW - 2 * kM - 10) / 2;
  button(screen, rect(kM, kButtonsY, half, kButtonH), "BACK", ActionRulesBack, false);
  button(screen, rect(kW - kM - half, kButtonsY, half, kButtonH), page + 1 < kRulesPages ? "NEXT" : "DONE",
         ActionRulesNext);
}

}  // namespace jjui
