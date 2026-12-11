#pragma once

// Map Crawl: a dungeon or a stretch of wilds drawn as you explore it. Tap a
// dark square next to you to see what is there; tap any square you have seen
// to go back to it. Kept on the card between visits.

#include <cstddef>
#include <memory>

#include "../../activities/Activity.h"
#include "MapCrawlCore.h"
#include "StoryUi.h"

class MapCrawlActivity final : public Activity {
 public:
  MapCrawlActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("MapCrawl", renderer, mappedInput) {}
  ~MapCrawlActivity() override = default;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  // What the Tabletop card says: the kind of map and how much is explored.
  static void status(char* line, size_t lineSize, char* sub, size_t subSize);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void save();
  void tap(int col, int row);
  void newMap(mapcrawl::Mode mode);

  mapcrawl::Map map;
  int infoX = -1;  // the square the box below the map describes
  int infoY = -1;
  int armed = -1;  // a New map button tapped once, waiting for the second

  story::Hit back;
  story::Hit grid;
  int cell = 0;
  story::Hit newButton[2];
};
