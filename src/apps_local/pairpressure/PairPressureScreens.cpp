#include "PairPressureScreens.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace pairpressureui {

namespace {

namespace pp = pairpressure;
using pp::Hand;
using pp::Stage;
using tabletopui::Face;

const fui::Paint kBlack = fui::Paint::solid(fui::Color::Black);
const fui::Paint kWhite = fui::Paint::solid(fui::Color::White);
const fui::Paint kGrey = fui::Paint::dither(fui::Color::DarkGray);
constexpr fui::FontId kTextSlot = 3;
constexpr int kButtonsY = 732;
constexpr int kLineBytes = 96;
tabletopui::FontBinder* gFonts = nullptr;

// ---- Tabletop's shapes --------------------------------------------------------

const toybox::CutMetrics& cutOf(const Face f) {
  // The reader's own faces, for letters the Rubik cuts have not got.
  static constexpr toybox::CutMetrics kWideTile{19, 16, 12};
  static constexpr toybox::CutMetrics kWideButton{30, 24, 18};
  static constexpr toybox::CutMetrics kWideUi{51, 41, 27};
  switch (f) {
    case Face::Tile:
      return toybox::kTileCut;
    case Face::Button:
      return toybox::kButtonCut;
    case Face::Ui:
      return toybox::kUiCut;
    case Face::Display:
      return toybox::kDisplayCut;
    case Face::WideTile:
      return kWideTile;
    case Face::WideButton:
      return kWideButton;
    case Face::WideUi:
      return kWideUi;
    default:
      return toybox::kLargeCut;
  }
}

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

int widthOf(toybox::Screen& screen, const char* text, const Face f) {
  const fui::TextStyle t = face(faceFor(text, f));
  return screen.target().measureText(t.font, text, t).width;
}

// In the largest of `faces` that fits, or the last.
void say(toybox::Screen& screen, const fui::Rect& box, const char* text, const std::initializer_list<Face> faces,
         const fui::TextAlign align = fui::TextAlign::Center, const bool paper = false) {
  Face f = Face::Tile;
  for (const Face want : faces) {
    f = want;
    if (widthOf(screen, text, want) <= box.width) break;
  }
  f = faceFor(text, f);
  screen.target().text(toybox::inkCentred(box, cutOf(f)), text, face(f, align, paper));
}

void hotspot(toybox::Screen& screen, const fui::Rect& r, const fui::ActionId action, const int value = 0) {
  fui::ButtonProps b;
  b.label = "";
  b.action = action;
  b.value = static_cast<int16_t>(value);
  b.styles = toybox::rowStyles();
  b.radius = 10;
  screen.button(b, r);
}

// A key: black, outlined, or grey when it can do nothing now.
struct Key {
  const char* label;
  fui::ActionId action;
  int value = 0;
  bool enabled = true;
};
void key(toybox::Screen& screen, const fui::Rect& r, const Key& k, const bool solid,
         const std::initializer_list<Face> faces = {Face::Ui, Face::Button}) {
  const bool black = solid && k.enabled;
  if (k.enabled) hotspot(screen, r, k.action, k.value);
  screen.target().fill(r, black ? kBlack : kWhite, 10);
  screen.target().stroke(r, k.enabled ? kBlack : kGrey, 2, 10);
  const fui::Rect inside = rect(r.x + 6, r.y + 4, r.width - 12, r.height - 8);
  say(screen, inside, k.label, faces, fui::TextAlign::Center, black);
  if (k.enabled) return;
  // Grey words: every other pixel of the black ones knocked back to white.
  for (int y = inside.y; y < inside.bottom(); ++y)
    for (int x = inside.x + (y & 1); x < inside.right(); x += 2) screen.target().fill(rect(x, y, 1, 1), kWhite);
}

// Back, then two keys sharing the rest of the row; the last is the loud one.
void bar(toybox::Screen& screen, const Key& middle, const Key& last, const bool loud = true) {
  const int w = screen.device().width;
  const fui::Rect back = rect(toybox::kMargin, kButtonsY, 64, toybox::kPillHeight);
  hotspot(screen, back, ActionBack);
  screen.target().fill(back, kWhite, 10);
  screen.target().stroke(back, kBlack, 2, 10);
  const int cx = back.x + back.width / 2;
  const int cy = back.y + back.height / 2;
  for (int i = 0; i < 12; ++i) {
    screen.target().fill(rect(cx - 6 + i, cy - i - 1, 4, 3), kBlack);
    screen.target().fill(rect(cx - 6 + i, cy + i - 1, 4, 3), kBlack);
  }
  const int x = back.right() + toybox::kGutter;
  const int half = (w - toybox::kMargin - x - toybox::kGutter) / 2;
  key(screen, rect(x, kButtonsY, half, toybox::kPillHeight), middle, false);
  key(screen, rect(w - toybox::kMargin - half, kButtonsY, half, toybox::kPillHeight), last, loud);
}

void header(toybox::Screen& screen, const char* title, const bool hands = false) {
  fui::HeaderProps h;
  h.title = title;
  h.borderEdges = fui::EdgesNone;
  toybox::absoluteChrome(screen);
  toybox::headerBand(screen, h);
  if (!hands) return;
  const int w = widthOf(screen, "HANDS", Face::Button) + 36;
  const fui::Rect r = rect(screen.device().width - toybox::kMargin - w, 16, w, 44);
  hotspot(screen, r, ActionHands);
  screen.target().fill(r, kWhite, 10);
  say(screen, r, "HANDS", {Face::Button});
}

// Words over as many lines as they take, from the left; returns the row under
// them.
int paragraph(toybox::Screen& screen, const int x, const int y, const int w, const char* text, const Face f,
              const int lineH) {
  char line[kLineBytes] = "";
  int row = y;
  const auto flush = [&] {
    if (line[0]) say(screen, rect(x, row, w, lineH), line, {f}, fui::TextAlign::Left);
    row += lineH;
  };
  while (*text) {
    const char* end = std::strchr(text, ' ');
    const int n = end ? static_cast<int>(end - text) : static_cast<int>(std::strlen(text));
    char with[kLineBytes];
    std::snprintf(with, sizeof(with), "%s%s%.*s", line, line[0] ? " " : "", n, text);
    if (line[0] && widthOf(screen, with, f) > w) {
      flush();
      std::snprintf(line, sizeof(line), "%.*s", n, text);
    } else {
      std::memcpy(line, with, sizeof(line));
    }
    text += n;
    while (*text == ' ') ++text;
  }
  flush();
  return row;
}

// ---- the dice -----------------------------------------------------------------

void die(toybox::Screen& screen, const int x, const int y, const int size, const int value, const bool black) {
  const int radius = size * 16 / 100;
  const fui::Rect box = rect(x, y, size, size);
  screen.target().fill(box, black ? kBlack : kWhite, static_cast<uint8_t>(radius));
  screen.target().stroke(box, kBlack, size > 90 ? 4 : 3, static_cast<uint8_t>(radius));
  static constexpr uint16_t kPips[7] = {0,           0b000010000, 0b100000001, 0b100010001,
                                        0b101000101, 0b101010101, 0b101101101};
  const int pip = size * 17 / 100;
  for (int i = 0; i < 9; ++i) {
    if (!(kPips[value] >> (8 - i) & 1)) continue;
    const int px = x + size * (i % 3 + 1) / 4 - pip / 2;
    const int py = y + size * (i / 3 + 1) / 4 - pip / 2;
    screen.target().fill(rect(px, py, pip, pip), black ? kWhite : kBlack, static_cast<uint8_t>(pip / 2));
  }
}

// The dice of `show` in a row, those of `black` in black.
void diceRow(toybox::Screen& screen, const uint8_t* dice, const uint8_t show, const uint8_t black, const int y,
             const int most) {
  int n = 0;
  for (int i = 0; i < pp::kDice; ++i) n += show >> i & 1;
  if (!n) return;
  const int w = screen.device().width;
  constexpr int kGap = 12;
  int size = (w - 2 * toybox::kMargin - (n - 1) * kGap) / n;
  if (size > most) size = most;
  int x = (w - n * size - (n - 1) * kGap) / 2;
  for (int i = 0; i < pp::kDice; ++i) {
    if (!(show >> i & 1)) continue;
    die(screen, x, y, size, dice[i], black >> i & 1);
    x += size + kGap;
  }
}

// All six, large, three to a row: tap one to keep it.
void bigDice(toybox::Screen& screen, const pp::Game& g, const bool tappable) {
  constexpr int kSize = 122;
  constexpr int kY = 204;
  const int gap = (screen.device().width - 2 * toybox::kMargin - 3 * kSize) / 2;
  for (int i = 0; i < pp::kDice; ++i) {
    const int x = toybox::kMargin + i % 3 * (kSize + gap);
    const int y = kY + i / 3 * (kSize + 34);
    const bool locked = g.locked >> i & 1;
    const bool kept = g.kept >> i & 1;
    if (tappable && !locked) {
      hotspot(screen, rect(x, y, kSize, kSize), ActionDie, i);
      // Its own outline has tighter corners than a die.
      screen.target().fill(rect(x, y, kSize, kSize), kWhite);
    }
    die(screen, x, y, kSize, g.die[i], kept);
    if (kept)
      say(screen, rect(x, y + kSize + 4, kSize, 20), locked || g.stage == Stage::Lock ? "LOCKED" : "KEPT",
          {Face::Tile});
  }
}

// ---- the pieces of a game -----------------------------------------------------

void scores(toybox::Screen& screen, const pp::Table& t, const int black) {
  const int w = screen.device().width;
  const int pw = (w - 2 * toybox::kMargin - 10) / 2;
  for (int i = 0; i < 2; ++i) {
    const fui::Rect r = rect(toybox::kMargin + i * (pw + 10), 92, pw, 64);
    const bool on = i == black;
    screen.target().fill(r, on ? kBlack : kWhite, 10);
    screen.target().stroke(r, kBlack, 2, 10);
    char n[12];
    std::snprintf(n, sizeof(n), "%d", t.game.score[i]);
    const int nw = widthOf(screen, n, Face::Display);
    say(screen, rect(r.x + 14, r.y, pw - nw - 38, 64), pp::nameOf(t, i), {Face::Button, Face::Tile},
        fui::TextAlign::Left, on);
    say(screen, rect(r.right() - 16 - nw, r.y, nw + 4, 64), n, {Face::Display}, fui::TextAlign::Right, on);
  }
}

// A line across the middle.
void line(toybox::Screen& screen, const int y, const int h, const char* text, const std::initializer_list<Face> faces) {
  say(screen, rect(toybox::kMargin, y, screen.device().width - 2 * toybox::kMargin, h), text, faces);
}

// "3 3 3 + 5 5": the dice that make the hand, the largest group first.
void spell(const uint8_t* dice, const Hand hand, char* out, const int size) {
  uint8_t of[pp::kFaces + 1] = {};
  const uint8_t mask = pp::bestDice(dice);
  for (int i = 0; i < pp::kDice; ++i)
    if (mask >> i & 1) ++of[dice[i]];
  int used = 0;
  out[0] = '\0';
  for (int n = pp::kDice; n > 0; --n) {
    for (int f = 1; f <= pp::kFaces; ++f) {
      if (of[f] != n) continue;
      for (int k = 0; k < n; ++k) {
        const char* gap = !used ? "" : k || hand == Hand::Straight ? " " : " + ";
        if (used < size) used += std::snprintf(out + used, static_cast<size_t>(size - used), "%s%d", gap, f);
      }
    }
  }
}

void handPanel(toybox::Screen& screen, const char* name, const char* sub, const int points) {
  const fui::Rect r = rect(toybox::kMargin, 530, screen.device().width - 2 * toybox::kMargin, 72);
  screen.target().stroke(r, kBlack, 2, 10);
  const int room = r.width - 100;
  say(screen, rect(r.x + 16, r.y + 6, room, 38), name, {Face::Ui, Face::Button}, fui::TextAlign::Left);
  say(screen, rect(r.x + 16, r.y + 44, r.width - 32 - 60, 20), sub, {Face::Tile}, fui::TextAlign::Left);
  if (points <= 0) return;
  char n[12];
  std::snprintf(n, sizeof(n), "%d", points);
  say(screen, rect(r.right() - 86, r.y, 72, 72), n, {Face::Display}, fui::TextAlign::Right);
}

constexpr Key kHandsKey{"HANDS", ActionHands};
constexpr Key kStepKey{"NEXT", ActionComputerStep};

// Mixed's own key, over the row at the bottom.
void wideKey(toybox::Screen& screen, const Key& k) {
  key(screen, rect(toybox::kMargin, 660, screen.device().width - 2 * toybox::kMargin, 54), k, false);
}

const char* modeName(const pp::Mode mode) {
  return mode == pp::Mode::Classic ? "Classic" : mode == pp::Mode::PassRoll ? "Pass Roll" : "Mixed";
}
const char* modeTitle(const pp::Mode mode) {
  return mode == pp::Mode::Classic ? "CLASSIC" : mode == pp::Mode::PassRoll ? "PASS ROLL" : "MIXED";
}

void rerollsLeft(const pp::Game& g, char* out, const int size) {
  std::snprintf(out, static_cast<size_t>(size), "%s%s", pp::lastTurn(g) ? "Last turn.  " : "",
                g.rerolls == 0   ? "No rerolls left"
                : g.rerolls == 1 ? "1 reroll left"
                                 : "2 rerolls left");
}

// Six dice in play: Classic's turn, choosing what to lock, or trying to beat it.
void buildDice(toybox::Screen& screen, const pp::Table& t) {
  const pp::Game& g = t.game;
  const bool cpu = pp::cpuToMove(g);
  const Hand hand = pp::best(g.die);
  const bool again = pp::canReroll(g);
  const bool mixed = g.mode == pp::Mode::Mixed;
  char text[kLineBytes];
  char sub[kLineBytes];

  if (cpu) {
    if (g.stage == Stage::Lock)
      std::snprintf(text, sizeof(text), "Computer locks %s", pp::handName(pp::exact(g.die, g.kept)));
    else if (again)
      std::snprintf(text, sizeof(text), "Computer rerolls %d", pp::rerollCount(g));
    else
      std::snprintf(text, sizeof(text), pp::cpuPasses(g) ? "Computer passes it on" : "Computer stops here");
  } else if (g.stage == Stage::Lock) {
    std::snprintf(text, sizeof(text), "Tap the dice of a hand to lock");
  } else if (g.stage == Stage::Beat) {
    std::snprintf(text, sizeof(text), "Beat %s", pp::handName(g.target));
  } else {
    std::snprintf(text, sizeof(text), g.rerolls ? "Tap the dice you want to keep" : "This is your hand");
  }
  line(screen, 166, 30, text, {Face::Button, Face::Tile});
  bigDice(screen, g, !cpu && (g.stage == Stage::Lock || g.rerolls > 0));

  if (g.stage == Stage::Lock) {
    const Hand chosen = pp::exact(g.die, g.kept);
    if (chosen != Hand::None) {
      std::snprintf(sub, sizeof(sub), "Scores %d if it is not beaten", 2 * pp::points(chosen));
      handPanel(screen, pp::handName(chosen), sub, pp::points(chosen));
    } else {
      handPanel(screen, g.kept ? "NOT A HAND" : "NO DICE CHOSEN",
                g.kept ? "Only the dice that make the hand" : "BEST picks your best hand for you", 0);
    }
    if (g.kept == pp::kAll && chosen != Hand::None) {
      line(screen, 612, 30, "All six: there is nothing to beat it with", {Face::Button, Face::Tile});
    } else {
      std::snprintf(text, sizeof(text), "%s gets 1 reroll to beat it", pp::nameOf(t, 1 - g.turn));
      line(screen, 612, 30, text, {Face::Button, Face::Tile});
    }
    if (cpu)
      bar(screen, kHandsKey, kStepKey);
    else
      bar(screen, {"BEST", ActionBest},
          {"LOCK", ActionLock, 0, chosen != Hand::None && !(mixed && g.kept == pp::kAll)});
    if (mixed && !cpu) wideKey(screen, {"KEEP PLAYING", ActionKeepPlaying});
    return;
  }

  if (g.stage == Stage::Beat)
    std::snprintf(sub, sizeof(sub), "%s %s",
                  hand > g.target ? "Beats"
                  : again         ? "Not yet better than"
                                  : "Does not beat",
                  pp::handName(g.target));
  else
    spell(g.die, hand, sub, sizeof(sub));
  // Mixed pays for the hand that was locked: show that, once it is beaten.
  const bool locked = mixed && g.stage == Stage::Beat;
  if (locked && hand > g.target)
    std::snprintf(sub, sizeof(sub), "Beats %s, for its %d points", pp::handName(g.target), pp::prize(g, hand));
  handPanel(screen, pp::handName(hand), sub, !locked ? pp::points(hand) : hand > g.target ? pp::prize(g, hand) : 0);
  rerollsLeft(g, text, sizeof(text));
  line(screen, 612, 30, text, {Face::Button, Face::Tile});

  char score[24];
  char reroll[24];
  const bool counts = g.stage == Stage::Play || hand > g.target;
  std::snprintf(score, sizeof(score), "SCORE %d",
                !counts                  ? 0
                : g.stage == Stage::Beat ? pp::prize(g, hand)
                                         : pp::points(hand));
  std::snprintf(reroll, sizeof(reroll), "REROLL %d", pp::rerollCount(g));
  if (cpu)
    bar(screen, kHandsKey, kStepKey);
  else if (g.rerolls > 0)
    bar(screen, {score, ActionScore, 0, pp::canScore(g)}, {reroll, ActionReroll, 0, again});
  else
    bar(screen, kHandsKey, {counts ? score : "DONE", ActionScore});
  if (mixed && g.stage == Stage::Play && !cpu) wideKey(screen, {"PASS IT ON", ActionPass, 0, pp::canPass(g)});
}

// Whose the device is now, over what the other player just scored.
void buildReady(toybox::Screen& screen, const pp::Table& t) {
  const pp::Game& g = t.game;
  const bool cpu = pp::cpuToMove(g);
  char text[kLineBytes];
  if (g.scorer == pp::kNobody) {
    std::snprintf(text, sizeof(text), "%s starts", pp::nameOf(t, g.turn));
    line(screen, 260, 60, text, {Face::Display, Face::Ui, Face::Button});
    line(screen, 330, 34, "First to 30 wins", {Face::Ui});
    line(screen, 376, 30,
         g.mode == pp::Mode::PassRoll  ? "Roll once, then lock a hand"
         : g.mode == pp::Mode::Classic ? "Roll, then keep and reroll twice"
                                       : "Score a hand, or pass it on",
         {Face::Button});
  } else {
    if (g.cpu) {
      line(screen, 210, 60, cpu ? "Computer's turn" : "Your turn", {Face::Display});
    } else {
      line(screen, 190, 56, "Pass the device", {Face::Display});
      std::snprintf(text, sizeof(text), "to %s", pp::nameOf(t, g.turn));
      line(screen, 246, 42, text, {Face::Ui, Face::Button});
    }
    diceRow(screen, g.die, pp::kAll, pp::bestDice(g.die), 330, 60);
    line(screen, 404, 36, pp::handName(g.scored), {Face::Ui});
    std::snprintf(text, sizeof(text), "%s +%d", pp::nameOf(t, g.scorer), g.gained);
    line(screen, 446, 54, text, {Face::Display, Face::Ui, Face::Button});
    if (pp::lastTurn(g)) {
      std::snprintf(text, sizeof(text), "Last turn: %d to beat", g.score[g.first]);
      line(screen, 540, 40, text, {Face::Ui, Face::Button});
    }
  }
  bar(screen, kHandsKey, cpu ? kStepKey : Key{"ROLL", ActionRoll});
}

void buildPass(toybox::Screen& screen, const pp::Table& t) {
  const pp::Game& g = t.game;
  const bool cpu = pp::cpuToMove(g);
  const char* who = pp::nameOf(t, g.roller);
  char text[kLineBytes];
  if (g.cpu) {
    line(screen, 210, 60, cpu ? "Computer's turn" : "Your turn", {Face::Display});
  } else {
    line(screen, 190, 56, "Pass the device", {Face::Display});
    std::snprintf(text, sizeof(text), "to %s", pp::nameOf(t, g.turn));
    line(screen, 246, 42, text, {Face::Ui, Face::Button});
  }
  diceRow(screen, g.die, g.locked, g.locked, 320, 84);
  std::snprintf(text, sizeof(text), "%s locked %s", who, pp::handName(g.target));
  line(screen, 424, 40, text, {Face::Ui, Face::Button, Face::Tile});
  if (g.mode == pp::Mode::Mixed)
    std::snprintf(text, sizeof(text), cpu ? "If it wins, it scores %d." : "Beat it and you score %d.",
                  pp::prize(g, g.target));
  else
    std::snprintf(text, sizeof(text), "%s",
                  cpu ? "If it wins, it scores its own hand." : "Beat it and you score your hand.");
  line(screen, 480, 28, text, {Face::Button});
  std::snprintf(text, sizeof(text), "If not, %s scores %d.", who, 2 * pp::points(g.target));
  line(screen, 510, 28, text, {Face::Button, Face::Tile});
  const int rest = pp::rerollCount(g);
  if (rest == 1)
    std::snprintf(text, sizeof(text), "1 reroll, for the last die.");
  else
    std::snprintf(text, sizeof(text), "1 reroll, for the other %d dice.", rest);
  line(screen, 562, 26, text, {Face::Button});
  bar(screen, kHandsKey, cpu ? kStepKey : Key{"READY", ActionReady});
}

void buildResult(toybox::Screen& screen, const pp::Table& t) {
  const pp::Game& g = t.game;
  const bool beaten = g.scorer != g.roller;
  char text[kLineBytes];
  line(screen, 190, 60, beaten ? "Beaten!" : g.locked == pp::kAll ? "All six dice!" : "Not beaten", {Face::Display});
  diceRow(screen, g.die, pp::kAll, g.locked, 280, 60);
  if (g.locked == pp::kAll)
    std::snprintf(text, sizeof(text), "%s: nothing left to reroll", pp::handName(g.target));
  else
    std::snprintf(text, sizeof(text), "%s ends with %s", pp::nameOf(t, 1 - g.roller), pp::handName(g.endHand));
  line(screen, 356, 34, text, {Face::Button, Face::Tile});
  std::snprintf(text, sizeof(text), "%s +%d", pp::nameOf(t, g.scorer), g.gained);
  line(screen, 420, 60, text, {Face::Display, Face::Ui, Face::Button});
  if (beaten)
    std::snprintf(text, sizeof(text), "It was %s", pp::handName(g.target));
  else
    std::snprintf(text, sizeof(text), "%s, %d doubled", pp::handName(g.target), pp::points(g.target));
  line(screen, 482, 30, text, {Face::Button, Face::Tile});
  const int next = 1 - g.roller;
  if (g.locked == pp::kAll && !g.cpu) {
    // The other player never had the device this round.
    std::snprintf(text, sizeof(text), "Pass the device to %s", pp::nameOf(t, next));
  } else if (g.mode == pp::Mode::Mixed) {
    std::snprintf(text, sizeof(text), "Now %s has a turn", pp::nameOf(t, next));
  } else {
    std::snprintf(text, sizeof(text), "Next, %s rolls and locks", pp::nameOf(t, next));
  }
  line(screen, 560, 34, text, {Face::Button, Face::Tile});
  bar(screen, kHandsKey, {g.cpu && next == 1 ? "NEXT" : "ROLL", ActionNextRound});
}

void buildOver(toybox::Screen& screen, const pp::Table& t) {
  const pp::Game& g = t.game;
  char text[kLineBytes];
  std::snprintf(text, sizeof(text), "%s wins!", pp::nameOf(t, pp::winner(g)));
  line(screen, 210, 70, text, {Face::Large, Face::Display, Face::Ui, Face::Button});
  std::snprintf(text, sizeof(text), "%d to %d", g.score[pp::winner(g)], g.score[1 - pp::winner(g)]);
  line(screen, 286, 40, text, {Face::Ui});
  diceRow(screen, g.die, pp::kAll, g.locked ? g.locked : pp::bestDice(g.die), 380, 60);
  std::snprintf(text, sizeof(text), "The last hand: %s", pp::handName(g.scored));
  line(screen, 456, 30, text, {Face::Button, Face::Tile});
  std::snprintf(text, sizeof(text), "%s +%d", pp::nameOf(t, g.scorer), g.gained);
  line(screen, 488, 30, text, {Face::Button, Face::Tile});
  bar(screen, {"MENU", ActionBack}, {"AGAIN", ActionNew, static_cast<int>(g.mode)});
}

}  // namespace

