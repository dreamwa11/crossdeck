#include "Mythic.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "mythic/MythicText.h"

namespace mythic {

namespace {

static_assert(sizeof(text::kTable) / sizeof(text::kTable[0]) == kTables, "a Meaning Table per name");
constexpr int kFocuses = static_cast<int>(sizeof(text::kFocus) / sizeof(text::kFocus[0]));

int d(const Dice& dice, const int n) { return 1 + dice.roll(dice.ctx, n); }

// Copies a name: control characters become spaces, the ends are trimmed, and a
// long one is cut between letters.
void copyName(char* out, const char* in) {
  while (*in == ' ') ++in;
  int n = 0;
  for (; *in && n < kNameBytes - 1; ++in) out[n++] = static_cast<unsigned char>(*in) < 0x20 ? ' ' : *in;
  if ((static_cast<unsigned char>(*in) & 0xC0) == 0x80) {
    // Cut inside a letter: the rest of it goes too.
    while (n > 0 && (static_cast<unsigned char>(out[n - 1]) & 0xC0) == 0x80) --n;
    if (n > 0) --n;
  }
  while (n > 0 && out[n - 1] == ' ') --n;
  out[n] = '\0';
}

Reading& log(State& s, const Reading& r) {
  if (s.len == kLog) {
    std::memmove(&s.log[0], &s.log[1], sizeof(Reading) * (kLog - 1));
    --s.len;
  }
  s.log[s.len] = r;
  return s.log[s.len++];
}

const text::Focus& focusOf(const Reading& r) {
  for (int i = 0; i < kFocuses; ++i)
    if (r.focus <= text::kFocus[i].top) return text::kFocus[i];
  return text::kFocus[kFocuses - 1];
}

// How many sections are in use: down to the last with a name in it.
int sections(const State& s, const List which) {
  for (int i = kLines - 1; i >= 0; --i)
    if (s.list[static_cast<int>(which)][i][0]) return i / kSection + 1;
  return 0;
}

// A line of the list, from 1; 0 when the list is empty. One section takes no
// die for it; two to five take a d4 to a d10, two faces a section.
int rollLine(const State& s, const Dice& dice, const List which) {
  const int active = sections(s, which);
  if (active == 0) return 0;
  const int section = active == 1 ? 0 : (d(dice, 2 * active) - 1) / 2;
  return section * kSection + (d(dice, 10) + 1) / 2;
}

void addEvent(const State& s, const Dice& dice, Reading& r) {
  r.focus = static_cast<uint8_t>(d(dice, 100));
  if (const int list = focusOf(r).list) {
    const List which = static_cast<List>(list - 1);
    r.line = static_cast<uint8_t>(rollLine(s, dice, which));
    if (r.line) std::memcpy(r.who, s.list[list - 1][r.line - 1], kNameBytes);
  }
  r.word[0] = static_cast<uint8_t>(d(dice, 100));
  r.word[1] = static_cast<uint8_t>(d(dice, 100));
}

const char* wordAt(const int table, const int column, const int roll) {
  // The first two tables have a list for each word.
  const int list = table < 2 ? table * 2 + column : table + 2;
  return roll >= 1 && roll <= 100 ? text::word(list, roll) : "";
}

// An event on the table's focus was asked of a list with nothing on it.
bool noList(const Reading& r) { return r.focus && r.line == 0 && focusOf(r).list; }
const char* focusName(const Reading& r) { return noList(r) ? text::kFocus[kFocuses - 1].name : focusOf(r).name; }

enum class Scene : uint8_t { Expected, Altered, Interrupted };
Scene sceneOf(const Reading& r) {
  if (r.roll > r.chaos) return Scene::Expected;
  return r.roll % 2 ? Scene::Altered : Scene::Interrupted;
}

void upper(char* text) {
  for (; *text; ++text)
    if (*text >= 'a' && *text <= 'z') *text = static_cast<char>(*text - 32);
}

}  // namespace

// ---- rolling ---------------------------------------------------------------------

void ask(State& s, const Dice& dice, const int odds) {
  if (odds < 0 || odds >= kOdds) return;
  Reading r;
  r.kind = static_cast<uint8_t>(Kind::Ask);
  r.what = static_cast<uint8_t>(odds);
  r.chaos = s.chaos;
  r.roll = static_cast<uint8_t>(d(dice, 100));
  // Doubles, 11 to 99, at the Chaos Factor or under.
  if (r.roll < 100 && r.roll % 11 == 0 && r.roll / 11 <= s.chaos) addEvent(s, dice, r);
  log(s, r);
}

void scene(State& s, const Dice& dice) {
  Reading r;
  r.kind = static_cast<uint8_t>(Kind::Scene);
  r.chaos = s.chaos;
  r.roll = static_cast<uint8_t>(d(dice, 10));
  if (sceneOf(r) == Scene::Interrupted) addEvent(s, dice, r);
  if (sceneOf(r) == Scene::Altered) {
    int first = d(dice, 10);
    if (first > 6) {
      // Two, neither of them another two. One that undoes the first is ignored.
      first = d(dice, 6);
      const int second = d(dice, 6);
      if (second == first || (second - 1) / 2 != (first - 1) / 2) r.adjust[1] = static_cast<uint8_t>(second);
    }
    r.adjust[0] = static_cast<uint8_t>(first);
  }
  log(s, r);
}

void event(State& s, const Dice& dice) {
  Reading r;
  r.kind = static_cast<uint8_t>(Kind::Event);
  r.chaos = s.chaos;
  addEvent(s, dice, r);
  log(s, r);
}

void words(State& s, const Dice& dice, const int table) {
  if (table < 0 || table >= kTables) return;
  Reading r;
  r.kind = static_cast<uint8_t>(Kind::Words);
  r.what = static_cast<uint8_t>(table);
  r.chaos = s.chaos;
  r.word[0] = static_cast<uint8_t>(d(dice, 100));
  r.word[1] = static_cast<uint8_t>(d(dice, 100));
  log(s, r);
}

bool pickLine(State& s, const Dice& dice, const List which) {
  if (sections(s, which) == 0) return false;
  Reading r;
  r.kind = static_cast<uint8_t>(Kind::Line);
  r.what = static_cast<uint8_t>(which);
  r.chaos = s.chaos;
  do {
    r.line = static_cast<uint8_t>(rollLine(s, dice, which));
    std::memcpy(r.who, s.list[r.what][r.line - 1], kNameBytes);
  } while (!r.who[0]);
  log(s, r);
  return true;
}

void stepChaos(State& s, const bool up) {
  const int to = s.chaos + (up ? 1 : -1);
  if (to < 1 || to > kMaxChaos) return;
  Reading* last = s.len ? &s.log[s.len - 1] : nullptr;
  // Another oracle's reading since then ends the run of steps.
  if (last && last->kind == static_cast<uint8_t>(Kind::Chaos) && !last->readings && !last->rolls) {
    last->roll = static_cast<uint8_t>(to);
    if (last->roll == last->chaos) --s.len;
  } else {
    Reading r;
    r.kind = static_cast<uint8_t>(Kind::Chaos);
    r.chaos = s.chaos;
    r.roll = static_cast<uint8_t>(to);
    log(s, r);
  }
  s.chaos = static_cast<uint8_t>(to);
}

const Reading* newest(const State& s) {
  for (int i = s.len - 1; i >= 0; --i)
    if (s.log[i].kind != static_cast<uint8_t>(Kind::Chaos)) return &s.log[i];
  return nullptr;
}

void again(State& s, const Dice& dice) {
  const Reading* last = newest(s);
  if (!last) return;
  const int what = last->what;
  switch (static_cast<Kind>(last->kind)) {
    case Kind::Ask:
      ask(s, dice, what);
      break;
    case Kind::Scene:
      scene(s, dice);
      break;
    case Kind::Event:
      event(s, dice);
      break;
    case Kind::Words:
      words(s, dice, what);
      break;
    case Kind::Line:
      pickLine(s, dice, static_cast<List>(what));
      break;
    default:
      break;
  }
}

int chanceOf(const int odds, const int chaos) { return text::kChart[odds][chaos - 1][1]; }
const char* oddsName(const int odds) { return text::kOdds[odds]; }
const char* tableName(const int table) { return text::kTable[table]; }
void tableKey(const int table, char* out, const int size) {
  const char* name = text::kTable[table];
  constexpr char kActions[] = "Character Actions, ";
  constexpr char kCharacter[] = "Character ";
  constexpr char kDescriptors[] = " Descriptors";
  if (std::strncmp(name, kActions, sizeof(kActions) - 1) == 0) {
    std::snprintf(out, size, "%s Actions", name + sizeof(kActions) - 1);
  } else if (std::strncmp(name, kCharacter, sizeof(kCharacter) - 1) == 0) {
    std::snprintf(out, size, "%s", name + sizeof(kCharacter) - 1);
  } else {
    std::snprintf(out, size, "%s", name);
    const int cut = static_cast<int>(std::strlen(out)) - static_cast<int>(sizeof(kDescriptors) - 1);
    if (cut > 0 && std::strcmp(out + cut, kDescriptors) == 0) out[cut] = '\0';
  }
}
const char* listName(const List which) { return which == List::Threads ? "Threads" : "Characters"; }

// ---- the lists -------------------------------------------------------------------

Added add(State& s, const List which, const char* name) {
  auto& list = s.list[static_cast<int>(which)];
  char clean[kNameBytes];
  copyName(clean, name);
  if (!clean[0]) return Added::Blank;
  int at = -1;
  int copies = 0;
  for (int i = kLines - 1; i >= 0; --i) {
    if (!list[i][0]) at = i;
    if (std::strcmp(list[i], clean) == 0) ++copies;
  }
  if (copies >= kCopies) return Added::Thrice;
  if (at < 0) return Added::Full;
  std::memcpy(list[at], clean, kNameBytes);
  return Added::Yes;
}

void rename(State& s, const List which, const int line, const char* name) {
  if (line < 0 || line >= kLines) return;
  auto& list = s.list[static_cast<int>(which)];
  char clean[kNameBytes];
  char old[kNameBytes];
  copyName(clean, name);
  if (!clean[0] || !list[line][0]) return;
  // Every copy of it is the same thread or character.
  std::memcpy(old, list[line], kNameBytes);
  for (auto& item : list)
    if (std::strcmp(item, old) == 0) std::memcpy(item, clean, kNameBytes);
}

void remove(State& s, const List which, const int line) {
  if (line >= 0 && line < kLines) std::memset(s.list[static_cast<int>(which)][line], 0, kNameBytes);
}

void clearList(State& s, const List which) { std::memset(s.list[static_cast<int>(which)], 0, sizeof(s.list[0])); }

int count(const State& s, const List which) {
  int n = 0;
  for (const auto& item : s.list[static_cast<int>(which)]) n += item[0] ? 1 : 0;
  return n;
}

void readingLogged(State& s) {
  for (int i = 0; i < s.len; ++i)
    if (s.log[i].readings < 255) ++s.log[i].readings;
}

void rollLogged(State& s) {
  for (int i = 0; i < s.len; ++i)
    if (s.log[i].rolls < 255) ++s.log[i].rolls;
}

// ---- words -----------------------------------------------------------------------

void heading(const Reading& r, char* out, const int size) {
  switch (static_cast<Kind>(r.kind)) {
    case Kind::Ask:
      std::snprintf(out, size, "%s, CHAOS %d", text::kOdds[r.what], r.chaos);
      break;
    case Kind::Scene:
      std::snprintf(out, size, "SCENE, CHAOS %d", r.chaos);
      break;
    case Kind::Event:
      std::snprintf(out, size, "RANDOM EVENT");
      break;
    case Kind::Words:
      std::snprintf(out, size, "%s", text::kTable[r.what]);
      break;
    case Kind::Line:
      std::snprintf(out, size, "%s LIST", listName(static_cast<List>(r.what)));
      break;
    default:
      std::snprintf(out, size, "CHAOS FACTOR");
      break;
  }
  upper(out);
}

void title(const Reading& r, char* out, const int size) {
  switch (static_cast<Kind>(r.kind)) {
    case Kind::Ask: {
      const uint8_t* at = text::kChart[r.what][r.chaos - 1];
      const char* say = r.roll <= at[0]   ? "Exceptional Yes"
                        : r.roll <= at[1] ? "Yes"
                        : r.roll < at[2]  ? "No"
                                          : "Exceptional No";
      std::snprintf(out, size, "%s", say);
      break;
    }
    case Kind::Scene: {
      const Scene k = sceneOf(r);
      std::snprintf(out, size, "%s",
                    k == Scene::Expected  ? "Expected"
                    : k == Scene::Altered ? "Altered"
                                          : "Interrupted");
      break;
    }
    case Kind::Event:
      std::snprintf(out, size, "%s", focusName(r));
      break;
    case Kind::Words:
      std::snprintf(out, size, "%s / %s", wordAt(r.what, 0, r.word[0]), wordAt(r.what, 1, r.word[1]));
      break;
    case Kind::Line:
      std::snprintf(out, size, "%s", r.who);
      break;
    default:
      std::snprintf(out, size, "%d to %d", r.chaos, r.roll);
      break;
  }
}

void body(const Reading& r, char* out, const int size) {
  out[0] = '\0';
  if (r.kind != static_cast<uint8_t>(Kind::Scene)) return;
  const Scene k = sceneOf(r);
  if (k == Scene::Expected) {
    std::snprintf(out, size, "The scene starts the way you thought it would.");
  } else if (k == Scene::Altered) {
    std::snprintf(out, size, "Go with the next most likely start. Stuck? %s%s%s.", text::kAdjust[r.adjust[0] - 1],
                  r.adjust[1] ? ", and " : "", r.adjust[1] ? text::kAdjust[r.adjust[1] - 1] : "");
  }
}

void focus(const Reading& r, char* out, const int size) {
  out[0] = '\0';
  // An event asked for by itself has it as its title.
  if (!r.focus || r.kind == static_cast<uint8_t>(Kind::Event)) return;
  std::snprintf(out, size, "%s%s", r.kind == static_cast<uint8_t>(Kind::Ask) ? "Random event: " : "", focusName(r));
}

void who(const Reading& r, char* out, const int size) {
  out[0] = '\0';
  if (!r.focus || !focusOf(r).list) return;
  if (r.who[0]) {
    std::snprintf(out, size, "%s", r.who);
  } else if (r.line) {
    std::snprintf(out, size, "Line %d is empty: choose, or roll again", r.line);
  } else {
    std::snprintf(out, size, "%s, but that list is empty", focusOf(r).name);
  }
}

void meaning(const Reading& r, char* out, const int size) {
  out[0] = '\0';
  if (r.focus) std::snprintf(out, size, "%s / %s", wordAt(0, 0, r.word[0]), wordAt(0, 1, r.word[1]));
}

void meta(const Reading& r, char* out, const int size) {
  out[0] = '\0';
  switch (static_cast<Kind>(r.kind)) {
    case Kind::Ask:
      std::snprintf(out, size, "Rolled %d, yes on %d or less", r.roll, text::kChart[r.what][r.chaos - 1][1]);
      break;
    case Kind::Scene:
      std::snprintf(out, size, "Rolled %d on d10, %d or less changes it", r.roll, r.chaos);
      break;
    case Kind::Event:
      std::snprintf(out, size, "Rolled %d on d100", r.focus);
      break;
    case Kind::Words:
      std::snprintf(out, size, "Rolled %d and %d", r.word[0], r.word[1]);
      break;
    case Kind::Line:
      std::snprintf(out, size, "Line %d", r.line);
      break;
    default:
      break;
  }
}

void brief(const Reading& r, char* out, const int size) {
  char said[96];
  title(r, said, sizeof(said));
  switch (static_cast<Kind>(r.kind)) {
    case Kind::Ask:
      std::snprintf(out, size, "%s: %s%s", text::kOdds[r.what], said, r.focus ? ", and an event" : "");
      break;
    case Kind::Scene:
      std::snprintf(out, size, "%s scene", said);
      break;
    case Kind::Event:
      std::snprintf(out, size, "Event: %s", said);
      break;
    case Kind::Chaos:
      std::snprintf(out, size, "Chaos %s", said);
      break;
    default:
      std::snprintf(out, size, "%s", said);
      break;
  }
}

void detail(const Reading& r, char* out, const int size) {
  char part[3][96];
  body(r, out, size);
  focus(r, part[0], sizeof(part[0]));
  who(r, part[1], sizeof(part[1]));
  meaning(r, part[2], sizeof(part[2]));
  for (const auto& p : part) {
    const int n = static_cast<int>(std::strlen(out));
    if (p[0]) std::snprintf(out + n, size - n, "%s%s.", n ? " " : "", p);
  }
}

// ---- the file --------------------------------------------------------------------

int serialize(const State& s, char* out, const int size) {
  int used = std::snprintf(out, size, "mythic 1\nchaos %d\n", s.chaos);
  const auto put = [&](const int n) {
    if (n < 0 || used + n >= size) return false;
    used += n;
    return true;
  };
  for (int k = 0; k < kLists; ++k)
    for (int i = 0; i < kLines; ++i)
      if (s.list[k][i][0] &&
          !put(std::snprintf(out + used, size - used, "%s %d %s\n", k ? "character" : "thread", i + 1, s.list[k][i])))
        return -1;
  for (int i = 0; i < s.len; ++i) {
    const Reading& r = s.log[i];
    if (!put(std::snprintf(out + used, size - used, "roll %d %d %d %d %d %d %d %d %d %d %d %d %s\n", r.kind, r.what,
                           r.chaos, r.roll, r.focus, r.line, r.word[0], r.word[1], r.adjust[0], r.adjust[1], r.readings,
                           r.rolls, r.who)))
      return -1;
  }
  return used;
}

namespace {

// Whether these dice could have been rolled, so that a damaged line never
// reaches past a table.
bool sound(const Reading& r) {
  if (r.chaos < 1 || r.chaos > kMaxChaos) return false;
  const bool twoWords = r.word[0] >= 1 && r.word[0] <= 100 && r.word[1] >= 1 && r.word[1] <= 100;
  const bool anEvent = r.focus >= 1 && r.focus <= 100 && r.line <= kLines && twoWords;
  switch (static_cast<Kind>(r.kind)) {
    case Kind::Ask:
      return r.what < kOdds && r.roll >= 1 && r.roll <= 100 && (!r.focus || anEvent);
    case Kind::Scene:
      if (r.roll < 1 || r.roll > 10) return false;
      if (sceneOf(r) == Scene::Altered) return r.adjust[0] >= 1 && r.adjust[0] <= 6 && r.adjust[1] <= 6 && !r.focus;
      return sceneOf(r) == Scene::Interrupted ? anEvent : !r.focus;
    case Kind::Event:
      return anEvent;
    case Kind::Words:
      return r.what < kTables && twoWords && !r.focus;
    case Kind::Line:
      return r.what < kLists && r.line >= 1 && r.line <= kLines && r.who[0] && !r.focus;
    case Kind::Chaos:
      return r.roll >= 1 && r.roll <= kMaxChaos && !r.focus;
    default:
      return false;
  }
}

// The next number of `p`, 0 to 255; false when there is none.
bool number(const char*& p, uint8_t& v) {
  while (*p == ' ') ++p;
  if (*p < '0' || *p > '9') return false;
  int n = 0;
  while (*p >= '0' && *p <= '9' && n < 1000) n = n * 10 + (*p++ - '0');
  if (n > 255) return false;
  v = static_cast<uint8_t>(n);
  return true;
}

// `p` past `word` and a space; null when it starts with something else.
const char* after(const char* p, const char* word) {
  const size_t n = std::strlen(word);
  return std::strncmp(p, word, n) == 0 && p[n] == ' ' ? p + n + 1 : nullptr;
}

void parseLine(const char* p, State& out) {
  uint8_t v = 0;
  if (const char* c = after(p, "chaos")) {
    if (number(c, v) && v >= 1 && v <= kMaxChaos) out.chaos = v;
    return;
  }
  for (int k = 0; k < kLists; ++k) {
    const char* c = after(p, k ? "character" : "thread");
    if (!c) continue;
    if (number(c, v) && v >= 1 && v <= kLines) copyName(out.list[k][v - 1], c);
    return;
  }
  if (const char* c = after(p, "roll")) {
    Reading r;
    for (uint8_t* n : {&r.kind, &r.what, &r.chaos, &r.roll, &r.focus, &r.line, &r.word[0], &r.word[1], &r.adjust[0],
                       &r.adjust[1], &r.readings, &r.rolls})
      if (!number(c, *n)) return;
    copyName(r.who, c);
    if (sound(r)) log(out, r);
  }
}

}  // namespace

void parse(const char* in, State& out) {
  // In place: a State on the stack would be 4 KB of it.
  out.chaos = kStartChaos;
  out.len = 0;
  std::memset(out.list, 0, sizeof(out.list));
  char line[kNameBytes + 80];
  while (*in) {
    const char* end = std::strchr(in, '\n');
    const size_t n = end ? static_cast<size_t>(end - in) : std::strlen(in);
    if (n < sizeof(line)) {
      std::memcpy(line, in, n);
      line[n] = '\0';
      parseLine(line, out);
    }
    in += n + (end ? 1 : 0);
  }
}

}  // namespace mythic
