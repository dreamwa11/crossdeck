#pragma once

// Prompts: decks of prompts kept as text files in /prompts on the card, dealt
// one at a time, in order or shuffled. Where you are in each deck is kept, and
// the deck read last opens first. The format is in PromptsCore.h.

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "../../activities/Activity.h"
#include "PromptsCore.h"
#include "StoryUi.h"

class PromptsActivity final : public Activity {
 public:
  PromptsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Prompts", renderer, mappedInput) {}
  ~PromptsActivity() override = default;

  static std::unique_ptr<Activity> create(GfxRenderer& renderer, MappedInputManager& mappedInput);

  // What the Tabletop card says: the deck read last, and where in it.
  static void status(char* line, size_t lineSize, char* sub, size_t subSize);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  static constexpr int kRowsPerPage = 7;

  void scan();
  bool openDeck(const std::string& name);
  void closeDeck();
  void savePlaces();
  void step(int delta);
  void toggleShuffle();
  void restart();
  prompts::Place& place();

  void renderList();
  void renderDeck();

  std::vector<std::string> files;  // the decks on the card, by file name
  prompts::Places places;
  std::unique_ptr<char[]> text;         // the open deck's file, split in place
  std::unique_ptr<prompts::Deck> deck;  // its prompts, pointing into `text`
  std::unique_ptr<uint16_t[]> order;    // dealing order
  std::string openName;                 // the open deck, "" on the list
  int listPage = 0;

  story::Hit back;
  story::Hit rows[kRowsPerPage];
  story::Hit card;
  story::Hit prevButton;
  story::Hit nextButton;
  story::Hit shuffleButton;
  story::Hit restartButton;
  story::Hit pageButton;
};
