#include "HomeRowActivity.h"

#include <FreeInkUIIcon.h>

#include <cstdio>
#include <cstring>

#include "../../components/UITheme.h"
#include "../Shelf.h"
#include "../ShelfShortcuts.h"

namespace fui = freeink::ui;

namespace {

// The folders first (item -1: the whole folder as one shortcut), then every
// game and app, GAMES first: index n is folder and item.
bool entryAt(const int n, int& folder, int& item) {
  if (n < shelf::folderCount()) {
    folder = n;
    item = -1;
    return true;
  }
  int k = shelf::folderCount();
  for (int f = 0; f < shelf::folderCount(); ++f) {
    const shelf::Folder& fo = shelf::folders()[f];
    if (n < k + fo.count) {
      folder = f;
      item = n - k;
      return true;
    }
    k += fo.count;
  }
  return false;
}

int entryCount() {
  int n = shelf::folderCount();
  for (int f = 0; f < shelf::folderCount(); ++f) n += shelf::folders()[f].count;
  return n;
}

// "JOKER JAILBREAK" reads as "Joker Jailbreak", like the rows around it.
void titleCase(const char* in, char* out, const int size) {
  int i = 0;
  bool start = true;
  for (; in[i] && i < size - 1; ++i) {
    const char c = in[i];
    out[i] = (!start && c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
    start = c == ' ' || c == '&';
  }
  out[i] = '\0';
}

constexpr const char* kPlace[] = {"1st", "2nd", "3rd", "4th"};

}  // namespace

// On/off, then (when on) the mode, then (in favourites mode) empty spots.
int HomeRowActivity::settingRows() const {
  if (!shelfshortcuts::enabled()) return 1;
  return shelfshortcuts::favoritesMode() ? 3 : 2;
}

int HomeRowActivity::listCount() const {
  // Most recent needs no picks, so the games and apps only list for favourites.
  if (!shelfshortcuts::enabled()) return 1;
  if (!shelfshortcuts::favoritesMode()) return 2;
  const int n = settingRows() + entryCount();
  return n < kMaxRows ? n : kMaxRows;
}

const char* HomeRowActivity::headerTitle() const { return full ? "Four chosen: untick one" : "Home Shortcuts"; }

void HomeRowActivity::activateIndex(const int index) {
  if (index < 0 || index >= listCount()) return;
  nav.selected = index;
  full = false;
  if (index == 0) {
    shelfshortcuts::setEnabled(!shelfshortcuts::enabled());
  } else if (index == 1) {
    shelfshortcuts::setFavoritesMode(!shelfshortcuts::favoritesMode());
  } else if (index == 2 && settingRows() == 3) {
    shelfshortcuts::setFillEmpty(!shelfshortcuts::fillEmpty());
  } else {
    int folder = 0;
    int item = 0;
    if (!entryAt(index - settingRows(), folder, item)) return;
    full = !shelfshortcuts::toggleFavorite(item < 0 ? shelf::folders()[folder].title
                                                    : shelf::folders()[folder].items[item].title);
  }
  requestUpdate();
}

void HomeRowActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));
  const bool fav = shelfshortcuts::favoritesMode();
  const int settings = settingRows();
  const int count = listCount();
  for (int i = 0; i < settings; ++i) rows[i].icon = fui::BitmapRef{};
  rows[0].label = "Shortcut row";
  rows[0].toggle = true;
  rows[0].toggleChecked = shelfshortcuts::enabled();
  if (settings >= 2) {
    rows[1].label = "Shortcuts show";
    rows[1].value = fav ? "Favourites" : "Most recent";
  }
  if (settings == 3) {
    rows[2].label = "Empty spots";
    rows[2].value = shelfshortcuts::fillEmpty() ? "Recent apps" : "Stay empty";
  }
  for (int i = settings; i < count; ++i) {
    int folder = 0;
    int item = 0;
    entryAt(i - settings, folder, item);
    const char* title = item < 0 ? shelf::folders()[folder].title : shelf::folders()[folder].items[item].title;
    if (item < 0) {
      std::snprintf(names[i], kNameBytes, "%s folder", title);
    } else {
      titleCase(title, names[i], kNameBytes);
    }
    rows[i].label = names[i];
    const freeink::Icon* icon = shelf::shortcutIcon(folder, item);
    rows[i].icon = icon ? fui::bitmapFromIcon(*icon) : fui::BitmapRef{};
    const int at = shelfshortcuts::favoriteIndex(title);
    rows[i].value = at >= 0 && at < 4 ? kPlace[at] : "";
  }
  for (int i = 0; i < count; ++i) rows[i].actionValue = static_cast<int16_t>(i);
  fui::ListProps props;
  props.items = rows;
  props.count = static_cast<uint16_t>(count);
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;
  syncListViewport(screen, props);
  screen.list(props);
}
