#include "DeckHome.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "Deck.h"
#include "DeckDraw.h"
#include "MappedInputManager.h"
#include "RecentBooksStore.h"
#include "apps_local/Shelf.h"
#include "apps_local/ShelfShortcuts.h"
#include "apps_local/homethemes/HomeStats.h"
#include "components/UITheme.h"
#include "components/icons/listIcons.h"
#include "fontIds.h"

namespace deckhome {

namespace {

constexpr int kMaxBooks = 4;
constexpr int kMaxShortcuts = 4;

// Everything a tap can land on, as last drawn.
struct Hit {
  Rect rect;
  int index;
};
Hit bookHits[kMaxBooks];
int bookHitCount = 0;
Hit shortcutHits[kMaxShortcuts];
int shortcutHitCount = 0;

bool inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

int bookCount(const std::vector<RecentBook>& books) { return std::min(static_cast<int>(books.size()), kMaxBooks); }

struct Shortcuts {
  int folders[kMaxShortcuts];
  int items[kMaxShortcuts];
  int count = 0;
};

Shortcuts shortcuts() {
  Shortcuts s;
  s.count = shelfshortcuts::pickItems(s.folders, s.items);
  return s;
}

int totalPlaces(const int books, const int shortcutCount) {
  return books + shortcutCount + deck::barCount(deck::Target::None);
}

void clampSelector(int& selector, const int total) {
  if (total <= 0) {
    selector = 0;
    return;
  }
  if (selector < 0 || selector >= total) selector = 0;
}

// A book's progress as a percent, or -1.
int progressOf(const RecentBook& book) { return homestats::book(book.path).progressPercent; }

// A cover on a white card a few pixels larger than it, so covers that overlap
// stay apart.
Rect coverCard(const GfxRenderer& renderer, const RecentBook& book, const int x, const int y, const int coverW,
               const int coverH, const int pad) {
  const Rect card{x, y, coverW + 2 * pad, coverH + 2 * pad};
  renderer.fillRect(card.x, card.y, card.width, card.height, false);
  renderer.drawRoundedRect(card.x, card.y, card.width, card.height, 2, 8, true);
  deck::drawCover(renderer, book, Rect{x + pad, y + pad, coverW, coverH}, kThumbHeight);
  return card;
}

void drawEmpty(const GfxRenderer& renderer, const Rect& area) {
  const int w = 220;
  const int h = std::min(area.height - 20, 260);
  const Rect card{area.x + (area.width - w) / 2, area.y + 10, w, h};
  deck::drawCard(renderer, card, nullptr, false);
  const int lineH = renderer.getLineHeight(UI_12_FONT_ID);
  deck::drawCentered(renderer, UI_12_FONT_ID, Rect{card.x + 12, card.y + h / 2 - lineH, w - 24, lineH},
                     tr(STR_DECK_NO_BOOKS), true);
  deck::drawCentered(renderer, UI_10_FONT_ID, Rect{card.x + 12, card.y + h / 2 + 4, w - 24, lineH},
                     tr(STR_DECK_NO_BOOKS_HINT));
}

// The title, the author under it, and under that the progress bar with the
// percent beside it, all centred. Returns the height used.
int drawBookLine(const GfxRenderer& renderer, const RecentBook& book, const int y, const int width) {
  const int titleH = renderer.getLineHeight(UI_12_FONT_ID);
  const int smallH = renderer.getLineHeight(UI_10_FONT_ID);
  deck::drawCentered(renderer, UI_12_FONT_ID, Rect{24, y, width - 48, titleH}, book.title.c_str(), true);
  int lineY = y + titleH + 4;
  if (!book.author.empty()) {
    deck::drawCentered(renderer, UI_10_FONT_ID, Rect{24, lineY, width - 48, smallH}, book.author.c_str());
    lineY += smallH + 6;
  }
  // The bar is there even before Reading Stats has a session for the book;
  // the percent only once it knows.
  const int pct = progressOf(book);
  char percent[13] = "";
  if (pct >= 0) std::snprintf(percent, sizeof(percent), "%d%%", pct);
  constexpr int kBarW = 160;
  constexpr int kGap = 12;
  const int pctW = pct >= 0 ? renderer.getTextWidth(UI_10_FONT_ID, percent) : 0;
  int x = (width - kBarW - (pctW ? kGap + pctW : 0)) / 2;
  deck::drawProgress(renderer, x, lineY + (smallH - 8) / 2, kBarW, std::max(pct, 0));
  if (pctW) renderer.drawText(UI_10_FONT_ID, x + kBarW + kGap, lineY, percent);
  return lineY + smallH + 6 - y;
}

// A cover card turned by `degrees` about a point below its middle, the way a
// card in a hand turns about the wrist. Drawn upright at the foot of the
// screen first (everything there is drawn later), read back, and set down
// turned; returns the box it covers, for taps.
Rect turnedCoverCard(const GfxRenderer& renderer, const RecentBook& book, const int x, const int y, const int coverW,
                     const int coverH, const int pad, const float degrees) {
  const int cw = coverW + 2 * pad;
  const int ch = coverH + 2 * pad;
  if (degrees == 0.0f) return coverCard(renderer, book, x, y, coverW, coverH, pad);
  const int scratchY = renderer.getScreenHeight() - ch - 2;
  const int rowBytes = (cw + 7) / 8;
  auto bits = makeUniqueNoThrow<uint8_t[]>(static_cast<size_t>(rowBytes) * ch);
  if (!bits) {
    LOG_ERR("DECK", "OOM: turned cover");
    return coverCard(renderer, book, x, y, coverW, coverH, pad);
  }
  renderer.fillRect(0, scratchY, cw, ch, false);
  coverCard(renderer, book, 0, scratchY, coverW, coverH, pad);
  for (int r = 0; r < ch; ++r) {
    uint8_t* row = bits.get() + r * rowBytes;
    for (int c = 0; c < cw; ++c)
      if (renderer.readPixel(c, scratchY + r)) row[c / 8] |= static_cast<uint8_t>(0x80 >> (c % 8));
  }
  renderer.fillRect(0, scratchY, cw, ch, false);

  const float rad = degrees * 3.14159265f / 180.0f;
  const float cs = std::cos(rad);
  const float sn = std::sin(rad);
  const float px = x + cw / 2.0f;  // the turning point
  const float py = y + ch * 1.2f;
  // The turned card's bounding box.
  float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
  const float cornersX[4] = {0.0f, static_cast<float>(cw), static_cast<float>(cw), 0.0f};
  const float cornersY[4] = {0.0f, 0.0f, static_cast<float>(ch), static_cast<float>(ch)};
  for (int i = 0; i < 4; ++i) {
    const float vx = x + cornersX[i] - px;
    const float vy = y + cornersY[i] - py;
    const float tx = px + vx * cs - vy * sn;
    const float ty = py + vx * sn + vy * cs;
    minX = std::min(minX, tx);
    maxX = std::max(maxX, tx);
    minY = std::min(minY, ty);
    maxY = std::max(maxY, ty);
  }
  constexpr int kRadius = 8;
  for (int dy = static_cast<int>(minY); dy <= static_cast<int>(maxY); ++dy) {
    for (int dx = static_cast<int>(minX); dx <= static_cast<int>(maxX); ++dx) {
      const float vx = dx + 0.5f - px;
      const float vy = dy + 0.5f - py;
      const int u = static_cast<int>(std::floor(px + vx * cs + vy * sn - x));
      const int v = static_cast<int>(std::floor(py - vx * sn + vy * cs - y));
      if (u < 0 || v < 0 || u >= cw || v >= ch) continue;
      // Outside the card's rounded corners stays whatever was there.
      const int cu = u < kRadius ? kRadius - u : (u >= cw - kRadius ? u - (cw - 1 - kRadius) : 0);
      const int cv = v < kRadius ? kRadius - v : (v >= ch - kRadius ? v - (ch - 1 - kRadius) : 0);
      if (cu * cu + cv * cv > kRadius * kRadius) continue;
      const bool ink = (bits[v * rowBytes + u / 8] >> (7 - u % 8)) & 1;
      renderer.drawPixel(dx, dy, ink);
    }
  }
  return Rect{static_cast<int>(minX), static_cast<int>(minY), static_cast<int>(maxX - minX) + 1,
              static_cast<int>(maxY - minY) + 1};
}

// Open books fanned like a hand of cards: the selected one raised in front,
// the rest turned out behind it, two to the left and one to the right.
int drawHand(const GfxRenderer& renderer, const std::vector<RecentBook>& books, const int selector, const int top) {
  const int width = renderer.getScreenWidth();
  const int n = bookCount(books);
  const int front = selector < n ? selector : 0;
  constexpr int kFrontW = 150;
  constexpr int kFrontH = 226;
  constexpr int kSideW = 124;
  constexpr int kSideH = 186;
  int others[kMaxBooks - 1];
  int otherCount = 0;
  for (int i = 0; i < n; ++i)
    if (i != front) others[otherCount++] = i;
  const int cx = width / 2;
  // Where each card behind goes, nearest first: left, right, far left.
  struct Spot {
    int x;
    int y;
    float degrees;
  };
  const Spot spots[3] = {{cx - 120, top + 30, -7.0f}, {cx + 36, top + 30, 7.0f}, {cx - 176, top + 34, -14.0f}};
  // Drawn far ones first, so the nearer ones lie on top.
  constexpr int kOrder[3] = {2, 0, 1};
  bookHitCount = 0;
  Hit behind[kMaxBooks - 1];
  int behindCount = 0;
  for (const int k : kOrder) {
    if (k >= otherCount) continue;
    const Rect box =
        turnedCoverCard(renderer, books[others[k]], spots[k].x, spots[k].y, kSideW, kSideH, 5, spots[k].degrees);
    behind[behindCount++] = {box, others[k]};
  }
  const Rect frontCard = coverCard(renderer, books[front], cx - kFrontW / 2 - 7, top, kFrontW, kFrontH, 7);
  // Taps try the top card first: the front one, then the nearer ones.
  bookHits[bookHitCount++] = {frontCard, front};
  for (int i = behindCount - 1; i >= 0; --i) bookHits[bookHitCount++] = behind[i];
  if (selector < n) deck::drawSelection(renderer, frontCard, 12);

  int y = frontCard.y + frontCard.height + 16;
  y += drawBookLine(renderer, books[front], y, width);
  if (n > 1) {
    char count[40];
    std::snprintf(count, sizeof(count), tr(STR_DECK_OPEN_BOOKS), front + 1, n);
    char line[56];
    std::snprintf(line, sizeof(line), "<  %s  >", count);
    deck::drawCentered(renderer, SMALL_FONT_ID, Rect{24, y, width - 48, renderer.getLineHeight(SMALL_FONT_ID)}, line);
    y += renderer.getLineHeight(SMALL_FONT_ID);
  }
  return y;
}

// The current book large beside its details, the other open books in a row
// of small cards under it.
int drawLeadAndRow(const GfxRenderer& renderer, const std::vector<RecentBook>& books, const int selector,
                   const int top) {
  const int width = renderer.getScreenWidth();
  const int side = UITheme::getInstance().getMetrics().contentSidePadding;
  const int n = bookCount(books);
  bookHitCount = 0;

  constexpr int kLeadW = 120;
  constexpr int kLeadH = 180;
  const Rect lead = coverCard(renderer, books[0], side + 6, top, kLeadW, kLeadH, 7);
  bookHits[bookHitCount++] = {lead, 0};
  if (selector == 0) deck::drawSelection(renderer, lead, 12);

  // Details, bottom-aligned with the cover.
  const int x = lead.x + lead.width + 18;
  const int w = width - side - x;
  const int titleH = renderer.getLineHeight(UI_12_FONT_ID);
  const int smallH = renderer.getLineHeight(UI_10_FONT_ID);
  const auto titleLines = renderer.wrappedText(UI_12_FONT_ID, books[0].title.c_str(), w, 3, EpdFontFamily::BOLD);
  const int pct = progressOf(books[0]);
  const int blockH = 18 + static_cast<int>(titleLines.size()) * titleH + (books[0].author.empty() ? 0 : smallH) +
                     (pct >= 0 ? 8 + 2 * smallH : 0);
  int y = lead.y + lead.height - blockH;
  deck::drawLabel(renderer, x, y, tr(STR_DECK_CONTINUE));
  y += 18;
  for (const auto& line : titleLines) {
    renderer.drawText(UI_12_FONT_ID, x, y, line.c_str(), true, EpdFontFamily::BOLD);
    y += titleH;
  }
  if (!books[0].author.empty()) {
    const std::string author = renderer.truncatedText(UI_10_FONT_ID, books[0].author.c_str(), w);
    renderer.drawText(UI_10_FONT_ID, x, y, author.c_str());
    y += smallH;
  }
  if (pct >= 0) {
    // The bar on its own line under the author, its percent beside it as in
    // the Hand layout; the time read under that.
    y += 8;
    char percent[13];
    std::snprintf(percent, sizeof(percent), "%d%%", pct);
    const int pctW = renderer.getTextWidth(UI_10_FONT_ID, percent);
    deck::drawProgress(renderer, x, y + (smallH - 8) / 2, std::max(40, w - pctW - 12), pct);
    renderer.drawText(UI_10_FONT_ID, x + std::max(40, w - pctW - 12) + 12, y, percent);
    y += smallH;
    const homestats::Book stats = homestats::book(books[0].path);
    char time[16] = "";
    if (stats.any) homestats::formatDuration(stats.seconds, time, sizeof(time));
    if (time[0]) renderer.drawText(UI_10_FONT_ID, x, y, time);
  }

  y = lead.y + lead.height + 18;
  if (n < 2) return y;
  deck::drawLabel(renderer, side, y, tr(STR_DECK_ALSO_OPEN));
  y += 20;
  const int colW = (width - 2 * side) / 3;
  constexpr int kSmallW = 100;
  constexpr int kSmallH = 140;
  int bottom = y;
  for (int i = 1; i < n; ++i) {
    const int cx = side + (i - 1) * colW + colW / 2;
    const Rect card = coverCard(renderer, books[i], cx - kSmallW / 2 - 5, y, kSmallW, kSmallH, 5);
    bookHits[bookHitCount++] = {card, i};
    if (selector == i) deck::drawSelection(renderer, card, 10);
    const int p = progressOf(books[i]);
    if (p >= 0) {
      deck::drawProgress(renderer, card.x, card.y + card.height + 8, card.width, p);
      char percent[13];
      std::snprintf(percent, sizeof(percent), "%d%%", p);
      renderer.drawText(SMALL_FONT_ID, card.x, card.y + card.height + 20, percent);
    }
    bottom = card.y + card.height + 20 + renderer.getLineHeight(SMALL_FONT_ID);
  }
  return bottom;
}

// Your four shortcuts dealt as a hand of cards: a corner index and the icon.
void drawShortcuts(const GfxRenderer& renderer, const Shortcuts& s, const int selector, const int firstPlace,
                   const int y, const int h) {
  shortcutHitCount = 0;
  if (s.count == 0) return;
  const int width = renderer.getScreenWidth();
  const int side = UITheme::getInstance().getMetrics().contentSidePadding;
  deck::drawLabel(renderer, side, y, tr(STR_DECK_YOUR_HAND));
  const int cardsY = y + 22;
  constexpr int kGap = 12;
  const int cardW = (width - 2 * side - (kMaxShortcuts - 1) * kGap) / kMaxShortcuts;
  for (int k = 0; k < s.count; ++k) {
    const Rect card{side + k * (cardW + kGap), cardsY, cardW, h};
    const bool selected = selector == firstPlace + k;
    deck::drawCard(renderer, card, deck::rankFor(k), selected);
    if (s.folders[k] == shelfshortcuts::kBook) {
      // A book shows its cover (from the recent list, which knows where the
      // cover lives), or a black card with its name.
      const std::string path = shelfshortcuts::shortcutPath(s.folders[k], s.items[k]);
      RecentBook book;
      for (const auto& r : RECENT_BOOKS.getBooks()) {
        if (r.path == path) {
          book = r;
          break;
        }
      }
      if (book.path.empty()) {
        book.path = path;
        book.title = shelfshortcuts::shortcutName(s.folders[k], s.items[k]);
      }
      deck::drawCover(renderer, book, Rect{card.x + 12, card.y + 34, card.width - 24, card.height - 44}, kThumbHeight);
      shortcutHits[shortcutHitCount++] = {card, k};
      continue;
    }
    if (s.folders[k] == shelfshortcuts::kDir) {
      // A folder: its mark, and its name under it.
      const int labelH = renderer.getLineHeight(SMALL_FONT_ID);
      const int iconY = card.y + 22 + (card.height - 22 - 64 - labelH - 6) / 2;
      deck::drawIcon(renderer, icon_folder_32, card.x + (card.width - 64) / 2, iconY, 2);
      const auto lines = deck::wrapName(
          renderer, SMALL_FONT_ID, shelfshortcuts::shortcutName(s.folders[k], s.items[k]).c_str(), card.width - 10, 1);
      if (!lines.empty())
        deck::drawCentered(renderer, SMALL_FONT_ID, Rect{card.x + 5, iconY + 64 + 6, card.width - 10, labelH},
                           lines[0].c_str());
      shortcutHits[shortcutHitCount++] = {card, k};
      continue;
    }
    const freeink::Icon* icon = shelf::shortcutIcon(s.folders[k], s.items[k]);
    if (icon) {
      const int scale = cardW - 16 >= 2 * icon->w ? 2 : 1;
      deck::drawIcon(renderer, *icon, card.x + (card.width - scale * icon->w) / 2,
                     card.y + 14 + (card.height - 14 - scale * icon->h) / 2, scale);
    }
    shortcutHits[shortcutHitCount++] = {card, k};
  }
}

}  // namespace

void render(const GfxRenderer& renderer, const std::vector<RecentBook>& books, int& selector) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int n = bookCount(books);
  const Shortcuts s = shortcuts();
  clampSelector(selector, totalPlaces(n, s.count));

