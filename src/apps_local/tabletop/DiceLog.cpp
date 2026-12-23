#include "DiceLog.h"

#include <cstdio>
#include <cstring>

namespace dicelog {

namespace tt = tabletop;

namespace {

void push(Log& log, const Roll& r) {
  if (log.len == kRolls) {
    std::memmove(&log.roll[0], &log.roll[1], sizeof(Roll) * (kRolls - 1));
    --log.len;
  }
  log.roll[log.len++] = r;
}

// The next number of `p`, up to 9999; -1 when there is none.
int number(const char*& p) {
  if (*p < '0' || *p > '9') return -1;
  int n = 0;
  for (int digits = 0; *p >= '0' && *p <= '9' && digits < 4; ++digits) n = n * 10 + (*p++ - '0');
  return n;
}

// A line of dice; false when it is not one.
bool line(const char* p, Roll& r) {
  while (*p && *p != '\n' && *p != '\r') {
    if (r.count == tt::kMaxDice) return false;
    int kind = 0;
    int value = 0;
    if (*p == 'F') {
      if (*++p != ':') return false;
      ++p;
      kind = static_cast<int>(tt::Die::Fate);
      value = *p == '-' ? 1 : *p == '0' ? 2 : *p == '+' ? 3 : 0;
      if (value) ++p;
    } else {
      const int of = number(p);
      if (*p++ != ':') return false;
      value = number(p);
      if (of == 66) {
        const int tens = value / 10;
        const int ones = value % 10;
        kind = static_cast<int>(tt::Die::D66);
        value = value > 0 && tens >= 1 && tens <= 6 && ones >= 1 && ones <= 6 ? (tens - 1) * 6 + ones : 0;
      } else {
        if (of < tt::kMinSides || of > tt::kMaxSides) return false;
        kind = static_cast<int>(tt::dieOf(of));
      }
    }
    if (value < 1 || value > tt::sidesOf(static_cast<tt::Die>(kind))) return false;
    r.pick[r.count] = static_cast<uint16_t>(kind);
    r.value[r.count++] = static_cast<uint16_t>(value);
    if (*p == ' ')
      ++p;
    else if (*p && *p != '\n' && *p != '\r')
      return false;
  }
  return r.count > 0;
}

}  // namespace

void add(Log& log, const tt::Dice& d) {
  if (!d.rolled || d.count == 0) return;
  Roll r;
  r.count = d.count;
  std::memcpy(r.pick, d.pick, d.count * sizeof(d.pick[0]));
  std::memcpy(r.value, d.value, d.count * sizeof(d.value[0]));
  push(log, r);
}

bool onTable(const Log& log, const tt::Dice& d) {
  if (!log.len || !d.rolled) return false;
  const Roll& r = log.roll[log.len - 1];
  return r.count == d.count && std::memcmp(r.pick, d.pick, d.count * sizeof(d.pick[0])) == 0 &&
         std::memcmp(r.value, d.value, d.count * sizeof(d.value[0])) == 0;
}

tt::Dice dice(const Roll& r) {
  tt::Dice d;
  d.count = r.count;
  d.rolled = true;
  std::memcpy(d.pick, r.pick, sizeof(d.pick));
  std::memcpy(d.value, r.value, sizeof(d.value));
  return d;
}

int serialize(const Log& log, char* out, const int size) {
  int used = std::snprintf(out, size, "dice 1\n");
  for (int i = 0; i < log.len; ++i) {
    const Roll& r = log.roll[i];
    for (int k = 0; k < r.count; ++k) {
      if (used >= size) return -1;
      const tt::Die die = static_cast<tt::Die>(r.pick[k]);
      char name[tt::kDieNameBytes];
      char face[tt::kDieNameBytes];
      tt::dieName(die, name);
      tt::faceText(die, r.value[k], face);
      used += std::snprintf(out + used, size - used, "%s:%s%s", name + 1, face, k + 1 < r.count ? " " : "\n");
    }
  }
  return used < size ? used : -1;
}

void parse(const char* in, Log& out) {
  out.len = 0;
  while (*in) {
    Roll r;
    if (line(in, r)) push(out, r);
    const char* end = std::strchr(in, '\n');
    if (!end) return;
    in = end + 1;
  }
}

}  // namespace dicelog
