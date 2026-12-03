#pragma once

// Settings > Display > Home Shortcuts: what the four shortcuts under Home's
// menu show. Either the favourites picked here, in the order they were picked,
// or the games and apps opened most recently. See ShelfShortcuts.h. A plain
// settings list, like the screens around it.

#include "../../activities/UiListActivity.h"

class HomeRowActivity final : public UiListActivity {
 public:
  HomeRowActivity(GfxRenderer& renderer, MappedInputManager& input) : UiListActivity("HomeRow", renderer, input) {}

 private:
  static constexpr int kMaxRows = 40;
  static constexpr int kNameBytes = 24;

  freeink::ui::ListItem rows[kMaxRows]{};
  char names[kMaxRows][kNameBytes] = {};
  bool full = false;  // the last tap tried a fifth favourite

  // Rows above the games and apps: the mode, and in favourites mode what an
  // empty spot shows.
  int settingRows() const;
  int listCount() const override;
  const char* headerTitle() const override;
  void buildScreen(UiScreen& screen) override;
  void activateIndex(int index) override;
};
