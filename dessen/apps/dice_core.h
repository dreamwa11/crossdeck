// Dice for Dessen: a pool of up to twelve dice of seven kinds, rolled
// together, the total and the six totals before it. No screen and no Dessen
// calls, so the host tests compile it as it is.
//
// A port of CrossDeck's Tabletop Dice (src/apps_local/tabletop/TabletopCore):
// the same generator and the same rules, checked against it.
#ifndef DICE_CORE_H
#define DICE_CORE_H

#include <stdint.h>

#define DICE_KINDS 7  // d4 d6 d8 d10 d12 d20 d100
#define DICE_MAX 12
#define DICE_HISTORY 6
#define DICE_SAVE_MAGIC 0x44  // 'D'
#define DICE_SAVE_VERSION 1

typedef struct {
  uint32_t rng;
  uint8_t pick[DICE_MAX];  // the kind of each die, 0..6
  uint8_t value[DICE_MAX];
  uint8_t count;
  uint8_t rolled;                 // 1 once the pool has been rolled since it last changed
  uint16_t totals[DICE_HISTORY];  // earlier totals, newest last
  uint8_t totals_len;
} dice_pool;

static inline int dice_sides(int kind) {
  static const uint8_t sides[DICE_KINDS] = {4, 6, 8, 10, 12, 20, 100};
  return kind >= 0 && kind < DICE_KINDS ? sides[kind] : 6;
}

static inline const char* dice_name(int kind) {
  static const char* const names[DICE_KINDS] = {"d4", "d6", "d8", "d10", "d12", "d20", "d100"};
  return kind >= 0 && kind < DICE_KINDS ? names[kind] : "?";
}

static inline uint32_t dice_next(dice_pool* d) {
  uint32_t s = d->rng;
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  d->rng = s;
  return s;
}

static inline int dice_below(dice_pool* d, int n) { return n <= 1 ? 0 : (int)(dice_next(d) % (uint32_t)n); }

// Returns 0 when the pool is full.
static inline int dice_add(dice_pool* d, int kind) {
  if (d->count >= DICE_MAX || kind < 0 || kind >= DICE_KINDS) return 0;
  d->pick[d->count] = (uint8_t)kind;
  d->value[d->count] = 0;
  ++d->count;
  d->rolled = 0;
  return 1;
}

// Takes one die away; the others keep their faces.
static inline void dice_remove(dice_pool* d, int slot) {
  if (slot < 0 || slot >= d->count) return;
  for (int i = slot; i < d->count - 1; ++i) {
    d->pick[i] = d->pick[i + 1];
    d->value[i] = d->value[i + 1];
  }
  --d->count;
  if (d->count == 0) d->rolled = 0;
}

static inline void dice_clear(dice_pool* d) {
  d->count = 0;
  d->rolled = 0;
}

static inline int dice_total(const dice_pool* d) {
  int sum = 0;
  for (int i = 0; i < d->count; ++i) sum += d->value[i];
  return sum;
}

// Roll every die. The last result joins the earlier totals first.
static inline void dice_roll(dice_pool* d) {
  if (d->count == 0) return;
  if (d->rolled) {
    if (d->totals_len == DICE_HISTORY) {
      for (int i = 1; i < DICE_HISTORY; ++i) d->totals[i - 1] = d->totals[i];
      --d->totals_len;
    }
    d->totals[d->totals_len++] = (uint16_t)dice_total(d);
  }
  for (int i = 0; i < d->count; ++i) d->value[i] = (uint8_t)(1 + dice_below(d, dice_sides(d->pick[i])));
  d->rolled = 1;
}

// A fresh pool, as CrossDeck's: two six-sided dice, not yet rolled.
static inline void dice_start(dice_pool* d, uint32_t seed) {
  d->rng = seed ? seed : 0x9E3779B9u;
  d->count = 0;
  d->rolled = 0;
  d->totals_len = 0;
  for (int i = 0; i < DICE_MAX; ++i) d->pick[i] = d->value[i] = 0;
  for (int i = 0; i < DICE_HISTORY; ++i) d->totals[i] = 0;
  dice_add(d, 1);
  dice_add(d, 1);
}

static inline int dice_count_of(const dice_pool* d, int kind) {
  int n = 0;
  for (int i = 0; i < d->count; ++i) n += d->pick[i] == kind;
  return n;
}

// "2d6 + 1d20", as CrossDeck writes it. Returns the length.
static inline int dice_formula(const dice_pool* d, char* out, int size) {
  int n = 0;
  if (size <= 0) return 0;
  for (int k = 0; k < DICE_KINDS; ++k) {
    const int c = dice_count_of(d, k);
    if (!c) continue;
    char part[12];
    int p = 0;
    if (n) part[p++] = ' ', part[p++] = '+', part[p++] = ' ';
    if (c >= 10) part[p++] = (char)('0' + c / 10);
    part[p++] = (char)('0' + c % 10);
    for (const char* s = dice_name(k); *s; ++s) part[p++] = *s;
    if (n + p > size - 1) break;
    for (int i = 0; i < p; ++i) out[n++] = part[i];
  }
  out[n] = 0;
  return n;
}

