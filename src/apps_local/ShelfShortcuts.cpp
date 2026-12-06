#include "ShelfShortcuts.h"

#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <strings.h>

#include <cstdio>
#include <cstring>

#include "RecentBooksStore.h"
#include "Shelf.h"
#include "ShelfState.h"
#include "ui/ToyboxFonts.h"
#include "ui/ToyboxTheme.h"
#include "ui/ToyboxTokens.h"

namespace shelfshortcuts {

namespace {

namespace fui = freeink::ui;

constexpr int kMax = 4;
constexpr fui::FontId kSlot = 3;

struct Tile {
  int folder = -1;
  int item = -1;
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;
};
Tile tiles[kMax];
int nTiles = 0;

constexpr char kPath[] = "/.crosspoint/shelf-favorites.cfg";
constexpr int kTitleBytes = kPathBytes + 5;  // "book:" and a path, or a title
bool loaded = false;
bool favMode = true;
bool rowOn = true;
bool fill = true;
char favs[kFavorites][kTitleBytes] = {};
int nFavs = 0;

void ensureLoaded() {
  if (loaded) return;
  loaded = true;
  // Nothing on the card yet: favourites, Tabletop first.
  static const char* const kDefaults[] = {"Tabletop", "PYRAMID", "SCOUNDREL", "LOBO"};
  for (const char* d : kDefaults) std::snprintf(favs[nFavs++], kTitleBytes, "%s", d);
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  if (!Storage.exists(kPath)) return;
  // Static: a few hundred bytes, too many for the stack.
  static char buffer[16 + kFavorites * (kTitleBytes + 1) + 1];
  std::memset(buffer, 0, sizeof(buffer));
  if (Storage.readFileToBuffer(kPath, buffer, sizeof(buffer) - 1) == 0) return;
  char* line = buffer;
  char* end = std::strchr(line, '\n');
  if (end) *end = '\0';
  favMode = std::strncmp(line, "recent", 6) != 0;
  rowOn = std::strstr(line, " off") == nullptr;
  fill = std::strstr(line, "empty") == nullptr;
  nFavs = 0;
  for (line = end ? end + 1 : nullptr; line && *line && nFavs < kFavorites;) {
    end = std::strchr(line, '\n');
    if (end) *end = '\0';
    if (*line) std::snprintf(favs[nFavs++], kTitleBytes, "%s", line);
    line = end ? end + 1 : nullptr;
  }
#endif
}

void store() {
#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
  static char out[16 + kFavorites * (kTitleBytes + 1) + 1];
  std::memset(out, 0, sizeof(out));
  int used = std::snprintf(out, sizeof(out), "%s %s%s\n", favMode ? "favorites" : "recent", fill ? "fill" : "empty",
                           rowOn ? "" : " off");
  for (int i = 0; i < nFavs; ++i) used += std::snprintf(out + used, sizeof(out) - used, "%s\n", favs[i]);
  Storage.writeFile(kPath, String(out));
#endif
}

// An item's title, or a folder's: a folder is a shortcut too, with item -1.
bool findTitle(const char* title, int& folder, int& item) {
  for (int f = 0; f < shelf::folderCount(); ++f) {
    const shelf::Folder& fo = shelf::folders()[f];
    for (int i = 0; i < fo.count; ++i) {
      if (std::strcmp(fo.items[i].title, title) == 0) {
        folder = f;
        item = i;
        return true;
      }
    }
  }
  for (int f = 0; f < shelf::folderCount(); ++f) {
    if (strcasecmp(shelf::folders()[f].title, title) == 0) {
      folder = f;
      item = -1;
      return true;
    }
  }
  return false;
}

bool seenIn(const int* folders, const int* items, const int n, const int f, const int i) {
  for (int k = 0; k < n; ++k)
    if (folders[k] == f && items[k] == i) return true;
  return false;
}

// Favourites first when that is the mode, then what was opened last, then
// GAMES from the top; never the same item twice, never a hidden one.
int pick(int* folders, int* items) {
  ensureLoaded();
  int n = 0;
  if (favMode) {
    for (int k = 0; k < nFavs && n < kMax; ++k) {
      int f = 0;
      int i = 0;
      if (std::strncmp(favs[k], "book:", 5) == 0 || std::strncmp(favs[k], "dir:", 4) == 0) {
        folders[n] = favs[k][0] == 'b' ? kBook : kDir;
        items[n] = k;
        ++n;
        continue;
      }
      if (findTitle(favs[k], f, i) && !shelf::isHidden(f, i) && !seenIn(folders, items, n, f, i)) {
        folders[n] = f;
        items[n] = i;
        ++n;
      }
    }
  }
  if (favMode && !fill) return n;
  int rf[kMax];
  int ri[kMax];
  const int recent = shelf::recentItems(rf, ri, kMax);
  for (int k = 0; k < recent && n < kMax; ++k) {
    if (seenIn(folders, items, n, rf[k], ri[k])) continue;
    folders[n] = rf[k];
    items[n] = ri[k];
    ++n;
  }
  const shelf::Folder& games = shelf::folders()[0];
  for (int i = 0; i < games.count && n < kMax; ++i) {
    if (shelf::isHidden(0, i) || seenIn(folders, items, n, 0, i)) continue;
    folders[n] = 0;
    items[n] = i;
    ++n;
  }
  return n;
}

fui::Rect rect(const int x, const int y, const int w, const int h) {
  return fui::makeRect(static_cast<int16_t>(x), static_cast<int16_t>(y), static_cast<int16_t>(w),
                       static_cast<int16_t>(h));
}

void label(fui::GfxRendererTarget& t, const fui::Rect& box, const char* text, const int fontId,
           const toybox::CutMetrics& cut, const fui::TextAlign align = fui::TextAlign::Center) {
  t.setFont(kSlot, fontId);
  fui::TextStyle s;
  s.font = kSlot;
  s.align = align;
  t.text(toybox::inkCentred(box, cut), text, s);
}

// The title, shrunk a cut when it does not fit.
void fitLabel(fui::GfxRendererTarget& t, const fui::Rect& box, const char* text,
              const fui::TextAlign align = fui::TextAlign::Center) {
  t.setFont(kSlot, toybox::kButtonFontId);
  fui::TextStyle s;
  s.font = kSlot;
  const bool fits = t.measureText(kSlot, text, s).width <= box.width;
  label(t, box, text, fits ? toybox::kButtonFontId : toybox::kTileFontId, fits ? toybox::kButtonCut : toybox::kTileCut,
        align);
}

// An icon at twice its size, pixel for pixel: the 32px shelf marks are too
// small to be a tap target's whole face.
void iconAt(fui::GfxRendererTarget& t, const freeink::Icon& icon, const int x, const int y, const fui::Paint& ink,
            const int scale) {
  const int rowBytes = (icon.w + 7) / 8;
  for (int r = 0; r < icon.h; ++r) {
    for (int c = 0; c < icon.w; ++c) {
      if (((icon.bits[r * rowBytes + c / 8] >> (7 - c % 8)) & 1) == 0)
        t.fill(rect(x + scale * c, y + scale * r, scale, scale), ink);
    }
  }
}

void iconTwice(fui::GfxRendererTarget& t, const freeink::Icon& icon, const int x, const int y, const fui::Paint& ink) {
  iconAt(t, icon, x, y, ink, 2);
}

}  // namespace

int reserve() {
  ensureLoaded();
  return rowOn ? 104 + 12 : 0;
}

bool enabled() {
  ensureLoaded();
  return rowOn;
}

void setEnabled(const bool on) {
  ensureLoaded();
  if (rowOn == on) return;
  rowOn = on;
  store();
}

void draw(GfxRenderer& renderer, const int x, const int y, const int w, const int h) {
  if (!enabled()) {
    nTiles = 0;
    return;
  }
  int folders[kMax];
  int items[kMax];
  nTiles = pick(folders, items);
  if (nTiles == 0 || h <= 0) return;
  toybox::ensureFonts(renderer);
  fui::GfxRendererTarget t = toybox::makeTarget(renderer);
  const fui::Paint black = fui::Paint::solid(fui::Color::Black);
  const fui::Paint white = fui::Paint::solid(fui::Color::White);
  constexpr int kGap = 10;
  for (int k = 0; k < nTiles; ++k) {
    const freeink::Icon* icon = shelf::shortcutIcon(folders[k], items[k]);
    const bool onCard = folders[k] < 0;
    const std::string cardName = onCard ? shortcutName(folders[k], items[k]) : std::string();
    const char* title = onCard         ? cardName.c_str()
                        : items[k] < 0 ? shelf::folders()[folders[k]].title
                                       : shelf::folders()[folders[k]].items[items[k]].title;
    Tile& tile = tiles[k];
    tile.folder = folders[k];
    tile.item = items[k];
    // A row of square-ish tiles: the icon large, the name under it.
    const int tw = (w - (kMax - 1) * kGap) / kMax;
    tile.x = x + k * (tw + kGap);
    tile.y = y;
    tile.w = tw;
    tile.h = h;
    const fui::Rect r = rect(tile.x, tile.y, tile.w, tile.h);
    t.fill(r, white, 12);
    t.stroke(r, black, 2, 12);
    // Icons only, like a phone's dock: the four are ones you picked or just
    // opened, and a name long enough to matter (JOKER JAILBREAK) never fit.
    if (onCard) {
      // A book or folder: its mark, and its name under it, since "a book"
      // alone does not say which.
      if (icon) iconAt(t, *icon, r.x + (tw - icon->w) / 2, r.y + 12, black, 1);
      fitLabel(t, rect(r.x + 4, r.y + 12 + 32, tw - 8, h - 12 - 32 - 8), title);
    } else if (icon) {
      iconTwice(t, *icon, r.x + (tw - 2 * icon->w) / 2, r.y + (h - 2 * icon->h) / 2, black);
    } else {
      fitLabel(t, rect(r.x + 4, r.y, tw - 8, h), title);
    }
  }
}

int pickItems(int* folders, int* items) { return enabled() ? pick(folders, items) : 0; }

bool hit(const int x, const int y, int& folder, int& item) {
  for (int k = 0; k < nTiles; ++k) {
    const Tile& tile = tiles[k];
    if (x >= tile.x && x < tile.x + tile.w && y >= tile.y && y < tile.y + tile.h) {
      folder = tile.folder;
      item = tile.item;
      return true;
    }
  }
  return false;
}

bool favoritesMode() {
  ensureLoaded();
  return favMode;
}

void setFavoritesMode(const bool on) {
  ensureLoaded();
  if (favMode == on) return;
  favMode = on;
  store();
}

bool fillEmpty() {
  ensureLoaded();
  return fill;
}

void setFillEmpty(const bool on) {
  ensureLoaded();
  if (fill == on) return;
  fill = on;
  store();
}

const char* shortcutPath(const int folder, const int item) {
  ensureLoaded();
  if ((folder != kBook && folder != kDir) || item < 0 || item >= nFavs) return "";
  const char* f = favs[item];
  if (std::strncmp(f, "book:", 5) == 0) return f + 5;
  if (std::strncmp(f, "dir:", 4) == 0) return f + 4;
  return "";
}

std::string shortcutName(const int folder, const int item) {
  std::string path = shortcutPath(folder, item);
  // A book that has been opened goes by its title.
  if (folder == kBook) {
    for (const auto& r : RECENT_BOOKS.getBooks())
      if (r.path == path && !r.title.empty()) return r.title;
  }
  while (path.size() > 1 && path.back() == '/') path.pop_back();
  const size_t slash = path.rfind('/');
  std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
  if (folder == kBook) {
    const size_t dot = name.rfind('.');
    if (dot != std::string::npos && dot > 0) name.resize(dot);
  }
  if (name.empty()) name = "/";
  return name;
}

std::string bookKey(const std::string& path) { return "book:" + path; }
std::string dirKey(const std::string& path) { return "dir:" + path; }

bool isFull() {
  ensureLoaded();
  return nFavs >= kFavorites;
}

int favoriteCount() {
  ensureLoaded();
  return nFavs;
}

const char* favoriteTitle(const int i) {
  ensureLoaded();
  return i >= 0 && i < nFavs ? favs[i] : "";
}

int favoriteIndex(const char* title) {
  ensureLoaded();
  for (int i = 0; i < nFavs; ++i)
    if (strcasecmp(favs[i], title) == 0) return i;
  return -1;
}

bool toggleFavorite(const char* title) {
  ensureLoaded();
  const int at = favoriteIndex(title);
  if (at >= 0) {
    for (int i = at + 1; i < nFavs; ++i) std::memcpy(favs[i - 1], favs[i], kTitleBytes);
    --nFavs;
  } else {
    if (nFavs >= kFavorites) return false;
    std::snprintf(favs[nFavs++], kTitleBytes, "%s", title);
  }
  store();
  return true;
}

}  // namespace shelfshortcuts
