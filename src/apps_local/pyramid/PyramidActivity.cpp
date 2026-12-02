#include "PyramidActivity.h"

#include <Memory.h>

#include <cstdio>
#include <cstring>

namespace {

namespace fui = freeink::ui;
using pk::Face;
using pk::rect;

enum : int { ActionCard = pk::ActionGame, ActionTurn, ActionHint };

// The pyramid's cards, and how far each card and each row steps on: rows
// overlap by half, so every covered card still shows its corner.
constexpr int kCardW = 62;
constexpr int kCardH = 88;
constexpr int kStepX = 66;
constexpr int kStepY = 44;
constexpr int kTop = 56;
constexpr int kBottom = kTop + (pyramid::kRows - 1) * kStepY + kCardH;

fui::Rect cardRect(const int place) {
  const int r = pyramid::rowOf(place);
  const int c = place - pyramid::placeOf(r, 0);
  const int rowW = (r + 1) * kStepX - (kStepX - kCardW);
  return rect((pk::kW - rowW) / 2 + c * kStepX, kTop + r * kStepY, kCardW, kCardH);
}

void artPyramid(toybox::Screen& screen, const fui::Rect& box) {
  // Four rows of small cards, a king on top.
  constexpr int w = kCardW;
  constexpr int h = kCardH;
  constexpr int sx = kStepX;
  constexpr int sy = kStepY;
  const int top = box.y + (box.height - (3 * sy + h)) / 2;
  const uint8_t ids[10] = {12, 13 + 4, 26 + 7, 39 + 0, 9, 13 + 11, 26 + 1, 39 + 5, 2, 13 + 10};
  int k = 0;
  for (int r = 0; r < 4; ++r) {
    const int rowW = (r + 1) * sx - (sx - w);
    for (int c = 0; c <= r; ++c) {
      pk::cardFace(screen, rect(box.x + (box.width - rowW) / 2 + c * sx, top + r * sy, w, h), ids[k++],
                   pk::Ink::Normal, r == 3);
    }
  }
}

const pk::RulesPage kRules[] = {
    {"Objective",
     "Clear the pyramid. Twenty-eight cards stand in seven rows, each row overlapping the one above. The other "
     "twenty-four are the stock.\n\nA standard deck, no jokers."},
    {"Pairs",
     "Tap two open cards that add up to 13 and they leave together. A card is open when no card lies on it.\n\nAce "
     "is 1, Jack 11, Queen 12. A King is 13 on its own: tap it and it goes."},
    {"The stock",
     "Tap the stock to turn its next card onto the waste. The waste's top card is open too, and pairs with the "
     "pyramid or with nothing but itself.\n\nWhen the stock runs out, turn the waste back over and go through again."},
    {"Difficulty",
     "Easy goes through the stock as often as a time through removes something. Normal goes through three times, "
     "Hard once.\n\nYou win when the pyramid is clear, and lose when nothing pairs and the stock is done."},
    {"Credits",
     "Pyramid is a traditional patience, public domain.\n\nSuits: game-icons.net (Lorc, Skoll, Delapouite), CC BY "
     "3.0."},
};

}  // namespace

std::unique_ptr<Activity> PyramidActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<PyramidActivity>(renderer, mappedInput);
}

const char* PyramidActivity::savePath() const { return "/.crosspoint/pyramid.sav"; }

// The setting counts from Normal, so a fresh save starts there: Normal, Hard, Easy.
pyramid::Level PyramidActivity::level() const {
  static constexpr pyramid::Level kOrder[3] = {pyramid::Level::Normal, pyramid::Level::Hard, pyramid::Level::Easy};
  const int v = settings[0];
  return kOrder[v >= 0 && v < 3 ? v : 0];
}

void PyramidActivity::startGame(const uint32_t seed) { pyramid::newGame(game, seed, level()); }

PatienceActivity::Over PyramidActivity::over() const { return static_cast<Over>(game.over); }

int PyramidActivity::serializeGame(char* out, const int size) const { return pyramid::serialize(game, out, size); }

bool PyramidActivity::parseGame(const char* in) { return pyramid::parse(in, game); }

