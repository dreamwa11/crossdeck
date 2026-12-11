#include "MapCrawlActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>

#include "../Shelf.h"
#include "../deck/DeckDraw.h"
#include "../ui/ToyboxFonts.h"
#include "../ui/ToyboxSeed.h"
#include "MapCrawlIcons.h"
#include "MappedInputManager.h"
#include "fontIds.h"

namespace {

constexpr char kSavePath[] = "/.crosspoint/mapcrawl.sav";
constexpr int kSaveBytes = 64 + mapcrawl::kRows * (2 * mapcrawl::kCols + 1);

// Each kind's mark, in MapCrawlCore's order. A blocked square has none: it is
// drawn solid.
const freeink::Icon* const kDungeonIcons[mapcrawl::kKinds] = {
    &icon_mc_entrance_32, &icon_mc_corridor_32, &icon_mc_chamber_32, &icon_mc_monster_32, &icon_mc_treasure_32,
    &icon_mc_trap_32,     &icon_mc_stairs_32,   &icon_mc_shrine_32,  &icon_mc_locked_32,  nullptr,
    &icon_mc_water_32,    &icon_mc_lair_32,     &icon_mc_secret_32,
};
const freeink::Icon* const kWildsIcons[mapcrawl::kKinds] = {
    &icon_mc_camp_32,  &icon_mc_plains_32, &icon_mc_forest_32, &icon_mc_hills_32,   nullptr,
    &icon_mc_river_32, &icon_mc_marsh_32,  &icon_mc_ruins_32,  &icon_mc_village_32, &icon_mc_cave_32,
    &icon_mc_tower_32, &icon_mc_road_32,   &icon_mc_chapel_32,
};

const freeink::Icon* iconFor(const mapcrawl::Mode mode, const int kind) {
  if (kind < 0 || kind >= mapcrawl::kKinds) return nullptr;
  return mode == mapcrawl::Mode::Wilds ? kWildsIcons[kind] : kDungeonIcons[kind];
}

}  // namespace

std::unique_ptr<Activity> MapCrawlActivity::create(GfxRenderer& renderer, MappedInputManager& mappedInput) {
  return makeUniqueNoThrow<MapCrawlActivity>(renderer, mappedInput);
}

void MapCrawlActivity::status(char* line, const size_t lineSize, char* sub, const size_t subSize) {
  line[0] = '\0';
  sub[0] = '\0';
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  auto m = makeUniqueNoThrow<mapcrawl::Map>();
  if (!buffer || !m) return;
  if (!story::readFile(kSavePath, buffer.get(), kSaveBytes) || !mapcrawl::parse(buffer.get(), *m)) {
    std::snprintf(line, lineSize, "%s", tr(STR_STORY_MAP_NONE));
    return;
  }
  std::snprintf(line, lineSize, "%s", m->mode == mapcrawl::Mode::Wilds ? tr(STR_STORY_WILDS) : tr(STR_STORY_DUNGEON));
  std::snprintf(sub, subSize, tr(STR_STORY_N_EXPLORED), mapcrawl::litCount(*m));
}

void MapCrawlActivity::onEnter() {
  Activity::onEnter();
  toybox::ensureFonts(renderer);
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  if (!buffer || !story::readFile(kSavePath, buffer.get(), kSaveBytes) || !mapcrawl::parse(buffer.get(), map)) {
    mapcrawl::start(map, mapcrawl::Mode::Dungeon, toybox::seed() | 1u);
    save();
  }
  infoX = map.x;
  infoY = map.y;
  requestUpdate();
}

void MapCrawlActivity::save() {
  auto buffer = makeUniqueNoThrow<char[]>(kSaveBytes);
  if (buffer && mapcrawl::serialize(map, buffer.get(), kSaveBytes) >= 0) story::writeFile(kSavePath, buffer.get());
}

void MapCrawlActivity::newMap(const mapcrawl::Mode mode) {
  mapcrawl::start(map, mode, toybox::seed() | 1u);
  infoX = map.x;
  infoY = map.y;
  save();
}

// A lit square is stepped onto (or, blocked, only described); a dark one next
// to you is lit; anything else does nothing.
void MapCrawlActivity::tap(const int col, const int row) {
  armed = -1;
  if (mapcrawl::lit(map, col, row)) {
    infoX = col;
    infoY = row;
    mapcrawl::tapAt(map, col, row);
    save();
    requestUpdate();
    return;
  }
  const auto moved = mapcrawl::tapAt(map, col, row);
  if (moved == mapcrawl::Move::None) return;
  infoX = col;
  infoY = row;
  save();
  requestUpdate();
}

void MapCrawlActivity::loop() {
  using Button = MappedInputManager::Button;
  if (mappedInput.wasReleased(Button::Back)) {
    shelf::leave(renderer, mappedInput);
    return;
  }
  int x = 0;
  int y = 0;
  if (mappedInput.wasScreenTapped(x, y)) {
    if (back.has(x, y)) {
      shelf::leave(renderer, mappedInput);
      return;
    }
    if (grid.has(x, y) && cell > 0) {
      tap((x - grid.x) / cell, (y - grid.y) / cell);
      return;
    }
    for (int i = 0; i < 2; ++i) {
      if (newButton[i].has(x, y)) {
        // Twice to start over: the map so far would be lost.
        if (armed == i) {
          armed = -1;
          newMap(i == 0 ? mapcrawl::Mode::Dungeon : mapcrawl::Mode::Wilds);
        } else {
          armed = i;
        }
        requestUpdate();
        return;
      }
    }
    if (armed >= 0) {
      armed = -1;
      requestUpdate();
    }
    return;
  }
  // The keys walk: onto the square in that direction.
  int dx = 0;
  int dy = 0;
  if (mappedInput.wasReleased(Button::Up)) dy = -1;
  if (mappedInput.wasReleased(Button::Down)) dy = 1;
  if (mappedInput.wasReleased(Button::Left)) dx = -1;
  if (mappedInput.wasReleased(Button::Right)) dx = 1;
  if (dx || dy) tap(map.x + dx, map.y + dy);
}

