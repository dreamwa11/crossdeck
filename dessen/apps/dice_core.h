// Dice for Dessen: a pool of up to twelve dice, rolled together, the total and
// the six totals before it. Seven kinds on the row; then the dF, the d66 and any
// other size. No screen and no Dessen
// calls, so the host tests compile it as it is.
//
// A port of CrossDeck's Tabletop Dice (src/apps_local/tabletop/TabletopCore):
// the same generator and the same rules, checked against it.
#ifndef DICE_CORE_H
#define DICE_CORE_H

#include <stdint.h>

#define DICE_KINDS 7  // d4 d6 d8 d10 d12 d20 d100
// Two that are not for adding up with others: a Fate die (dF: -, 0 or +) and a
// d66 (two d6 read as tens and ones). Any other size is DICE_SIZED and its
// sides: a d13 is 1013.
#define DICE_FATE 7
#define DICE_D66 8
#define DICE_SIZED 1000
#define DICE_MIN_SIDES 2
#define DICE_MAX_SIDES 1000
#define DICE_FIRST_SIZE 13
#define DICE_MAX 12
#define DICE_HISTORY 6
#define DICE_SAVE_MAGIC 0x44  // 'D'
#define DICE_SAVE_VERSION 2  // 1: the seven kinds only, a byte each

typedef struct {
  uint32_t rng;
  uint16_t pick[DICE_MAX];   // the kind of each die
  uint16_t value[DICE_MAX];  // from 1; dice_face has what it shows
  uint16_t size;             // the size More Dice is set to
  uint8_t count;
  uint8_t rolled;                 // 1 once the pool has been rolled since it last changed
  uint16_t totals[DICE_HISTORY];  // earlier totals, newest last
  uint8_t totals_len;
} dice_pool;

static inline int dice_sides(int kind) {
  static const uint8_t sides[DICE_KINDS] = {4, 6, 8, 10, 12, 20, 100};
  if (kind >= 0 && kind < DICE_KINDS) return sides[kind];
  return kind == DICE_FATE ? 3 : kind == DICE_D66 ? 36 : kind - DICE_SIZED;
}

// The kind with that many sides: one of the seven where there is one.
static inline int dice_kind(int sides) {
  for (int k = 0; k < DICE_KINDS; ++k)
    if (dice_sides(k) == sides) return k;
  return DICE_SIZED + sides;
}

static inline int dice_is(int kind) {
  if (kind >= 0 && kind <= DICE_D66) return 1;
  const int sides = kind - DICE_SIZED;
  return sides >= DICE_MIN_SIDES && sides <= DICE_MAX_SIDES && sides != 66 && dice_kind(sides) == kind;
}

static inline int dice_adds(int kind) { return kind != DICE_FATE && kind != DICE_D66; }

// Appends whole or not at all; the length after.
static inline int dice_put(char* out, int size, int n, const char* s) {
  int len = 0;
  while (s[len]) ++len;
  if (n + len >= size) return -1;
  for (int i = 0; i <= len; ++i) out[n + i] = s[i];
  return n + len;
}

static inline void dice_num(char* out, int v) {
  char tmp[12];
  int len = 0;
  unsigned u = v < 0 ? (unsigned)-v : (unsigned)v;
  if (v < 0) *out++ = '-';
  do tmp[len++] = (char)('0' + u % 10);
  while (u /= 10);
  while (len) *out++ = tmp[--len];
  *out = 0;
}

#define DICE_NAME_BYTES 14
// "d6", "dF", "d66", "d1000"
static inline void dice_name(int kind, char* out) {
  out[0] = 'd';
  if (kind == DICE_FATE)
    out[1] = 'F', out[2] = 0;
  else
    dice_num(out + 1, kind == DICE_D66 ? 66 : dice_sides(kind));
}

