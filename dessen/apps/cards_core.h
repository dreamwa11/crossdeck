// Cards for Dessen: the deck, its shuffle and its draws. No screen and no
// Dessen calls, so the host tests compile it as it is.
//
// A port of CrossDeck's Tabletop deck (src/apps_local/tabletop/TabletopCore):
// the same card ids, the same xorshift and the same Fisher-Yates, so one seed
// deals one order in both.
//
// Card ids: 0..51 are suit * 13 + rank - 1 (spades, hearts, diamonds, clubs;
// ace = 1 .. king = 13); 52 and 53 are the jokers.
#ifndef CARDS_CORE_H
#define CARDS_CORE_H

#include <stdint.h>

#define CARDS_PLAYING 52
#define CARDS_JOKERS 2
#define CARDS_MAX (CARDS_PLAYING + CARDS_JOKERS)
#define CARDS_HISTORY 5        // earlier draws kept for the strip
#define CARDS_NONE 0xff        // no card on the table
#define CARDS_SAVE_MAGIC 0x43  // 'C', first byte of a saved deck
#define CARDS_SAVE_VERSION 1

typedef struct {
  uint32_t rng;
  uint8_t order[CARDS_MAX];  // still to draw; the next card is order[left - 1]
  uint8_t left;
  uint8_t size;                    // 52 or 54
  uint8_t jokers;                  // 1: the next shuffle takes the jokers in
  uint8_t back;                    // 0 diamonds, 1 chevrons: picked at each shuffle
  uint8_t current;                 // the card on the table, or CARDS_NONE
  uint8_t history[CARDS_HISTORY];  // earlier draws, newest last
  uint8_t history_len;
} cards_deck;

static inline uint32_t cards_next(cards_deck* d) {
  uint32_t s = d->rng;
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  d->rng = s;
  return s;
}

static inline int cards_below(cards_deck* d, int n) { return n <= 1 ? 0 : (int)(cards_next(d) % (uint32_t)n); }

// Gather every card back and shuffle, with or without the jokers as the
// setting stands. The table and the strip are cleared.
static inline void cards_shuffle(cards_deck* d) {
  // The back first, as CrossDeck picks it, so the order after it matches.
  d->back = (uint8_t)cards_below(d, 2);
  d->size = (uint8_t)(CARDS_PLAYING + (d->jokers ? CARDS_JOKERS : 0));
  for (int i = 0; i < d->size; ++i) d->order[i] = (uint8_t)i;
  for (int i = d->size - 1; i > 0; --i) {
    const int j = cards_below(d, i + 1);
    const uint8_t c = d->order[i];
    d->order[i] = d->order[j];
    d->order[j] = c;
  }
  d->left = d->size;
  d->current = CARDS_NONE;
  d->history_len = 0;
}

static inline void cards_start(cards_deck* d, uint32_t seed) {
  d->rng = seed ? seed : 0x9E3779B9u;
  d->jokers = 0;
  cards_shuffle(d);
}

// Turn over the next card; the one on the table moves to the strip. Returns 0
// when the deck is empty.
static inline int cards_draw(cards_deck* d) {
  if (d->left == 0) return 0;
  if (d->current != CARDS_NONE) {
    if (d->history_len == CARDS_HISTORY) {
      for (int i = 1; i < CARDS_HISTORY; ++i) d->history[i - 1] = d->history[i];
      --d->history_len;
    }
    d->history[d->history_len++] = d->current;
  }
  d->current = d->order[--d->left];
  return 1;
}

// The deck changes size, so it is gathered and shuffled, as in CrossDeck.
static inline void cards_toggle_jokers(cards_deck* d) {
  d->jokers = (uint8_t)!d->jokers;
  cards_shuffle(d);
}

static inline int cards_is_joker(uint8_t id) { return id >= CARDS_PLAYING; }
static inline int cards_suit(uint8_t id) { return id / 13; }      // 0 spades, 1 hearts, 2 diamonds, 3 clubs
static inline int cards_rank(uint8_t id) { return id % 13 + 1; }  // 1 ace .. 13 king
static inline int cards_is_red(uint8_t id) {
  return !cards_is_joker(id) && (cards_suit(id) == 1 || cards_suit(id) == 2);
}

