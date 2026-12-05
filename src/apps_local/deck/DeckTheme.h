#pragma once

// The CrossDeck UI theme: Lyra's styling for every screen it does not draw
// itself, and the numbers its own Home needs from the shared Home activity
// (how many recent books to load, the height of their cover thumbs).

#include "components/themes/lyra/LyraTheme.h"

namespace DeckMetrics {
constexpr ThemeMetrics values = [] {
  ThemeMetrics v = LyraMetrics::values;
  v.homeRecentBooksCount = 4;
  v.homeCoverHeight = 226;
  return v;
}();
}  // namespace DeckMetrics

class DeckTheme final : public LyraTheme {
 public:
  int homeCoverThumbHeight(const GfxRenderer&) const override { return DeckMetrics::values.homeCoverHeight; }
};
