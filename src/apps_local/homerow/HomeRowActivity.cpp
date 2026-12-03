#include "HomeRowActivity.h"

#include <FreeInkUIIcon.h>
#include <Memory.h>

#include <cstdio>
#include <cstring>

#include "../Shelf.h"
#include "../ShelfShortcuts.h"
#include "../patience/PatienceKit.h"
#include "../ui/Toybox.h"
#include "../ui/ToyboxFonts.h"
#include "../ui/ToyboxTheme.h"

namespace {

namespace fui = freeink::ui;
using pk::Face;
using pk::rect;

enum : fui::ActionId { ActionMode = 1, ActionFill, ActionToggle, ActionPage, ActionBack };

constexpr int kRowH = 56;
constexpr int kRowGap = 6;
constexpr int kListTop = 196;
constexpr int kRowsPerPage = 8;

// Every game and app but this one, GAMES first: index n is folder and item.
struct Entry {
  int folder;
  int item;
};
int entries(Entry* out, const int max) {
  int n = 0;
  for (int f = 0; f < shelf::folderCount(); ++f) {
    const shelf::Folder& fo = shelf::folders()[f];
    for (int i = 0; i < fo.count && n < max; ++i) {
      if (std::strcmp(fo.items[i].title, "HOME ROW") == 0) continue;
      out[n++] = {f, i};
    }
  }
  return n;
}

int faceId(const Face face) {
  switch (face) {
    case Face::Tile:
      return toybox::kTileFontId;
    case Face::Button:
      return toybox::kButtonFontId;
    case Face::Ui:
      return toybox::kUiFontId;
    case Face::Display:
      return toybox::kDisplayFontId;
    case Face::Large:
      return toybox::kLargeFontId;
    case Face::Huge:
    default:
      return toybox::kHugeFontId;
  }
}

struct TargetFonts final : pk::FontBinder {
  fui::GfxRendererTarget& target;
  explicit TargetFonts(fui::GfxRendererTarget& t) : target(t) {}
  void bind(const fui::FontId slot, const Face face) override { target.setFont(slot, faceId(face)); }
};

}  // namespace

std::unique_ptr<Activity> HomeRowActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<HomeRowActivity>(renderer, mappedInput);
}

void HomeRowActivity::leave() {
  if (fromSettings) {
    finish();
  } else {
    shelf::leave(renderer, mappedInput);
  }
}

void HomeRowActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  requestUpdate();
}

void HomeRowActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    leave();
    return;
  }
  int tapX = 0;
  int tapY = 0;
  if (!mappedInput.wasScreenTapped(tapX, tapY) || !interactionsReady) return;
  fui::InputSnapshot input;
  input.touchReleased = true;
  input.touchX = static_cast<int16_t>(tapX);
  input.touchY = static_cast<int16_t>(tapY);
  const fui::ActionEvent event = interactions.route(input);
  note[0] = '\0';
  switch (event.action) {
    case ActionMode:
      shelfshortcuts::setFavoritesMode(event.value == 1);
      break;
    case ActionFill:
      shelfshortcuts::setFillEmpty(event.value == 1);
      break;
    case ActionToggle: {
      Entry all[64];
      const int n = entries(all, 64);
      if (event.value < 0 || event.value >= n) return;
      const shelf::Item& it = shelf::folders()[all[event.value].folder].items[all[event.value].item];
      if (!shelfshortcuts::toggleFavorite(it.title)) {
        std::snprintf(note, sizeof(note), "FOUR ALREADY. UNTICK ONE FIRST.");
      }
      break;
    }
    case ActionPage:
      page = event.value;
      break;
    case ActionBack:
      leave();
      return;
    default:
      return;
  }
  requestUpdate();
}