static inline const char* cards_rank_short(int rank) {
  static const char* const r[13] = {"A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};
  return rank >= 1 && rank <= 13 ? r[rank - 1] : "?";
}

static inline const char* cards_rank_word(int rank) {
  static const char* const r[13] = {"Ace",   "Two",  "Three", "Four", "Five",  "Six", "Seven",
                                    "Eight", "Nine", "Ten",   "Jack", "Queen", "King"};
  return rank >= 1 && rank <= 13 ? r[rank - 1] : "?";
}

static inline const char* cards_suit_word(int suit) {
  static const char* const s[4] = {"Spades", "Hearts", "Diamonds", "Clubs"};
  return suit >= 0 && suit < 4 ? s[suit] : "?";
}

// "Queen of Hearts", "Joker". Returns the length written, without the NUL.
static inline int cards_name(uint8_t id, char* out, int size) {
  int n = 0;
  const char* parts[3];
  int count = 0;
  if (cards_is_joker(id)) {
    parts[count++] = "Joker";
  } else {
    parts[count++] = cards_rank_word(cards_rank(id));
    parts[count++] = " of ";
    parts[count++] = cards_suit_word(cards_suit(id));
  }
  for (int p = 0; p < count; ++p)
    for (const char* s = parts[p]; *s && n < size - 1; ++s) out[n++] = *s;
  if (size > 0) out[n] = 0;
  return n;
}

// Save form: magic, version, then the struct's fields in order. Returns bytes
// written, or 0 if `size` is too small.
#define CARDS_SAVE_BYTES (2 + 4 + CARDS_MAX + 6 + CARDS_HISTORY)

static inline int cards_save(const cards_deck* d, uint8_t* out, int size) {
  if (size < CARDS_SAVE_BYTES) return 0;
  int n = 0;
  out[n++] = CARDS_SAVE_MAGIC;
  out[n++] = CARDS_SAVE_VERSION;
  for (int i = 0; i < 4; ++i) out[n++] = (uint8_t)(d->rng >> (8 * i));
  for (int i = 0; i < CARDS_MAX; ++i) out[n++] = d->order[i];
  out[n++] = d->left;
  out[n++] = d->size;
  out[n++] = d->jokers;
  out[n++] = d->back;
  out[n++] = d->current;
  out[n++] = d->history_len;
  for (int i = 0; i < CARDS_HISTORY; ++i) out[n++] = d->history[i];
  return n;
}

// Reads what cards_save wrote. Anything that does not hold together (wrong
// magic or version, a count past its array, a card id that cannot exist, a
// card twice) returns 0 and leaves `d` alone, and the app starts a new deck.
static inline int cards_load(cards_deck* d, const uint8_t* in, int len) {
  if (len != CARDS_SAVE_BYTES || in[0] != CARDS_SAVE_MAGIC || in[1] != CARDS_SAVE_VERSION) return 0;
  cards_deck t;
  int n = 2;
  t.rng = 0;
  for (int i = 0; i < 4; ++i) t.rng |= (uint32_t)in[n++] << (8 * i);
  for (int i = 0; i < CARDS_MAX; ++i) t.order[i] = in[n++];
  t.left = in[n++];
  t.size = in[n++];
  t.jokers = in[n++];
  t.back = in[n++];
  t.current = in[n++];
  t.history_len = in[n++];
  for (int i = 0; i < CARDS_HISTORY; ++i) t.history[i] = in[n++];
  if (t.size != CARDS_PLAYING && t.size != CARDS_MAX) return 0;
  if (t.left > t.size || t.history_len > CARDS_HISTORY || t.jokers > 1 || t.back > 1 || t.rng == 0) return 0;
  if (t.current != CARDS_NONE && t.current >= t.size) return 0;
  uint8_t seen[CARDS_MAX] = {0};
  for (int i = 0; i < t.left; ++i) {
    if (t.order[i] >= t.size || seen[t.order[i]]) return 0;
    seen[t.order[i]] = 1;
  }
  if (t.current != CARDS_NONE && seen[t.current]) return 0;
  for (int i = 0; i < t.history_len; ++i)
    if (t.history[i] >= t.size) return 0;
  *d = t;
  return 1;
}

#endif
