#pragma once

// Turns: an initiative order. A card says whose turn it is and who comes next,
// over the list, highest first; Next turn passes it on and counts the rounds.
// Tapping someone opens a screen of their own for their initiative, name and
// state. Kept on the card, so a fight survives leaving for the rules or a game.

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
  enum Act : uint8_t { Minus, Plus, Roll, Rename, Out, Remove, Done, Add, Restart, Clear, Prev, Next, ActCount };

  void save();
  void act(Act a);
  void askName(int index);
  void renderEmpty(int y);
  void renderList(int y);
  void renderPerson(int y);

  turns::Turns t;
  int selected = -1;     // whose screen is open, or -1 for the list
  Act armed = ActCount;  // Restart or Clear, tapped once: both ask twice

  story::Hit back;
  story::Hit rows[turns::kMaxEntries];
  story::Hit buttons[ActCount];
};