void HomeRowActivity::render(RenderLock&&) {
  renderer.clearScreen();
  fui::GfxRendererTarget target = toybox::makeTarget(renderer);
  TargetFonts fonts(target);
  pk::useFonts(&fonts);
  const fui::DeviceContext device = target.deviceContext();
  const fui::InputSnapshot noInput{};
  interactionsReady = false;
  toybox::Frame frame(target, device, noInput, interactions);
  toybox::Screen screen(frame);
  toybox::absoluteChrome(screen);
  auto& t = screen.target();
  const fui::Paint black = fui::Paint::solid(fui::Color::Black);
  const int w = pk::kW;
  const int m = pk::kM;

  pk::topBar(screen, "HOME SHORTCUTS", nullptr);
  // Which the row shows.
  const bool fav = shelfshortcuts::favoritesMode();
  pk::say(screen, rect(m, 56, w - 2 * m, 28), "THE FOUR SHORTCUTS UNDER HOME'S MENU SHOW", Face::Tile,
          fui::TextAlign::Left);
  const int half = (w - 2 * m - 10) / 2;
  pk::button(screen, rect(m, 90, half, 52), "FAVOURITES", ActionMode, fav, 1);
  pk::button(screen, rect(w - m - half, 90, half, 52), "MOST RECENT", ActionMode, !fav, 0);
  if (fav) {
    // What a spot with no favourite in it shows.
    const bool fill = shelfshortcuts::fillEmpty();
    const int chip = 112;
    pk::say(screen, rect(m, 148, w - 2 * m - 2 * chip - 10, 40), "EMPTY SPOTS", Face::Tile, fui::TextAlign::Left);
    pk::button(screen, rect(w - m - 2 * chip - 8, 148, chip, 40), "RECENT", ActionFill, fill, 1);
    pk::button(screen, rect(w - m - chip, 148, chip, 40), "EMPTY", ActionFill, !fill, 0);
  } else {
    pk::say(screen, rect(m, 150, w - 2 * m, 30), "YOUR PICKS WAIT FOR WHEN YOU SWITCH BACK.", Face::Tile,
            fui::TextAlign::Left);
  }

  Entry all[64];
  const int n = entries(all, 64);
  const int pages = (n + kRowsPerPage - 1) / kRowsPerPage;
  if (page >= pages) page = pages - 1;
  if (page < 0) page = 0;
  for (int r = 0; r < kRowsPerPage; ++r) {
    const int idx = page * kRowsPerPage + r;
    if (idx >= n) break;
    const shelf::Item& it = shelf::folders()[all[idx].folder].items[all[idx].item];
    const fui::Rect row = rect(m, kListTop + r * (kRowH + kRowGap), w - 2 * m, kRowH);
    pk::hotspot(screen, row, ActionToggle, idx);
    t.stroke(row, black, 2, 8);
    // The box says its place in the row: 1 to 4.
    const fui::Rect box = rect(row.x + 12, row.y + (kRowH - 34) / 2, 34, 34);
    const int at = shelfshortcuts::favoriteIndex(it.title);
    if (at >= 0) {
      t.fill(box, black, 6);
      char num[4];
      std::snprintf(num, sizeof(num), "%d", at + 1);
      pk::say(screen, box, num, Face::Ui, fui::TextAlign::Center, true);
    } else {
      t.stroke(box, black, 2, 6);
    }
    pk::say(screen, rect(box.right() + 14, row.y, row.width - 120, kRowH), it.title,
            pk::fit(screen, it.title, row.width - 120, {Face::Ui, Face::Button}), fui::TextAlign::Left);
    if (it.icon) {
      t.bitmap(rect(row.right() - 12 - 32, row.y + (kRowH - 32) / 2, 32, 32), fui::bitmapFromIcon(*it.icon),
               fui::BitmapMode::Center, black);
    }
  }
  // The pages, and what a tap could not do.
  const int barY = kListTop + kRowsPerPage * (kRowH + kRowGap) + 4;
  if (note[0]) {
    pk::say(screen, rect(m, barY, w - 2 * m, 40), note, Face::Button);
  } else if (pages > 1) {
    const int pw = 64;
    const int x0 = (w - pages * pw - (pages - 1) * 10) / 2;
    for (int p = 0; p < pages; ++p) {
      char num[4];
      std::snprintf(num, sizeof(num), "%d", p + 1);
      pk::button(screen, rect(x0 + p * (pw + 10), barY, pw, 40), num, ActionPage, p == page, p);
    }
  }

  pk::useFonts(nullptr);
  interactionsReady = true;
  toybox::reportOverflow(interactions, "HomeRow");
  const auto labels = mappedInput.mapLabels("Back", "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
