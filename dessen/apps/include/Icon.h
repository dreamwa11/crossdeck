#pragma once
// Freestanding stand-in for the FreeInk SDK's Icon.h, for the icon headers
// CrossDeck's apps include: the same struct. The bits are drawn with
// dsn_bitmap(..., DSN_BITMAP_MASK, ...): a clear bit is ink.
#include <cstdint>

namespace freeink {

struct Icon {
  uint16_t w;
  uint16_t h;
  int16_t opticalCenterY;
  const uint8_t* bits;
};

}  // namespace freeink
