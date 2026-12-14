// Hit Points for Dessen: up to three counters (you and two foes), each with a
// starting value and a name, and the first counter's latest changes. No
// screen and no Dessen calls, so the host tests compile it as it is.
//
// A port of CrossDeck's Tabletop HitPoints (src/apps_local/tabletop/
// TabletopCore): the same limits, names and start values, checked against it.
#ifndef HP_CORE_H
#define HP_CORE_H

#include <stdint.h>

#define HP_COUNTERS 3
#define HP_NAME_BYTES 17  // sixteen bytes and the end
#define HP_CHANGES 8
#define HP_MAX 999
#define HP_SAVE_MAGIC 0x48  // 'H'
#define HP_SAVE_VERSION 1

typedef struct {
  int16_t value[HP_COUNTERS];
  int16_t start[HP_COUNTERS];
  uint8_t shown;               // counters on screen: 1, 2 or 3
  int16_t change[HP_CHANGES];  // the first counter's, newest last
  uint8_t changes;
  char name[HP_COUNTERS][HP_NAME_BYTES];  // "" for the default
} hp_state;

static inline void hp_init(hp_state* h) {
  for (int i = 0; i < HP_COUNTERS; ++i) {
    h->value[i] = 20;
    h->start[i] = 20;
    for (int b = 0; b < HP_NAME_BYTES; ++b) h->name[i][b] = 0;
  }
  for (int i = 0; i < HP_CHANGES; ++i) h->change[i] = 0;
  h->shown = 1;
  h->changes = 0;
}

static inline const char* hp_default_name(int which) {
  static const char* const names[HP_COUNTERS] = {"You", "Foe", "Foe 2"};
  return which >= 0 && which < HP_COUNTERS ? names[which] : "";
}

static inline const char* hp_shown_name(const hp_state* h, int which) {
  return h->name[which][0] ? h->name[which] : hp_default_name(which);
}

// Add `delta`, held within +-999. The first counter remembers what moved.
static inline void hp_add(hp_state* h, int which, int delta) {
  if (which < 0 || which >= HP_COUNTERS || delta == 0) return;
  int v = h->value[which] + delta;
  v = v < -HP_MAX ? -HP_MAX : v > HP_MAX ? HP_MAX : v;
  const int moved = v - h->value[which];
  h->value[which] = (int16_t)v;
  if (which != 0 || moved == 0) return;
  if (h->changes == HP_CHANGES) {
    for (int i = 1; i < HP_CHANGES; ++i) h->change[i - 1] = h->change[i];
    --h->changes;
  }
  h->change[h->changes++] = (int16_t)moved;
}

// Every counter back to its start; the changes go.
static inline void hp_reset(hp_state* h) {
  for (int i = 0; i < HP_COUNTERS; ++i) h->value[i] = h->start[i];
  h->changes = 0;
}

static inline void hp_reset_one(hp_state* h, int which) {
  if (which < 0 || which >= HP_COUNTERS) return;
  h->value[which] = h->start[which];
  if (which == 0) h->changes = 0;
}

static inline void hp_set_start(hp_state* h, int which, int start) {
  if (which < 0 || which >= HP_COUNTERS || start < 1 || start > HP_MAX) return;
  h->start[which] = (int16_t)start;
  h->value[which] = (int16_t)start;
  if (which == 0) h->changes = 0;
}

// The usual starting values, in turn: the next after the counter's own, or
// the first when its own is not one of them.
static inline void hp_next_start(hp_state* h, int which) {
  static const int16_t starts[] = {10, 15, 20, 21, 25, 30, 40, 50};
  const int n = (int)(sizeof starts / sizeof starts[0]);
  if (which < 0 || which >= HP_COUNTERS) return;
  int next = 0;
  for (int i = 0; i < n; ++i)
    if (starts[i] == h->start[which]) next = (i + 1) % n;
  hp_set_start(h, which, starts[next]);
}

// One counter, two, three, one again.
static inline void hp_cycle_shown(hp_state* h) { h->shown = (uint8_t)(h->shown % HP_COUNTERS + 1); }

