#include "TabletopEngines.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "TabletopCore.h"
#include "TabletopOracle.h"

namespace tabletop {

namespace {

// ---- One Page Solo Engine v1.6 (Karl Hendricks, Inflatable Studios), CC BY-SA 4.0 ----
// The tables below are adapted from it and shared under the same licence.

// Card tables run 2, 3 .. 10, J, Q, K, A.
constexpr const char* kAction[13] = {"Seek",   "Oppose", "Communicate", "Move",    "Harm",      "Create", "Reveal",
                                     "Command", "Take",  "Protect",     "Assist",  "Transform", "Deceive"};
constexpr const char* kDetail[13] = {"Small",     "Large",       "Old",        "New",    "Mundane",   "Simple", "Complex",
                                     "Unsavoury", "Specialised", "Unexpected", "Exotic", "Dignified", "Unique"};
constexpr const char* kTopic[13] = {"Current need", "Allies",        "Community", "History", "Future plans",
                                    "Enemies",      "Knowledge",     "Rumours",   "A plot arc", "Recent events",
                                    "Equipment",    "A faction",     "The PCs"};
constexpr const char* kIdentity[13] = {"Outlaw",     "Drifter",  "Tradesman", "Commoner", "Soldier",
                                       "Merchant",   "Specialist", "Entertainer", "Adherent", "Leader",
                                       "Mystic",     "Adventurer", "Lord"};
constexpr const char* kGoal[13] = {"Obtain",   "Learn",  "Harm",        "Restore", "Find",   "Travel", "Protect",
                                   "Enrich self", "Avenge", "Fulfil duty", "Escape",  "Create", "Serve"};
// Suits in card-id order: spades, hearts, diamonds, clubs.
constexpr const char* kDomain[4] = {"mystical", "social", "technical", "physical"};
constexpr const char* kSuitName[4] = {"spades", "hearts", "diamonds", "clubs"};
constexpr const char* kRankName[13] = {"A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};

// d6 tables, 1..6.
constexpr const char* kHow[6] = {"Surprisingly lacking", "Less than expected", "About average",
                                 "About average",        "More than expected", "Extraordinary"};
constexpr const char* kComplication[6] = {"Hostile forces oppose you", "An obstacle blocks your way",
                                          "Wouldn't it suck if...",    "An NPC acts suddenly",
                                          "All is not as it seems",    "Things actually go as planned"};
constexpr const char* kAltered[6] = {"A major detail of the scene is enhanced or somehow worse",
                                     "The environment is different", "Unexpected NPCs are present",
                                     "Add a scene complication",     "Add a pacing move",
                                     "Add a random event"};
constexpr const char* kPacing[6] = {"Foreshadow trouble", "Reveal a new detail", "An NPC takes action",
                                    "Advance a threat",   "Advance a plot",      "Add a random event"};
constexpr const char* kFailure[6] = {"Cause harm",       "Put someone in a spot",     "Offer a choice",
                                     "Advance a threat", "Reveal an unwelcome truth", "Foreshadow trouble"};
constexpr const char* kObjective[6] = {"Eliminate a threat",         "Learn the truth",
                                       "Recover something valuable", "Escort or deliver to safety",
                                       "Restore something broken",   "Save an ally in peril"};
constexpr const char* kAdversary[6] = {"a powerful organisation", "outlaws",
                                       "guardians",               "local inhabitants",
                                       "an enemy horde or force", "a new or recurring villain"};
constexpr const char* kReward[6] = {"money or valuables",   "money or valuables", "knowledge and secrets",
                                    "the support of an ally", "a step on a plot arc", "a unique item of power"};
constexpr const char* kFeature[6] = {"Unremarkable",        "A notable nature",  "An obvious physical trait",
                                     "A quirk or mannerism", "Unusual equipment", "An unexpected age or origin"};
constexpr const char* kLocation[6] = {"Typical area",           "Transitional area",
                                      "Living area or meeting place", "Working or utility area",
                                      "Area with a special feature",  "Location for a specialised purpose"};
constexpr const char* kEncounter[6] = {"none", "none", "hostile enemies", "hostile enemies",
                                       "an obstacle blocks the way", "a unique NPC or adversary"};
constexpr const char* kObject[6] = {"nothing, or mundane things", "nothing, or mundane things",
                                    "an interesting item or clue", "a useful tool, key or device",
                                    "something valuable",          "a rare or special item"};
constexpr const char* kExits[6] = {"a dead end", "a dead end", "1 more exit", "1 more exit", "2 more exits",
                                   "2 more exits"};
constexpr const char* kTerrain[6] = {"Same as this hex", "Same as this hex", "Common terrain",
                                     "Common terrain",   "Uncommon terrain", "Rare terrain"};
constexpr const char* kHexFeature[6] = {"a notable structure",      "a dangerous hazard",
                                        "a settlement",             "a strange natural feature",
                                        "a new region (new terrain)", "a dungeon entrance"};

constexpr const char* kOpseName[kOpseKinds] = {"ASK",   "HOW",    "SCENE",  "PACING", "FAILURE", "EVENT",   "ACTION",
                                               "DETAIL", "TOPIC", "NPC",    "HOOK",   "GENERIC", "DUNGEON", "HEX"};
constexpr const char* kOpseOddsName[kOpseOdds] = {"LIKELY", "EVEN", "UNLIKELY"};
constexpr int kOpseNeed[kOpseOdds] = {3, 4, 5};

// ---- Recluse (Graven Utterance), CC BY 4.0 ----
constexpr const char* kRecluseOddsName[kRecluseOdds] = {"UNLIKELY", "EVEN", "LIKELY"};

constexpr uint8_t kNone = 255;
constexpr uint8_t kOnePage = 3;
constexpr uint8_t kRecluse = 4;

int d6(Rng& rng) { return rng.below(6) + 1; }

// A card from a 54-card deck. A joker means: shuffle, and add a random event;
// the table still needs a card, so draw again.
uint8_t card(Rng& rng, bool& joker) {
  int c = rng.below(54);
  if (c >= 52) {
    joker = true;
    c = rng.below(52);
  }
  return static_cast<uint8_t>(c);
}

int rankIndex(const uint8_t id) {
  const int rank = id % 13 + 1;
  return rank == 1 ? 12 : rank - 2;
}
const char* cardText(const char* const* table, const uint8_t id) { return table[rankIndex(id) % 13]; }
const char* domain(const uint8_t id) { return kDomain[(id / 13) & 3]; }
const char* d6Text(const char* const* table, const uint8_t v) { return table[(v >= 1 && v <= 6 ? v : 1) - 1]; }

void add(char* out, const int size, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
void add(char* out, const int size, const char* fmt, ...) {
  const int used = static_cast<int>(std::strlen(out));
  if (used >= size - 1) return;
  va_list args;
  va_start(args, fmt);
  std::vsnprintf(out + used, size - used, fmt, args);
  va_end(args);
}

void lowerFirst(const char* in, char* out, const int size) {
  std::snprintf(out, size, "%s", in);
  if (out[0] >= 'A' && out[0] <= 'Z' && !(out[1] >= 'A' && out[1] <= 'Z')) out[0] = static_cast<char>(out[0] + 32);
}

void upper(const char* in, char* out, const int size) {
  std::snprintf(out, size, "%s", in);
  for (char* c = out; *c; ++c)
    if (*c >= 'a' && *c <= 'z') *c = static_cast<char>(*c - 32);
}

// "Seek (mystical)", the way a focus result reads.
void focus(const char* const* table, const uint8_t id, char* out, const int size) {
  char a[32];
  lowerFirst(cardText(table, id), a, sizeof(a));
  std::snprintf(out, size, "%s (%s)", a, domain(id));
}

void randomEvent(const uint8_t action, const uint8_t topic, char* out, const int size) {
  char a[48];
  char t[48];
  focus(kAction, action, a, sizeof(a));
  focus(kTopic, topic, t, sizeof(t));
  add(out, size, "Random event: %s, involving %s.", a, t);
}

void logIt(Oracle& o, const Reading& r) {
  if (o.len == kOracleLog) {
    for (int i = 1; i < kOracleLog; ++i) o.log[i - 1] = o.log[i];
    --o.len;
  }
  o.log[o.len++] = r;
}

// Recluse: the highest of each colour, and whether white wins.
struct Duel {
  int white;
  int black;
};
Duel duel(const Reading& r) {
  Duel d;
  d.white = r.pick[0] > r.pick[1] ? r.pick[0] : r.pick[1];
  d.black = r.pick[2] > r.pick[3] ? r.pick[2] : r.pick[3];
  return d;
}

}  // namespace

const char* opseKindName(const Opse kind) { return kOpseName[static_cast<int>(kind) % kOpseKinds]; }
const char* opseOddsName(const int odds) { return kOpseOddsName[odds >= 0 && odds < kOpseOdds ? odds : 1]; }
const char* recluseOddsName(const int odds) {
  return kRecluseOddsName[odds >= 0 && odds < kRecluseOdds ? odds : 1];
}

const Reading& consultOpse(Oracle& o, Rng& rng, const Opse kind, const int odds) {
  Reading r;
  r.genre = kOnePage;
  r.kind = static_cast<uint8_t>(kind);
  r.odds = static_cast<uint8_t>(odds >= 0 && odds < kOpseOdds ? odds : 1);
  for (uint8_t& p : r.pick) p = kNone;
  bool joker = false;
  uint8_t* p = r.pick;
  const auto event = [&]() {
    p[4] = card(rng, joker);
    p[5] = card(rng, joker);
  };
  switch (kind) {
    case Opse::Ask:
      p[0] = static_cast<uint8_t>(d6(rng));
      p[1] = static_cast<uint8_t>(d6(rng));
      break;
    case Opse::How:
    case Opse::Failure:
      p[0] = static_cast<uint8_t>(d6(rng));
      break;
    case Opse::Scene:
      p[0] = static_cast<uint8_t>(d6(rng));
      p[1] = static_cast<uint8_t>(d6(rng));
      if (p[1] >= 5) {
        p[2] = static_cast<uint8_t>(d6(rng));
        if (p[2] == 4 || p[2] == 5) p[3] = static_cast<uint8_t>(d6(rng));
        if (p[2] == 6 || (p[2] == 5 && p[3] == 6)) event();
      }
      break;
    case Opse::Pacing:
      p[0] = static_cast<uint8_t>(d6(rng));
      if (p[0] == 6) event();
      break;
    case Opse::Event:
      event();
      break;
    case Opse::Action:
    case Opse::Detail:
    case Opse::Topic:
      p[0] = card(rng, joker);
      break;
    case Opse::Npc:
      p[0] = card(rng, joker);
      p[1] = card(rng, joker);
      p[2] = static_cast<uint8_t>(d6(rng));
      p[3] = card(rng, joker);
      p[4] = static_cast<uint8_t>(d6(rng));
      p[5] = card(rng, joker);
      break;
    case Opse::Hook:
      for (int i = 0; i < 3; ++i) p[i] = static_cast<uint8_t>(d6(rng));
      break;
    case Opse::Generic:
      p[0] = card(rng, joker);
      p[1] = card(rng, joker);
      p[2] = static_cast<uint8_t>(d6(rng));
      break;
    case Opse::Dungeon:
      for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(d6(rng));
      break;
    case Opse::Hex:
      p[0] = static_cast<uint8_t>(d6(rng));
      p[1] = static_cast<uint8_t>(d6(rng));
      if (p[1] == 6) p[2] = static_cast<uint8_t>(d6(rng));
      p[3] = static_cast<uint8_t>(d6(rng));
      if (p[3] >= 5) event();
      break;
    default:
      break;
  }
  r.roll = joker ? 2 : 1;
  logIt(o, r);
  return o.log[o.len - 1];
}

const Reading& consultRecluse(Oracle& o, Rng& rng, const int odds) {
  Reading r;
  r.genre = kRecluse;
  r.kind = 0;
  r.odds = static_cast<uint8_t>(odds >= 0 && odds < kRecluseOdds ? odds : 1);
  r.roll = 1;
  for (uint8_t& p : r.pick) p = 0;
  r.pick[0] = static_cast<uint8_t>(d6(rng));
  if (r.odds == 2) r.pick[1] = static_cast<uint8_t>(d6(rng));
  r.pick[2] = static_cast<uint8_t>(d6(rng));
  if (r.odds == 0) r.pick[3] = static_cast<uint8_t>(d6(rng));
  // Equal dice: a hint for what the question got wrong, from the One Page
  // Solo Engine's random event (Recluse leaves the twist generator open).
  const Duel d = duel(r);
  if (d.white == d.black) {
    bool joker = false;
    r.pick[4] = card(rng, joker);
    r.pick[5] = card(rng, joker);
  }
  logIt(o, r);
  return o.log[o.len - 1];
}

const char* engineKindName(const Reading& r) {
  if (r.genre == kRecluse) return "RECLUSE";
  return opseKindName(static_cast<Opse>(r.kind));
}

void engineTitle(const Reading& r, char* out, const int size) {
  out[0] = '\0';
  const uint8_t* p = r.pick;
  char a[64];
  if (r.genre == kRecluse) {
    const Duel d = duel(r);
    if (d.white == d.black) {
      add(out, size, "THE QUESTION IS WRONG");
      return;
    }
    const bool yes = d.white > d.black;
    const bool high = d.white >= 4 && d.black >= 4;
    const bool low = d.white <= 3 && d.black <= 3;
    add(out, size, "%s%s", yes ? "YES" : "NO", high ? ", AND..." : low ? ", BUT..." : "");
    return;
  }
  switch (static_cast<Opse>(r.kind)) {
    case Opse::Ask: {
      const bool yes = p[0] >= kOpseNeed[r.odds % kOpseOdds];
      add(out, size, "%s%s", yes ? "YES" : "NO", p[1] == 1 ? ", BUT..." : p[1] == 6 ? ", AND..." : "");
      return;
    }
    case Opse::How:
      upper(d6Text(kHow, p[0]), out, size);
      return;
    case Opse::Scene:
      upper(d6Text(kComplication, p[0]), out, size);
      return;
    case Opse::Pacing:
      upper(d6Text(kPacing, p[0]), out, size);
      return;
    case Opse::Failure:
      upper(d6Text(kFailure, p[0]), out, size);
      return;
    case Opse::Event: {
      char t[32];
      upper(cardText(kAction, p[4]), a, sizeof(a));
      upper(cardText(kTopic, p[5]), t, sizeof(t));
      add(out, size, "%s / %s", a, t);
      return;
    }
    case Opse::Action:
      upper(cardText(kAction, p[0]), out, size);
      return;
    case Opse::Detail:
      upper(cardText(kDetail, p[0]), out, size);
      return;
    case Opse::Topic:
      upper(cardText(kTopic, p[0]), out, size);
      return;
    case Opse::Npc:
      upper(cardText(kIdentity, p[0]), out, size);
      return;
    case Opse::Hook:
      upper(d6Text(kObjective, p[0]), out, size);
      return;
    case Opse::Generic: {
      char t[32];
      upper(cardText(kAction, p[0]), a, sizeof(a));
      upper(cardText(kDetail, p[1]), t, sizeof(t));
      add(out, size, "%s / %s", a, t);
      return;
    }
    case Opse::Dungeon:
      upper(d6Text(kLocation, p[0]), out, size);
      return;
    case Opse::Hex:
      upper(d6Text(kTerrain, p[0]), out, size);
      return;
    default:
      return;
  }
}

void engineBody(const Reading& r, char* out, const int size) {
  out[0] = '\0';
  const uint8_t* p = r.pick;
  char a[64];
  char b[64];
  char c[64];
  if (r.genre == kRecluse) {
    const Duel d = duel(r);
    if (d.white == d.black) {
      add(out, size, "Something the question takes for granted is not so. Rethink it, then ask again. ");
      focus(kAction, p[4], a, sizeof(a));
      focus(kTopic, p[5], b, sizeof(b));
      add(out, size, "A hint: %s, involving %s.", a, b);
    }
    return;
  }
  switch (static_cast<Opse>(r.kind)) {
    case Opse::Scene:
      if (p[1] < 5) {
        add(out, size, "The scene is as you expected.");
        break;
      }
      add(out, size, "Altered scene: %s.", d6Text(kAltered, p[2]));
      if (p[2] == 4) {
        lowerFirst(d6Text(kComplication, p[3]), a, sizeof(a));
        add(out, size, " Complication: %s.", a);
      } else if (p[2] == 5) {
        lowerFirst(d6Text(kPacing, p[3]), a, sizeof(a));
        add(out, size, " Pacing move: %s.", a);
      }
      if (p[4] != kNone) {
        add(out, size, " ");
        randomEvent(p[4], p[5], out, size);
      }
      break;
    case Opse::Pacing:
      if (p[4] != kNone) randomEvent(p[4], p[5], out, size);
      break;
    case Opse::Event:
      focus(kAction, p[4], a, sizeof(a));
      focus(kTopic, p[5], b, sizeof(b));
      add(out, size, "What happens: %s. Involving: %s.", a, b);
      break;
    case Opse::Action:
    case Opse::Detail:
    case Opse::Topic:
      add(out, size, "In the %s domain.", domain(p[0]));
      break;
    case Opse::Npc:
      focus(kGoal, p[1], a, sizeof(a));
      focus(kDetail, p[3], b, sizeof(b));
      focus(kTopic, p[5], c, sizeof(c));
      add(out, size, "Wants to %s. %s: %s. Attitude to you: ", a, d6Text(kFeature, p[2]), b);
      lowerFirst(d6Text(kHow, p[4]), a, sizeof(a));
      add(out, size, "%s. Talks about %s.", a, c);
      break;
    case Opse::Hook:
      add(out, size, "Against %s. Reward: %s.", d6Text(kAdversary, p[1]), d6Text(kReward, p[2]));
      break;
    case Opse::Generic:
      focus(kAction, p[0], a, sizeof(a));
      focus(kDetail, p[1], b, sizeof(b));
      lowerFirst(d6Text(kHow, p[2]), c, sizeof(c));
      add(out, size, "What it does: %s. How it looks: %s. How significant: %s.", a, b, c);
      break;
    case Opse::Dungeon:
      add(out, size, "Encounter: %s. Object: %s. Exits: %s.", d6Text(kEncounter, p[1]), d6Text(kObject, p[2]),
          d6Text(kExits, p[3]));
      break;
    case Opse::Hex:
      if (p[2] != kNone) {
        add(out, size, "Contents: %s.", d6Text(kHexFeature, p[2]));
      } else {
        add(out, size, "Contents: nothing notable.");
      }
      if (p[4] != kNone) {
        add(out, size, " Event here: ");
        randomEvent(p[4], p[5], out, size);
        add(out, size, " Then set the scene.");
      } else {
        add(out, size, " No event here.");
      }
      break;
    default:
      break;
  }
  if (r.roll == 2) add(out, size, "%sJoker drawn: shuffle, and add a random event.", out[0] ? " " : "");
}

void engineBrief(const Reading& r, char* out, const int size) {
  out[0] = '\0';
  char t[64];
  engineTitle(r, t, sizeof(t));
  if (r.genre == kRecluse) {
    add(out, size, "Recluse, %s: %s", recluseOddsName(r.odds), t);
    return;
  }
  if (static_cast<Opse>(r.kind) == Opse::Ask) {
    add(out, size, "%s: %s", opseOddsName(r.odds), t);
    return;
  }
  char k[16];
  std::snprintf(k, sizeof(k), "%s", opseKindName(static_cast<Opse>(r.kind)));
  for (char* ch = k + 1; *ch; ++ch)
    if (*ch >= 'A' && *ch <= 'Z') *ch = static_cast<char>(*ch + 32);
  add(out, size, "%s: %s", k, t);
}

void engineMeta(const Reading& r, char* out, const int size) {
  out[0] = '\0';
  const uint8_t* p = r.pick;
  if (r.genre == kRecluse) {
    add(out, size, "%s: white %d", recluseOddsName(r.odds), p[0]);
    if (p[1]) add(out, size, " and %d", p[1]);
    add(out, size, ", black %d", p[2]);
    if (p[3]) add(out, size, " and %d", p[3]);
    return;
  }
  switch (static_cast<Opse>(r.kind)) {
    case Opse::Ask:
      add(out, size, "%s (yes on %d+): rolled %d, then %d", opseOddsName(r.odds), kOpseNeed[r.odds % kOpseOdds], p[0],
          p[1]);
      return;
    case Opse::Action:
    case Opse::Detail:
    case Opse::Topic:
    case Opse::Npc:
      add(out, size, "Card: %s of %s", kRankName[p[0] % 13], kSuitName[(p[0] / 13) & 3]);
      return;
    default:
      return;
  }
}

}  // namespace tabletop
