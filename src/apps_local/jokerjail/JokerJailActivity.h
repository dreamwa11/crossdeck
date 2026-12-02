#pragma once

// Joker Jailbreak on the device. The thin layer: renderer, storage, input,
// shelf. Rules live in JokerJailCore, pixels in JokerJailScreens.

#include <memory>

#include "../../activities/Activity.h"
#include "../ui/ToyboxScreen.h"
#include "JokerJailCore.h"
#include "JokerJailScreens.h"

class JokerJailActivity final : public Activity {
 public:
  JokerJailActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("JokerJailbreak", renderer, mappedInput) {}
  ~JokerJailActivity() override = default;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void goTo(jjui::Screen next);
  void newGame();
  void tapPlace(int place);
  void afterMove();
  void load();
  void save();

  jjui::Screen screen = jjui::Screen::Menu;
  jj::Game game{};
  bool hasGame = false;
  jj::Level level = jj::Level::Normal;
  bool jokerAny = false;  // any card on the joker may be played, not only the top one
  uint8_t sel[jj::kOpen] = {};
  int nSel = 0;
  const char* note = nullptr;
  bool showEnd = false;
  int played = 0;
  int won = 0;
  int rulesPage = 0;
  jjui::Screen rulesReturn = jjui::Screen::Menu;

  toybox::Interactions interactions;
  bool interactionsReady = false;
};