// Rename: printable bytes only, cut to fit without splitting a UTF-8
// character, trailing spaces dropped; "" brings the default back.
static inline void hp_name(hp_state* h, int which, const char* name, int len) {
  if (which < 0 || which >= HP_COUNTERS) return;
  char* out = h->name[which];
  int n = 0;
  for (int i = 0; name && i < len && name[i] && n < HP_NAME_BYTES - 1; ++i) {
    const unsigned char u = (unsigned char)name[i];
    if (u < 0x20 || u == 0x7F) continue;
    out[n++] = name[i];
  }
  // Only the last character can be cut short: find where it starts, and drop
  // it if it has fewer bytes than its lead byte says.
  if (n > 0) {
    int lead = n - 1;
    while (lead > 0 && ((unsigned char)out[lead] & 0xC0) == 0x80) --lead;
    const unsigned char b = (unsigned char)out[lead];
    const int need = b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : b >= 0xC0 ? 2 : 1;
    if (n - lead < need) n = lead;
  }
  while (n > 0 && out[n - 1] == ' ') --n;
  for (int b = n; b < HP_NAME_BYTES; ++b) out[b] = 0;
}

// "+5  -3  -1", newest last, or "No changes yet.". Returns the length.
static inline int hp_changes_line(const hp_state* h, char* out, int size) {
  int n = 0;
  if (size <= 0) return 0;
  if (!h->changes) {
    const char* none = "No changes yet.";
    while (*none && n < size - 1) out[n++] = *none++;
    out[n] = 0;
    return n;
  }
  for (int i = 0; i < h->changes; ++i) {
    char tmp[8];
    int t = 0, v = h->change[i];
    tmp[t++] = v < 0 ? '-' : '+';
    unsigned u = (unsigned)(v < 0 ? -v : v);
    char digits[6];
    int d = 0;
    do digits[d++] = (char)('0' + u % 10);
    while (u /= 10);
    while (d) tmp[t++] = digits[--d];
    if (n + (i ? 2 : 0) + t > size - 1) break;
    if (i) out[n++] = ' ', out[n++] = ' ';
    for (int k = 0; k < t; ++k) out[n++] = tmp[k];
  }
  out[n] = 0;
  return n;
}

// Save form: magic, version, then every field, little-endian.
#define HP_SAVE_BYTES (2 + HP_COUNTERS * 4 + 1 + HP_CHANGES * 2 + 1 + HP_COUNTERS * HP_NAME_BYTES)

static inline int hp_save(const hp_state* h, uint8_t* out, int size) {
  if (size < HP_SAVE_BYTES) return 0;
  int n = 0;
  out[n++] = HP_SAVE_MAGIC;
  out[n++] = HP_SAVE_VERSION;
  for (int i = 0; i < HP_COUNTERS; ++i) {
    out[n++] = (uint8_t)h->value[i], out[n++] = (uint8_t)((uint16_t)h->value[i] >> 8);
    out[n++] = (uint8_t)h->start[i], out[n++] = (uint8_t)((uint16_t)h->start[i] >> 8);
  }
  out[n++] = h->shown;
  for (int i = 0; i < HP_CHANGES; ++i)
    out[n++] = (uint8_t)h->change[i], out[n++] = (uint8_t)((uint16_t)h->change[i] >> 8);
  out[n++] = h->changes;
  for (int i = 0; i < HP_COUNTERS; ++i)
    for (int b = 0; b < HP_NAME_BYTES; ++b) out[n++] = (uint8_t)h->name[i][b];
  return n;
}

// Reads what hp_save wrote; anything out of range leaves `h` alone and
// returns 0, and the app starts fresh.
static inline int hp_load(hp_state* h, const uint8_t* in, int len) {
  if (len != HP_SAVE_BYTES || in[0] != HP_SAVE_MAGIC || in[1] != HP_SAVE_VERSION) return 0;
  hp_state t;
  int n = 2;
  for (int i = 0; i < HP_COUNTERS; ++i) {
    t.value[i] = (int16_t)(in[n] | in[n + 1] << 8), n += 2;
    t.start[i] = (int16_t)(in[n] | in[n + 1] << 8), n += 2;
    if (t.value[i] < -HP_MAX || t.value[i] > HP_MAX || t.start[i] < 1 || t.start[i] > HP_MAX) return 0;
  }
  t.shown = in[n++];
  if (t.shown < 1 || t.shown > HP_COUNTERS) return 0;
  for (int i = 0; i < HP_CHANGES; ++i) t.change[i] = (int16_t)(in[n] | in[n + 1] << 8), n += 2;
  t.changes = in[n++];
  if (t.changes > HP_CHANGES) return 0;
  for (int i = 0; i < HP_COUNTERS; ++i) {
    for (int b = 0; b < HP_NAME_BYTES; ++b) t.name[i][b] = (char)in[n++];
    if (t.name[i][HP_NAME_BYTES - 1]) return 0;  // must end
    for (int b = 0; t.name[i][b]; ++b)
      if ((unsigned char)t.name[i][b] < 0x20 || t.name[i][b] == 0x7F) return 0;
  }
  *h = t;
  return 1;
}

#endif
