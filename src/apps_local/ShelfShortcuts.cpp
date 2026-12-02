#include "ShelfShortcuts.h"

#include <FreeInkUIIcon.h>
#include <GfxRenderer.h>

#include <cstdio>

#include "Shelf.h"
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

// Recent items first, then GAMES from the top, never the same item twice.
int pick(int* folders, int* items) {
  int n = shelf::recentItems(folders, items, kMax);
  const shelf::Folder& games = shelf::folders()[0];
  for (int i = 0; i < games.count && n < kMax; ++i) {
    if (shelf::isHidden(0, i)) continue;
    bool seen = false;
    for (int k = 0; k < n; ++k) seen = seen || (folders[k] == 0 && items[k] == i);
    if (seen) continue;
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
  label(t, box, text, fits ? toybox::kButtonFontId : toybox::kTileFontId,
        fits ? toybox::kButtonCut : toybox::kTileCut, align);
}

// An icon at twice its size, pixel for pixel: the 32px shelf marks are too
// small to be a tap target's whole face.
void iconTwice(fui::GfxRendererTarget& t, const freeink::Icon& icon, const int x, const int y,
               const fui::Paint& ink) {
  const int rowBytes = (icon.w + 7) / 8;
  for (int r = 0; r < icon.h; ++r) {
    for (int c = 0; c < icon.w; ++c) {
      if (((icon.bits[r * rowBytes + c / 8] >> (7 - c % 8)) & 1) == 0) t.fill(rect(x + 2 * c, y + 2 * r, 2, 2), ink);
    }
  }
}

}  // namespace

int reserve() { return 104 + 12; }

void draw(GfxRenderer& renderer, const int x, const int y, const int w, const int h) {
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
    const shelf::Item& it = shelf::folders()[folders[k]].items[items[k]];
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
    if (it.icon) iconTwice(t, *it.icon, r.x + (tw - 2 * it.icon->w) / 2, r.y + 8, black);
    fitLabel(t, rect(r.x + 4, r.y + h - 34, tw - 8, 28), it.title);
  }
}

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

}  // namespace shelfshortcuts