// What a value (1 to its sides) shows: "5", "35" on a d66, "-", "0" or "+".
static inline void dice_face(int kind, int value, char* out) {
  if (kind == DICE_FATE)
    out[0] = value == 1 ? '-' : value == 3 ? '+' : '0', out[1] = 0;
  else
    dice_num(out, kind == DICE_D66 ? ((value - 1) / 6 + 1) * 10 + (value - 1) % 6 + 1 : value);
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
  if (d->count >= DICE_MAX || !dice_is(kind)) return 0;
  d->pick[d->count] = (uint16_t)kind;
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

// Without the dF and d66.
static inline int dice_total(const dice_pool* d) {
  int sum = 0;
  for (int i = 0; i < d->count; ++i) sum += dice_adds(d->pick[i]) ? d->value[i] : 0;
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
    const int sum = dice_total(d);
    d->totals[d->totals_len++] = (uint16_t)(sum < DICE_MAX * 100 ? sum : DICE_MAX * 100);
  }
  for (int i = 0; i < d->count; ++i) d->value[i] = (uint16_t)(1 + dice_below(d, dice_sides(d->pick[i])));
  d->rolled = 1;
}

// A fresh pool, as CrossDeck's: two six-sided dice, not yet rolled.
static inline void dice_start(dice_pool* d, uint32_t seed) {
  d->rng = seed ? seed : 0x9E3779B9u;
  d->count = 0;
  d->rolled = 0;
  d->totals_len = 0;
  d->size = DICE_FIRST_SIZE;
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

// More Dice's size, never 66, which is a d66.
static inline void dice_resize(dice_pool* d, int by) {
  int v = d->size + by;
  if (v == 66) v += by < 0 ? -1 : 1;
  d->size = (uint16_t)(v < DICE_MIN_SIDES ? DICE_MIN_SIDES : v > DICE_MAX_SIDES ? DICE_MAX_SIDES : v);
}

// The kinds in the pool, smallest first, then the dF and the d66.
static inline int dice_order(int kind) { return dice_adds(kind) ? dice_sides(kind) : DICE_MAX_SIDES + kind; }
static inline int dice_kinds_of(const dice_pool* d, uint16_t kind[DICE_MAX]) {
  int n = 0;
  for (int i = 0; i < d->count; ++i) {
    int at = 0;
    while (at < n && dice_order(kind[at]) < dice_order(d->pick[i])) ++at;
    if (at < n && kind[at] == d->pick[i]) continue;
    for (int k = n++; k > at; --k) kind[k] = kind[k - 1];
    kind[at] = d->pick[i];
  }
  return n;
}

#define DICE_FORMULA_BYTES 144
#define DICE_GROUP_BYTES 100

static inline int dice_write_formula(const dice_pool* d, int plain_only, char* out, int size) {
  uint16_t kind[DICE_MAX];
  const int kinds = dice_kinds_of(d, kind);
  int n = 0;
  if (size <= 0) return 0;
  out[0] = 0;
  for (int k = 0; k < kinds; ++k) {
    if (plain_only && !dice_adds(kind[k])) continue;
    char part[32];
    int p = n ? dice_put(part, sizeof part, 0, " + ") : 0;
    dice_num(part + p, dice_count_of(d, kind[k]));
    while (part[p]) ++p;
    dice_name(kind[k], part + p);
    const int to = dice_put(out, size, n, part);
    if (to < 0) break;
    n = to;
  }
  return n;
}

// "2d6 + 1d20", as CrossDeck writes it. Returns the length.
static inline int dice_formula(const dice_pool* d, char* out, int size) { return dice_write_formula(d, 0, out, size); }

// What a roll says, in parts, as CrossDeck's: by kind; or, with totals, the dice
// that add up, then the dF's own sum, then the d66s.
static inline int dice_plain_kinds(const uint16_t kind[DICE_MAX], int n) {
  int plain = 0;
  while (plain < n && dice_adds(kind[plain])) ++plain;
  return plain;
}

static inline int dice_groups(const dice_pool* d, int totals) {
  uint16_t kind[DICE_MAX];
  const int n = dice_kinds_of(d, kind);
  if (!totals) return n;
  const int plain = dice_plain_kinds(kind, n);
  return n - plain + (plain ? 1 : 0);
}

// Which kind part `i` is, or -1 for the dice that add up.
static inline int dice_part(const dice_pool* d, int totals, int i) {
  uint16_t kind[DICE_MAX];
  const int n = dice_kinds_of(d, kind);
  if (!totals) return kind[i];
  const int plain = dice_plain_kinds(kind, n);
  if (plain) --i;
  return i < 0 ? -1 : kind[plain + i];
}

static inline void dice_group_value(const dice_pool* d, int totals, int i, const char* space, char* out, int size) {
  const int kind = dice_part(d, totals, i);
  int n = 0, sum = 0;
  out[0] = 0;
  char part[16];
  if (kind < 0) {
    dice_num(part, dice_total(d));
    dice_put(out, size, 0, part);
    return;
  }
  for (int k = 0; k < d->count; ++k) {
    if (d->pick[k] != kind) continue;
    sum += d->value[k] - 2;
    if (totals && kind == DICE_FATE) continue;
    const int p = n ? dice_put(part, sizeof part, 0, space) : 0;
    dice_face(kind, d->value[k], part + p);
    const int to = dice_put(out, size, n, part);
    if (to < 0) return;
    n = to;
  }
  if (totals && kind == DICE_FATE) {
    dice_num(part + 1, sum);
    part[0] = '+';
    dice_put(out, size, 0, sum > 0 ? part : part + 1);
  }
}

static inline void dice_group_name(const dice_pool* d, int totals, int i, char* out, int size) {
  const int kind = dice_part(d, totals, i);
  if (kind < 0) {
    dice_write_formula(d, 1, out, size);
    return;
  }
  char part[24];
  int p = 0;
  const int c = dice_count_of(d, kind);
  if (c > 1) {
    dice_num(part, c);
    while (part[p]) ++p;
  }
  dice_name(kind, part + p);
  out[0] = 0;
  dice_put(out, size, 0, part);
}

// Every part's values: "4 | 3 8" for a d6 and two d10s, "11 | +2 | 35" with
// totals. Returns the length.
static inline int dice_result(const dice_pool* d, int totals, char* out, int size) {
  const int parts = dice_groups(d, totals);
  int n = 0;
  if (size <= 0) return 0;
  out[0] = 0;
  for (int i = 0; i < parts; ++i) {
    char part[DICE_GROUP_BYTES + 3];
    const int p = i ? dice_put(part, sizeof part, 0, " | ") : 0;
    dice_group_value(d, totals, i, " ", part + p, DICE_GROUP_BYTES);
    const int to = dice_put(out, size, n, part);
    if (to < 0) break;
    n = to;
  }
  return n;
}
static inline int dice_grouped(const dice_pool* d, char* out, int size) { return dice_result(d, 0, out, size); }

// The log: every die of the last fifty rolls and its face. In a file of its
// own, so the pool's save stays the one older versions read.
#define DICE_LOG 50
typedef struct {
  uint16_t count;
  uint16_t pick[DICE_MAX];
  uint16_t value[DICE_MAX];
} dice_entry;
typedef struct {
  uint16_t len;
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
  d->count = (uint8_t)e->count;
  d->size = DICE_FIRST_SIZE;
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
      if (!dice_is(e->pick[j]) || !e->value[j] || e->value[j] > dice_sides(e->pick[j])) return 0;
  }
  return 1;
}

