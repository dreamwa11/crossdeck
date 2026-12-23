#pragma once

// Tabletop on the device: playing cards, tarot, dice and the oracle. The thin layer:
// renderer, storage, input, shelf. State lives in TabletopCore, pixels in
// TabletopScreens.

#include <memory>

#include "../../activities/Activity.h"
#include "../ui/ToyboxScreen.h"
#include "DiceLog.h"
#include "MyTables.h"
#include "Mythic.h"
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
  static void loadOptions(mytables::Options& out);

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
  void saveOptions();
  void saveRolls();
  // Reads /tables, once a visit: an empty folder gets the example file.
  void readTables();
  void rollOn(int index);
  void useOracle(mytables::Oracle which);
  void saveDiceLog();
  void saveMythic();
  // Mythic's own actions; false when `action` is not one.
  bool mythicAction(int action, int value);
  // The keyboard, for a new name on the list shown or the one picked.
  void nameLine(bool fresh);

  tabletopui::Screen home;
  tabletopui::Screen screen = tabletopui::Screen::Menu;
  tabletop::Table table{};
  bool trackEditing = false;  // clocks: name, size and remove showing
  int logPage = 0;            // the oracle log's page, not saved; Check files' too
  int tablePage = -1;         // My tables' page, or -1 for the last table's

  // My tables: the settings, and on the heap what is read from /tables and the
  // rolls kept (about 20 KB). `cards` stays null when there is no room, and
  // the other oracles go on without.
  struct Cards {
    mytables::Library library;
    mytables::Log log;
    mytables::Reader reader;
    bool read = false;
  };
  mytables::Options options;
  std::unique_ptr<Cards> cards;

  dicelog::Log diceLog;

  // Mythic, and where its screens are.
  mythic::State mythicState;
  int wordsPage = 0;
  tabletopui::ListsView lists;

  toybox::Interactions interactions;
  bool interactionsReady = false;
};
