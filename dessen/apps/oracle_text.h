#pragma once
// oracle_tables::rowText for a build whose tables keep their text in
// oracle.dat (see tools/gen_oracle_file.py). The file is read a row at a
// time through `oracle_text_read`, which the program defines: the Dessen app
// reads the card, the host test a plain file.
#include <cstdint>
#include <cstring>

#include "oracle_tables_file.h"

// Reads up to `n` bytes at `offset` of oracle.dat; returns how many, or < 0.
int oracle_text_read(uint32_t offset, void* out, int n);

namespace tabletop::oracle_tables {

namespace detail {
constexpr int kSlots = 16;
constexpr int kSlotBytes = 96;  // the longest row is 73 bytes
inline char ring[kSlots][kSlotBytes];
inline int next;

inline uint32_t u32(const uint8_t* b) {
  return b[0] | static_cast<uint32_t>(b[1]) << 8 | static_cast<uint32_t>(b[2]) << 16 |
         static_cast<uint32_t>(b[3]) << 24;
}
}  // namespace detail

inline const char* rowText(const List& list, int row) {
  char* out = detail::ring[detail::next];
  detail::next = (detail::next + 1) % detail::kSlots;
  out[0] = 0;
  uint8_t b[4];
  // The list's row offsets, then the row's, then its text.
  if (oracle_text_read(12 + 4u * list.id, b, 4) != 4) return out;
  if (oracle_text_read(detail::u32(b) + 4u * static_cast<uint32_t>(row), b, 4) != 4) return out;
  const int got = oracle_text_read(detail::u32(b), out, detail::kSlotBytes - 1);
  out[got > 0 ? got : 0] = 0;
  return out;
}

}  // namespace tabletop::oracle_tables