void useFonts(tabletopui::FontBinder* binder) { gFonts = binder; }

void buildMenu(toybox::Screen& screen, const pp::Table& t) {
  header(screen, "PAIR PRESSURE");
  const int m = toybox::kMargin;
  const int room = screen.device().width - 2 * m;
  char text[kLineBytes];
  say(screen, rect(m, 92, room, 30), "6 dice, 2 players, first to 30", {Face::Button}, fui::TextAlign::Left);
  int y = 136;
  const auto row = [&](const char* title, const char* sub, const fui::ActionId action, const int value,
                       const bool black) {
    const fui::Rect r = rect(m, y, room, 86);
    hotspot(screen, r, action, value);
    screen.target().fill(r, black ? kBlack : kWhite, 10);
    screen.target().stroke(r, kBlack, 2, 10);
    say(screen, rect(m + 18, y + 6, room - 36, 40), title, {Face::Ui}, fui::TextAlign::Left, black);
    say(screen, rect(m + 18, y + 47, room - 36, 28), sub, {Face::Tile}, fui::TextAlign::Left, black);
    y += 94;
  };
  if (pp::live(t.game)) {
    std::snprintf(text, sizeof(text), "%s, round %d.  %s %d - %d %s", modeName(t.game.mode), t.game.round,
                  pp::nameOf(t, 0), t.game.score[0], t.game.score[1], pp::nameOf(t, 1));
    row("CONTINUE", text, ActionContinue, 0, true);
  }
  row("CLASSIC", "Roll, keep, reroll. Score your own hand.", ActionNew, static_cast<int>(pp::Mode::Classic), false);
  row("PASS ROLL", "One locks a hand, the other tries to beat it.", ActionNew, static_cast<int>(pp::Mode::PassRoll),
      false);
  row("MIXED", "Classic, but pass a hand on whenever you like.", ActionNew, static_cast<int>(pp::Mode::Mixed), false);
  y += 6;
  say(screen, rect(m, y, room, 24), "PLAYERS", {Face::Tile}, fui::TextAlign::Left);
  y += 28;
  const int half = (room - 10) / 2;
  // The next game's, which may not be this one's.
  key(screen, rect(m, y, half, 54), {t.name[0], ActionName, 0}, false, {Face::Button, Face::Tile});
  key(screen, rect(m + half + 10, y, half, 54), {t.cpu ? "Computer" : t.name[1], ActionName, 1}, false,
      {Face::Button, Face::Tile});
  y += 64;
  key(screen, rect(m, y, room, 50), {t.cpu ? "Playing the computer" : "Play the computer", ActionComputer}, t.cpu,
      {Face::Button});
  y += 58;
  say(screen, rect(m, y, room, 24), "Tap a name to change it. The computer is player 2.", {Face::Tile},
      fui::TextAlign::Left);
  bar(screen, {"RULES", ActionRules}, kHandsKey, false);
}

