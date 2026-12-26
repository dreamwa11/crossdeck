#include "TabletopCore.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace tabletop {

namespace {

const char* const kMajorNames[kMajors] = {
    "THE FOOL",       "THE MAGICIAN", "THE HIGH PRIESTESS", "THE EMPRESS", "THE EMPEROR",      "THE HIEROPHANT",
    "THE LOVERS",     "THE CHARIOT",  "STRENGTH",           "THE HERMIT",  "WHEEL OF FORTUNE", "JUSTICE",
    "THE HANGED MAN", "DEATH",        "TEMPERANCE",         "THE DEVIL",   "THE TOWER",        "THE STAR",
    "THE MOON",       "THE SUN",      "JUDGEMENT",          "THE WORLD"};
const char* const kRoman[kMajors] = {"0",  "I",   "II",   "III", "IV", "V",   "VI",   "VII",   "VIII", "IX", "X",
                                     "XI", "XII", "XIII", "XIV", "XV", "XVI", "XVII", "XVIII", "XIX",  "XX", "XXI"};
const char* const kRankWords[14] = {"ACE",   "TWO",  "THREE", "FOUR", "FIVE",   "SIX",   "SEVEN",
                                    "EIGHT", "NINE", "TEN",   "PAGE", "KNIGHT", "QUEEN", "KING"};
const char* const kRankShort[13] = {"A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};
const char* const kPlayingRanks[13] = {"ACE",   "TWO",  "THREE", "FOUR", "FIVE",  "SIX", "SEVEN",
                                       "EIGHT", "NINE", "TEN",   "JACK", "QUEEN", "KING"};
const char* const kTarotSuits[4] = {"WANDS", "CUPS", "SWORDS", "PENTACLES"};
const char* const kPlayingSuits[4] = {"SPADES", "HEARTS", "DIAMONDS", "CLUBS"};
constexpr int kMaxTotal = 100 * kMaxDice;  // what the save has room for in an earlier total
constexpr int kSides[kDieKinds] = {4, 6, 8, 10, 12, 20, 100};

void fill(Table& t, Deck& deck, const bool tarot) {
  int first = 0;
  if (tarot) {
    first = t.arcana == Arcana::Minor ? kMajors : 0;
    const int last = t.arcana == Arcana::Major ? kMajors : kTarotCards;
    deck.size = static_cast<uint8_t>(last - first);
  } else {
    deck.size = static_cast<uint8_t>(kPlayingCards + (t.jokers ? kJokers : 0));
  }
  for (int i = 0; i < deck.size; ++i) deck.order[i] = static_cast<uint8_t>(first + i);
  for (int i = deck.size - 1; i > 0; --i) {
    const int j = t.rng.below(i + 1);
    const uint8_t c = deck.order[i];
    deck.order[i] = deck.order[j];
    deck.order[j] = c;
  }
  deck.left = deck.size;
}

void remember(Deck& deck, const Drawn& d) {
  if (deck.historyLen == kHistory) {
    std::memmove(deck.history, deck.history + 1, sizeof(Drawn) * (kHistory - 1));
    --deck.historyLen;
  }
  deck.history[deck.historyLen++] = d;
}

// Small reader for parse: the next integer, or false.
bool num(const char*& p, long& out) {
  char* end = nullptr;
  out = std::strtol(p, &end, 10);
  if (end == p) return false;
  p = end;
  return true;
}

int writeDeck(const Deck& d, char* out, int size) {
  int used = std::snprintf(out, size, "%d %d %d %d", d.size, d.left, d.shown, d.back);
  if (used < 0 || used >= size) return -1;
  for (int i = 0; i < d.left; ++i) {
    const int n = std::snprintf(out + used, size - used, " %d", d.order[i]);
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  for (int i = 0; i < d.shown; ++i) {
    const int n = std::snprintf(out + used, size - used, " %d", d.current[i].id * 2 + (d.current[i].reversed ? 1 : 0));
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  int n = std::snprintf(out + used, size - used, " %d", d.historyLen);
  if (n < 0 || n >= size - used) return -1;
  used += n;
  for (int i = 0; i < d.historyLen; ++i) {
    n = std::snprintf(out + used, size - used, " %d", d.history[i].id * 2 + (d.history[i].reversed ? 1 : 0));
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  return used;
}

bool readDeck(const char*& p, Deck& d, const int maxSize, const bool hasBack) {
  long v[3];
  for (long& x : v)
    if (!num(p, x)) return false;
  long back = 0;
  if (hasBack && (!num(p, back) || back < 0 || back >= kBacks)) return false;
  d.back = static_cast<uint8_t>(back);
  // Any count up to a spread is on the table: a spread drawn from the last
  // one or two cards of the deck leaves that many.
  if (v[0] < 1 || v[0] > maxSize || v[1] < 0 || v[1] > v[0] || v[2] < 0 || v[2] > kSpread) return false;
  d.size = static_cast<uint8_t>(v[0]);
  d.left = static_cast<uint8_t>(v[1]);
  d.shown = static_cast<uint8_t>(v[2]);
  long c;
  for (int i = 0; i < d.left; ++i) {
    if (!num(p, c) || c < 0 || c >= maxSize) return false;
    d.order[i] = static_cast<uint8_t>(c);
  }
  for (int i = 0; i < d.shown; ++i) {
    if (!num(p, c) || c < 0 || c >= 2 * maxSize) return false;
    d.current[i] = Drawn{static_cast<uint8_t>(c / 2), (c & 1) != 0};
  }
  long h;
  if (!num(p, h) || h < 0 || h > kHistory) return false;
  d.historyLen = static_cast<uint8_t>(h);
  for (int i = 0; i < d.historyLen; ++i) {
    if (!num(p, c) || c < 0 || c >= 2 * maxSize) return false;
    d.history[i] = Drawn{static_cast<uint8_t>(c / 2), (c & 1) != 0};
  }
  return true;
}

}  // namespace

int sidesOf(const Die die) {
  const int code = static_cast<int>(die);
  if (code < kDieKinds) return kSides[code];
  if (die == Die::Fate) return 3;
  if (die == Die::D66) return 36;
  return code - kSizedDie;
}

Die dieOf(const int sides) {
  for (int k = 0; k < kDieKinds; ++k)
    if (kSides[k] == sides) return static_cast<Die>(k);
  return static_cast<Die>(kSizedDie + sides);
}

bool isDie(const int code) {
  if (code >= 0 && code <= static_cast<int>(Die::D66)) return true;
  const int sides = code - kSizedDie;
  return sides >= kMinSides && sides <= kMaxSides && sides != 66 && dieOf(sides) == static_cast<Die>(code);
}

bool addsUp(const Die die) { return die != Die::Fate && die != Die::D66; }

void dieName(const Die die, char* out) {
  if (die == Die::Fate)
    std::snprintf(out, kDieNameBytes, "dF");
  else
    std::snprintf(out, kDieNameBytes, "d%u", die == Die::D66 ? 66u : static_cast<unsigned>(sidesOf(die)) % 10000u);
}

void faceText(const Die die, const int value, char* out) {
  const unsigned v = static_cast<unsigned>(value) % 10000u;
  if (die == Die::Fate)
    std::snprintf(out, kDieNameBytes, "%s", value == 1 ? "-" : value == 3 ? "+" : "0");
  else
    std::snprintf(out, kDieNameBytes, "%u", die == Die::D66 ? ((v - 1) / 6 + 1) * 10 % 100 + (v - 1) % 6 + 1 : v);
}

void start(Table& t, const uint32_t seed) {
  t = Table{};
  t.rng.seed(seed);
  shuffle(t, t.cards, false);
  shuffle(t, t.tarot, true);
  addDie(t.dice, Die::D6);
  addDie(t.dice, Die::D6);
}

void shuffle(Table& t, Deck& deck, const bool tarot) {
  deck.shown = 0;
  deck.historyLen = 0;
  // Tarot always wears the rays; playing cards get the diamonds or the chevrons.
  deck.back = static_cast<uint8_t>(tarot ? kTarotBack : t.rng.below(kTarotBack));
  fill(t, deck, tarot);
}

int draw(Table& t, Deck& deck, int n, const bool tarot) {
  if (n > kSpread) n = kSpread;
  if (n > deck.left) n = deck.left;
  if (n <= 0) return 0;
  for (int i = 0; i < deck.shown; ++i) remember(deck, deck.current[i]);
  for (int i = 0; i < n; ++i) {
    Drawn d;
    d.id = deck.order[--deck.left];
    d.reversed = tarot && t.reversals && t.rng.below(2) == 1;
    deck.current[i] = d;
  }
  deck.shown = static_cast<uint8_t>(n);
  return n;
}

bool addDie(Dice& d, const Die die) {
  if (d.count >= kMaxDice) return false;
  d.pick[d.count] = static_cast<uint16_t>(die);
  d.value[d.count] = 0;
  ++d.count;
  d.rolled = false;
  return true;
}

void removeDie(Dice& d, const int slot) {
  if (slot < 0 || slot >= d.count) return;
  std::memmove(d.pick + slot, d.pick + slot + 1, sizeof(d.pick[0]) * static_cast<size_t>(d.count - slot - 1));
  std::memmove(d.value + slot, d.value + slot + 1, sizeof(d.value[0]) * static_cast<size_t>(d.count - slot - 1));
  --d.count;
  if (d.count == 0) d.rolled = false;
}

void clearDice(Dice& d) {
  d.count = 0;
  d.rolled = false;
}

void roll(Table& t) {
  Dice& d = t.dice;
  if (d.count == 0) return;
  if (d.rolled) {
    // The last result joins the earlier totals before the new one replaces it.
    if (d.totalsLen == kRollHistory) {
      std::memmove(d.totals, d.totals + 1, sizeof(uint16_t) * (kRollHistory - 1));
      --d.totalsLen;
    }
    const int sum = total(d);
    d.totals[d.totalsLen++] = static_cast<uint16_t>(sum < kMaxTotal ? sum : kMaxTotal);
  }
  for (int i = 0; i < d.count; ++i) {
    d.value[i] = static_cast<uint16_t>(1 + t.rng.below(sidesOf(static_cast<Die>(d.pick[i]))));
  }
  d.rolled = true;
}

int total(const Dice& d) {
  int sum = 0;
  for (int i = 0; i < d.count; ++i)
    if (addsUp(static_cast<Die>(d.pick[i]))) sum += d.value[i];
  return sum;
}

void resizeDie(Table& t, const int by) {
  int v = t.dieSize + by;
  if (v == 66) v += by < 0 ? -1 : 1;
  t.dieSize = static_cast<uint16_t>(v < kMinSides ? kMinSides : v > kMaxSides ? kMaxSides : v);
}

namespace {
// Adds `s` whole, or not at all.
bool put(char* out, const int size, int& used, const char* s) {
  const int n = static_cast<int>(std::strlen(s));
  if (used + n >= size) return false;
  std::memcpy(out + used, s, static_cast<size_t>(n) + 1);
  used += n;
  return true;
}

// The kinds in the pool, smallest first, then the dF and the d66.
int kindsOf(const Dice& d, uint16_t (&kind)[kMaxDice]) {
  const auto order = [](const int code) {
    return addsUp(static_cast<Die>(code)) ? sidesOf(static_cast<Die>(code)) : kMaxSides + code;
  };
  int n = 0;
  for (int i = 0; i < d.count; ++i) {
    int at = 0;
    while (at < n && order(kind[at]) < order(d.pick[i])) ++at;
    if (at < n && kind[at] == d.pick[i]) continue;
    for (int k = n++; k > at; --k) kind[k] = kind[k - 1];
    kind[at] = d.pick[i];
  }
  return n;
}

int countOf(const Dice& d, const int kind) {
  int n = 0;
  for (int i = 0; i < d.count; ++i) n += d.pick[i] == kind ? 1 : 0;
  return n;
}

// Which kind part `i` is, or -1 for the dice that add up.
int partKind(const Dice& d, const bool totals, int i) {
  uint16_t kind[kMaxDice];
  const int n = kindsOf(d, kind);
  if (!totals) return kind[i];
  int plain = 0;
  while (plain < n && addsUp(static_cast<Die>(kind[plain]))) ++plain;
  if (plain) --i;
  return i < 0 ? -1 : kind[plain + i];
}

void writeFormula(const Dice& d, const bool plainOnly, char* out, const int size) {
  uint16_t kind[kMaxDice];
  const int n = kindsOf(d, kind);
  int used = 0;
  out[0] = '\0';
  for (int k = 0; k < n; ++k) {
    const Die die = static_cast<Die>(kind[k]);
    if (plainOnly && !addsUp(die)) continue;
    char name[kDieNameBytes];
    char part[24];
    dieName(die, name);
    std::snprintf(part, sizeof(part), "%s%d%s", used ? " + " : "", countOf(d, kind[k]), name);
    if (!put(out, size, used, part)) return;
  }
}
}  // namespace

int groups(const Dice& d, const bool totals) {
  uint16_t kind[kMaxDice];
  const int n = kindsOf(d, kind);
  if (!totals) return n;
  int plain = 0;
  while (plain < n && addsUp(static_cast<Die>(kind[plain]))) ++plain;
  return n - plain + (plain ? 1 : 0);
}

void groupValue(const Dice& d, const bool totals, const int i, const char* space, char* out, const int size) {
  const int kind = partKind(d, totals, i);
  if (kind < 0) {
    std::snprintf(out, size, "%d", total(d));
    return;
  }
  const Die die = static_cast<Die>(kind);
  int used = 0;
  int sum = 0;
  out[0] = '\0';
  for (int k = 0; k < d.count; ++k) {
    if (d.pick[k] != kind) continue;
    sum += d.value[k] - 2;
    if (totals && die == Die::Fate) continue;
    char part[16];
    char face[kDieNameBytes];
    faceText(die, d.value[k], face);
    std::snprintf(part, sizeof(part), "%s%s", used ? space : "", face);
    if (!put(out, size, used, part)) return;
  }
  if (totals && die == Die::Fate) std::snprintf(out, size, sum > 0 ? "+%d" : "%d", sum);
}

void groupName(const Dice& d, const bool totals, const int i, char* out, const int size) {
  const int kind = partKind(d, totals, i);
  if (kind < 0) {
    writeFormula(d, true, out, size);
    return;
  }
  char name[kDieNameBytes];
  dieName(static_cast<Die>(kind), name);
  const int n = countOf(d, kind);
  if (n > 1)
    std::snprintf(out, size, "%d%s", n, name);
  else
    std::snprintf(out, size, "%s", name);
}

void result(const Dice& d, const bool totals, char* out, const int size) {
  const int n = groups(d, totals);
  int used = 0;
  out[0] = '\0';
  for (int i = 0; i < n; ++i) {
    char part[kFacesBytes];
    groupValue(d, totals, i, " ", part, sizeof(part));
    if (i && !put(out, size, used, " | ")) return;
    if (!put(out, size, used, part)) return;
  }
}

void formula(const Dice& d, char* out, const int size) { writeFormula(d, false, out, size); }

const char* majorName(const int n) { return kMajorNames[(n % kMajors + kMajors) % kMajors]; }
const char* roman(const int n) { return kRoman[(n % kMajors + kMajors) % kMajors]; }
const char* rankWord(const int rank) { return kRankWords[(rank - 1 + 14) % 14]; }
const char* rankShort(const int rank) { return kRankShort[(rank - 1 + 13) % 13]; }
const char* tarotSuitName(const int suit) { return kTarotSuits[suit & 3]; }
const char* playingSuitName(const int suit) { return kPlayingSuits[suit & 3]; }

void cardName(const uint8_t id, const bool tarot, char* out, const int size) {
  if (tarot) {
    if (isMajor(id)) {
      std::snprintf(out, size, "%s", majorName(id));
    } else {
      std::snprintf(out, size, "%s OF %s", rankWord(tarotRank(id)), tarotSuitName(tarotSuit(id)));
    }
    return;
  }
  if (isJoker(id)) {
    std::snprintf(out, size, "JOKER");
    return;
  }
  std::snprintf(out, size, "%s OF %s", kPlayingRanks[playingRank(id) - 1], playingSuitName(playingSuit(id)));
}

// T4 seed jokers reversals spread arcana (T3 has no oracle, T2 no arcana, T1 no card backs)
// <cards deck>
// <tarot deck>
// count picks... rolled values... totalsLen totals...
// <oracle>
void hpAdd(HitPoints& h, const int which, const int delta) {
  if (which < 0 || which >= kCounters || delta == 0) return;
  int v = h.value[which] + delta;
  v = v < -kHpMax ? -kHpMax : v > kHpMax ? kHpMax : v;
  const int moved = v - h.value[which];
  h.value[which] = static_cast<int16_t>(v);
  if (which != 0 || moved == 0) return;
  if (h.changes == kHpChanges) {
    for (int i = 1; i < kHpChanges; ++i) h.change[i - 1] = h.change[i];
    --h.changes;
  }
  h.change[h.changes++] = static_cast<int16_t>(moved);
}

void hpReset(HitPoints& h) {
  for (int i = 0; i < kCounters; ++i) h.value[i] = h.start[i];
  h.changes = 0;
}

void hpName(HitPoints& h, const int which, const char* name) {
  if (which < 0 || which >= kCounters) return;
  int n = 0;
  for (const char* c = name ? name : ""; *c && n < kHpNameBytes - 1; ++c) {
    const unsigned char u = static_cast<unsigned char>(*c);
    if (u < 0x20 || u == 0x7F) continue;  // no line breaks or tabs: the save is line-based
    h.name[which][n++] = *c;
  }
  // Never end on part of a multi-byte character. Only the last one can be cut
  // short, including right after its lead byte: find where it starts, and
  // drop it if it has fewer bytes than that lead byte says.
  if (n > 0) {
    int lead = n - 1;
    while (lead > 0 && (static_cast<unsigned char>(h.name[which][lead]) & 0xC0) == 0x80) --lead;
    const unsigned char b = static_cast<unsigned char>(h.name[which][lead]);
    const int need = b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : b >= 0xC0 ? 2 : 1;
    if (n - lead < need) n = lead;
  }
  while (n > 0 && h.name[which][n - 1] == ' ') --n;
  h.name[which][n] = '\0';
}

void hpResetOne(HitPoints& h, const int which) {
  if (which < 0 || which >= kCounters) return;
  h.value[which] = h.start[which];
  if (which == 0) h.changes = 0;
}

void hpStart(HitPoints& h, const int which, const int start) {
  if (which < 0 || which >= kCounters || start < 1 || start > kHpMax) return;
  h.start[which] = static_cast<int16_t>(start);
  h.value[which] = static_cast<int16_t>(start);
  if (which == 0) h.changes = 0;
}

const char* const* clockNames(int& n) {
  static const char* const kNames[] = {"DANGER", "ALARM",   "PURSUIT", "RITUAL", "DEADLINE", "RIVAL",
                                       "STORM",  "PROJECT", "SIEGE",   "PLAGUE", "ESCAPE",   "SECRET"};
  n = static_cast<int>(sizeof(kNames) / sizeof(kNames[0]));
  return kNames;
}

const char* const* trackNames(int& n) {
  static const char* const kNames[] = {"VOW",        "JOURNEY", "FIGHT",   "BOND", "QUEST",  "DISCOVERY",
                                       "EXPEDITION", "DEBT",    "PROJECT", "TASK", "PROMISE"};
  n = static_cast<int>(sizeof(kNames) / sizeof(kNames[0]));
  return kNames;
}

const char* rankName(const Rank rank) {
  switch (rank) {
    case Rank::Troublesome:
      return "TROUBLESOME";
    case Rank::Dangerous:
      return "DANGEROUS";
    case Rank::Formidable:
      return "FORMIDABLE";
    case Rank::Extreme:
      return "EXTREME";
    case Rank::Plain:
      return "PLAIN";
    default:
      return "EPIC";
  }
}

int ticksFor(const Rank rank) {
  switch (rank) {
    case Rank::Troublesome:
      return 12;
    case Rank::Dangerous:
      return 8;
    case Rank::Formidable:
    case Rank::Plain:
      return 4;
    case Rank::Extreme:
      return 2;
    default:
      return 1;
  }
}

int stepCount(const Rank rank) {
  const int ticks = ticksFor(rank);
  return ticks >= 4 ? ticks / 4 : ticks;
}

const char* stepUnit(const Rank rank) {
  const int ticks = ticksFor(rank);
  if (ticks >= 4) return ticks == 4 ? "BOX" : "BOXES";
  return ticks == 1 ? "TICK" : "TICKS";
}

namespace {
constexpr int kFirstPlainName = 8;    // PROJECT
constexpr int kFirstTrackNames = 10;  // as many as every version knows
int roomIn(const Tracker& k) { return k.kind == TrackKind::Clock ? k.size : k.length * 4; }
int shortest(const Tracker& k) { return k.filled ? (k.filled + 3) / 4 : 1; }
}  // namespace

bool addTracker(Trackers& t, const TrackKind kind, const Rank rank) {
  if (t.n >= kTrackers) return false;
  Tracker k;
  k.kind = kind;
  k.size = kind == TrackKind::Clock ? 4 : static_cast<uint8_t>(rank);
  // A name not already on screen, if there is one. A plain track looks from
  // PROJECT on first, past Ironsworn's.
  int names = 0;
  kind == TrackKind::Clock ? clockNames(names) : trackNames(names);
  const int first = isPlain(k) ? kFirstPlainName : 0;
  for (int at = 0; at < names; ++at) {
    const int c = (first + at) % names;
    bool used = false;
    for (int i = 0; i < t.n; ++i) used = used || (t.item[i].kind == kind && t.item[i].name == c);
    if (!used) {
      k.name = static_cast<uint8_t>(c);
      break;
    }
  }
  t.item[t.n++] = k;
  return true;
}

bool removeTracker(Trackers& t, const int i) {
  if (i < 0 || i >= t.n) return false;
  for (int k = i + 1; k < t.n; ++k) t.item[k - 1] = t.item[k];
  --t.n;
  return true;
}

bool isFull(const Tracker& k) { return k.filled >= roomIn(k); }
bool hasRoll(const Tracker& k) { return k.kind == TrackKind::Track && !isPlain(k) && k.length == kTrackBoxes; }
bool canRoll(const Tracker& k) { return hasRoll(k) && k.filled >= 4; }
bool canStretch(const Tracker& k) { return k.kind == TrackKind::Track && shortest(k) < kTrackBoxes; }

bool stretchTrack(Trackers& t, const int i, const int dir) {
  if (i < 0 || i >= t.n || dir == 0 || !canStretch(t.item[i])) return false;
  Tracker& k = t.item[i];
  const int least = shortest(k);
  const int to = k.length + (dir > 0 ? 1 : -1);
  k.length = static_cast<uint8_t>(to > kTrackBoxes ? least : to < least ? kTrackBoxes : to);
  k.result = Progress::None;
  return true;
}

namespace {
// So many slices or ticks more, or less, within what there is room for.
bool move(Tracker& k, const int by) {
  const int max = roomIn(k);
  int v = k.filled + by;
  v = v < 0 ? 0 : v > max ? max : v;
  if (v == k.filled) return false;
  k.filled = static_cast<uint8_t>(v);
  k.result = Progress::None;
  return true;
}
}  // namespace

bool tickTracker(Trackers& t, const int i, const int dir) {
  if (i < 0 || i >= t.n || dir == 0) return false;
  Tracker& k = t.item[i];
  const int step = k.kind == TrackKind::Clock ? 1 : ticksFor(static_cast<Rank>(k.size));
  return move(k, dir > 0 ? step : -step);
}

bool adjustTrack(Trackers& t, const int i, const int ticks) {
  if (i < 0 || i >= t.n || t.item[i].kind != TrackKind::Track) return false;
  return move(t.item[i], ticks);
}

void cycleSize(Trackers& t, const int i) {
  if (i < 0 || i >= t.n) return;
  Tracker& k = t.item[i];
  if (k.kind == TrackKind::Clock) {
    k.size = k.size == 4 ? 6 : k.size == 6 ? 8 : 4;
    if (k.filled > k.size) k.filled = k.size;
  } else {
    k.size = static_cast<uint8_t>((k.size + 1) % static_cast<int>(Rank::Count));
    if (isPlain(k)) k.result = Progress::None;
  }
}

void cycleName(Trackers& t, const int i) {
  if (i < 0 || i >= t.n) return;
  int n = 0;
  t.item[i].kind == TrackKind::Clock ? clockNames(n) : trackNames(n);
  t.item[i].name = static_cast<uint8_t>((t.item[i].name + 1) % n);
}

// Ironsworn's progress move: the full boxes against two challenge dice.
void progressRoll(Trackers& t, Rng& rng, const int i) {
  if (i < 0 || i >= t.n || !canRoll(t.item[i])) return;
  Tracker& k = t.item[i];
  k.dice[0] = static_cast<uint8_t>(rng.below(10) + 1);
  k.dice[1] = static_cast<uint8_t>(rng.below(10) + 1);
  const int score = k.filled / 4;
  const int beat = (score > k.dice[0] ? 1 : 0) + (score > k.dice[1] ? 1 : 0);
  k.result = beat == 2 ? Progress::Strong : beat == 1 ? Progress::Weak : Progress::Miss;
}

int serialize(const Table& t, char* out, const int size) {
  int used = std::snprintf(out, size, "T4 %lu %d %d %d %d\n", static_cast<unsigned long>(t.rng.s), t.jokers ? 1 : 0,
                           t.reversals ? 1 : 0, t.spread ? 1 : 0, static_cast<int>(t.arcana));
  if (used < 0 || used >= size) return -1;
  for (const Deck* d : {&t.cards, &t.tarot}) {
    const int n = writeDeck(*d, out + used, size - used - 1);
    if (n < 0) return -1;
    used += n;
    out[used++] = '\n';
    out[used] = '\0';
  }
  // The dice of the row only, as every version reads them; the X line at the end
  // has them all.
  Dice d;
  d.totalsLen = t.dice.totalsLen;
  std::memcpy(d.totals, t.dice.totals, sizeof(d.totals));
  for (int i = 0; i < t.dice.count; ++i) {
    if (t.dice.pick[i] >= kDieKinds) continue;
    d.pick[d.count] = t.dice.pick[i];
    d.value[d.count++] = t.dice.value[i];
  }
  d.rolled = t.dice.rolled && d.count > 0;
  int n = std::snprintf(out + used, size - used, "%d", d.count);
  if (n < 0 || n >= size - used) return -1;
  used += n;
  for (int i = 0; i < d.count; ++i) {
    n = std::snprintf(out + used, size - used, " %d", d.pick[i]);
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  n = std::snprintf(out + used, size - used, " %d", d.rolled ? 1 : 0);
  if (n < 0 || n >= size - used) return -1;
  used += n;
  for (int i = 0; d.rolled && i < d.count; ++i) {
    n = std::snprintf(out + used, size - used, " %d", d.value[i]);
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  n = std::snprintf(out + used, size - used, " %d", d.totalsLen);
  if (n < 0 || n >= size - used) return -1;
  used += n;
  for (int i = 0; i < d.totalsLen; ++i) {
    n = std::snprintf(out + used, size - used, " %d", d.totals[i]);
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  n = std::snprintf(out + used, size - used, "\n");
  if (n < 0 || n >= size - used) return -1;
  used += n;
  n = serializeOracle(t.oracle, out + used, size - used);
  if (n < 0) return -1;
  used += n;
  // Hit points last, so a file from before them still parses.
  const HitPoints& h = t.hp;
  n = std::snprintf(out + used, size - used, "I %d %d %d %d %d %d %d %d", h.shown, h.value[0], h.value[1], h.value[2],
                    h.start[0], h.start[1], h.start[2], h.changes);
  if (n < 0 || n >= size - used) return -1;
  used += n;
  for (int i = 0; i < h.changes; ++i) {
    n = std::snprintf(out + used, size - used, " %d", h.change[i]);
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  n = std::snprintf(out + used, size - used, "\n");
  if (n < 0 || n >= size - used) return -1;
  used += n;
  // Then the clocks and tracks, one line, likewise optional.
  const Trackers& k = t.trackers;
  n = std::snprintf(out + used, size - used, "C %d", k.n);
  if (n < 0 || n >= size - used) return -1;
  used += n;
  for (int i = 0; i < k.n; ++i) {
    const Tracker& c = k.item[i];
    n = std::snprintf(out + used, size - used, " %d %d %d %d %d %d %d", static_cast<int>(c.kind), c.size, c.filled,
                      oldName(c), static_cast<int>(c.result), c.dice[0], c.dice[1]);
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  n = std::snprintf(out + used, size - used, "\n");
  if (n < 0 || n >= size - used) return -1;
  used += n;
  // The counters' names, last and optional: each as its length, a colon and
  // the bytes, so a name may hold spaces.
  n = std::snprintf(out + used, size - used, "N");
  if (n < 0 || n >= size - used) return -1;
  used += n;
  for (int i = 0; i < kCounters; ++i) {
    n = std::snprintf(out + used, size - used, " %d:%s", static_cast<int>(std::strlen(h.name[i])), h.name[i]);
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  n = std::snprintf(out + used, size - used, "\n");
  if (n < 0 || n >= size - used) return -1;
  used += n;
  // What the trackers' line had no room for, if anything.
  n = writeTrackExtras(t.trackers, out + used, size - used);
  if (n < 0) return -1;
  used += n;
  // Last, and only when the row's dice are not all there is to say: every die,
  // and More dice's size.
  const Dice& all = t.dice;
  if (d.count == all.count && t.dieSize == kFirstSize) return used;
  n = std::snprintf(out + used, size - used, "X %d %d %d", t.dieSize, all.rolled ? 1 : 0, all.count);
  if (n < 0 || n >= size - used) return -1;
  used += n;
  for (int i = 0; i < all.count; ++i) {
    n = std::snprintf(out + used, size - used, " %d %d", all.pick[i], all.rolled ? all.value[i] : 0);
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  n = std::snprintf(out + used, size - used, "\n");
  if (n < 0 || n >= size - used) return -1;
  return used + n;
}

// The line with every die, if the file has one; a bad line leaves the row's.
void parseDice(const char* in, Table& t) {
  const char* p = std::strchr(in, '\n');
  while (p && std::strncmp(p, "\nX ", 3) != 0) p = std::strchr(p + 1, '\n');
  if (!p) return;
  p += 3;
  long size, rolled, count;
  if (!num(p, size) || size < kMinSides || size > kMaxSides || size == 66) return;
  if (!num(p, rolled) || rolled < 0 || rolled > 1 || !num(p, count) || count < 0 || count > kMaxDice) return;
  Dice d = t.dice;
  for (int i = 0; i < count; ++i) {
    long kind, value;
    if (!num(p, kind) || !num(p, value) || kind < 0 || kind > kSizedDie + kMaxSides || !isDie(kind)) return;
    if (value < rolled || value > (rolled ? sidesOf(static_cast<Die>(kind)) : 0)) return;
    d.pick[i] = static_cast<uint16_t>(kind);
    d.value[i] = static_cast<uint16_t>(value);
  }
  d.count = static_cast<uint8_t>(count);
  d.rolled = rolled == 1 && count > 0;
  t.dice = d;
  t.dieSize = static_cast<uint16_t>(size);
}

// The counters' names line, if the file has one.
void parseNames(const char*& p, HitPoints& out) {
  while (*p == ' ' || *p == '\n') ++p;
  if (*p != 'N') return;
  ++p;
  char names[kCounters][kHpNameBytes] = {};
  for (int i = 0; i < kCounters; ++i) {
    long len;
    if (!num(p, len) || len < 0 || len >= kHpNameBytes || *p != ':') return;
    ++p;
    for (int k = 0; k < len; ++k) {
      if (p[k] == '\0' || p[k] == '\n') return;
    }
    std::memcpy(names[i], p, static_cast<size_t>(len));
    p += len;
  }
  for (int i = 0; i < kCounters; ++i) hpName(out, i, names[i]);
}

// The clocks-and-tracks line, if the file has one; a bad line keeps none.
void parseTrackers(const char*& p, Trackers& out) {
  while (*p == ' ' || *p == '\n') ++p;
  if (*p != 'C') return;
  ++p;
  Trackers t;
  long n;
  if (!num(p, n) || n < 0 || n > kTrackers) return;
  int clocks = 0;
  int tracks = 0;
  clockNames(clocks);
  trackNames(tracks);
  for (int i = 0; i < n; ++i) {
    long v[7];
    for (long& x : v)
      if (!num(p, x)) return;
    Tracker& c = t.item[i];
    if (v[0] < 0 || v[0] > 1) return;
    c.kind = static_cast<TrackKind>(v[0]);
    const bool clock = c.kind == TrackKind::Clock;
    if (clock ? (v[1] != 4 && v[1] != 6 && v[1] != 8) : (v[1] < 0 || v[1] >= static_cast<long>(Rank::Count))) return;
    if (v[2] < 0 || v[2] > (clock ? v[1] : kTrackBoxes * 4)) return;
    if (v[3] < 0 || v[3] >= (clock ? clocks : tracks) || v[4] < 0 || v[4] > 3) return;
    if (v[5] < 0 || v[5] > 10 || v[6] < 0 || v[6] > 10) return;
    c.size = static_cast<uint8_t>(v[1]);
    c.filled = static_cast<uint8_t>(v[2]);
    c.name = static_cast<uint8_t>(v[3]);
    c.result = static_cast<Progress>(v[4]);
    c.dice[0] = static_cast<uint8_t>(v[5]);
    c.dice[1] = static_cast<uint8_t>(v[6]);
  }
  t.n = static_cast<uint8_t>(n);
  out = t;
}

// The hit-point line, if the file has one; a bad or missing line keeps the
// defaults. "I" holds three counters; "H", from before the third, two.
void parseHp(const char*& p, HitPoints& out) {
  while (*p == ' ' || *p == '\n') ++p;
  if (*p != 'H' && *p != 'I') return;
  const int k = *p == 'I' ? 3 : 2;
  ++p;
  HitPoints h;
  long v[8];
  const int need = 2 + 2 * k;
  for (int i = 0; i < need; ++i)
    if (!num(p, v[i])) return;
  for (int i = 1; i <= 2 * k; ++i)
    if (v[i] < -kHpMax || v[i] > kHpMax) return;
  for (int i = 0; i < k; ++i)
    if (v[1 + k + i] < 1) return;
  const long changes = v[need - 1];
  if (changes < 0 || changes > kHpChanges) return;
  // "H" kept 0 or 1 for whether the second was showing.
  const long shown = k == 3 ? v[0] : v[0] + 1;
  if (shown < 1 || shown > kCounters) return;
  h.shown = static_cast<uint8_t>(shown);
  for (int i = 0; i < k; ++i) {
    h.value[i] = static_cast<int16_t>(v[1 + i]);
    h.start[i] = static_cast<int16_t>(v[1 + k + i]);
  }
  h.changes = static_cast<uint8_t>(changes);
  for (int i = 0; i < h.changes; ++i) {
    long c;
    if (!num(p, c) || c < -2 * kHpMax || c > 2 * kHpMax) return;
    h.change[i] = static_cast<int16_t>(c);
  }
  out = h;
}

int oldName(const Tracker& k) {
  return k.kind == TrackKind::Track && k.name >= kFirstTrackNames ? kFirstTrackNames - 1 : k.name;
}

int writeTrackExtras(const Trackers& t, char* out, const int size) {
  bool any = false;
  for (int i = 0; i < t.n; ++i) any = any || t.item[i].length != kTrackBoxes || oldName(t.item[i]) != t.item[i].name;
  if (!any) return 0;
  int used = std::snprintf(out, size, "L");
  for (int i = 0; i < t.n && used < size; ++i)
    used += std::snprintf(out + used, size - used, " %d %d", t.item[i].length, t.item[i].name);
  if (used < size) used += std::snprintf(out + used, size - used, "\n");
  return used < size ? used : -1;
}

void readTrackExtras(const char* in, Trackers& t) {
  const char* p = std::strchr(in, '\n');
  while (p && std::strncmp(p, "\nL ", 3) != 0) p = std::strchr(p + 1, '\n');
  if (!p) return;
  p += 3;
  int names = 0;
  trackNames(names);
  Trackers to = t;
  for (int i = 0; i < t.n; ++i) {
    Tracker& k = to.item[i];
    long length, name;
    if (!num(p, length) || !num(p, name)) return;
    if (k.kind == TrackKind::Clock) continue;
    if (length < 1 || length > kTrackBoxes || k.filled > length * 4 || name < 0 || name >= names) return;
    k.length = static_cast<uint8_t>(length);
    k.name = static_cast<uint8_t>(name);
  }
  t = to;
}

bool parse(const char* in, Table& out) {
  // T3 is the same file without the oracle, T2 without the arcana, T1 without the card backs too.
  const bool hasOracle = std::strncmp(in, "T4 ", 3) == 0;
  const bool hasArcana = hasOracle || std::strncmp(in, "T3 ", 3) == 0;
  const bool hasBack = hasArcana || std::strncmp(in, "T2 ", 3) == 0;
  if (!hasBack && std::strncmp(in, "T1 ", 3) != 0) return false;
  const char* p = in + 3;
  Table t;
  long v[4];
  for (long& x : v)
    if (!num(p, x)) return false;
  t.rng.seed(static_cast<uint32_t>(static_cast<unsigned long>(v[0])));
  t.jokers = v[1] != 0;
  t.reversals = v[2] != 0;
  t.spread = v[3] != 0;
  if (hasArcana) {
    long a;
    if (!num(p, a) || a < 0 || a >= static_cast<long>(Arcana::Count)) return false;
    t.arcana = static_cast<Arcana>(a);
  }
  if (!readDeck(p, t.cards, kPlayingCards + kJokers, hasBack)) return false;
  if (!readDeck(p, t.tarot, kTarotCards, hasBack)) return false;
  if (t.cards.size != kPlayingCards && t.cards.size != kPlayingCards + kJokers) return false;
  const int tarotSize = t.arcana == Arcana::Major   ? kMajors
                        : t.arcana == Arcana::Minor ? kTarotCards - kMajors
                                                    : kTarotCards;
  if (t.tarot.size != tarotSize) return false;
  t.tarot.back = kTarotBack;
  if (t.cards.back == kTarotBack) t.cards.back = 0;
  long c;
  if (!num(p, c) || c < 0 || c > kMaxDice) return false;
  t.dice.count = static_cast<uint8_t>(c);
  for (int i = 0; i < t.dice.count; ++i) {
    long k;
    if (!num(p, k) || k < 0 || k >= kDieKinds) return false;
    t.dice.pick[i] = static_cast<uint16_t>(k);
  }
  long rolled;
  if (!num(p, rolled)) return false;
  t.dice.rolled = rolled != 0 && t.dice.count > 0;
  for (int i = 0; rolled && i < t.dice.count; ++i) {
    long k;
    if (!num(p, k) || k < 1 || k > sidesOf(static_cast<Die>(t.dice.pick[i]))) return false;
    t.dice.value[i] = static_cast<uint16_t>(k);
  }
  long h;
  if (!num(p, h) || h < 0 || h > kRollHistory) return false;
  t.dice.totalsLen = static_cast<uint8_t>(h);
  for (int i = 0; i < t.dice.totalsLen; ++i) {
    long k;
    if (!num(p, k) || k < 0 || k > kMaxTotal) return false;
    t.dice.totals[i] = static_cast<uint16_t>(k);
  }
  if (hasOracle && !parseOracle(p, t.oracle)) return false;
  if (hasOracle) parseHp(p, t.hp);
  if (hasOracle) parseTrackers(p, t.trackers);
  if (hasOracle) parseNames(p, t.hp);
  if (hasOracle) readTrackExtras(p, t.trackers);
  if (hasOracle) parseDice(p, t);
  out = t;
  return true;
}

}  // namespace tabletop