// The log of versions before the dF, d66 and other sizes: a byte a number.
#define DICE_OLD_ENTRY (1 + 2 * DICE_MAX)
#define DICE_OLD_LOG (1 + DICE_LOG * DICE_OLD_ENTRY)
static inline void dice_log_old(dice_log* l, const uint8_t* in) {
  l->len = in[0];
  for (int i = 0; i < DICE_LOG; ++i) {
    const uint8_t* e = in + 1 + i * DICE_OLD_ENTRY;
    l->roll[i].count = e[0];
    for (int j = 0; j < DICE_MAX; ++j)
      l->roll[i].pick[j] = e[1 + j], l->roll[i].value[j] = e[1 + DICE_MAX + j];
  }
}

// Magic, version, generator, kinds, faces, count, rolled, earlier totals and
// how many; from version 2 the kinds and faces take two bytes, and More Dice's
// size comes last.
#define DICE_OLD_BYTES (2 + 4 + DICE_MAX * 2 + 2 + DICE_HISTORY * 2 + 1)
#define DICE_SAVE_BYTES (DICE_OLD_BYTES + DICE_MAX * 2 + 2)

static inline int dice_save(const dice_pool* d, uint8_t* out, int size) {
  if (size < DICE_SAVE_BYTES) return 0;
  int n = 0;
  out[n++] = DICE_SAVE_MAGIC;
  out[n++] = DICE_SAVE_VERSION;
  for (int i = 0; i < 4; ++i) out[n++] = (uint8_t)(d->rng >> (8 * i));
  for (int i = 0; i < DICE_MAX; ++i) out[n++] = (uint8_t)d->pick[i], out[n++] = (uint8_t)(d->pick[i] >> 8);
  for (int i = 0; i < DICE_MAX; ++i) out[n++] = (uint8_t)d->value[i], out[n++] = (uint8_t)(d->value[i] >> 8);
  out[n++] = d->count;
  out[n++] = d->rolled;
  for (int i = 0; i < DICE_HISTORY; ++i) out[n++] = (uint8_t)d->totals[i], out[n++] = (uint8_t)(d->totals[i] >> 8);
  out[n++] = d->totals_len;
  out[n++] = (uint8_t)d->size, out[n++] = (uint8_t)(d->size >> 8);
  return n;
}

