#include "StoryUi.h"

#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <string>
#include <vector>

#include "apps_local/ui/ToyboxFonts.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace story {

int side() { return UITheme::getInstance().getMetrics().contentSidePadding; }

int drawTitle(const GfxRenderer& renderer, const char* title, Hit& back) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int s = side();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.homeTopPadding - metrics.topPadding}, nullptr,
                 nullptr, false);
  const int titleY = metrics.homeTopPadding + 6;
  const int titleH = renderer.getLineHeight(toybox::kDisplayFontId);
  const int cy = titleY + titleH / 2;
  renderer.drawLine(s + 10, cy - 9, s + 1, cy, 3, true);
  renderer.drawLine(s + 1, cy, s + 10, cy + 9, 3, true);
  drawFitted(renderer, toybox::kDisplayFontId, s + 22, titleY, width - 2 * s - 22, title);
  back = {0, titleY - 6,
          s + 22 + std::min(width - 2 * s - 22, renderer.getTextWidth(toybox::kDisplayFontId, title)) + 12,
          titleH + 12};
  return titleY + titleH + 12;
}

Hit drawButton(const GfxRenderer& renderer, const int x, const int y, const int w, const int h, const char* label,
               const bool solid, int font) {
  if (font == 0) font = UI_12_FONT_ID;
  const int r = std::min(12, h / 3);
  if (solid) {
    renderer.fillRoundedRect(x, y, w, h, r, Color::Black);
  } else {
    renderer.fillRoundedRect(x, y, w, h, r, Color::White);
    renderer.drawRoundedRect(x, y, w, h, 2, r, true);
  }
  const auto style = EpdFontFamily::BOLD;
  const std::string text = renderer.truncatedText(font, label, w - 12, style);
  const int tw = renderer.getTextWidth(font, text.c_str(), style);
  const int lh = renderer.getLineHeight(font);
  renderer.drawText(font, x + (w - tw) / 2, y + (h - lh) / 2, text.c_str(), !solid, style);
  return {x, y, w, h};
}

void drawWrapped(const GfxRenderer& renderer, const int font, const int x, const int y, const int w, const int h,
                 const char* text, const int maxLines, const bool bold) {
  const auto style = bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
  const int lh = renderer.getLineHeight(font);
  const int fit = std::max(1, std::min(maxLines, h / std::max(1, lh)));
  const std::vector<std::string> lines = renderer.wrappedText(font, text, w, fit, style);
  int ly = y + (h - static_cast<int>(lines.size()) * lh) / 2;
  for (const auto& line : lines) {
    const int tw = renderer.getTextWidth(font, line.c_str(), style);
    renderer.drawText(font, x + (w - tw) / 2, ly, line.c_str(), true, style);
    ly += lh;
  }
}

void drawFitted(const GfxRenderer& renderer, const int font, const int x, const int y, const int w, const char* text,
                const bool black, const bool bold) {
  const auto style = bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
  const std::string cut = renderer.truncatedText(font, text, w, style);
  renderer.drawText(font, x, y, cut.c_str(), black, style);
}

bool readFile(const char* path, char* buffer, const int size) {
  if (size <= 0) return false;
  buffer[0] = '\0';
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  if (!Storage.exists(path)) return false;
  const size_t n = Storage.readFileToBuffer(path, buffer, static_cast<size_t>(size));
  buffer[n < static_cast<size_t>(size) ? n : size - 1] = '\0';
  return n > 0;
#else
  (void)path;
  return false;
#endif
}

void writeFile(const char* path, const char* text) {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  if (!Storage.writeFile(path, String(text))) LOG_ERR("STORY", "Could not write %s", path);
#else
  (void)path;
  (void)text;
#endif
}

}  // namespace story