  const int top = metrics.homeTopPadding + 12;
  int y;
  if (n == 0) {
    bookHitCount = 0;
    drawEmpty(renderer, Rect{0, top, renderer.getScreenWidth(), 300});
    y = top + 300;
  } else if (deck::layout() == deck::Layout::Row) {
    y = drawLeadAndRow(renderer, books, selector, top);
  } else {
    y = drawHand(renderer, books, selector, top);
  }

  // The hand sits in the middle of what is left above the bar.
  const int barTop = deck::barTop(renderer);
  const int handH = std::clamp(barTop - y - 70, 96, 150);
  const int handY = y + std::max(16, (barTop - y - handH - 22) / 2);
  drawShortcuts(renderer, s, selector, n, handY, handH);

  const int barSelected = selector - n - s.count;
  deck::drawBar(renderer, deck::Target::None, barSelected);
}

Action input(MappedInputManager& mappedInput, const std::vector<RecentBook>& books, int& selector) {
  using Button = MappedInputManager::Button;
  const int n = bookCount(books);
  const Shortcuts s = shortcuts();
  const int total = totalPlaces(n, s.count);
  clampSelector(selector, total);

  const auto activate = [&](const int place) -> Action {
    Action action;
    if (place < n) {
      action.kind = Action::Book;
      action.a = place;
      return action;
    }
    if (place < n + s.count) {
      action.kind = Action::Shortcut;
      action.a = s.folders[place - n];
      action.b = s.items[place - n];
      return action;
    }
    switch (deck::barTarget(place - n - s.count, deck::Target::None)) {
      case deck::Target::Library:
      case deck::Target::Read:
        action.kind = Action::Library;
        break;
      case deck::Target::GamesApps:
      case deck::Target::Play:
        action.kind = Action::GamesApps;
        break;
      case deck::Target::Tools:
        action.kind = Action::Tools;
        break;
      case deck::Target::Settings:
        action.kind = Action::Settings;
        break;
      default:
        break;
    }
    return action;
  };
  const auto move = [&](const int step) -> Action {
    if (total <= 0) return {};
    selector = (selector + step + total) % total;
    return Action{Action::Redraw};
  };

  int tapX = 0;
  int tapY = 0;
  if (mappedInput.wasScreenTapped(tapX, tapY)) {
    for (int i = 0; i < bookHitCount; ++i) {
      if (!inside(bookHits[i].rect, tapX, tapY)) continue;
      const int book = bookHits[i].index;
      // In the hand, a card behind comes to the front first; the front one opens.
      if (deck::layout() == deck::Layout::Hand && book != selector && i != 0) {
        selector = book;
        return Action{Action::Redraw};
      }
      selector = book;
      return activate(book);
    }
    for (int i = 0; i < shortcutHitCount; ++i) {
      if (inside(shortcutHits[i].rect, tapX, tapY)) return activate(n + shortcutHits[i].index);
    }
    const deck::Target target = deck::barAt(tapX, tapY);
    for (int i = 0; i < deck::barCount(deck::Target::None); ++i) {
      if (target != deck::Target::None && deck::barTarget(i, deck::Target::None) == target)
        return activate(n + s.count + i);
    }
    return {};
  }

  const auto swipe = mappedInput.wasSwipe();
  if ((swipe == MappedInputManager::SwipeDir::Left || swipe == MappedInputManager::SwipeDir::Right) && n > 1) {
    const int current = selector < n ? selector : 0;
    selector = (current + (swipe == MappedInputManager::SwipeDir::Left ? 1 : n - 1)) % n;
    return Action{Action::Redraw};
  }
  if (swipe == MappedInputManager::SwipeDir::Up) return move(1);
  if (swipe == MappedInputManager::SwipeDir::Down) return move(-1);

  if (mappedInput.wasReleased(Button::Down) || mappedInput.wasReleased(Button::Right)) return move(1);
  if (mappedInput.wasReleased(Button::Up) || mappedInput.wasReleased(Button::Left)) return move(-1);
  if (mappedInput.wasReleased(Button::Confirm)) return activate(selector);
  if (mappedInput.wasReleased(Button::Back) && n > 0) {
    Action action;
    action.kind = Action::Book;
    action.a = 0;
    return action;
  }
  return {};
}

}  // namespace deckhome
