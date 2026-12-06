#include "DeckDraw.h"

#include <Bitmap.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "Deck.h"
#include "DeckIcons.h"
#include "components/UITheme.h"
#include "components/icons/listIcons.h"
#include "fontIds.h"

namespace deck {

namespace {

constexpr const char* kRanks[] = {"A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};

// The bar as last drawn: what each place leads to and where it is.
struct Place {
  Rect rect;
  Target target;
};
Place places[4];
int placeCount = 0;

bool inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

}  // namespace

const char* rankFor(const int i) { return kRanks[((i % 13) + 13) % 13]; }

void drawIcon(const GfxRenderer& renderer, const freeink::Icon& icon, const int x, const int y, const int scale) {
  const int rowBytes = (icon.w + 7) / 8;
  for (int r = 0; r < icon.h; ++r) {
    for (int c = 0; c < icon.w; ++c) {
      // Runs of ink as one rect each: an icon is mostly strokes.
      if (((icon.bits[r * rowBytes + c / 8] >> (7 - c % 8)) & 1) != 0) continue;
      int end = c;
      while (end + 1 < icon.w && ((icon.bits[r * rowBytes + (end + 1) / 8] >> (7 - (end + 1) % 8)) & 1) == 0) ++end;
      renderer.fillRect(x + c * scale, y + r * scale, (end - c + 1) * scale, scale, true);
      c = end;
    }
  }
}

void drawCard(const GfxRenderer& renderer, const Rect& r, const char* rank, const bool selected) {
  renderer.fillRect(r.x, r.y, r.width, r.height, false);
  renderer.drawRoundedRect(r.x, r.y, r.width, r.height, selected ? 3 : 2, 10, true);
  renderer.drawRoundedRect(r.x + 5, r.y + 5, r.width - 10, r.height - 10, 1, 6, true);
  if (selected) renderer.drawRoundedRect(r.x - 5, r.y - 5, r.width + 10, r.height + 10, 2, 14, true);
  if (rank && *rank) renderer.drawText(UI_10_FONT_ID, r.x + 11, r.y + 9, rank, true, EpdFontFamily::BOLD);
}

void drawSelection(const GfxRenderer& renderer, const Rect& r, const int radius) {
  renderer.drawRoundedRect(r.x, r.y, r.width, r.height, 3, radius, true);
  renderer.drawRoundedRect(r.x - 6, r.y - 6, r.width + 12, r.height + 12, 2, radius + 5, true);
}

void drawCover(const GfxRenderer& renderer, const RecentBook& book, const Rect& slot, const int thumbHeight) {
  bool drawn = false;
  if (!book.coverBmpPath.empty()) {
    HalFile file;
    if (Storage.openFileForRead("DECK", UITheme::getCoverThumbPath(book.coverBmpPath, thumbHeight), file)) {
      Bitmap bitmap(file);
      if (bitmap.parseHeaders() == BmpReaderError::Ok) drawn = BaseTheme::drawCoverThumbFill(renderer, bitmap, slot);
    }
  }
  if (!drawn) {
    // A plain black card with the title on it, which reads as a book at this
    // size where a grey placeholder reads as nothing.
    renderer.fillRect(slot.x, slot.y, slot.width, slot.height, true);
    renderer.drawRect(slot.x + 6, slot.y + 6, slot.width - 12, slot.height - 12, false);
    // The larger face unless a word will not fit across the cover.
    const int textW = slot.width - 20;
    int font = UI_10_FONT_ID;
    std::string word;
    for (const char* c = book.title.c_str();; ++c) {
      if (*c == ' ' || *c == '\0') {
        if (!word.empty() && renderer.getTextWidth(UI_10_FONT_ID, word.c_str()) > textW) font = SMALL_FONT_ID;
        word.clear();
        if (*c == '\0') break;
      } else {
        word += *c;
      }
    }
    const int lineH = renderer.getLineHeight(font);
    // Hyphenated where a word will not fit a line, as card names are.
    auto lines = wrapName(renderer, font, book.title.c_str(), textW, std::max(1, (slot.height - 20) / lineH));
    int y = slot.y + (slot.height - static_cast<int>(lines.size()) * lineH) / 2;
    for (const auto& line : lines) {
      const int w = renderer.getTextWidth(font, line.c_str());
      renderer.drawText(font, slot.x + (slot.width - w) / 2, y, line.c_str(), false);
      y += lineH;
    }
  }
  renderer.drawRect(slot.x, slot.y, slot.width, slot.height, true);
}

void drawProgress(const GfxRenderer& renderer, const int x, const int y, const int w, const int percent) {
  constexpr int kH = 8;
  renderer.drawRoundedRect(x, y, w, kH, 1, 3, true);
  const int fill = (w - 4) * std::clamp(percent, 0, 100) / 100;
  if (fill > 0) renderer.fillRect(x + 2, y + 2, fill, kH - 4, true);
}

void drawCentered(const GfxRenderer& renderer, const int font, const Rect& box, const char* text, const bool bold) {
  const auto style = bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
  const std::string fitted = renderer.truncatedText(font, text, box.width, style);
  const int w = renderer.getTextWidth(font, fitted.c_str(), style);
  renderer.drawText(font, box.x + (box.width - w) / 2, box.y, fitted.c_str(), true, style);
}

void drawLabel(const GfxRenderer& renderer, const int x, const int y, const char* text) {
  // Letter-spaced by hand: the face has no tracking of its own.
  int cx = x;
  char one[2] = {0, 0};
  for (const char* c = text; *c; ++c) {
    one[0] = *c;
    renderer.drawText(SMALL_FONT_ID, cx, y, one, true, EpdFontFamily::BOLD);
    cx += renderer.getTextWidth(SMALL_FONT_ID, one, EpdFontFamily::BOLD) + 2;
  }
}

std::vector<std::string> wrapName(const GfxRenderer& renderer, const int font, const char* name, const int width,
                                  const int maxLines) {
  constexpr auto kStyle = EpdFontFamily::BOLD;
  const auto fits = [&](const std::string& t) { return renderer.getTextWidth(font, t.c_str(), kStyle) <= width; };
  // Words, with any word too wide cut into pieces that fit.
  std::vector<std::string> pieces;
  std::string word;
  const auto flush = [&] {
    while (!word.empty() && !fits(word)) {
      // After a joining mark first: "D&" "Diagrams".
      size_t cut = std::string::npos;
      for (size_t i = word.size() - 1; i >= 1; --i) {
        const char c = word[i - 1];
        if ((c == '&' || c == '/' || c == '-') && fits(word.substr(0, i))) {
          cut = i;
          break;
        }
      }
      if (cut != std::string::npos) {
        pieces.push_back(word.substr(0, cut));
        word.erase(0, cut);
        continue;
      }
      // Then a hyphen, as late as fits.
      size_t at = 0;
      for (size_t i = 3; i + 3 <= word.size(); ++i) {
        if (fits(word.substr(0, i) + "-")) at = i;
      }
      if (at == 0) break;  // nothing sensible: let the line run over
      pieces.push_back(word.substr(0, at) + "-");
      word.erase(0, at);
    }
    if (!word.empty()) pieces.push_back(word);
    word.clear();
  };
  for (const char* c = name;; ++c) {
    if (*c == ' ' || *c == '\0') {
      flush();
      if (*c == '\0') break;
    } else {
      word += *c;
    }
  }
  // Pieces back into lines; a piece that ended in a joining mark or hyphen
  // runs straight on, the others take a space.
  std::vector<std::string> lines;
  std::string line;
  bool joined = false;
  for (const auto& piece : pieces) {
    const std::string next = line.empty() ? piece : line + (joined ? "" : " ") + piece;
    if (line.empty() || fits(next)) {
      line = next;
    } else {
      lines.push_back(line);
      line = piece;
    }
    const char last = piece.back();
    joined = last == '&' || last == '/' || last == '-';
  }
  if (!line.empty()) lines.push_back(line);
  if (static_cast<int>(lines.size()) > maxLines) {
    lines.resize(maxLines);
    lines.back() = renderer.truncatedText(font, (lines.back() + "...").c_str(), width, kStyle);
  }
  return lines;
}

void titleCase(const char* in, char* out, const int size) {
  bool start = true;
  int n = 0;
  for (const char* c = in; *c && n + 1 < size; ++c, ++n) {
    char ch = *c;
    if (ch >= 'A' && ch <= 'Z' && !start) ch = static_cast<char>(ch - 'A' + 'a');
    out[n] = ch;
    start = !((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '\'');
  }
  out[n] = '\0';
}

// --- The bottom bar ----------------------------------------------------------

int barHeight() { return bar() == Bar::Suits ? 72 : 78; }

int barTop(const GfxRenderer& renderer) {
  const int hints = gpio.hasTouch() ? 0 : UITheme::getInstance().getMetrics().buttonHintsHeight;
  return renderer.getScreenHeight() - hints - barHeight();
}

int barCount(const Target current) {
  if (bar() == Bar::Buttons) return 3;
  return current == Target::None ? 4 : 3;
}

Target barTarget(const int i, const Target current) {
  if (bar() == Bar::Buttons) {
    constexpr Target kButtons[] = {Target::Library, Target::GamesApps, Target::Settings};
    return i >= 0 && i < 3 ? kButtons[i] : Target::None;
  }
  constexpr Target kSuits[] = {Target::Read, Target::Play, Target::Tools, Target::Settings};
  int k = 0;
  for (const Target t : kSuits) {
    if (t == current) continue;
    if (k++ == i) return t;
  }
  return Target::None;
}

void drawBar(const GfxRenderer& renderer, const Target current, const int selected) {
  placeCount = 0;
  const int w = renderer.getScreenWidth();
  const int top = barTop(renderer);
  const int h = barHeight();

  if (bar() == Bar::Buttons) {
    const int side = UITheme::getInstance().getMetrics().contentSidePadding;
    renderer.fillRect(side, top, w - 2 * side, 2, true);
    const int cellW = w / 3;
    const freeink::Icon* icons[3] = {&icon_book_32, &icon_deck_games_apps, &icon_settings_32};
    const char* labels[3] = {tr(STR_LIBRARY), tr(STR_DECK_GAMES_APPS), tr(STR_SETTINGS_TITLE)};
    const int labelH = renderer.getLineHeight(UI_10_FONT_ID);
    for (int i = 0; i < 3; ++i) {
      const Rect cell{i * cellW, top + 2, i == 2 ? w - 2 * cellW : cellW, h - 2};
      const freeink::Icon& icon = *icons[i];
      const int iconY = cell.y + 8;
      drawIcon(renderer, icon, cell.x + (cell.width - icon.w) / 2, iconY);
      drawCentered(renderer, UI_10_FONT_ID, Rect{cell.x + 2, iconY + icon.h + 4, cell.width - 4, labelH}, labels[i],
                   i == selected);
      if (i == selected) drawSelection(renderer, Rect{cell.x + 10, cell.y + 4, cell.width - 20, cell.height - 8}, 8);
      places[placeCount++] = {cell, barTarget(i, current)};
    }
    return;
  }

  // Suit tabs: the four across the screen's foot, this screen's in black.
  struct Suit {
    const char* label;
    Target target;
  };
  const Suit suits[4] = {{tr(STR_DECK_READ), Target::Read},
                         {tr(STR_DECK_PLAY), Target::Play},
                         {tr(STR_DECK_TOOLS), Target::Tools},
                         {tr(STR_SETTINGS_TITLE), Target::Settings}};
  renderer.fillRect(0, top, w, 2, true);
  const int cellW = w / 4;
  int place = 0;
  for (int i = 0; i < 4; ++i) {
    const Rect cell{i * cellW, top + 2, i == 3 ? w - 3 * cellW : cellW, h - 2};
    const bool here = suits[i].target == current;
    if (here) renderer.fillRect(cell.x, cell.y, cell.width, cell.height, true);
    // The suit, drawn: the panel's UI faces carry no suit glyphs.
    const int cx = cell.x + cell.width / 2;
    const int sy = cell.y + 10;
    switch (i) {
      case 0: {  // spade: a heart upside down, on a stem
        const int xs[3] = {cx - 11, cx + 11, cx};
        const int ys[3] = {sy + 12, sy + 12, sy};
        renderer.fillPolygon(xs, ys, 3, !here);
        renderer.fillRoundedRect(cx - 11, sy + 8, 11, 10, 5, here ? Color::White : Color::Black);
        renderer.fillRoundedRect(cx, sy + 8, 11, 10, 5, here ? Color::White : Color::Black);
        const int sxs[3] = {cx - 5, cx + 5, cx};
        const int sys[3] = {sy + 23, sy + 23, sy + 14};
        renderer.fillPolygon(sxs, sys, 3, !here);
        break;
      }
      case 1: {  // heart
        const int xs[3] = {cx - 11, cx + 11, cx};
        const int ys[3] = {sy + 9, sy + 9, sy + 22};
        renderer.fillPolygon(xs, ys, 3, !here);
        renderer.fillRoundedRect(cx - 11, sy + 2, 11, 10, 5, here ? Color::White : Color::Black);
        renderer.fillRoundedRect(cx, sy + 2, 11, 10, 5, here ? Color::White : Color::Black);
        break;
      }
      case 2: {  // diamond
        const int xs[4] = {cx, cx + 9, cx, cx - 9};
        const int ys[4] = {sy, sy + 11, sy + 22, sy + 11};
        renderer.fillPolygon(xs, ys, 4, !here);
        break;
      }
      default: {  // club
        renderer.fillRoundedRect(cx - 5, sy, 10, 10, 5, here ? Color::White : Color::Black);
        renderer.fillRoundedRect(cx - 11, sy + 7, 10, 10, 5, here ? Color::White : Color::Black);
        renderer.fillRoundedRect(cx + 1, sy + 7, 10, 10, 5, here ? Color::White : Color::Black);
        renderer.fillRect(cx - 2, sy + 12, 4, 11, !here);
        break;
      }
    }
    const int labelY = sy + 28;
    const auto style = here ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
    const std::string label = renderer.truncatedText(UI_10_FONT_ID, suits[i].label, cell.width - 8, style);
    const int lw = renderer.getTextWidth(UI_10_FONT_ID, label.c_str(), style);
    renderer.drawText(UI_10_FONT_ID, cx - lw / 2, labelY, label.c_str(), !here, style);
    if (here) continue;
    if (place == selected) drawSelection(renderer, Rect{cell.x + 8, cell.y + 6, cell.width - 16, cell.height - 12}, 8);
    places[placeCount++] = {cell, suits[i].target};
    ++place;
  }
}

Target barAt(const int x, const int y) {
  for (int i = 0; i < placeCount; ++i)
    if (inside(places[i].rect, x, y)) return places[i].target;
  return Target::None;
}

}  // namespace deck
