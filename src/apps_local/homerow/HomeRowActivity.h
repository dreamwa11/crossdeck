#pragma once

// HOME ROW: what the four shortcuts under Home's menu show. Either the
// favourites picked here, in the order they were picked, or the games and apps
// opened most recently. See ShelfShortcuts.h.

#include <memory>

#include "../../activities/Activity.h"
#include "../ui/ToyboxScreen.h"

class HomeRowActivity final : public Activity {
 public:
  // Opened from Settings, Back returns there rather than to the shelf.
  HomeRowActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const bool fromSettings = false)
      : Activity("HomeRow", renderer, mappedInput), fromSettings(fromSettings) {}
  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void leave();

  bool fromSettings;
  int page = 0;
  char note[64] = "";
  toybox::Interactions interactions;
  bool interactionsReady = false;
};