// Reads what dice_save wrote, or version 1; anything that cannot be leaves `d`
// alone.
static inline int dice_load(dice_pool* d, const uint8_t* in, int len) {
  if (len < 2 || in[0] != DICE_SAVE_MAGIC) return 0;
  const int old = in[1] == 1;
  if ((!old && in[1] != DICE_SAVE_VERSION) || len != (old ? DICE_OLD_BYTES : DICE_SAVE_BYTES)) return 0;
  dice_pool t;
  int n = 2;
  const int wide = old ? 1 : 2;
  t.rng = 0;
  for (int i = 0; i < 4; ++i) t.rng |= (uint32_t)in[n++] << (8 * i);
  for (int i = 0; i < DICE_MAX; ++i, n += wide) t.pick[i] = (uint16_t)(in[n] | (old ? 0 : in[n + 1] << 8));
  for (int i = 0; i < DICE_MAX; ++i, n += wide) t.value[i] = (uint16_t)(in[n] | (old ? 0 : in[n + 1] << 8));
  t.count = in[n++];
  t.rolled = in[n++];
  for (int i = 0; i < DICE_HISTORY; ++i) t.totals[i] = (uint16_t)(in[n] | in[n + 1] << 8), n += 2;
  t.totals_len = in[n++];
  t.size = old ? DICE_FIRST_SIZE : (uint16_t)(in[n] | in[n + 1] << 8);
  if (t.rng == 0 || t.count > DICE_MAX || t.rolled > 1 || t.totals_len > DICE_HISTORY) return 0;
  if (t.size < DICE_MIN_SIDES || t.size > DICE_MAX_SIDES || t.size == 66) return 0;
  for (int i = 0; i < t.count; ++i) {
    if (!dice_is(t.pick[i])) return 0;
    if (t.rolled && (t.value[i] < 1 || t.value[i] > dice_sides(t.pick[i]))) return 0;
  }
  for (int i = 0; i < t.totals_len; ++i)
    if (t.totals[i] > DICE_MAX * 100) return 0;
  *d = t;
  return 1;
}

#endif
