#pragma once

// The classic solitaires' deck, freestanding so their rules can be host-tested.
//
// Card ids: 0..51 is suit * 13 + rank - 1 (spades, hearts, diamonds, clubs),
// as in Joker Jailbreak.

#include <cstdint>

namespace pk {

constexpr int kCards = 52;
inline int rankOf(const uint8_t id) { return id % 13 + 1; }
inline int suitOf(const uint8_t id) { return id / 13; }
inline bool isRed(const uint8_t id) { return suitOf(id) == 1 || suitOf(id) == 2; }
const char* rankShort(int rank);  // "A", "10", "K"

struct Rng {
  uint32_t s = 0x9E3779B9u;
  void seed(uint32_t v) { s = v ? v : 0x9E3779B9u; }
  uint32_t next() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }
  int below(int n) { return n <= 1 ? 0 : static_cast<int>(next() % static_cast<uint32_t>(n)); }
};
// A shuffled deck: out[0..51].
void shuffled(Rng& rng, uint8_t* out);

// Text save helpers: a list of card ids as numbers, -1 ending the read.
int writeCards(char* out, int size, const uint8_t* cards, int n);
bool readNum(const char*& p, long& v);

}  // namespace pk
