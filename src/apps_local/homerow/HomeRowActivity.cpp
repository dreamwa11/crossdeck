#include "HomeRowActivity.h"

#include <FreeInkUIIcon.h>
#include <I18n.h>

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "../../activities/home/FileBrowserActivity.h"
#include "../../components/UITheme.h"
#include "../../components/icons/listIcons.h"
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

bool isCardKey(const char* key) { return std::strncmp(key, "book:", 5) == 0 || std::strncmp(key, "dir:", 4) == 0; }

int HomeRowActivity::cardRows() const {
  if (settingRows() != 3) return 0;
  int n = 2;
  for (int i = 0; i < shelfshortcuts::favoriteCount(); ++i) n += isCardKey(shelfshortcuts::favoriteTitle(i)) ? 1 : 0;
  return n;
}

int HomeRowActivity::cardFavorite(const int row) const {
  int k = 2;
  for (int i = 0; i < shelfshortcuts::favoriteCount(); ++i) {
    if (!isCardKey(shelfshortcuts::favoriteTitle(i))) continue;
    if (k++ == row) return i;
  }
  return -1;
}

void HomeRowActivity::pick(const bool folder) {
  startActivityForResult(std::make_unique<FileBrowserActivity>(
                             renderer, mappedInput, "/",
                             folder ? FileBrowserActivity::Mode::PickFolder : FileBrowserActivity::Mode::PickBook),
                         [this, folder](const ActivityResult& result) {
                           const auto* path = std::get_if<FilePathResult>(&result.data);
                           if (result.isCancelled || !path) return;
                           const std::string key =
                               folder ? shelfshortcuts::dirKey(path->path) : shelfshortcuts::bookKey(path->path);
                           if (shelfshortcuts::favoriteIndex(key.c_str()) < 0)
                             full = !shelfshortcuts::toggleFavorite(key.c_str());
                           requestUpdate();
                         });
}

int HomeRowActivity::listCount() const {
  // Most recent needs no picks, so the games and apps only list for favourites.
  if (!shelfshortcuts::enabled()) return 1;
  if (!shelfshortcuts::favoritesMode()) return 2;
  const int n = settingRows() + cardRows() + entryCount();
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
  } else if (index - settingRows() < cardRows()) {
    const int row = index - settingRows();
    if (row < 2) {
      if (shelfshortcuts::isFull()) {
        full = true;
      } else {
        pick(row == 1);
        return;
      }
    } else {
      const int fav = cardFavorite(row);
      if (fav >= 0) {
        const std::string key = shelfshortcuts::favoriteTitle(fav);
        shelfshortcuts::toggleFavorite(key.c_str());
      }
    }
  } else {
    int folder = 0;
    int item = 0;
    if (!entryAt(index - settingRows() - cardRows(), folder, item)) return;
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
  const int cards = cardRows();
  for (int i = settings; i < settings + cards && i < count; ++i) {
    const int row = i - settings;
    rows[i].toggle = false;
    if (row < 2) {
      rows[i].label = row == 0 ? tr(STR_DECK_ADD_BOOK) : tr(STR_DECK_ADD_FOLDER);
      rows[i].icon = fui::bitmapFromIcon(row == 0 ? icon_book_32 : icon_folder_32);
      rows[i].value = "+";
      continue;
    }
    const int fav = cardFavorite(row);
    const char* key = shelfshortcuts::favoriteTitle(fav);
    const bool isBook = key[0] == 'b';
    const int f = isBook ? shelfshortcuts::kBook : shelfshortcuts::kDir;
    std::snprintf(names[i], kNameBytes, "%s", shelfshortcuts::shortcutName(f, fav).c_str());
    rows[i].label = names[i];
    rows[i].icon = fui::bitmapFromIcon(isBook ? icon_book_32 : icon_folder_32);
    rows[i].value = fav >= 0 && fav < 4 ? kPlace[fav] : "";
  }
  for (int i = settings + cards; i < count; ++i) {
    int folder = 0;
    int item = 0;
    entryAt(i - settings - cards, folder, item);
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