void buildConfirm(toybox::Screen& screen, const pp::Table& t, const pp::Mode mode) {
  header(screen, modeTitle(mode));
  char text[kLineBytes];
  line(screen, 220, 60, "Start a new game?", {Face::Display, Face::Ui});
  line(screen, 310, 32, "The game you have going will be lost:", {Face::Button, Face::Tile});
  std::snprintf(text, sizeof(text), "%s, round %d", modeName(t.game.mode), t.game.round);
  line(screen, 370, 36, text, {Face::Ui});
  std::snprintf(text, sizeof(text), "%s %d - %d %s", pp::nameOf(t, 0), t.game.score[0], t.game.score[1],
                pp::nameOf(t, 1));
  line(screen, 408, 36, text, {Face::Ui, Face::Button, Face::Tile});
  bar(screen, {"KEEP IT", ActionBack}, {"START", ActionConfirm, static_cast<int>(mode)});
}

void buildRules(toybox::Screen& screen, const int page) {
  header(screen, "RULES");
  const int m = toybox::kMargin;
  const int room = screen.device().width - 2 * m;
  constexpr int kLine = 25;
  int y = 92;
  const auto title = [&](const char* text) {
    say(screen, rect(m, y, room, 36), text, {Face::Ui}, fui::TextAlign::Left);
    screen.target().fill(rect(m, y + 38, room, 2), kBlack);
    y += 46;
  };
  if (page == 1) {
    title("MIXED");
    constexpr const char* kMixed[] = {
        "Play a turn as in Classic. After any roll you can score your hand, or tap PASS IT ON and lock it.",
        "The other player keeps the locked dice and gets 1 reroll on the rest.",
        "A stronger type of hand beats it, and scores the points of the hand you locked.",
        "If not, a tie included, you score double.",
        "Then the other player has a turn of their own.",
        "A hand of all 6 dice cannot be passed: there is nothing left to reroll.",
        "First to 30 wins. If the player who started gets there, the other has one last turn.",
    };
    for (const char* s : kMixed) y = paragraph(screen, m, y, room, s, Face::Button, kLine) + 10;
    bar(screen, {"OTHERS", ActionRules, 0}, {"DONE", ActionBack});
    return;
  }
  title("CLASSIC");
  y = paragraph(screen, m, y, room,
                "Roll all 6 dice. Keep any and reroll the rest, up to 2 times. Kept dice can go back into play. "
                "Score your best hand.",
                Face::Button, kLine);
  y = paragraph(screen, m, y + 6, room,
                "First to 30 wins. If the player who started gets there, the other has one last turn.", Face::Button,
                kLine);
  y += 12;
  title("PASS ROLL");
  constexpr const char* kSteps[] = {
      "1. Roll once and lock the dice of a hand. BEST picks your best one.",
      "2. The other player keeps those and gets 1 reroll on the rest.",
      "3. A stronger type of hand beats it, and scores.",
      "4. If not, a tie included, the locked hand scores double.",
      "5. Swap every round. First to 30 wins.",
  };
  for (const char* s : kSteps) y = paragraph(screen, m, y, room, s, Face::Button, kLine) + 4;
  bar(screen, {"MIXED", ActionRules, 1}, {"DONE", ActionBack});
}

