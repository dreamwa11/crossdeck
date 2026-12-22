#include "MyTables.h"

#include <cstdio>
#include <cstring>

namespace mytables {

namespace {

bool digit(const char c) { return c >= '0' && c <= '9'; }
bool space(const char c) { return c == ' ' || c == '\t'; }

// Copies `in`, cut with an ellipsis and never inside a character.
void cut(char* out, const int size, const char* in) {
  int n = static_cast<int>(std::strlen(in));
  if (n < size) {
    std::memcpy(out, in, n + 1);
    return;
  }
  n = size - 4;
  while (n > 0 && (static_cast<unsigned char>(in[n]) & 0xC0) == 0x80) --n;
  while (n > 0 && in[n - 1] == ' ') --n;
  std::memcpy(out, in, n);
  std::memcpy(out + n, "...", 4);
}

// The length of the UTF-8 character at `s`, or 0 when it is not one.
int utf8(const unsigned char* s) {
  const int n = s[0] < 0x80 ? 1 : (s[0] & 0xE0) == 0xC0 ? 2 : (s[0] & 0xF0) == 0xE0 ? 3 : (s[0] & 0xF8) == 0xF0 ? 4 : 0;
  for (int i = 1; i < n; ++i)
    if ((s[i] & 0xC0) != 0x80) return 0;
  return n;
}

// Tidies a line in place: controls and hard spaces to spaces, typographic
// quotes, dashes and dots to the ones every font here has, a stray byte to
// "?". Returns whether there was a stray byte.
bool tidy(char* s) {
  bool stray = false;
  char* w = s;
  const char* r = s;
  while (*r) {
    const auto* u = reinterpret_cast<const unsigned char*>(r);
    const int n = utf8(u);
    if (n == 0) {
      stray = true;
      *w++ = '?';
      ++r;
    } else if (n == 1) {
      *w++ = u[0] < 0x20 || u[0] == 0x7F ? ' ' : *r;
      ++r;
    } else {
      const char* as = nullptr;
      if (n == 2 && u[0] == 0xC2 && u[1] == 0xA0) {
        as = " ";
      } else if (n == 3 && u[0] == 0xE2 && u[1] == 0x80) {
        const unsigned char c = u[2];
        if (c == 0x98 || c == 0x99) as = "'";
        if (c == 0x9C || c == 0x9D) as = "\"";
        if (c >= 0x90 && c <= 0x95) as = "-";
        if (c == 0xA6) as = "...";
        if (c == 0xAF || c == 0x89) as = " ";
        if (c == 0xA2) as = "*";
        if (c == 0x8B) as = "";
      }
      if (as) {
        while (*as) *w++ = *as++;
      } else {
        for (int i = 0; i < n; ++i) *w++ = r[i];
      }
      r += n;
    }
  }
  *w = '\0';
  return stray;
}

char* trim(char* s) {
  while (space(*s)) ++s;
  char* end = s + std::strlen(s);
  while (end > s && space(end[-1])) --end;
  *end = '\0';
  return s;
}

// Digits at `s`, up to six, into `v`: all zeros are the top of the die, so 0
// is 10, 00 is 100 and 000 is 1000. Returns how many digits, 0 for none.
int number(const char* s, int32_t& v) {
  int n = 0;
  int32_t value = 0;
  int32_t top = 1;
  while (digit(s[n]) && n < 6) {
    value = value * 10 + (s[n] - '0');
    top *= 10;
    ++n;
  }
  if (digit(s[n])) return 0;
  v = value ? value : top;
  return n;
}

// Whether a number could be on a d66: 11 to 16, 21 to 26 .. 61 to 66.
bool on66(const int32_t v) { return v >= 11 && v <= 66 && v % 10 >= 1 && v % 10 <= 6; }

// The next number on the die after `v`: its order on a d66, or v + 1.
int after(const Style style, const int v) { return style == Style::D66 && v % 10 == 6 ? v + 5 : v + 1; }

const char* const kOracleWord[kOracles] = {"fantasy", "scifi", "mystery", "onepage", "recluse", "mythic", "mytables"};

// The next line of `p` up to `out`; false at the end.
bool takeLine(const char*& p, char* out, const int size) {
  if (!*p) return false;
  const char* nl = std::strchr(p, '\n');
  const int n = nl ? static_cast<int>(nl - p) : static_cast<int>(std::strlen(p));
  const int k = n < size ? n : size - 1;
  std::memcpy(out, p, k);
  out[k] = '\0';
  p += nl ? n + 1 : n;
  return true;
}

bool readNumber(const char*& p, int& v) {
  while (*p == ' ') ++p;
  if (!digit(*p)) return false;
  v = 0;
  while (digit(*p) && v < 100000) v = v * 10 + (*p++ - '0');
  return true;
}

// Appends to out; false when it does not fit.
bool put(char* out, const int size, int& used, const char* text) {
  const int n = static_cast<int>(std::strlen(text));
  if (used + n >= size) return false;
  std::memcpy(out + used, text, n + 1);
  used += n;
  return true;
}

}  // namespace

// ---- the library -----------------------------------------------------------------

void clear(Library& lib) {
  lib.files = 0;
  lib.tables = 0;
  lib.problems = 0;
}

int find(const Library& lib, const char* file, const char* name) {
  for (int i = 0; i < lib.tables; ++i)
    if (std::strcmp(lib.table[i].name, name) == 0 && std::strcmp(lib.file[lib.table[i].file], file) == 0) return i;
  return -1;
}

void shownFile(const char* file, char* out, const int size) {
  cut(out, size, file);
  const int n = static_cast<int>(std::strlen(out));
  if (n > 4 && out[n - 4] == '.') out[n - 4] = '\0';
}

void dieName(const TableInfo& t, char* out, const int size) { std::snprintf(out, size, "d%d", t.sides); }

void where(const Library& lib, const Problem& p, char* out, const int size) {
  char file[40];
  cut(file, sizeof(file), p.what == Trouble::LongName || p.what == Trouble::TooMany ? p.quote : lib.file[p.file]);
  if (p.line) {
    std::snprintf(out, size, "%s, line %d", file, p.line);
  } else if (p.what == Trouble::Gap || p.what == Trouble::NoResults) {
    std::snprintf(out, size, "%s, %s", file, p.quote);
  } else {
    std::snprintf(out, size, "%s", file);
  }
}

void explain(const Problem& p, char* out, const int size) {
  switch (p.what) {
    case Trouble::NoNumber:
      std::snprintf(out, size, "\"%s\" has no number, but the rest of the table does. Skipped.", p.quote);
      return;
    case Trouble::Overlap:
      std::snprintf(out, size, "\"%s\" overlaps line %d. The first line wins.", p.quote, p.b);
      return;
    case Trouble::Gap: {
      char run[32];
      if (p.a == p.b) {
        std::snprintf(run, sizeof(run), "%d", p.a);
      } else {
        std::snprintf(run, sizeof(run), "%d to %d", p.a, p.b);
      }
      if (p.more) {
        std::snprintf(out, size, "Nothing for %s, and %d more. Rolling one of those says so.", run, p.more);
      } else {
        std::snprintf(out, size, "Nothing for %s. Rolling %s says so.", run, p.a == p.b ? "it" : "one of those");
      }
      return;
    }
    case Trouble::Backwards:
      std::snprintf(out, size, "\"%s\" runs backwards. Put the low number first. Skipped.", p.quote);
      return;
    case Trouble::ZeroFirst:
      std::snprintf(out, size, "\"%s\" starts at zero, but zero is the top of the die. Put it last. Skipped.", p.quote);
      return;
    case Trouble::TooBig:
      std::snprintf(out, size, "\"%s\" goes past %d, the biggest die. Skipped.", p.quote, kMaxNumber);
      return;
    case Trouble::NoText:
      std::snprintf(out, size, "\"%s\" has nothing after its number. Skipped.", p.quote);
      return;
    case Trouble::NoName:
      std::snprintf(out, size, "A table with no name after its ##. It is listed as \"%s\".", p.quote);
      return;
    case Trouble::NoResults:
      std::snprintf(out, size, "This table has no results to roll, so it is not listed.");
      return;
    case Trouble::Empty:
      std::snprintf(out, size, "There is no table in this file.");
      return;
    case Trouble::NotText:
      std::snprintf(out, size, "This is not a plain text file. Save it as UTF-8 text.");
      return;
    case Trouble::OddLetters:
      std::snprintf(out, size, "Some letters cannot be read and show as \"?\". Save it as UTF-8 text.");
      return;
    case Trouble::TooLong:
      std::snprintf(out, size, "Only the first %d KB is read. Split it into smaller files.",
                    static_cast<int>(kFileBytes / 1024));
      return;
    case Trouble::LongName:
      std::snprintf(out, size, "This file's name is too long. Skipped.");
      return;
    case Trouble::NoRead:
      std::snprintf(out, size, "This file could not be read.");
      return;
    case Trouble::TooMany:
      std::snprintf(out, size, "There is room for %d tables in %d files. The rest are not listed.", kMaxTables,
                    kMaxFiles);
      return;
  }
  out[0] = '\0';
}

// ---- reading -----------------------------------------------------------------------

void Reader::open(const Source& s, const uint32_t at, const uint16_t lineBefore) {
  src = s;
  have = 0;
  pos = 0;
  offset = at;
  lineNo = lineBefore;
}

int Reader::byte() {
  if (pos == have) {
    if (offset >= kFileBytes) {
      char more;
      if (src.read(src.ctx, offset, &more, 1) > 0) tooLong = true;
      return -1;
    }
    const uint32_t room = kFileBytes - offset;
    const int want = room < sizeof(window) ? static_cast<int>(room) : static_cast<int>(sizeof(window));
    const int n = src.read(src.ctx, offset, window, want);
    if (n < 0) failed = true;
    if (n <= 0) return -1;
    have = n;
    pos = 0;
    offset += static_cast<uint32_t>(n);
  }
  return static_cast<unsigned char>(window[pos++]);
}

bool Reader::next() {
  lineAt = offset - static_cast<uint32_t>(have - pos);
  int n = 0;
  int c = byte();
  if (c < 0) return false;
  // "\n" ends a line, and so does "\r", alone or before a "\n".
  for (; c >= 0 && c != '\n' && c != '\r'; c = byte()) {
    if (n < kLineBytes - 1) line[n++] = c ? static_cast<char>(c) : ' ';
  }
  if (c == '\r') {
    const int d = byte();
    if (d >= 0 && d != '\n') --pos;
  }
  line[n] = '\0';
  if (n == kLineBytes - 1) {
    // Cut between characters, not inside one.
    int k = n;
    while (k > 0 && (static_cast<unsigned char>(line[k - 1]) & 0xC0) == 0x80) --k;
    if (k > 0 && k > n - 4 && utf8(reinterpret_cast<unsigned char*>(line + k - 1)) == 0) line[k - 1] = '\0';
  }
  if (lineAt == 0 && std::memcmp(line, "\xEF\xBB\xBF", 3) == 0) std::memmove(line, line + 3, std::strlen(line + 3) + 1);
  if (tidy(line)) odd = true;
  if (lineNo < 0xFFFF) ++lineNo;
  return true;
}

void Reader::parse(Line& out) {
  out = Line{};
  char* s = trim(line);
  if (s[0] == '\0') return;
  if (s[0] == '#') {
    if (s[1] != '#') return;  // a note
    while (*s == '#') ++s;
    out.kind = Line::Heading;
    out.whole = trim(s);
    return;
  }
  out.kind = Line::Result;
  if ((s[0] == '-' || s[0] == '*') && space(s[1])) {
    out.text = true;
    out.whole = out.rest = trim(s + 1);
    if (!out.whole[0]) out.kind = Line::Blank;
    return;
  }
  out.whole = out.rest = s;
  int32_t lo = 0;
  int n = number(s, lo);
  if (n == 0) return;
  bool zeroLo = true;
  for (int i = 0; i < n; ++i) zeroLo = zeroLo && s[i] == '0';
  int at = n;
  // "01-05" or "1 - 5".
  int k = n;
  while (space(s[k])) ++k;
  int32_t hi = lo;
  bool range = false;
  if (s[k] == '-') {
    ++k;
    while (space(s[k])) ++k;
    int32_t v = 0;
    const int m = number(s + k, v);
    if (m && (s[k + m] == '\0' || space(s[k + m]) ||
              (std::strchr(".:)", s[k + m]) && (s[k + m + 1] == '\0' || space(s[k + m + 1]))))) {
      range = true;
      hi = v;
      at = k + m;
    }
  }
  // Then ".", ":" or ")", and a space or the end: "6.5 metres" is words.
  if (s[at] && std::strchr(".:)", s[at])) ++at;
  if (s[at] && !space(s[at])) return;
  while (space(s[at])) ++at;
  // "6 - Rain", "6 | Rain".
  if ((s[at] == '-' || s[at] == '|' || s[at] == '=') && (space(s[at + 1]) || !s[at + 1])) {
    ++at;
    while (space(s[at])) ++at;
  }
  out.number = true;
  out.range = range;
  out.lo = lo;
  out.hi = hi;
  out.zeroFirst = range && zeroLo && hi < lo;
  out.rest = s + at;
}

void Reader::trouble(Library& lib, const uint8_t file, const Trouble what, const uint16_t at, const char* quote,
                     const int a, const int b, const int more) {
  if (lib.problems < kMaxProblems) {
    Problem& p = lib.problem[lib.problems];
    p.what = what;
    p.file = file;
    p.line = at;
    p.a = static_cast<uint16_t>(a);
    p.b = static_cast<uint16_t>(b);
    p.more = static_cast<uint16_t>(more);
    cut(p.quote, sizeof(p.quote), quote);
  }
  if (lib.problems < 0xFFFF) ++lib.problems;
}

// Decides how a table is rolled, by reading its lines from `t.at` to `end`, and
// adds it with whatever is wrong in it.
void Reader::finish(Library& lib, const uint8_t file, TableInfo& t, const uint32_t end) {
  const Source s = src;
  Line l;
  int results = 0;
  int numbered = 0;
  bool range = false;
  bool all66 = true;
  int32_t low = kMaxNumber + 1;
  int32_t high = 0;
  open(s, t.at, static_cast<uint16_t>(t.line - 1));
  while (lineAtEnd() < end && next()) {
    parse(l);
    if (l.kind != Line::Result) continue;
    ++results;
    if (!l.number) continue;
    ++numbered;
    range = range || l.range;
    all66 = all66 && on66(l.lo) && on66(l.hi);
    if (l.lo < low) low = l.lo;
    if (l.hi > high) high = l.hi;
  }
  if (results == 0) {
    trouble(lib, file, Trouble::NoResults, 0, t.name);
    return;
  }
  if (!range && numbered < results) {
    t.style = Style::Even;
    t.sides = static_cast<uint16_t>(results < kMaxNumber ? results : kMaxNumber);
  } else {
    t.style = all66 && (low == 11 || high == 66) ? Style::D66 : Style::Numbered;
    std::memset(seen, 0, sizeof(seen));
    const auto has = [this](const int v) { return (seen[v / 8] >> (v % 8) & 1) != 0; };
    int top = 0;
    const uint16_t before = lib.problems;
    open(s, t.at, static_cast<uint16_t>(t.line - 1));
    while (lineAtEnd() < end && next()) {
      parse(l);
      if (l.kind != Line::Result) continue;
      if (!l.number) {
        trouble(lib, file, Trouble::NoNumber, lineNo, l.whole);
      } else if (l.zeroFirst) {
        trouble(lib, file, Trouble::ZeroFirst, lineNo, l.whole);
      } else if (l.hi > kMaxNumber || l.lo > kMaxNumber) {
        trouble(lib, file, Trouble::TooBig, lineNo, l.whole);
      } else if (l.hi < l.lo) {
        trouble(lib, file, Trouble::Backwards, lineNo, l.whole);
      } else if (!l.rest[0]) {
        trouble(lib, file, Trouble::NoText, lineNo, l.whole);
      } else {
        int clash = 0;
        for (int v = l.lo; v <= l.hi; ++v) {
          if (t.style == Style::D66 && !on66(v)) continue;
          if (has(v)) {
            if (!clash) clash = v;
          } else {
            seen[v / 8] = static_cast<uint8_t>(seen[v / 8] | 1 << (v % 8));
          }
        }
        if (l.hi > top) top = l.hi;
        if (clash) trouble(lib, file, Trouble::Overlap, lineNo, l.whole, clash);
      }
    }
    if (top == 0) {
      trouble(lib, file, Trouble::NoResults, 0, t.name);
      return;
    }
    t.sides = static_cast<uint16_t>(t.style == Style::D66 ? 66 : top);
    // Which line each clash is with.
    bool clashes = false;
    for (int i = before; i < lib.problems && i < kMaxProblems; ++i)
      clashes = clashes || lib.problem[i].what == Trouble::Overlap;
    if (clashes) {
      open(s, t.at, static_cast<uint16_t>(t.line - 1));
      while (lineAtEnd() < end && next()) {
        parse(l);
        if (l.kind != Line::Result || !l.number || !l.rest[0]) continue;
        for (int i = before; i < lib.problems && i < kMaxProblems; ++i) {
          Problem& p = lib.problem[i];
          if (p.what == Trouble::Overlap && !p.b && p.a >= l.lo && p.a <= l.hi) p.b = lineNo;
        }
      }
    }
    // The numbers no line has: the first run of them, and how many more.
    int from = 0;
    int to = 0;
    int more = 0;
    bool running = false;
    for (int v = t.style == Style::D66 ? 11 : 1; v <= t.sides; v = after(t.style, v)) {
      if (has(v)) {
        running = false;
      } else if (!from) {
        from = to = v;
        running = true;
      } else if (running) {
        to = v;
      } else {
        ++more;
      }
    }
    if (from) trouble(lib, file, Trouble::Gap, 0, t.name, from, to, more);
  }
  if (lib.tables == kMaxTables) {
    trouble(lib, file, Trouble::TooMany, 0, lib.file[file]);
    return;
  }
  t.file = file;
  lib.table[lib.tables++] = t;
}

void Reader::scan(const Source& source, const char* fileName, Library& lib) {
  failed = tooLong = odd = false;
  if (std::strlen(fileName) >= kFileNameBytes) {
    trouble(lib, 0, Trouble::LongName, 0, fileName);
    return;
  }
  if (lib.files == kMaxFiles) {
    trouble(lib, 0, Trouble::TooMany, 0, fileName);
    return;
  }
  const uint8_t file = lib.files++;
  std::memcpy(lib.file[file], fileName, std::strlen(fileName) + 1);

  open(source, 0, 0);
  // UTF-16, or something that is not text.
  char head[2] = {};
  const int got = source.read(source.ctx, 0, head, 2);
  if (got < 0) {
    trouble(lib, file, Trouble::NoRead, 0, fileName);
    return;
  }
  const auto h0 = static_cast<unsigned char>(head[0]);
  const auto h1 = static_cast<unsigned char>(head[1]);
  if (got == 2 && ((h0 == 0xFF && h1 == 0xFE) || (h0 == 0xFE && h1 == 0xFF) || !h0 || !h1)) {
    trouble(lib, file, Trouble::NotText, 0, fileName);
    return;
  }

  TableInfo t;
  shownFile(fileName, t.name, sizeof(t.name));
  t.at = 0;
  t.line = 1;
  bool named = false;  // past the first heading
  bool any = false;    // a result since the last heading
  bool found = false;  // a table at all
  Line l;
  while (true) {
    const bool more = next();
    if (more) parse(l);
    if (more && l.kind == Line::Result) any = found = true;
    if (more && l.kind != Line::Heading) continue;
    // A heading or the end: the table so far is whole. finish() reads it
    // again, so what comes next is remembered.
    TableInfo up;
    if (more) {
      cut(up.name, sizeof(up.name), l.whole);
      if (!up.name[0]) {
        std::snprintf(up.name, sizeof(up.name), "Line %d", lineNo);
        trouble(lib, file, Trouble::NoName, lineNo, up.name);
      }
      found = true;
    }
    const uint32_t end = more ? lineAt : 0xFFFFFFFFu;
    const uint32_t resume = lineAtEnd();
    const uint16_t at = lineNo;
    if (named || any) finish(lib, file, t, end);
    if (!more) break;
    open(source, resume, at);
    up.at = resume;
    up.line = static_cast<uint16_t>(at + 1);
    t = up;
    named = true;
    any = false;
  }
  if (failed) trouble(lib, file, Trouble::NoRead, 0, fileName);
  if (!found && !failed) trouble(lib, file, Trouble::Empty, 0, fileName);
  if (odd) trouble(lib, file, Trouble::OddLetters, 0, fileName);
  if (tooLong) trouble(lib, file, Trouble::TooLong, 0, fileName);
}

bool Reader::look(const Source& source, const TableInfo& t, const int number, Roll& out) {
  failed = false;
  out = Roll{};
  cut(out.table, sizeof(out.table), t.name);
  out.number = static_cast<uint16_t>(number);
  out.sides = t.sides;
  out.style = t.style;
  open(source, t.at, static_cast<uint16_t>(t.line - 1));
  Line l;
  int nth = 0;
  while (next()) {
    parse(l);
    if (l.kind == Line::Heading) break;
    if (l.kind != Line::Result) continue;
    if (t.style == Style::Even) {
      if (++nth != number) continue;
      cut(out.text, sizeof(out.text), l.whole);
      return true;
    }
    if (!l.number || !l.rest[0] || l.hi < l.lo || l.hi > kMaxNumber || number < l.lo || number > l.hi) continue;
    out.lo = static_cast<uint16_t>(l.lo);
    out.hi = static_cast<uint16_t>(l.hi);
    cut(out.text, sizeof(out.text), l.rest);
    return true;
  }
  return !failed;
}

int rollNumber(const TableInfo& t, int (*die)(void* ctx, int n), void* ctx) {
  if (t.style == Style::D66) {
    const int tens = die(ctx, 6) + 1;
    return tens * 10 + die(ctx, 6) + 1;
  }
  return die(ctx, t.sides) + 1;
}

// ---- the words -----------------------------------------------------------------------

namespace {
// Where the first sentence ends, or -1 when there is only one: after ".", "!"
// or "?" and a space, but not after "Mr." or "St.".
int sentence(const char* s) {
  int word = 0;
  for (int i = 0; s[i]; ++i) {
    if (s[i] == ' ') word = i + 1;
    if ((s[i] != '.' && s[i] != '!' && s[i] != '?') || s[i + 1] != ' ') continue;
    if (s[i] == '.' && i - word <= 3 && s[word] >= 'A' && s[word] <= 'Z') continue;
    return i;
  }
  return -1;
}
}  // namespace

void title(const Roll& r, char* out, const int size) {
  if (!r.text[0]) {
    std::snprintf(out, size, "Nothing for %d", r.number);
    return;
  }
  const int end = sentence(r.text);
  char first[kTextBytes];
  std::memcpy(first, r.text, sizeof(first));
  if (end >= 0) first[end + 1] = '\0';
  int n = static_cast<int>(std::strlen(first));
  // One full stop goes; "..." stays.
  if (n > 1 && first[n - 1] == '.' && first[n - 2] != '.') first[--n] = '\0';
  cut(out, size, first);
}

void body(const Roll& r, char* out, const int size) {
  if (!r.text[0]) {
    std::snprintf(out, size, "No line in the table has this number.");
    return;
  }
  const int end = sentence(r.text);
  cut(out, size, end < 0 ? "" : r.text + end + 2);
}

void meta(const Roll& r, char* out, const int size) {
  if (r.style == Style::Even) {
    std::snprintf(out, size, "Rolled %d of %d", r.number, r.sides);
  } else if (r.lo < r.hi) {
    std::snprintf(out, size, "Rolled %d on d%d (%d-%d)", r.number, r.sides, r.lo, r.hi);
  } else {
    std::snprintf(out, size, "Rolled %d on d%d", r.number, r.sides);
  }
}

void brief(const Roll& r, char* out, const int size) {
  char t[kTextBytes];
  title(r, t, sizeof(t));
  std::snprintf(out, size, "%s: %s", r.table, t);
}

// ---- the log ---------------------------------------------------------------------------

void add(Log& log, const Roll& r) {
  if (log.len == kLog) {
    std::memmove(&log.roll[0], &log.roll[1], sizeof(Roll) * (kLog - 1));
    --log.len;
  }
  log.roll[log.len++] = r;
}

void readingLogged(Log& log) {
  for (int i = 0; i < log.len; ++i)
    if (log.roll[i].newer < 0xFF) ++log.roll[i].newer;
}

int serialize(const Log& log, char* out, const int size) {
  int used = 0;
  if (!put(out, size, used, "M1\n")) return -1;
  for (int i = 0; i < log.len; ++i) {
    const Roll& r = log.roll[i];
    const int n = std::snprintf(out + used, size - used, "%d %d %d %d %d %d\t%s\t%s\n", r.number, r.sides, r.lo, r.hi,
                                static_cast<int>(r.style), r.newer, r.table, r.text);
    if (n < 0 || n >= size - used) return -1;
    used += n;
  }
  return used;
}

void parse(const char* in, Log& out) {
  out.len = 0;
  const char* p = in;
  char row[kNameBytes + kTextBytes + 48];
  if (!takeLine(p, row, sizeof(row)) || std::strcmp(row, "M1") != 0) return;
  while (takeLine(p, row, sizeof(row))) {
    char* table = std::strchr(row, '\t');
    char* text = table ? std::strchr(table + 1, '\t') : nullptr;
    if (!text) continue;
    *table++ = '\0';
    *text++ = '\0';
    int v[6];
    const char* q = row;
    bool ok = true;
    for (int& x : v) ok = ok && readNumber(q, x);
    if (!ok || !v[0] || v[0] > kMaxNumber || v[1] > kMaxNumber || v[2] > kMaxNumber || v[3] > kMaxNumber || v[4] > 2 ||
        v[5] > 255)
      continue;
    Roll r;
    r.number = static_cast<uint16_t>(v[0]);
    r.sides = static_cast<uint16_t>(v[1]);
    r.lo = static_cast<uint16_t>(v[2]);
    r.hi = static_cast<uint16_t>(v[3]);
    r.style = static_cast<Style>(v[4]);
    r.newer = static_cast<uint8_t>(v[5]);
    cut(r.table, sizeof(r.table), table);
    cut(r.text, sizeof(r.text), text);
    add(out, r);
  }
}

// ---- the settings -----------------------------------------------------------------------

bool toggle(Options& o, const Oracle k) {
  const uint8_t bit = static_cast<uint8_t>(1 << static_cast<int>(k));
  const uint8_t next = static_cast<uint8_t>(o.hidden ^ bit);
  if (next == (1 << kOracles) - 1) return false;
  o.hidden = next;
  return true;
}

Oracle visible(const Options& o, const Oracle now) {
  int k = static_cast<int>(now);
  for (int i = 0; i < kOracles; ++i, k = (k + 1) % kOracles)
    if (shows(o, static_cast<Oracle>(k))) return static_cast<Oracle>(k);
  return now;
}

void keepRoll(Options& o, const char* dice) {
  if (o.rollsLen == kRollsKept) {
    std::memmove(o.rolls[0], o.rolls[1], sizeof(o.rolls[0]) * (kRollsKept - 1));
    --o.rollsLen;
  }
  cut(o.rolls[o.rollsLen++], kDiceTextBytes, dice);
}

int serialize(const Options& o, char* out, const int size) {
  int used = 0;
  bool ok = put(out, size, used, "hidden");
  for (int i = 0; i < kOracles; ++i) {
    if (shows(o, static_cast<Oracle>(i))) continue;
    ok = ok && put(out, size, used, " ") && put(out, size, used, kOracleWord[i]);
  }
  ok = ok && put(out, size, used, o.mine ? "\nmine on" : "\nmine off");
  ok = ok && put(out, size, used, o.mythic ? "\nmythic on" : "\nmythic off");
  ok = ok && put(out, size, used, o.total ? "\ntotal on" : "\ntotal off");
  ok = ok && put(out, size, used, "\nfile ") && put(out, size, used, o.file);
  ok = ok && put(out, size, used, "\ntable ") && put(out, size, used, o.table);
  for (int i = 0; i < o.rollsLen; ++i) ok = ok && put(out, size, used, "\nroll ") && put(out, size, used, o.rolls[i]);
  ok = ok && put(out, size, used, "\n");
  return ok ? used : -1;
}

void parse(const char* in, Options& out) {
  out = Options{};
  const char* p = in;
  char row[128];
  while (takeLine(p, row, sizeof(row))) {
    char* value = std::strchr(row, ' ');
    if (value) {
      *value++ = '\0';
    } else {
      value = row + std::strlen(row);
    }
    if (std::strcmp(row, "hidden") == 0) {
      while (*value) {
        char* end = std::strchr(value, ' ');
        if (end) *end = '\0';
        for (int i = 0; i < kOracles; ++i)
          if (std::strcmp(value, kOracleWord[i]) == 0) out.hidden = static_cast<uint8_t>(out.hidden | 1 << i);
        if (!end) break;
        value = end + 1;
      }
      if (out.hidden == (1 << kOracles) - 1) out.hidden = 0;
    } else if (std::strcmp(row, "mine") == 0) {
      out.mine = std::strcmp(value, "on") == 0;
    } else if (std::strcmp(row, "mythic") == 0) {
      out.mythic = std::strcmp(value, "on") == 0;
    } else if (std::strcmp(row, "total") == 0) {
      out.total = std::strcmp(value, "off") != 0;
    } else if (std::strcmp(row, "file") == 0) {
      cut(out.file, sizeof(out.file), value);
    } else if (std::strcmp(row, "table") == 0) {
      cut(out.table, sizeof(out.table), value);
    } else if (std::strcmp(row, "roll") == 0) {
      keepRoll(out, value);
    }
  }
  if (out.mine) out.mythic = false;
}

// ---- the example -------------------------------------------------------------------------

const char kExampleName[] = "Example tables.txt";
// examples/tables/Example tables.txt, letter for letter (host-tests/mytables).
const char kExampleFile[] =
    "# Tables of your own, for the Oracle's My tables.\n"
    "# Copy .txt files like this one into /tables on the card.\n"
    "# A line starting with one # is a note and never shows.\n"
    "# Two of them, ##, start a table and give it its name.\n"
    "\n"
    "## Weather on the road\n"
    "# Numbers in front make the odds. The highest is the die: this is a d100.\n"
    "01-30 Clear and still\n"
    "31-50 Low cloud. The hills come and go.\n"
    "51-65 A thin, steady rain. Everything you own is damp by noon.\n"
    "66-78 Wind. It is in your face, whichever way you turn.\n"
    "79-88 Fog. You hear the river before you see it.\n"
    "89-95 A storm on the horizon, coming this way\n"
    "96-00 Roll twice, and both are true\n"
    "\n"
    "## Who is on the road?\n"
    "# No numbers: every line is as likely as the next.\n"
    "A tinker with a cart that squeaks in three keys\n"
    "Two sisters who are not speaking to each other\n"
    "A soldier walking home without boots\n"
    "A child who says her goose knows the way\n"
    "A tax collector, lost, and trying to hide it\n"
    "Someone wearing your coat. You are also wearing your coat.\n"
    "- 7 monks, one of them arguing with the other six\n"
    "\n"
    "## Tavern names\n"
    "# Numbered 11 to 66 in sixes: a d66, two dice read one after the other.\n"
    "11-13 The Patient Eel\n"
    "14-16 The Second Bell\n"
    "21-23 The Borrowed Ladle\n"
    "24-26 The Lantern and Louse\n"
    "31-33 The Quiet Anvil\n"
    "34-36 The Last Dry Step\n"
    "41-43 The Honest Badger\n"
    "44-46 The Upside-Down Boat\n"
    "51-53 The Widow's Kettle\n"
    "54-56 The Sleeping Magistrate\n"
    "61-63 The Half Moon and a Bit\n"
    "64-66 No name, only a painted fish\n"
    "\n"
    "## How does it go wrong?\n"
    "1 The door was never locked\n"
    "2 Someone else got here first\n"
    "3 It works, but it is loud\n"
    "4 You are recognised\n"
    "5 The price just went up\n"
    "6 Nothing goes wrong. That is worse.\n";

}  // namespace mytables
