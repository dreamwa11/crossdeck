#pragma once

// Turns: an initiative order. Tap someone to change their initiative, name or
// state; Next passes the turn and counts the rounds. Kept on the card, so a
// fight survives leaving for the rules or a game.

#include <cstddef>
#include <memory>

#include "../../activities/Activity.h"
#include "StoryUi.h"
#include "TurnsCore.h"

class TurnsActivity final : public Activity {
 public:
  TurnsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput) : Activity("Turns", renderer, mappedInput) {}
  ~TurnsActivity() override = default;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  // What the Tabletop card says: the round and whose turn.
  static void status(char* line, size_t lineSize, char* sub, size_t subSize);

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  enum Act : uint8_t { Minus, Plus, Roll, Rename, Out, Remove, Add, NewFight, Clear, Prev, Next, ActCount };

  void save();
  void act(Act a);
  void askName(int index);

  turns::Turns t;
  int selected = -1;
  bool clearArmed = false;  // Clear asks twice

  story::Hit back;
  story::Hit rows[turns::kMaxEntries];
  story::Hit buttons[ActCount];
};