void MapCrawlActivity::render(RenderLock&&) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int s = story::side();
  renderer.clearScreen();
  int y = story::drawTitle(renderer, tr(STR_STORY_MAP_CRAWL), back);

  // What kind of map, and how much of it is seen.
  char seen[40];
  std::snprintf(seen, sizeof(seen), tr(STR_STORY_N_EXPLORED), mapcrawl::litCount(map));
  deck::drawLabel(renderer, s, y + 4,
                  map.mode == mapcrawl::Mode::Wilds ? tr(STR_STORY_WILDS_CAPS) : tr(STR_STORY_DUNGEON_CAPS));
  renderer.drawText(UI_10_FONT_ID, width - s - renderer.getTextWidth(UI_10_FONT_ID, seen), y, seen);
  y += 30;

  // The grid, as large as fits between the label and the box under it.
  const int buttonsTop = height - 24 - 52;
  const int infoH = 96;
  const int gridBottom = buttonsTop - 12 - infoH - 12;
  cell = std::min((width - 2 * s) / mapcrawl::kCols, (gridBottom - y) / mapcrawl::kRows);
  const int gw = cell * mapcrawl::kCols;
  const int gh = cell * mapcrawl::kRows;
  const int gx = (width - gw) / 2;
  const int gy = y;
  grid = {gx, gy, gw, gh};
  for (int r = 0; r < mapcrawl::kRows; ++r) {
    for (int c = 0; c < mapcrawl::kCols; ++c) {
      const int cx = gx + c * cell;
      const int cy = gy + r * cell;
      if (!mapcrawl::lit(map, c, r)) {
        if (mapcrawl::reachable(map, c, r)) {
          // Dark but next to you: white, with a dotted edge, to say "tap".
          for (int k = 4; k < cell - 4; k += 6) {
            renderer.fillRect(cx + k, cy + 4, 3, 2, true);
            renderer.fillRect(cx + k, cy + cell - 6, 3, 2, true);
            renderer.fillRect(cx + 4, cy + k, 2, 3, true);
            renderer.fillRect(cx + cell - 6, cy + k, 2, 3, true);
          }
        } else {
          renderer.fillRectDither(cx, cy, cell, cell, Color::LightGray);
        }
        continue;
      }
      const int kind = map.cell[r][c] - 1;
      if (mapcrawl::blocked(map, c, r)) {
        renderer.fillRect(cx, cy, cell, cell, true);
        continue;
      }
      const freeink::Icon* icon = iconFor(map.mode, kind);
      if (icon) deck::drawIcon(renderer, *icon, cx + (cell - icon->w) / 2, cy + (cell - icon->h) / 2);
    }
  }
  // Grid lines over it all, then where you stand.
  for (int c = 0; c <= mapcrawl::kCols; ++c) renderer.fillRect(gx + c * cell - (c == mapcrawl::kCols), gy, 1, gh, true);
  for (int r = 0; r <= mapcrawl::kRows; ++r) renderer.fillRect(gx, gy + r * cell - (r == mapcrawl::kRows), gw, 1, true);
  renderer.drawRect(gx - 2, gy - 2, gw + 4, gh + 4, 2, true);
  {
    const int cx = gx + map.x * cell;
    const int cy = gy + map.y * cell;
    renderer.drawRect(cx + 2, cy + 2, cell - 4, cell - 4, 4, true);
  }
  if (infoX >= 0 && (infoX != map.x || infoY != map.y) && mapcrawl::lit(map, infoX, infoY)) {
    // The square described below, when it is not where you stand.
    const int cx = gx + infoX * cell;
    const int cy = gy + infoY * cell;
    const bool solid = mapcrawl::blocked(map, infoX, infoY);
    renderer.drawRect(cx + 5, cy + 5, cell - 10, cell - 10, 2, !solid);
  }

  // What is here.
  const int iy = gridBottom + 12;
  deck::drawCard(renderer, Rect{s, iy, width - 2 * s, infoH}, nullptr, false);
  if (mapcrawl::lit(map, infoX, infoY)) {
    const mapcrawl::Kind& k = mapcrawl::kindOf(map.mode, map.cell[infoY][infoX] - 1);
    const int nh = renderer.getLineHeight(UI_12_FONT_ID);
    const int dh = renderer.getLineHeight(UI_10_FONT_ID);
    const int ty = iy + (infoH - nh - dh - 4) / 2;
    story::drawFitted(renderer, UI_12_FONT_ID, s + 18, ty, width - 2 * s - 36, k.name, true, true);
    story::drawFitted(renderer, UI_10_FONT_ID, s + 18, ty + nh + 4, width - 2 * s - 36,
                      k.detail[map.detail[infoY][infoX] % mapcrawl::kDetails]);
  }

  // Start over, as a dungeon or as wilds.
  const int bw = (width - 2 * s - 12) / 2;
  newButton[0] = story::drawButton(renderer, s, buttonsTop, bw, 52,
                                   armed == 0 ? tr(STR_STORY_SURE_NEW) : tr(STR_STORY_NEW_DUNGEON), armed == 0);
  newButton[1] = story::drawButton(renderer, s + bw + 12, buttonsTop, bw, 52,
                                   armed == 1 ? tr(STR_STORY_SURE_NEW) : tr(STR_STORY_NEW_WILDS), armed == 1);
  renderer.displayBuffer();
}
