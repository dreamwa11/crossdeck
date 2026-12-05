#include "DeckShelfActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>

#include "Deck.h"
#include "DeckDraw.h"
#include "MappedInputManager.h"
#include "activities/ActivityManager.h"
#include "apps_local/Shelf.h"
#include "apps_local/ui/ToyboxFonts.h"
#include "components/UITheme.h"
#include "components/icons/listIcons.h"
#include "fontIds.h"

namespace {

// The device's own screens, as cards beside the games and apps.
struct Tool {
  StrId name;
  const freeink::Icon* icon;
  void (*open)();
};
const Tool kTools[] = {
    {StrId::STR_BROWSE_FILES, &icon_folder_32, [] { activityManager.goToFileBrowser(); }},
    {StrId::STR_FILE_TRANSFER, &icon_upload_32, [] { activityManager.goToFileTransfer(); }},
};
constexpr int kToolCount = static_cast<int>(sizeof(kTools) / sizeof(kTools[0]));

bool inside(const int x, const int y, const int hx, const int hy, const int hw, const int hh) {
  return x >= hx && x < hx + hw && y >= hy && y < hy + hh;
}

deck::Target suitFor(const int tab) { return tab == deckshelf::kTools ? deck::Target::Tools : deck::Target::Play; }

}  // namespace

namespace deckshelf {

std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput, const int tab, const int row) {
  return makeUniqueNoThrow<DeckShelfActivity>(renderer, mappedInput, tab, row);
}

void open(GfxRenderer& renderer, MappedInputManager& mappedInput, const int tab) {
  auto activity = create(renderer, mappedInput, tab);
  if (!activity) {
    LOG_ERR("DECK", "OOM opening Games & Apps");
    return;
  }
  activityManager.replaceActivity(std::move(activity));
}

}  // namespace deckshelf

DeckShelfActivity::DeckShelfActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const int tab,
                                     const int row)
    : Activity("DeckShelf", renderer, mappedInput), tab(std::clamp(tab, 0, 2)) {
  const int n = count(this->tab);
  const int r = std::clamp(row, 0, std::max(0, n - 1));
  page = r / kPerPage;
  selected = r % kPerPage;
}

void DeckShelfActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  requestUpdate();
}

int DeckShelfActivity::count(const int t) const {
  if (t == deckshelf::kTools) return kToolCount;
  return shelf::shownCount(t);
}

int DeckShelfActivity::pageCount() const { return std::max(1, (count(tab) + kPerPage - 1) / kPerPage); }

void DeckShelfActivity::showTab(const int t) {
  if (t == tab) return;
  tab = t;
  page = 0;
  selected = 0;
  requestUpdate();
}

void DeckShelfActivity::showPage(const int p) {
  const int pages = pageCount();
  page = (p + pages) % pages;
  selected = 0;
  requestUpdate();
}

void DeckShelfActivity::openCard(const int index) {
  if (index < 0 || index >= count(tab)) return;
  if (tab == deckshelf::kTools) {
    kTools[index].open();
    return;
  }
  const int item = shelf::shownItem(tab, index);
  if (item >= 0) shelf::openItem(tab, item, renderer, mappedInput);
}

