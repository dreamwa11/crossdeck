#include "Deck.h"

#include <HalStorage.h>

#include <cstring>

#include "CrossPointSettings.h"
#include "components/UITheme.h"

namespace deck {

namespace {

constexpr char kPath[] = "/.crosspoint/deck.cfg";
bool loaded = false;
Layout layoutValue = Layout::Hand;
Bar barValue = Bar::Buttons;

void ensureLoaded() {
  if (loaded) return;
  loaded = true;
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  if (!Storage.exists(kPath)) return;
  char line[32] = {};
  if (Storage.readFileToBuffer(kPath, line, sizeof(line) - 1) == 0) return;
  layoutValue = std::strstr(line, "row") ? Layout::Row : Layout::Hand;
  barValue = std::strstr(line, "suits") ? Bar::Suits : Bar::Buttons;
#endif
}

void store() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  String out = layoutValue == Layout::Row ? "row" : "hand";
  out += barValue == Bar::Suits ? " suits\n" : " buttons\n";
  Storage.writeFile(kPath, out);
#endif
}

}  // namespace

bool active() { return SETTINGS.uiTheme == CrossPointSettings::DECK; }

bool barHome() { return active() || UITheme::getInstance().hasCoverGridHome(); }

Layout layout() {
  ensureLoaded();
  return layoutValue;
}

void setLayout(const Layout value) {
  ensureLoaded();
  if (layoutValue == value) return;
  layoutValue = value;
  store();
}

Bar bar() {
  ensureLoaded();
  return barValue;
}

void setBar(const Bar value) {
  ensureLoaded();
  if (barValue == value) return;
  barValue = value;
  store();
}

}  // namespace deck