bool PyramidActivity::clearSelection() {
  const bool had = nSel || note[0];
  nSel = 0;
  note[0] = '\0';
  return had;
}

void PyramidActivity::settingLabel(int, char* out, const int size) const {
  std::snprintf(out, size, "DIFFICULTY: %s", pyramid::levelName(level()));
}

void PyramidActivity::onSetting(int) {
  // For the next game; the one in play keeps its passes.
  settings[0] = (settings[0] + 1) % 3;
}

pk::MenuSpec PyramidActivity::menu() const {
  pk::MenuSpec m{};
  m.kicker = "A CLASSIC PATIENCE";
  m.title = "PYRAMID";
  m.art = artPyramid;
  return m;
}

const pk::RulesPage* PyramidActivity::rules(int& n) const {
  n = static_cast<int>(sizeof(kRules) / sizeof(kRules[0]));
  return kRules;
}

pk::EndSpec PyramidActivity::ending() const {
  static char line[48];
  std::snprintf(line, sizeof(line), "%d OF 28 CLEARED  %s", game.removed, pyramid::levelName(game.level));
  pk::EndSpec e{};
  e.kicker = "PYRAMID";
  const bool won = game.over == pyramid::Over::Win;
  e.title = won ? "The pyramid is clear!" : "The pyramid stands";
  e.line = line;
  e.body = won ? "Every card is paired away." : "Nothing left pairs to 13, and the stock is done.";
  e.art = artPyramid;
  return e;
}

// Tap an open card: a king goes at once; a second card that makes 13 with the
// first takes both; anything else becomes the one picked.
void PyramidActivity::tap(const int place) {
  const int id = pyramid::openCard(game, place);
  note[0] = '\0';
  if (id < 0) {
    std::snprintf(note, sizeof(note), "That card is covered. Clear the two cards on it first.");
    requestUpdate();
    return;
  }
  const uint8_t one[1] = {static_cast<uint8_t>(place)};
  if (pyramid::canRemove(game, one, 1)) {
    pyramid::remove(game, one, 1);
    nSel = 0;
    afterMove();
    return;
  }
  if (nSel == 1 && sel[0] == place) {
    nSel = 0;
    requestUpdate();
    return;
  }
  if (nSel == 1) {
    const uint8_t pair[2] = {sel[0], static_cast<uint8_t>(place)};
    if (pyramid::remove(game, pair, 2)) {
      nSel = 0;
      afterMove();
      return;
    }
    const int a = pk::rankOf(static_cast<uint8_t>(pyramid::openCard(game, sel[0])));
    const int b = pk::rankOf(static_cast<uint8_t>(id));
    std::snprintf(note, sizeof(note), "%s + %s = %d, not 13.", pk::rankShort(a), pk::rankShort(b), a + b);
  }
  sel[0] = static_cast<uint8_t>(place);
  nSel = 1;
  requestUpdate();
}

void PyramidActivity::onAction(const int action, const int value) {
  switch (action) {
    case ActionCard:
      tap(value);
      return;
    case ActionTurn:
      if (pyramid::turn(game)) {
        nSel = 0;
        note[0] = '\0';
        afterMove();
      }
      return;
    case ActionHint: {
      uint8_t p[2];
      const int n = pyramid::findRemoval(game, p);
      note[0] = '\0';
      if (n == 1) {
        // A king is a move on its own: show it rather than take it.
        nSel = 1;
        sel[0] = p[0];
        std::snprintf(note, sizeof(note), "A King leaves on its own. Tap it.");
      } else if (n == 2) {
        nSel = 1;
        sel[0] = p[0];
        const int a = pk::rankOf(static_cast<uint8_t>(pyramid::openCard(game, p[0])));
        std::snprintf(note, sizeof(note), "The %s pairs with a %s.", pk::rankShort(a), pk::rankShort(13 - a));
      } else {
        nSel = 0;
        std::snprintf(note, sizeof(note), "Nothing pairs. Turn a card from the stock.");
      }
      requestUpdate();
      return;
    }
    default:
      return;
  }
}

