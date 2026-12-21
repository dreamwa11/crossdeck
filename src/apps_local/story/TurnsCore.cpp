#include "TurnsCore.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace turns {

namespace {

void copyName(char* out, const char* in) {
  int n = 0;
  for (const char* c = in ? in : ""; *c && n < kNameBytes - 1; ++c) {
    const unsigned char u = static_cast<unsigned char>(*c);
    if (u < 0x20 || u == 0x7F) continue;
    out[n++] = *c;
  }
  // Not half of a multi-byte character at the end.
  while (n > 0 && (static_cast<unsigned char>(out[n - 1]) & 0x80)) {
    int lead = n - 1;
    while (lead > 0 && (static_cast<unsigned char>(out[lead]) & 0xC0) == 0x80) --lead;
    const unsigned char b = static_cast<unsigned char>(out[lead]);
    const int need = b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : b >= 0xC0 ? 2 : 1;
    if (n - lead >= need) break;
    n = lead;
  }
  while (n > 0 && out[n - 1] == ' ') --n;
  out[n] = '\0';
}

int clampInit(const int v) { return v < kInitMin ? kInitMin : v > kInitMax ? kInitMax : v; }

bool before(const Entry& a, const Entry& b) { return a.init != b.init ? a.init > b.init : a.seq < b.seq; }

// Insertion sort, keeping `current` pointing at the same entry. Returns where
// entry `track` went.
int sortKeeping(Turns& t, const int track) {
  const int curSeq = t.current >= 0 ? t.e[t.current].seq : -1;
  const int trackSeq = track >= 0 && track < t.n ? t.e[track].seq : -1;
  for (int i = 1; i < t.n; ++i) {
    const Entry x = t.e[i];
    int j = i - 1;
    while (j >= 0 && before(x, t.e[j])) {
      t.e[j + 1] = t.e[j];
      --j;
    }
    t.e[j + 1] = x;
  }
  int moved = -1;
  for (int i = 0; i < t.n; ++i) {
    if (t.e[i].seq == curSeq) t.current = i;
    if (t.e[i].seq == trackSeq) moved = i;
  }
  return moved;
}

bool anyIn(const Turns& t) {
  for (int i = 0; i < t.n; ++i)
    if (!t.e[i].out) return true;
  return false;
}

}  // namespace

bool add(Turns& t, const char* name, const int init, int* added) {
  if (t.n >= kMaxEntries) return false;
  Entry& e = t.e[t.n];
  e = Entry{};
  copyName(e.name, name);
  e.init = static_cast<int16_t>(clampInit(init));
  e.seq = t.nextSeq++;
  ++t.n;
  const int at = sortKeeping(t, t.n - 1);
  if (added) *added = at;
  return true;
}

void remove(Turns& t, const int i) {
  if (i < 0 || i >= t.n) return;
  for (int k = i; k + 1 < t.n; ++k) t.e[k] = t.e[k + 1];
  --t.n;
  if (t.n == 0) {
    t.current = -1;
  } else if (t.current > i) {
    --t.current;
  } else if (t.current == i) {
    // The turn goes to whoever was next, or round the table.
    if (t.current >= t.n) {
      t.current = 0;
      ++t.round;
    }
    if (t.e[t.current].out && anyIn(t)) {
      --t.current;
      if (t.current < 0) t.current = t.n - 1;
      next(t);
    }
  }
}

void rename(Turns& t, const int i, const char* name) {
  if (i < 0 || i >= t.n) return;
  copyName(t.e[i].name, name);
}

int setInit(Turns& t, const int i, const int init) {
  if (i < 0 || i >= t.n) return i;
  t.e[i].init = static_cast<int16_t>(clampInit(init));
  return sortKeeping(t, i);
}

void toggleOut(Turns& t, const int i) {
  if (i < 0 || i >= t.n) return;
  t.e[i].out = !t.e[i].out;
}

void next(Turns& t) {
  if (!anyIn(t)) return;
  if (t.current < 0) {
    t.current = 0;
    while (t.e[t.current].out) ++t.current;
    return;
  }
  do {
    ++t.current;
    if (t.current >= t.n) {
      t.current = 0;
      ++t.round;
    }
  } while (t.e[t.current].out);
}

int upNext(const Turns& t, bool* newRound) {
  if (newRound) *newRound = false;
  for (int k = 1; k <= t.n; ++k) {
    const int i = t.current + k;
    if (t.e[i % t.n].out) continue;
    if (newRound) *newRound = i >= t.n;
    return i % t.n;
  }
  return -1;
}

void previous(Turns& t) {
  if (!anyIn(t) || t.current < 0) return;
  do {
    --t.current;
    if (t.current < 0) {
      if (t.round <= 1) {
        // Before the first turn of the first round: nobody's turn yet.
        t.current = -1;
        t.round = 1;
        return;
      }
      t.current = t.n - 1;
      --t.round;
    }
  } while (t.e[t.current].out);
}

void restart(Turns& t) {
  t.round = 1;
  t.current = -1;
  for (int i = 0; i < t.n; ++i) t.e[i].out = false;
}

void clear(Turns& t) { t = Turns{}; }

int serialize(const Turns& t, char* out, const int size) {
  int used = std::snprintf(out, size, "T %d %d %d %d\n", t.round, t.current, t.n, t.nextSeq);
  if (used < 0 || used >= size) return -1;
  for (int i = 0; i < t.n; ++i) {
    const Entry& e = t.e[i];
    const int n = std::snprintf(out + used, size - used, "%d %d %d %s\n", e.init, e.out ? 1 : 0, e.seq, e.name);
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  return used;
}

bool parse(const char* in, Turns& out) {
  if (!in || in[0] != 'T') return false;
  Turns t;
  const char* p = in + 1;
  char* end = nullptr;
  long v[4];
  for (long& x : v) {
    x = std::strtol(p, &end, 10);
    if (end == p) return false;
    p = end;
  }
  if (v[0] < 1 || v[0] > 9999 || v[2] < 0 || v[2] > kMaxEntries || v[1] < -1 || v[1] >= v[2] || v[3] < 0 || v[3] > 255)
    return false;
  t.round = static_cast<int>(v[0]);
  t.current = static_cast<int>(v[1]);
  t.n = static_cast<int>(v[2]);
  t.nextSeq = static_cast<uint8_t>(v[3]);
  for (int i = 0; i < t.n; ++i) {
    while (*p == '\n' || *p == ' ') ++p;
    long w[3];
    for (long& x : w) {
      x = std::strtol(p, &end, 10);
      if (end == p) return false;
      p = end;
    }
    if (*p == ' ') ++p;
    const char* nl = std::strchr(p, '\n');
    const int len = nl ? static_cast<int>(nl - p) : static_cast<int>(std::strlen(p));
    char name[kNameBytes * 2] = {};
    std::snprintf(name, sizeof(name), "%.*s", len < static_cast<int>(sizeof(name)) - 1 ? len : 0, p);
    p += len;
    Entry& e = t.e[i];
    copyName(e.name, name);
    e.init = static_cast<int16_t>(clampInit(static_cast<int>(w[0])));
    e.out = w[1] != 0;
    e.seq = static_cast<uint8_t>(w[2]);
  }
  out = t;
  return true;
}

}  // namespace turns
