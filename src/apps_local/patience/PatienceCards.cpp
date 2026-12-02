#include "PatienceCards.h"

#include <cstdio>
#include <cstdlib>

namespace pk {

const char* rankShort(const int rank) {
  static const char* const kRanks[13] = {"A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};
  return rank >= 1 && rank <= 13 ? kRanks[rank - 1] : "?";
}

void shuffled(Rng& rng, uint8_t* out) {
  for (int i = 0; i < kCards; ++i) out[i] = static_cast<uint8_t>(i);
  for (int i = kCards - 1; i > 0; --i) {
    const int j = rng.below(i + 1);
    const uint8_t t = out[i];
    out[i] = out[j];
    out[j] = t;
  }
}

int writeCards(char* out, const int size, const uint8_t* cards, const int n) {
  int used = std::snprintf(out, size, "%d", n);
  if (used < 0 || used >= size) return -1;
  for (int i = 0; i < n; ++i) {
    const int k = std::snprintf(out + used, size - used, " %d", cards[i]);
    if (k < 0 || k >= size - used) return -1;
    used += k;
  }
  return used;
}

bool readNum(const char*& p, long& v) {
  while (*p == ' ' || *p == '\n' || *p == '\r') ++p;
  char* end = nullptr;
  v = std::strtol(p, &end, 10);
  if (end == p) return false;
  p = end;
  return true;
}

}  // namespace pk