void DeckShelfActivity::loop() {
  using Button = MappedInputManager::Button;
  const int onPage = std::min(kPerPage, count(tab) - page * kPerPage);

  if (mappedInput.wasReleased(Button::Back)) {
    activityManager.goHome();
    return;
  }

  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (inside(x, y, title.x, title.y, title.w, title.h)) {
      activityManager.goHome();
      return;
    }
    for (int t = 0; t < 3; ++t) {
      if (inside(x, y, tabs[t].x, tabs[t].y, tabs[t].w, tabs[t].h)) {
        showTab(t);
        return;
      }
    }
    for (int i = 0; i < cardCount; ++i) {
      if (inside(x, y, cards[i].x, cards[i].y, cards[i].w, cards[i].h)) {
        selected = i;
        openCard(page * kPerPage + i);
        return;
      }
    }
    if (inside(x, y, dots.x, dots.y, dots.w, dots.h)) {
      showPage(page + 1);
      return;
    }
    switch (deck::barAt(x, y)) {
      case deck::Target::Read:
        activityManager.goHome();
        return;
      case deck::Target::Play:
        showTab(deckshelf::kGames);
        return;
      case deck::Target::Tools:
        showTab(deckshelf::kTools);
        return;
      case deck::Target::Settings:
        activityManager.goToSettings();
        return;
      default:
        return;
    }
  }

  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Left) {
    showTab((tab + 1) % 3);
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Right) {
    showTab((tab + 2) % 3);
    return;
  }
  // The side keys page, as they do in every list on the device; past the last
  // page they go on to the next tab.
  if (mappedInput.wasReleased(Button::Down) || swipe == MappedInputManager::SwipeDir::Up) {
    if (page + 1 < pageCount()) {
      showPage(page + 1);
    } else {
      tab = (tab + 1) % 3;
      page = 0;
      selected = 0;
      requestUpdate();
    }
    return;
  }
  if (mappedInput.wasReleased(Button::Up) || swipe == MappedInputManager::SwipeDir::Down) {
    if (page > 0) {
      showPage(page - 1);
    } else {
      tab = (tab + 2) % 3;
      page = pageCount() - 1;
      selected = 0;
      requestUpdate();
    }
    return;
  }
  if (onPage > 0 && mappedInput.wasReleased(Button::Right)) {
    selected = (selected + 1) % onPage;
    requestUpdate();
    return;
  }
  if (onPage > 0 && mappedInput.wasReleased(Button::Left)) {
    selected = (selected + onPage - 1) % onPage;
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(Button::Confirm)) openCard(page * kPerPage + selected);
}

void DeckShelfActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int side = metrics.contentSidePadding;
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.homeTopPadding - metrics.topPadding}, nullptr,
                 nullptr, false);

  // The title, with the way back in front of it.
  const int titleY = metrics.homeTopPadding + 6;
  const int titleH = renderer.getLineHeight(toybox::kDisplayFontId);
  const char* name = tr(STR_DECK_GAMES_APPS);
  {
    const int cy = titleY + titleH / 2;
    renderer.drawLine(side + 10, cy - 9, side + 1, cy, 3, true);
    renderer.drawLine(side + 1, cy, side + 10, cy + 9, 3, true);
  }
  renderer.drawText(toybox::kDisplayFontId, side + 22, titleY, name);
  title = {0, titleY - 6, side + 22 + renderer.getTextWidth(toybox::kDisplayFontId, name) + 12, titleH + 12};

  // Tabs: a pill each, the open one in black.
  const char* names[3] = {tr(STR_DECK_GAMES), tr(STR_DECK_APPS), tr(STR_DECK_TOOLS)};
  int x = side;
  const int pillY = titleY + titleH + 12;
  const int pillH = renderer.getLineHeight(UI_10_FONT_ID) + 14;
  for (int t = 0; t < 3; ++t) {
    char label[32];
    std::snprintf(label, sizeof(label), "%s  %d", names[t], count(t));
    const bool on = t == tab;
    const auto style = on ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
    const int w = renderer.getTextWidth(UI_10_FONT_ID, label, style) + 32;
    if (on) {
      renderer.fillRoundedRect(x, pillY, w, pillH, pillH / 2, Color::Black);
    } else {
      renderer.drawRoundedRect(x, pillY, w, pillH, 2, pillH / 2, true);
    }
    renderer.drawText(UI_10_FONT_ID, x + 16, pillY + 7, label, !on, style);
    tabs[t] = {x, pillY - 6, w, pillH + 12};
    x += w + 10;
  }

  // The cards.
  const int gridY = pillY + pillH + 22;
  constexpr int kGap = 12;
  constexpr int kRowGap = 14;
  // As tall as the rows fit between the tabs and the page marks.
  const int cardFloor =
      deck::bar() == deck::Bar::Suits ? deck::barTop(renderer) : deck::barTop(renderer) + deck::barHeight();
  const int kCardH = std::min(188, (cardFloor - gridY - 40 - (kRows - 1) * kRowGap) / kRows);
  const int cardW = (width - 2 * side - (kColumns - 1) * kGap) / kColumns;
  const int first = page * kPerPage;
  const int n = std::min(kPerPage, count(tab) - first);
  cardCount = 0;
  // One cut for the page's names: the largest every word on it fits a line of.
  const int textW = cardW - 14;
  int pageFont = UI_12_FONT_ID;
  for (int i = 0; i < n; ++i) {
    char name[32];
    if (tab == deckshelf::kTools) {
      std::snprintf(name, sizeof(name), "%s", I18N.get(kTools[first + i].name));
    } else {
      deck::titleCase(shelf::folders()[tab].items[shelf::shownItem(tab, first + i)].title, name, sizeof(name));
    }
    char word[32];
    int wn = 0;
    for (const char* c = name;; ++c) {
      if (*c == ' ' || *c == '\0') {
        word[wn] = '\0';
        if (wn) {
          if (pageFont == UI_12_FONT_ID && renderer.getTextWidth(UI_12_FONT_ID, word, EpdFontFamily::BOLD) > textW)
            pageFont = UI_10_FONT_ID;
          if (pageFont == UI_10_FONT_ID && renderer.getTextWidth(UI_10_FONT_ID, word, EpdFontFamily::BOLD) > textW)
            pageFont = SMALL_FONT_ID;
        }
        wn = 0;
        if (*c == '\0') break;
      } else if (wn + 1 < static_cast<int>(sizeof(word))) {
        word[wn++] = *c;
      }
    }
  }
  for (int i = 0; i < n; ++i) {
    const int index = first + i;
    const Rect card{side + (i % kColumns) * (cardW + kGap), gridY + (i / kColumns) * (kCardH + kRowGap), cardW, kCardH};
    deck::drawCard(renderer, card, deck::rankFor(index), i == selected);
    const freeink::Icon* icon = nullptr;
    char label[32];
    if (tab == deckshelf::kTools) {
      icon = kTools[index].icon;
      std::snprintf(label, sizeof(label), "%s", I18N.get(kTools[index].name));
    } else {
      const shelf::Item& item = shelf::folders()[tab].items[shelf::shownItem(tab, index)];
      icon = item.icon;
      deck::titleCase(item.title, label, sizeof(label));
    }
    // The larger cut unless one of the words will not fit a line of it.
    const int font = pageFont;
    const int lineH = renderer.getLineHeight(font);
    const auto lines = deck::wrapName(renderer, font, label, textW, 2);
    int ly = card.y + card.height - 12 - static_cast<int>(lines.size()) * lineH;
    // The icon in the middle of the space between the corner index and the name.
    if (icon) {
      const int spaceTop = card.y + 32;
      const int iconY = spaceTop + std::max(0, (ly - 4 - spaceTop - 2 * icon->h) / 2);
      deck::drawIcon(renderer, *icon, card.x + (card.width - 2 * icon->w) / 2, iconY, 2);
    }
    for (const auto& line : lines) {
      deck::drawCentered(renderer, font, Rect{card.x + 7, ly, textW, lineH}, line.c_str(), true);
      ly += lineH;
    }
    cards[cardCount++] = {card.x, card.y, card.width, card.height};
  }

  // Page marks.
  const int pages = pageCount();
  const int dotsY = gridY + kRows * kCardH + (kRows - 1) * kRowGap + 18;
  dots = {0, 0, 0, 0};
  if (pages > 1) {
    constexpr int kDot = 10;
    constexpr int kDotGap = 12;
    const int total = pages * kDot + (pages - 1) * kDotGap;
    int dx = (width - total) / 2;
    for (int p = 0; p < pages; ++p) {
      if (p == page) {
        renderer.fillRoundedRect(dx, dotsY, kDot, kDot, kDot / 2, Color::Black);
      } else {
        renderer.drawRoundedRect(dx, dotsY, kDot, kDot, 1, kDot / 2, true);
      }
      dx += kDot + kDotGap;
    }
    dots = {(width - total) / 2 - 20, dotsY - 14, total + 40, kDot + 28};
  }

  // Suit tabs live on this screen too; the three buttons are Home's.
  if (deck::bar() == deck::Bar::Suits) deck::drawBar(renderer, suitFor(tab), -1);

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
