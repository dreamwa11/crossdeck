#pragma once

// A classic solitaire on the device: the part every one of them shares. The
// title menu, the rules, the ending, the save file, the back button and a tap
// on nothing are handled here; a game supplies its rules, its table and its
// words through the hooks below.
//
// Save file: "P1 played won hasGame s0 s1 s2 s3" on the first line (s are the
// game's own settings), then the game in its own text form.

#include <memory>

#include "../../activities/Activity.h"
#include "../ui/ToyboxScreen.h"
#include "PatienceKit.h"

class PatienceActivity : public Activity {
 public:
  PatienceActivity(const char* name, GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity(name, renderer, mappedInput) {}
  ~PatienceActivity() override = default;

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 protected:
  enum class Screen : uint8_t { Menu = 0, Board, Rules };
  enum class Over : uint8_t { No = 0, Win, Lose };
  static constexpr int kSettings = 4;

  // ---- what a game supplies ----
  virtual const char* savePath() const = 0;
  virtual int saveBytes() const { return 1024; }
  virtual void startGame(uint32_t seed) = 0;
  virtual Over over() const = 0;
  virtual int serializeGame(char* out, int size) const = 0;
  virtual bool parseGame(const char* in) = 0;
  // The table, drawn below its own top bar.
  virtual void buildBoard(toybox::Screen& screen) = 0;
  // A game action (pk::ActionGame and up). Call afterMove() when it moved.
  virtual void onAction(int action, int value) = 0;
  // A tap on nothing, or Back on the table: let a selection go. Returns
  // whether there was one.
  virtual bool clearSelection() = 0;
  // The menu after CONTINUE, NEW GAME and RULES: up to three setting rows.
  virtual int settingRows() const { return 0; }
  virtual void settingLabel(int row, char* out, int size) const {}
  virtual void onSetting(int row) {}
  virtual pk::MenuSpec menu() const = 0;
  virtual const pk::RulesPage* rules(int& n) const = 0;
  virtual pk::EndSpec ending() const = 0;

  // ---- what a game uses ----
  void afterMove();
  void save();

  Screen screen = Screen::Menu;
  bool hasGame = false;
  bool showEnd = false;
  int played = 0;
  int won = 0;
  int settings[kSettings] = {};

 private:
  void load();
  void goTo(Screen next);
  void newGame();

  int rulesPage = 0;
  toybox::Interactions interactions;
  bool interactionsReady = false;
};
