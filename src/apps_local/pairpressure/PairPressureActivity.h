#pragma once

// Pair Pressure on the device: a dice game for two on one screen, or one against
// the computer. The thin layer: renderer, storage, input, shelf. The rules are in
// PairPressureCore, the pixels in PairPressureScreens.

#include <memory>

#include "../../activities/Activity.h"
#include "../ui/ToyboxScreen.h"
#include "PairPressureCore.h"
#include "PairPressureScreens.h"

class PairPressureActivity final : public Activity {
 public:
  PairPressureActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("PairPressure", renderer, mappedInput) {}
  ~PairPressureActivity() override = default;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void load();
  void save();
  void back();
  void goTo(pairpressureui::Screen to);
  void start(pairpressure::Mode mode);
  void rename(int who);
  // One press of the game's own keys; false when it did nothing.
  bool play(freeink::ui::ActionId action, int value);

  pairpressure::Table table;
  // What the computer thinks with, only there when it plays.
  std::unique_ptr<pairpressure::Brain> brain;
  pairpressureui::Screen screen = pairpressureui::Screen::Menu;
  pairpressureui::Screen before = pairpressureui::Screen::Menu;  // where Rules and Hands go back to
  int rulesPage = 0;
  pairpressure::Mode wanted = pairpressure::Mode::Classic;  // what Confirm asks about

  toybox::Interactions interactions;
  bool interactionsReady = false;
};
