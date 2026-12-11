#pragma once

// Tabletop on the device: playing cards, tarot, dice and the oracle. The thin layer:
// renderer, storage, input, shelf. State lives in TabletopCore, pixels in
// TabletopScreens.

#include <memory>

#include "../../activities/Activity.h"
#include "../ui/ToyboxScreen.h"
#include "TabletopCore.h"
#include "TabletopScreens.h"

class TabletopActivity final : public Activity {
 public:
  // `home` is the screen it opens on and leaves from: the menu, or one tool
  // when that tool is opened as an app of its own from the Tabletop folder.
  TabletopActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                   tabletopui::Screen home = tabletopui::Screen::Menu)
      : Activity("Tabletop", renderer, mappedInput), home(home) {}
  ~TabletopActivity() override = default;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);
  // The six tools, each opened straight onto its own screen.
  static std::unique_ptr<Activity> createCards(GfxRenderer& renderer, MappedInputManager& mappedInput);
  static std::unique_ptr<Activity> createTarot(GfxRenderer& renderer, MappedInputManager& mappedInput);
  static std::unique_ptr<Activity> createDice(GfxRenderer& renderer, MappedInputManager& mappedInput);
  static std::unique_ptr<Activity> createOracle(GfxRenderer& renderer, MappedInputManager& mappedInput);
  static std::unique_ptr<Activity> createHitPoints(GfxRenderer& renderer, MappedInputManager& mappedInput);
  static std::unique_ptr<Activity> createClocks(GfxRenderer& renderer, MappedInputManager& mappedInput);

  // The saved table, for a screen that shows a tool's state without opening
  // it (CrossDeck's Tabletop tab). False when there is none.
  static bool loadSaved(tabletop::Table& out);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void goTo(tabletopui::Screen next);
  void back();
  void load();
  void save();
  void renameCounter(int which);

  tabletopui::Screen home;
  tabletopui::Screen screen = tabletopui::Screen::Menu;
  tabletop::Table table{};
  bool trackEditing = false;  // clocks: name, size and remove showing
  int logPage = 0;            // the oracle log's page, not saved

  toybox::Interactions interactions;
  bool interactionsReady = false;
};
