#include "DeckSettings.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>

#include "DeckDraw.h"
#include "activities/settings/SettingsSection.h"
#include "components/UITheme.h"
#include "components/icons/listIcons.h"
#include "fontIds.h"

namespace deck {

namespace {

constexpr int kTabs = static_cast<int>(SETTINGS_SECTION_COUNT);
constexpr int kTabH = 62;     // a tab
constexpr int kOpenRise = 8;  // how much taller the open one stands

const freeink::Icon* const kIcons[kTabs] = {&icon_settings_24, &icon_sun_24,     &icon_book_open_24,
                                            &icon_pointer_24,  &icon_library_24, &icon_wifi_24};

struct Hit {
  int x, w;
};
Hit hits[kTabs];
int hitTop = 0;
int hitBottom = 0;

int remembered = 0;
int requested = -1;

int tabsTop() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  return metrics.homeTopPadding + 6;
}

}  // namespace

int settingsTabsBottom() { return tabsTop() + kOpenRise + kTabH + 2; }

int drawSettingsTabs(const GfxRenderer& renderer, const int current) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.homeTopPadding - metrics.topPadding}, nullptr,
                 nullptr, false);
  const int top = tabsTop();
  const int base = top + kOpenRise + kTabH;  // the line the tabs stand on
  constexpr int kGap = 3;
  const int side = 6;
  const int tabW = (width - 2 * side - (kTabs - 1) * kGap) / kTabs;
  const int labelH = renderer.getLineHeight(SMALL_FONT_ID);

  // The line, broken under the open tab so it reads as one piece with the list.
  renderer.fillRect(0, base, width, 2, true);
  for (int i = 0; i < kTabs; ++i) {
    const bool open = i == current;
    const int x = side + i * (tabW + kGap);
    const int y = open ? top : top + kOpenRise;
    const int h = base - y + (open ? 2 : 0);
    renderer.drawRoundedRect(x, y, tabW, h, open ? 2 : 1, 8, true, true, false, false, true);
    if (open) renderer.fillRect(x + 2, base, tabW - 4, 4, false);
    const freeink::Icon& icon = *kIcons[i];
    const int iconY = y + (h - icon.h - labelH - 4) / 2;
    drawIcon(renderer, icon, x + (tabW - icon.w) / 2, iconY);
    // "Connections" is wider than a sixth of the screen; the tab says Connect.
    const char* name = i == static_cast<int>(SettingsSection::Network) ? tr(STR_DECK_TAB_CONNECT)
                                                                       : I18N.get(SETTINGS_SECTION_TITLES[i]);
    const auto style = open ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
    const std::string fitted = renderer.truncatedText(SMALL_FONT_ID, name, tabW - 4, style);
    const int nw = renderer.getTextWidth(SMALL_FONT_ID, fitted.c_str(), style);
    renderer.drawText(SMALL_FONT_ID, x + (tabW - nw) / 2, iconY + icon.h + 4, fitted.c_str(), true, style);
    hits[i] = {x, tabW};
  }
  hitTop = top - 4;
  hitBottom = base + 2;
  return base + 2;
}

int settingsTabAt(const int x, const int y) {
  if (y < hitTop || y >= hitBottom) return -1;
  for (int i = 0; i < kTabs; ++i)
    if (x >= hits[i].x && x < hits[i].x + hits[i].w) return i;
  return -1;
}

int settingsTab() { return remembered; }
void rememberSettingsTab(const int tab) { remembered = std::clamp(tab, 0, kTabs - 1); }

void requestSettingsTab(const int tab) { requested = tab; }
int takeSettingsTab() {
  const int tab = requested;
  requested = -1;
  return tab;
}

}  // namespace deck
