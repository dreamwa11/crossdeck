#pragma once

// Games & Apps, while CrossDeck is the UI theme: every game, app and tool as a
// portrait card with a corner index and its icon, twelve to a page, under four
// tabs. Tabletop's tools get bigger cards, nine to a page, each with what
// it holds now (the last roll, the hit points). The shelf opens this in place of its folder list (Shelf.cpp), so an
// app still leaves back to the tab it was opened from.

#include <memory>

#include "../../activities/Activity.h"
#include "../tabletop/MyTables.h"
#include "../tabletop/TabletopCore.h"

namespace deckshelf {

constexpr int kGames = 0;  // the shelf's folders keep their index
constexpr int kApps = 1;
constexpr int kTabletop = 2;
constexpr int kTools = 3;  // ours: the device's own screens
constexpr int kTabs = 4;

std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput, int tab, int row = 0);
void open(GfxRenderer& renderer, MappedInputManager& mappedInput, int tab);

}  // namespace deckshelf

class DeckShelfActivity final : public Activity {
 public:
  DeckShelfActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, int tab, int row);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr int kMaxPerPage = 12;

  // The grid for a tab: Tabletop's cards are bigger and say more.
  int columns() const;
  int rows() const;
  int perPage() const { return columns() * rows(); }

  int count(int tab) const;
  int pageCount() const;
  void showTab(int tab);
  void showPage(int page);
  void openCard(int index);

  int tab;
  int page = 0;
  int selected = 0;  // on this page

  // Tap targets as last drawn.
  struct Hit {
    int x = 0, y = 0, w = 0, h = 0;
  };
  Hit title;
  Hit tabs[deckshelf::kTabs];
  Hit cards[kMaxPerPage];
  int cardCount = 0;
  Hit dots;

  tabletop::Table table{};  // for the Tabletop tab's lines
  bool tableLoaded = false;
  mytables::Options tableOptions;
  static constexpr int kStoryCards = 3;  // Prompts, Turns, Map Crawl: their lines
  char storyLine[kStoryCards][40] = {};
  char storySub[kStoryCards][40] = {};
};
