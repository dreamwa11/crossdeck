#include "DiceLog.h"

#include <cstdio>
#include <cstring>

namespace dicelog {

namespace tt = tabletop;

namespace {

int sides(const int kind) { return tt::sidesOf(static_cast<tt::Die>(kind)); }

void push(Log& log, const Roll& r) {
  if (log.len == kRolls) {
    std::memmove(&log.roll[0], &log.roll[1], sizeof(Roll) * (kRolls - 1));
    --log.len;
  }
  log.roll[log.len++] = r;
}

// The next number of `p`, up to 999; -1 when there is none.
int number(const char*& p) {
  if (*p < '0' || *p > '9') return -1;
  int n = 0;
  for (int digits = 0; *p >= '0' && *p <= '9' && digits < 3; ++digits) n = n * 10 + (*p++ - '0');
  return n;
}

// A line of dice; false when it is not one.
bool line(const char* p, Roll& r) {
  while (*p && *p != '\n' && *p != '\r') {
    if (r.count == tt::kMaxDice) return false;
    const int of = number(p);
    if (*p++ != ':') return false;
    const int face = number(p);
    int kind = 0;
    while (kind < tt::kDieKinds && sides(kind) != of) ++kind;
    if (kind == tt::kDieKinds || face < 1 || face > of) return false;
    r.pick[r.count] = static_cast<uint8_t>(kind);
    r.value[r.count++] = static_cast<uint8_t>(face);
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
  std::memcpy(r.pick, d.pick, d.count);
  std::memcpy(r.value, d.value, d.count);
  push(log, r);
}

bool onTable(const Log& log, const tt::Dice& d) {
  if (!log.len || !d.rolled) return false;
  const Roll& r = log.roll[log.len - 1];
  return r.count == d.count && std::memcmp(r.pick, d.pick, d.count) == 0 && std::memcmp(r.value, d.value, d.count) == 0;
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
      used +=
          std::snprintf(out + used, size - used, "%d:%d%s", sides(r.pick[k]), r.value[k], k + 1 < r.count ? " " : "\n");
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
