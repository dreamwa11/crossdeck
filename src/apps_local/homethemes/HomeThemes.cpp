#include "HomeThemes.h"

#include <GfxRenderer.h>
#include <Arduino.h>
#include <HalStorage.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "HomeStats.h"
#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "CrossPointSettings.h"
#include "fontIds.h"

namespace homethemes {

namespace {

// Carousel's covers as last drawn: the tap targets coverAt() answers from.
struct Target {
  Rect rect;
  int book;
};
Target targets[3];
int targetCount = 0;

bool inside(const Rect& r, const int x, const int y) {
  return x >= r.x && x < r.x + r.width && y >= r.y && y < r.y + r.height;
}

}  // namespace

bool ownsCovers() {
  return static_cast<CrossPointSettings::UI_THEME>(SETTINGS.uiTheme) == CrossPointSettings::CAROUSEL;
}

int coverAt(const int x, const int y) {
  if (!ownsCovers()) return -1;
  for (int i = 0; i < targetCount; ++i)
    if (inside(targets[i].rect, x, y)) return targets[i].book;
  return -1;
}

}  // namespace homethemes

namespace {

// A cover as wide as a book is for its height.
int coverWidthFor(const int height) { return height * 3 / 5; }

// The book's cover thumb in `slot`, or a drawn stand-in; a frame either way.
void drawCover(const GfxRenderer& renderer, const RecentBook& book, const Rect& slot, const int thumbHeight) {
  bool drawn = false;
  if (!book.coverBmpPath.empty()) {
    HalFile file;
    if (Storage.openFileForRead("HOME", UITheme::getCoverThumbPath(book.coverBmpPath, thumbHeight), file)) {
      Bitmap bitmap(file);
      if (bitmap.parseHeaders() == BmpReaderError::Ok) drawn = BaseTheme::drawCoverThumbFill(renderer, bitmap, slot);
      file.close();
    }
  }
  if (!drawn) BaseTheme::drawCoverPlaceholder(renderer, slot);
  renderer.drawRect(slot.x, slot.y, slot.width, slot.height, true);
}

// The selection: a frame standing a few pixels off the cover, so it shows on a
// dark cover as well as a light one.
void drawSelectedFrame(const GfxRenderer& renderer, const Rect& slot) {
  for (int i = 4; i <= 6; ++i) {
    renderer.drawRoundedRect(slot.x - i, slot.y - i, slot.width + 2 * i, slot.height + 2 * i, 1, 4, true);
  }
}

void drawBookBar(const GfxRenderer& renderer, const int x, const int y, const int width, const int percent) {
  constexpr int kHeight = 6;
  renderer.fillRectDither(x, y, width, kHeight, Color::LightGray);
  const int fill = width * std::clamp(percent, 0, 100) / 100;
  if (fill > 0) renderer.fillRect(x, y, fill, kHeight, true);
}

void drawCentered(const GfxRenderer& renderer, const int font, const Rect& box, const char* text,
                  const EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  const std::string fitted = renderer.truncatedText(font, text, box.width, style);
  const int w = renderer.getTextWidth(font, fitted.c_str(), style);
  renderer.drawText(font, box.x + (box.width - w) / 2, box.y, fitted.c_str(), true, style);
}

// Your streak and week on one line; nothing until there is something to say.
void overallLine(char* out, const size_t size) {
  out[0] = '\0';
  const homestats::Overall& all = homestats::overall();
  if (!all.clock || (all.streak == 0 && all.weekSeconds == 0)) return;
  char week[16];
  homestats::formatDuration(all.weekSeconds, week, sizeof(week));
  if (all.streak > 0) {
    std::snprintf(out, size, "%d-day streak  \xC2\xB7  %s this week", all.streak, week);
  } else {
    std::snprintf(out, size, "%s read this week", week);
  }
}

// A line or two worth keeping a book for, when there is no book yet. Every one
// is old enough to be anyone's.
struct Quote {
  const char* text;
  const char* author;
};
constexpr Quote kQuotes[] = {
    {"A room without books is like a body without a soul.", "Cicero"},
    {"Reading is to the mind what exercise is to the body.", "Richard Steele"},
    {"Reading maketh a full man.", "Francis Bacon"},
    {"Books are the quietest and most constant of friends.", "Charles W. Eliot"},
};

}  // namespace

