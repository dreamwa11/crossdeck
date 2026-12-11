#pragma once

// Prompts: a deck of writing or play prompts read from a text file, dealt one
// at a time, in order or shuffled. No hardware here, so host-tests/prompts can
// build it alone.
//
// The file format, kept small enough to write on a phone:
//
//   # A line starting with "#" is a note to yourself, never shown.
//   ## A heading         -- starts a section; its name shows over its prompts.
//   Any other line is one prompt. Blank lines are skipped, and a leading
//   "- ", "* " or "12. " is dropped, so a list copied from elsewhere works.

#include <cstddef>
#include <cstdint>

namespace prompts {

constexpr int kMaxPrompts = 400;
constexpr int kMaxSections = 40;
constexpr int kFileBytes = 48 * 1024;  // the most of a file that is read
constexpr int kNameBytes = 64;
constexpr int kMaxDecks = 32;

// A parsed deck. The prompts point into the text handed to parse(), which is
// changed in place and has to outlive the deck.
struct Deck {
  const char* prompt[kMaxPrompts] = {};
  int16_t section[kMaxPrompts] = {};  // index into sections, or -1
  const char* sections[kMaxSections] = {};
  int count = 0;
  int sectionCount = 0;
};

// Splits `text` (NUL-terminated, changed in place) into prompts.
void parse(char* text, Deck& out);

// Where a reader is in one deck.
struct Place {
  int16_t pos = -1;  // the prompt showing, in dealing order; -1 before the first
  bool shuffled = false;
  uint32_t seed = 1;
};

// The prompt shown at dealing position `pos`: itself in order, or its place in
// a shuffle made from the seed. `order` must hold `count` entries.
void dealOrder(const Place& place, int count, uint16_t* order);

// Every deck's place, by file name, plus the deck opened last.
struct Places {
  char name[kMaxDecks][kNameBytes] = {};
  Place place[kMaxDecks];
  int n = 0;
  char last[kNameBytes] = {};
};

// The place kept for `name`, made if new (the oldest goes when full).
Place& placeFor(Places& places, const char* name);
const Place* findPlace(const Places& places, const char* name);
int serialize(const Places& places, char* out, int size);
void parsePlaces(const char* in, Places& out);

// The deck written to the card the first time Prompts opens, so there is
// something to read and the format explains itself.
extern const char kExampleName[];
extern const char kExampleDeck[];

}  // namespace prompts