void buildHands(toybox::Screen& screen) {
  header(screen, "HANDS");
  const int m = toybox::kMargin;
  const int w = screen.device().width;
  const int x = m + 14;
  const auto cells = [&](const int y, const int h, const char* name, const char* points, const char* odds,
                         const Face f) {
    say(screen, rect(x, y, 270, h), name, {f}, fui::TextAlign::Left);
    say(screen, rect(w - m - 178, y, 80, h), points, {f}, fui::TextAlign::Right);
    say(screen, rect(w - m - 94, y, 84, h), odds, {f}, fui::TextAlign::Right);
  };
  cells(92, 26, "Strongest first", "Points", "Odds", Face::Tile);
  int y = 122;
  for (int i = pp::kHands - 1; i > 0; --i, y += 46) {
    const Hand hand = static_cast<Hand>(i);
    char n[12];
    std::snprintf(n, sizeof(n), "%d", pp::points(hand));
    screen.target().fill(rect(m, y, w - 2 * m, 1), kBlack);
    cells(y, 46, pp::handName(hand), n, pp::oddsText(hand), Face::Button);
  }
  screen.target().fill(rect(m, y, w - 2 * m, 2), kBlack);
  say(screen, rect(m, y + 10, w - 2 * m, 24), "Odds: one roll of all 6 dice, before rerolls.", {Face::Tile},
      fui::TextAlign::Left);
  say(screen, rect(m, y + 34, w - 2 * m, 24), "Four of a kind plus a pair is four of a kind.", {Face::Tile},
      fui::TextAlign::Left);
  bar(screen, {"RULES", ActionRules}, {"DONE", ActionBack});
}

void buildGame(toybox::Screen& screen, const pp::Table& t) {
  const pp::Game& g = t.game;
  const bool dice = g.stage == Stage::Play || g.stage == Stage::Lock || g.stage == Stage::Beat;
  header(screen, modeTitle(g.mode), dice);
  scores(screen, t, g.stage == Stage::Over ? pp::winner(g) : g.stage == Stage::Result ? g.scorer : g.turn);
  switch (g.stage) {
    case Stage::Ready:
      buildReady(screen, t);
      break;
    case Stage::Pass:
      buildPass(screen, t);
      break;
    case Stage::Result:
      buildResult(screen, t);
      break;
    case Stage::Over:
      buildOver(screen, t);
      break;
    case Stage::None:
      break;
    default:
      buildDice(screen, t);
      break;
  }
}

}  // namespace pairpressureui