// The values by kind, smallest die first: "4 | 3 8" for a d6 and two d10s, as
// CrossDeck writes them. Returns the length.
static inline int dice_grouped(const dice_pool* d, char* out, int size) {
  int n = 0;
  if (size <= 0) return 0;
  for (int k = 0; k < DICE_KINDS; ++k) {
    int first = 1;
    for (int i = 0; i < d->count; ++i) {
      if (d->pick[i] != k) continue;
      char part[8];
      int p = 0;
      const int v = d->value[i];
      if (n && first) part[p++] = ' ', part[p++] = '|';
      if (n) part[p++] = ' ';
      if (v >= 100) part[p++] = (char)('0' + v / 100);
      if (v >= 10) part[p++] = (char)('0' + v / 10 % 10);
      part[p++] = (char)('0' + v % 10);
      if (n + p > size - 1) goto full;
      for (int j = 0; j < p; ++j) out[n++] = part[j];
      first = 0;
    }
  }
full:
  out[n] = 0;
  return n;
}

#define DICE_GROUP_BYTES 56

// The log: every die of the last fifty rolls and its face. In a file of its
// own, so the pool's save stays the one older versions read.
#define DICE_LOG 50
typedef struct {
  uint8_t count;
  uint8_t pick[DICE_MAX];
  uint8_t value[DICE_MAX];
} dice_entry;
typedef struct {
  uint8_t len;
  dice_entry roll[DICE_LOG];  // newest last
} dice_log;

// Adds the dice in the pool, once they have been rolled.
static inline void dice_keep(dice_log* l, const dice_pool* d) {
  if (!d->rolled || !d->count) return;
  if (l->len == DICE_LOG) {
    for (int i = 1; i < DICE_LOG; ++i) l->roll[i - 1] = l->roll[i];
    --l->len;
  }
  dice_entry* e = &l->roll[l->len++];
  e->count = d->count;
  for (int i = 0; i < DICE_MAX; ++i) {
    e->pick[i] = i < d->count ? d->pick[i] : 0;
    e->value[i] = i < d->count ? d->value[i] : 0;
  }
}

// Whether the newest roll is the one in the pool.
static inline int dice_shown(const dice_log* l, const dice_pool* d) {
  if (!l->len || !d->rolled || l->roll[l->len - 1].count != d->count) return 0;
  const dice_entry* e = &l->roll[l->len - 1];
  for (int i = 0; i < d->count; ++i)
    if (e->pick[i] != d->pick[i] || e->value[i] != d->value[i]) return 0;
  return 1;
}

// A roll as a pool, for its total, formula and faces.
static inline void dice_of(const dice_entry* e, dice_pool* d) {
  d->rng = 1;
  d->count = e->count;
  d->rolled = 1;
  d->totals_len = 0;
  for (int i = 0; i < DICE_MAX; ++i) d->pick[i] = e->pick[i], d->value[i] = e->value[i];
}

// Whether what was read back is one.
static inline int dice_log_ok(const dice_log* l) {
  if (l->len > DICE_LOG) return 0;
  for (int i = 0; i < l->len; ++i) {
    const dice_entry* e = &l->roll[i];
    if (!e->count || e->count > DICE_MAX) return 0;
    for (int j = 0; j < e->count; ++j)
      if (e->pick[j] >= DICE_KINDS || !e->value[j] || e->value[j] > dice_sides(e->pick[j])) return 0;
  }
  return 1;
}

#define DICE_SAVE_BYTES (2 + 4 + DICE_MAX * 2 + 2 + DICE_HISTORY * 2 + 1)

static inline int dice_save(const dice_pool* d, uint8_t* out, int size) {
  if (size < DICE_SAVE_BYTES) return 0;
  int n = 0;
  out[n++] = DICE_SAVE_MAGIC;
  out[n++] = DICE_SAVE_VERSION;
  for (int i = 0; i < 4; ++i) out[n++] = (uint8_t)(d->rng >> (8 * i));
  for (int i = 0; i < DICE_MAX; ++i) out[n++] = d->pick[i];
  for (int i = 0; i < DICE_MAX; ++i) out[n++] = d->value[i];
  out[n++] = d->count;
  out[n++] = d->rolled;
  for (int i = 0; i < DICE_HISTORY; ++i) out[n++] = (uint8_t)d->totals[i], out[n++] = (uint8_t)(d->totals[i] >> 8);
  out[n++] = d->totals_len;
  return n;
}

// Reads what dice_save wrote; anything that cannot be leaves `d` alone.
static inline int dice_load(dice_pool* d, const uint8_t* in, int len) {
  if (len != DICE_SAVE_BYTES || in[0] != DICE_SAVE_MAGIC || in[1] != DICE_SAVE_VERSION) return 0;
  dice_pool t;
  int n = 2;
  t.rng = 0;
  for (int i = 0; i < 4; ++i) t.rng |= (uint32_t)in[n++] << (8 * i);
  for (int i = 0; i < DICE_MAX; ++i) t.pick[i] = in[n++];
  for (int i = 0; i < DICE_MAX; ++i) t.value[i] = in[n++];
  t.count = in[n++];
  t.rolled = in[n++];
  for (int i = 0; i < DICE_HISTORY; ++i) t.totals[i] = (uint16_t)(in[n] | in[n + 1] << 8), n += 2;
  t.totals_len = in[n++];
  if (t.rng == 0 || t.count > DICE_MAX || t.rolled > 1 || t.totals_len > DICE_HISTORY) return 0;
  for (int i = 0; i < t.count; ++i) {
    if (t.pick[i] >= DICE_KINDS) return 0;
    if (t.rolled && (t.value[i] < 1 || t.value[i] > dice_sides(t.pick[i]))) return 0;
  }
  for (int i = 0; i < t.totals_len; ++i)
    if (t.totals[i] > DICE_MAX * 100) return 0;
  *d = t;
  return 1;
}

#endif
