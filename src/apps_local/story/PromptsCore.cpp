#include "PromptsCore.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace prompts {

namespace {

bool space(const char c) { return c == ' ' || c == '\t' || c == '\r'; }

char* trim(char* s) {
  while (space(*s)) ++s;
  char* end = s + std::strlen(s);
  while (end > s && space(end[-1])) --end;
  *end = '\0';
  return s;
}

// "- ", "* ", "• " or "12. " / "12) " before a prompt.
char* dropMarker(char* s) {
  if ((s[0] == '-' || s[0] == '*') && s[1] == ' ') return trim(s + 2);
  if (static_cast<unsigned char>(s[0]) == 0xE2 && static_cast<unsigned char>(s[1]) == 0x80 &&
      static_cast<unsigned char>(s[2]) == 0xA2 && s[3] == ' ')
    return trim(s + 4);
  int d = 0;
  while (s[d] >= '0' && s[d] <= '9' && d < 4) ++d;
  if (d > 0 && (s[d] == '.' || s[d] == ')') && s[d + 1] == ' ') return trim(s + d + 2);
  return s;
}

uint32_t next(uint32_t& state) {
  // xorshift32; never zero.
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

}  // namespace

void parse(char* text, Deck& out) {
  out = Deck{};
  int16_t section = -1;
  char* line = text;
  // A UTF-8 byte-order mark is not part of the first prompt.
  if (static_cast<unsigned char>(line[0]) == 0xEF && static_cast<unsigned char>(line[1]) == 0xBB &&
      static_cast<unsigned char>(line[2]) == 0xBF)
    line += 3;
  while (line && *line && out.count < kMaxPrompts) {
    char* nl = std::strchr(line, '\n');
    if (nl) *nl = '\0';
    char* s = trim(line);
    if (s[0] == '#' && s[1] == '#') {
      char* name = trim(s + 2);
      while (*name == '#') name = trim(name + 1);
      if (*name && out.sectionCount < kMaxSections) {
        out.sections[out.sectionCount] = name;
        section = static_cast<int16_t>(out.sectionCount++);
      }
    } else if (s[0] != '#' && s[0] != '\0') {
      s = dropMarker(s);
      if (*s) {
        out.prompt[out.count] = s;
        out.section[out.count] = section;
        ++out.count;
      }
    }
    line = nl ? nl + 1 : nullptr;
  }
}

void dealOrder(const Place& place, const int count, uint16_t* order) {
  for (int i = 0; i < count; ++i) order[i] = static_cast<uint16_t>(i);
  if (!place.shuffled) return;
  uint32_t state = place.seed ? place.seed : 1;
  for (int i = count - 1; i > 0; --i) {
    const int j = static_cast<int>(next(state) % static_cast<uint32_t>(i + 1));
    const uint16_t t = order[i];
    order[i] = order[j];
    order[j] = t;
  }
}

const Place* findPlace(const Places& places, const char* name) {
  for (int i = 0; i < places.n; ++i)
    if (std::strcmp(places.name[i], name) == 0) return &places.place[i];
  return nullptr;
}

Place& placeFor(Places& places, const char* name) {
  for (int i = 0; i < places.n; ++i)
    if (std::strcmp(places.name[i], name) == 0) return places.place[i];
  if (places.n == kMaxDecks) {
    // The oldest goes: shift everything down one.
    std::memmove(places.name[0], places.name[1], sizeof(places.name[0]) * (kMaxDecks - 1));
    std::memmove(&places.place[0], &places.place[1], sizeof(Place) * (kMaxDecks - 1));
    --places.n;
  }
  std::snprintf(places.name[places.n], kNameBytes, "%.*s", kNameBytes - 1, name);
  places.place[places.n] = Place{};
  return places.place[places.n++];
}

int serialize(const Places& places, char* out, const int size) {
  int used = std::snprintf(out, size, "last %s\n", places.last);
  if (used < 0 || used >= size) return -1;
  for (int i = 0; i < places.n; ++i) {
    const Place& p = places.place[i];
    const int n = std::snprintf(out + used, size - used, "%d %d %lu %s\n", p.pos, p.shuffled ? 1 : 0,
                                static_cast<unsigned long>(p.seed), places.name[i]);
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  return used;
}

void parsePlaces(const char* in, Places& out) {
  out = Places{};
  const char* p = in;
  while (p && *p) {
    const char* nl = std::strchr(p, '\n');
    const int len = nl ? static_cast<int>(nl - p) : static_cast<int>(std::strlen(p));
    char line[kNameBytes + 40];
    std::snprintf(line, sizeof(line), "%.*s", len, p);
    if (std::strncmp(line, "last ", 5) == 0) {
      std::snprintf(out.last, kNameBytes, "%.*s", kNameBytes - 1, line + 5);
    } else if (out.n < kMaxDecks) {
      char* end = nullptr;
      const long pos = std::strtol(line, &end, 10);
      const char* q = end;
      const long shuffled = std::strtol(q, &end, 10);
      q = end;
      const unsigned long seed = std::strtoul(q, &end, 10);
      if (end != q && *end == ' ' && end[1] && pos >= -1 && pos < kMaxPrompts) {
        std::snprintf(out.name[out.n], kNameBytes, "%.*s", kNameBytes - 1, end + 1);
        out.place[out.n].pos = static_cast<int16_t>(pos);
        out.place[out.n].shuffled = shuffled != 0;
        out.place[out.n].seed = seed ? static_cast<uint32_t>(seed) : 1;
        ++out.n;
      }
    }
    p = nl ? nl + 1 : nullptr;
  }
}

const char kExampleName[] = "Getting started.txt";

const char kExampleDeck[] =
    "# This is a Prompts deck: a plain text file in the /prompts folder.\n"
    "# Each line is one prompt. Lines starting with # are notes like this one,\n"
    "# and a line starting with ## begins a section. Copy files here over\n"
    "# File Transfer, or write them on your computer and put them on the card.\n"
    "\n"
    "## Opening\n"
    "Who are you, and what did you leave behind to be here?\n"
    "Describe the place where this begins using only three things you can touch.\n"
    "Someone is waiting for news from you. Who, and what will you tell them?\n"
    "\n"
    "## The road\n"
    "A stranger offers help and asks for something small in return. What?\n"
    "You find a thing that should not be here. What is it, and who lost it?\n"
    "An old promise catches up with you. Do you keep it?\n"
    "The weather turns. What do you do to stay warm, and what does it cost?\n"
    "You overhear your own name. Who is speaking, and what do they say?\n"
    "\n"
    "## Turning points\n"
    "Something you trusted fails you. Write how you learn of it.\n"
    "You are offered the thing you came for, but not in the way you wanted.\n"
    "A small kindness changes your mind about someone. Who?\n"
    "\n"
    "## Endings\n"
    "What do you carry away from this that you did not have before?\n"
    "Write one sentence you would want someone to read about all of this.\n";

}  // namespace prompts