// --- Minimal -----------------------------------------------------------------

void MinimalHomeTheme::drawRecentBookCover(GfxRenderer& renderer, const Rect rect,
                                           const std::vector<RecentBook>& recentBooks, const int selectorIndex,
                                           bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                                           std::function<bool()> storeCoverBuffer) const {
  (void)bufferRestored;
  constexpr int kBlock = 40;  // the line under the cover: time, bar, percent
  const int coverH = std::min(MinimalHomeMetrics::values.homeCoverHeight, rect.height - kBlock - 6);
  const int coverW = coverWidthFor(coverH);
  const Rect slot{rect.x + (rect.width - coverW) / 2, rect.y + 6, coverW, coverH};

  if (recentBooks.empty()) {
    // A frame the size of a cover, wider so a quote reads, holding one.
    const int fw = std::min(rect.width - 2 * MinimalHomeMetrics::values.contentSidePadding, 300);
    const Rect frame{rect.x + (rect.width - fw) / 2, slot.y, fw, slot.height};
    renderer.drawRoundedRect(frame.x, frame.y, frame.width, frame.height, 1, 8, true);
    const Quote& q = kQuotes[(millis() / 1000) % (sizeof(kQuotes) / sizeof(kQuotes[0]))];
    const int pad = 22;
    const int lineH = renderer.getLineHeight(UI_12_FONT_ID);
    auto lines = renderer.wrappedText(UI_12_FONT_ID, q.text, frame.width - 2 * pad, 6);
    int y = frame.y + frame.height / 3;
    for (const auto& line : lines) {
      renderer.drawText(UI_12_FONT_ID, frame.x + pad, y, line.c_str());
      y += lineH;
    }
    const std::string author =
        renderer.truncatedText(UI_10_FONT_ID, q.author, frame.width - 2 * pad, EpdFontFamily::ITALIC);
    const int aw = renderer.getTextWidth(UI_10_FONT_ID, author.c_str(), EpdFontFamily::ITALIC);
    renderer.drawText(UI_10_FONT_ID, frame.x + frame.width - pad - aw, y + lineH / 2, author.c_str(), true,
                      EpdFontFamily::ITALIC);
    coverRendered = false;
    coverBufferStored = false;
    return;
  }

  if (!coverRendered) {
    drawCover(renderer, recentBooks[0], slot, MinimalHomeMetrics::values.homeCoverHeight);
    coverBufferStored = storeCoverBuffer();
    coverRendered = coverBufferStored;
  }
  if (selectorIndex == 0) drawSelectedFrame(renderer, slot);

  // Time on the left, the bar under, the percent on the right.
  const homestats::Book& stats = homestats::book(recentBooks[0].path);
  const int textY = slot.y + slot.height + 8;
  if (stats.any) {
    char time[16];
    homestats::formatDuration(stats.seconds, time, sizeof(time));
    renderer.drawText(SMALL_FONT_ID, slot.x, textY, time);
  }
  if (stats.progressPercent >= 0) {
    char pct[8];
    std::snprintf(pct, sizeof(pct), "%d%%", stats.progressPercent);
    const int pw = renderer.getTextWidth(SMALL_FONT_ID, pct);
    renderer.drawText(SMALL_FONT_ID, slot.x + slot.width - pw, textY, pct);
    drawBookBar(renderer, slot.x, textY + renderer.getLineHeight(SMALL_FONT_ID) + 4, slot.width,
                    stats.progressPercent);
  }
}

