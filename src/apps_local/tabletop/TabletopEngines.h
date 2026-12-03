#pragma once

// Two more solo engines for the oracle, beside the Ironsworn tables: the One
// Page Solo Engine and Recluse. Each is a "genre" of the oracle, so its
// readings sit in the same log and switch with the same chip.
//
// One Page Solo Engine v1.6 by Karl Hendricks (Inflatable Studios), CC BY-SA
// 4.0: a yes/no oracle on d6, "how much", scenes, GM moves, random events,
// focus tables drawn from a deck of cards, and generators for hooks, NPCs,
// dungeons and hexes. Its tables (TabletopEngines.cpp) are adapted from it and
// shared under the same licence.
//
// Recluse by Graven Utterance, CC BY 4.0: a white die against a black die.
// White higher is yes, black higher no; both 4+ adds "and", both 3 or less
// "but"; an extra die of one colour (keep its highest) weights the odds. Equal
// dice mean the question itself takes something for granted that is not so.
//
// A reading keeps its dice and cards in its picks, like every other reading.

#include <cstdint>

namespace tabletop {

struct Oracle;
struct Reading;
struct Rng;

// The One Page Solo Engine's kinds, in the order its grid shows them.
enum class Opse : uint8_t {
  Ask = 0,
  How,
  Scene,
  Pacing,
  Failure,
  Event,
  Action,
  Detail,
  Topic,
  Npc,
  Hook,
  Generic,
  Dungeon,
  Hex,
  Count
};
constexpr int kOpseKinds = static_cast<int>(Opse::Count);
constexpr int kOpseOdds = 3;  // likely 3+, even 4+, unlikely 5+
constexpr int kRecluseOdds = 3;  // unlikely (an extra black), even, likely (an extra white)

const char* opseKindName(Opse kind);  // "SCENE", for the grid
const char* opseOddsName(int odds);   // "LIKELY"
const char* recluseOddsName(int odds);

// Roll and log. `odds` is for Ask only.
const Reading& consultOpse(Oracle& o, Rng& rng, Opse kind, int odds);
const Reading& consultRecluse(Oracle& o, Rng& rng, int odds);

// The words, as for the Ironsworn readings: a big title, a sentence or two, a
// line for the log, and the dice.
void engineTitle(const Reading& r, char* out, int size);
void engineBody(const Reading& r, char* out, int size);
void engineBrief(const Reading& r, char* out, int size);
void engineMeta(const Reading& r, char* out, int size);
// The heading a log entry gets: "SCENE", "ASK".
const char* engineKindName(const Reading& r);

}  // namespace tabletop
