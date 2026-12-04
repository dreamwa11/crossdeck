#pragma once

// CrossDeck's own Home themes, after CrossInk's: Minimal, Dashboard and
// Carousel. Built natively on CrossPlay's Home screen (the same header, menu
// and shortcut row) and on Reading Stats' records (HomeStats.h), rather than
// ported, so a CrossPlay update does not have to be merged into them.
//
//   Minimal    one large cover with the book's reading time and progress
//              under it, and a plain text menu in a single outlined panel.
//   Dashboard  the cover beside the book's numbers (progress, time, sessions,
//              when it was started) and a line of your streak and week.
//   Carousel   the last three books side by side, the current one raised in
//              the middle; tap either side to open that one.
//
// Picked in Settings > Display > UI Theme, after CrossPlay's themes.

#include "components/themes/lyra/LyraTheme.h"

namespace homethemes {

// The book under a tap on Carousel's covers, or -1. HomeActivity asks before
// its own column grid, which assumes covers in book order left to right.
int coverAt(int x, int y);
// True while Carousel is the theme: its covers answer only through coverAt().
bool ownsCovers();

}  // namespace homethemes

namespace MinimalHomeMetrics {
constexpr ThemeMetrics values = [] {
  ThemeMetrics v = LyraMetrics::values;
  v.homeTopPadding = 48;
  v.homeCoverHeight = 300;
  v.homeCoverTileHeight = 356;
  v.homeRecentBooksCount = 1;
  v.homeMenuTopOffset = 6;
  v.menuRowHeight = 44;
  v.menuSpacing = 0;
  return v;
}();
}  // namespace MinimalHomeMetrics

namespace DashboardHomeMetrics {
constexpr ThemeMetrics values = [] {
  ThemeMetrics v = LyraMetrics::values;
  v.homeCoverHeight = 252;
  v.homeCoverTileHeight = 300;
  v.homeRecentBooksCount = 1;
  v.homeMenuTopOffset = 8;
  v.menuRowHeight = 52;
  v.menuSpacing = 4;
  return v;
}();
}  // namespace DashboardHomeMetrics

namespace CarouselHomeMetrics {
constexpr ThemeMetrics values = [] {
  ThemeMetrics v = LyraMetrics::values;
  v.homeCoverHeight = 200;
  v.homeCoverTileHeight = 296;
  v.homeRecentBooksCount = 3;
  v.homeMenuTopOffset = 8;
  v.menuRowHeight = 52;
  v.menuSpacing = 4;
  return v;
}();
}  // namespace CarouselHomeMetrics

class MinimalHomeTheme final : public LyraTheme {
 public:
  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           std::function<bool()> storeCoverBuffer) const override;
  void drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                      const std::function<std::string(int index)>& buttonLabel,
                      const std::function<UIIcon(int index)>& rowIcon, int rowSpacing = -1,
                      int rowHeight = -1) const override;
  int homeCoverThumbHeight(const GfxRenderer&) const override { return MinimalHomeMetrics::values.homeCoverHeight; }
};

class DashboardHomeTheme final : public LyraTheme {
 public:
  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           std::function<bool()> storeCoverBuffer) const override;
  int homeCoverThumbHeight(const GfxRenderer&) const override { return DashboardHomeMetrics::values.homeCoverHeight; }
};

class CarouselHomeTheme final : public LyraTheme {
 public:
  void drawRecentBookCover(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           int selectorIndex, bool& coverRendered, bool& coverBufferStored, bool& bufferRestored,
                           std::function<bool()> storeCoverBuffer) const override;
  int homeCoverThumbHeight(const GfxRenderer&) const override { return CarouselHomeMetrics::values.homeCoverHeight; }
};