void MinimalHomeTheme::drawButtonMenu(GfxRenderer& renderer, const Rect rect, const int buttonCount,
                                      const int selectedIndex,
                                      const std::function<std::string(int index)>& buttonLabel,
                                      const std::function<UIIcon(int index)>& rowIcon, const int rowSpacing,
                                      const int rowHeight) const {
  (void)rowIcon;
  if (buttonCount <= 0) return;
  const auto& metrics = MinimalHomeMetrics::values;
  const int rowH = rowHeight > 0 ? rowHeight : metrics.menuRowHeight;
  const int gap = rowSpacing >= 0 ? rowSpacing : metrics.menuSpacing;
  // One outlined panel, narrower than the screen; rows exactly where the
  // touch grid has them.
  const int panelW = std::min(rect.width - 2 * metrics.contentSidePadding, 320);
  const int panelX = rect.x + (rect.width - panelW) / 2;
  const int panelH = buttonCount * rowH + (buttonCount - 1) * gap;
  renderer.drawRoundedRect(panelX, rect.y, panelW, panelH, 1, 10, true);
  const int lineH = renderer.getLineHeight(UI_12_FONT_ID);
  for (int i = 0; i < buttonCount; ++i) {
    const int rowY = rect.y + i * (rowH + gap);
    const std::string label = buttonLabel ? buttonLabel(i) : std::string();
    const bool selected = i == selectedIndex;
    if (selected) {
      // A small pointer at the left, as CrossInk's Minimal has.
      const int cy = rowY + rowH / 2;
      const int xs[3] = {panelX + 16, panelX + 16, panelX + 26};
      const int ys[3] = {cy - 6, cy + 6, cy};
      renderer.fillPolygon(xs, ys, 3, true);
    }
    drawCentered(renderer, UI_12_FONT_ID, Rect{panelX + 32, rowY + (rowH - lineH) / 2, panelW - 64, lineH},
                 label.c_str(), selected ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  }
}

// --- Dashboard ---------------------------------------------------------------

void DashboardHomeTheme::drawRecentBookCover(GfxRenderer& renderer, const Rect rect,
                                             const std::vector<RecentBook>& recentBooks, const int selectorIndex,
                                             bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                                             std::function<bool()> storeCoverBuffer) const {
  (void)bufferRestored;
  const auto& metrics = DashboardHomeMetrics::values;
  const int pad = metrics.contentSidePadding;
  const int footerH = renderer.getLineHeight(SMALL_FONT_ID) + 10;
  char footer[64];
  overallLine(footer, sizeof(footer));

  if (recentBooks.empty()) {
    drawEmptyRecents(renderer, Rect{rect.x, rect.y, rect.width, rect.height - (footer[0] ? footerH : 0)});
  } else {
    const int coverH = std::min(metrics.homeCoverHeight, rect.height - footerH - 8);
    const Rect slot{rect.x + pad + 3, rect.y + 6, coverWidthFor(coverH), coverH};
    if (!coverRendered) {
      drawCover(renderer, recentBooks[0], slot, metrics.homeCoverHeight);
      coverBufferStored = storeCoverBuffer();
      coverRendered = coverBufferStored;
    }
    if (selectorIndex == 0) drawSelectedFrame(renderer, slot);

    // The right-hand column: title, author, then the book's numbers.
    const int x = slot.x + slot.width + 18;
    const int w = rect.x + rect.width - pad - x;
    int y = slot.y;
    const RecentBook& book = recentBooks[0];
    const int titleH = renderer.getLineHeight(UI_12_FONT_ID);
    for (const auto& line : renderer.wrappedText(UI_12_FONT_ID, book.title.c_str(), w, 2, EpdFontFamily::BOLD)) {
      renderer.drawText(UI_12_FONT_ID, x, y, line.c_str(), true, EpdFontFamily::BOLD);
      y += titleH;
    }
    if (!book.author.empty()) {
      const std::string author = renderer.truncatedText(UI_10_FONT_ID, book.author.c_str(), w);
      renderer.drawText(UI_10_FONT_ID, x, y, author.c_str());
      y += renderer.getLineHeight(UI_10_FONT_ID);
    }
    y += 10;

    const homestats::Book& stats = homestats::book(book.path);
    const int labelH = renderer.getLineHeight(SMALL_FONT_ID);
    const int valueH = renderer.getLineHeight(UI_12_FONT_ID);
    const auto stat = [&](const char* label, const char* value) {
      if (y + labelH + valueH > slot.y + slot.height) return;
      renderer.drawText(SMALL_FONT_ID, x, y, label);
      renderer.drawText(UI_12_FONT_ID, x, y + labelH, value, true, EpdFontFamily::BOLD);
      y += labelH + valueH + 6;
    };
    char value[24];
    if (stats.progressPercent >= 0) {
      std::snprintf(value, sizeof(value), "%d%%", stats.progressPercent);
      stat("PROGRESS", value);
      drawBookBar(renderer, x, y - 6, std::min(w, 140), stats.progressPercent);
      y += 6;
    }
    if (stats.any) {
      homestats::formatDuration(stats.seconds, value, sizeof(value));
      stat("READING TIME", value);
      std::snprintf(value, sizeof(value), "%d", stats.sessions);
      stat("SESSIONS", value);
      homestats::formatDay(stats.firstDay, value, sizeof(value));
      stat("STARTED", value);
    } else {
      renderer.drawText(SMALL_FONT_ID, x, y, "Numbers appear after a few minutes of reading.");
    }
  }

  if (footer[0]) {
    const int fy = rect.y + rect.height - footerH + 4;
    renderer.drawLine(rect.x + pad, fy - 4, rect.x + rect.width - pad, fy - 4, true);
    drawCentered(renderer, SMALL_FONT_ID, Rect{rect.x + pad, fy, rect.width - 2 * pad, footerH}, footer);
  }
}

// --- Carousel ----------------------------------------------------------------

void CarouselHomeTheme::drawRecentBookCover(GfxRenderer& renderer, const Rect rect,
                                            const std::vector<RecentBook>& recentBooks, const int selectorIndex,
                                            bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                                            std::function<bool()> storeCoverBuffer) const {
  (void)bufferRestored;
  homethemes::targetCount = 0;
  if (recentBooks.empty()) {
    drawEmptyRecents(renderer, rect);
    return;
  }
  const auto& metrics = CarouselHomeMetrics::values;
  const int textH = renderer.getLineHeight(SMALL_FONT_ID);
  const int coverH = std::min(metrics.homeCoverHeight, rect.height - 2 * textH - 30);
  const int coverW = coverWidthFor(coverH);
  const int drop = 22;  // how much lower the side covers sit
  const int cx = rect.x + rect.width / 2;
  const int gap = std::max(12, (rect.width - 2 * metrics.contentSidePadding - 3 * coverW) / 2);
  // The current book in the middle, the next two either side of it.
  const int count = std::min(static_cast<int>(recentBooks.size()), 3);
  Rect slots[3];
  slots[0] = Rect{cx - coverW / 2, rect.y + 6, coverW, coverH};
  slots[1] = Rect{slots[0].x - gap - coverW, rect.y + 6 + drop, coverW, coverH - drop};
  slots[2] = Rect{slots[0].x + coverW + gap, rect.y + 6 + drop, coverW, coverH - drop};

  if (!coverRendered) {
    for (int i = 0; i < count; ++i) drawCover(renderer, recentBooks[i], slots[i], metrics.homeCoverHeight);
    coverBufferStored = storeCoverBuffer();
    coverRendered = coverBufferStored;
  }
  for (int i = 0; i < count; ++i) homethemes::targets[homethemes::targetCount++] = {slots[i], i};
  if (selectorIndex >= 0 && selectorIndex < count) drawSelectedFrame(renderer, slots[selectorIndex]);

  // Under the middle: the selected book's title and where it stands.
  const int shown = selectorIndex >= 0 && selectorIndex < count ? selectorIndex : 0;
  const RecentBook& book = recentBooks[shown];
  const int y = rect.y + 6 + coverH + 10;
  const int w = rect.width - 2 * metrics.contentSidePadding;
  drawCentered(renderer, SMALL_FONT_ID, Rect{rect.x + metrics.contentSidePadding, y, w, textH}, book.title.c_str(),
               EpdFontFamily::BOLD);
  const homestats::Book& stats = homestats::book(book.path);
  char line[48] = "";
  char time[16];
  if (stats.any) homestats::formatDuration(stats.seconds, time, sizeof(time));
  if (stats.progressPercent >= 0 && stats.any) {
    std::snprintf(line, sizeof(line), "%d%%  \xC2\xB7  %s", stats.progressPercent, time);
  } else if (!book.author.empty()) {
    std::snprintf(line, sizeof(line), "%s", book.author.c_str());
  }
  if (line[0]) drawCentered(renderer, SMALL_FONT_ID, Rect{rect.x + metrics.contentSidePadding, y + textH, w, textH}, line);
}