void PyramidActivity::buildBoard(toybox::Screen& screen) {
  pk::topBar(screen, "Pyramid", nullptr);
  const auto picked = [this](const int place) { return nSel && sel[0] == place; };

  // The pyramid, top row first so each row lies over the one above.
  for (int p = 0; p < pyramid::kPyramid; ++p) {
    if (game.card[p] == pyramid::kGone) continue;
    const fui::Rect r = cardRect(p);
    const bool open = pyramid::isOpen(game, p);
    const pk::Ink ink = picked(p) ? pk::Ink::Picked : pk::Ink::Normal;
    // Only open cards take taps: the screen holds two dozen targets at most.
    if (open) pk::hotspot(screen, r, ActionCard, p);
    // The big suit only on a card nothing lies on; on a covered one it shows in the gaps.
    pk::cardFace(screen, r, game.card[p], ink, open);
  }

  // Under the pyramid: the stock, the waste, and what to do.
  constexpr int kPileW = 80;
  constexpr int kPileH = 112;
  const int py = kBottom + 24;
  const fui::Rect stock = rect(pk::kM, py, kPileW, kPileH);
  const fui::Rect waste = rect(pk::kM + kPileW + 14, py, kPileW, kPileH);
  char n[32];
  if (game.nStock) {
    pk::hotspot(screen, stock, ActionTurn);
    pk::cardBack(screen, stock);
    std::snprintf(n, sizeof(n), "%d", game.nStock);
    pk::pill(screen, stock.x + kPileW / 2, stock.y + kPileH - 14, n, true);
  } else {
    if (pyramid::canTurn(game)) pk::hotspot(screen, stock, ActionTurn);
    pk::cardSlot(screen, stock);
    pk::say(screen, stock, pyramid::canTurn(game) ? "AGAIN" : "DONE", Face::Button);
  }
  if (game.nWaste) {
    pk::hotspot(screen, waste, ActionCard, pyramid::kWaste);
    pk::cardFace(screen, waste, game.waste[game.nWaste - 1],
                 picked(pyramid::kWaste) ? pk::Ink::Picked : pk::Ink::Normal);
  } else {
    pk::cardSlot(screen, waste);
  }
  // How many times through are left, under the stock.
  const int left = pyramid::passesLeft(game);
  if (left >= 0) {
    std::snprintf(n, sizeof(n), left == 1 ? "1 MORE TIME THROUGH" : left == 0 ? "LAST TIME THROUGH" : "%d MORE TIMES THROUGH", left);
    pk::sayGrey(screen, rect(stock.x, py + kPileH + 10, pk::widthOf(screen, n, Face::Button) + 4, 24), n, Face::Button,
                fui::TextAlign::Left);
  }

  char msg[120];
  if (note[0]) {
    std::snprintf(msg, sizeof(msg), "%s", note);
  } else if (nSel) {
    const int a = pk::rankOf(static_cast<uint8_t>(pyramid::openCard(game, sel[0])));
    std::snprintf(msg, sizeof(msg), "%s picked. Find a %s to make 13.", pk::rankShort(a), pk::rankShort(13 - a));
  } else {
    uint8_t p[2];
    std::snprintf(msg, sizeof(msg), "%s", pyramid::findRemoval(game, p)
                                            ? "Tap two open cards that add up to 13. A King goes alone."
                                            : "Nothing pairs. Turn a card from the stock.");
  }
  const int mx = waste.right() + 14;
  pk::message(screen, rect(mx, py, pk::kW - pk::kM - mx, kPileH), msg);

  constexpr int kHintW = 130;
  const int turnW = pk::kW - 2 * pk::kM - 10 - kHintW;
  pk::button(screen, rect(pk::kM, pk::kButtonsY, kHintW, pk::kButtonH), "HINT", ActionHint, false);
  const fui::Rect turnR = rect(pk::kW - pk::kM - turnW, pk::kButtonsY, turnW, pk::kButtonH);
  if (pyramid::canTurn(game)) {
    pk::button(screen, turnR, game.nStock ? "TURN A CARD" : "TURN THE WASTE OVER", ActionTurn);
  } else {
    pk::buttonOff(screen, turnR, "STOCK DONE");
  }
}
