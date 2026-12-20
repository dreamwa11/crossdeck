// Holds dessen/apps/libc/dsn_libc.c to the host's C library, for everything
// CrossDeck's oracle code and the Dessen apps ask of it.
#include <climits>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

extern "C" {
#define DSN_LIBC_PREFIX(name) dsn_##name
#include "../apps/libc/dsn_libc.c"
}

static int checks = 0, failed = 0;

// The same format and arguments through both, at a roomy size and a tight one.
template <typename... A>
static void same(const char* what, const char* fmt, A... args) {
  for (const size_t size : {size_t{128}, size_t{6}, size_t{1}}) {
    char want[128], have[128];
    std::memset(want, 'x', sizeof want);
    std::memset(have, 'x', sizeof have);
    const int wn = std::snprintf(want, size, fmt, args...);
    const int hn = dsn_snprintf(have, size, fmt, args...);
    ++checks;
    if (wn != hn || std::memcmp(want, have, size) != 0) {
      ++failed;
      std::printf("FAIL %s at %zu: \"%s\" (%d), want \"%s\" (%d)\n", what, size, have, hn, want, wn);
    }
  }
}

#define CHECK(cond, what)                                 \
  do {                                                    \
    ++checks;                                             \
    if (!(cond)) {                                        \
      ++failed;                                           \
      std::printf("FAIL %s (line %d)\n", what, __LINE__); \
    }                                                     \
  } while (0)

int main() {
  same("plain text", "an oracle");
  same("%s", "%s, %s.", "Yes", "and");
  same("%.15s", "[%.15s]", "a name longer than fifteen");
  same("%.15s short", "[%.15s]", "short");
  same("%d", "%d %d %d", 0, -7, 2147483647);
  same("INT_MIN", "%d", INT_MIN);
  same("%+d", "%+d %+d %+d", 5, -3, 0);
  same("%u", "%u", 4000000000u);
  same("%02d", "%02d:%02d", 7, 45);
  same("%5d / %-5d", "[%5d][%-5d]", 42, 42);
  same("%c", "%c%c", 'O', 'K');
  same("%x", "%x", 0xbeef);
  same("%%", "%d%%", 50);
  same("%10s / %-10s", "[%10s][%-10s]", "right", "left");
  same("empty", "");
  same("%lu", "%lu %lu", 0ul, 4294967295ul);
  same("%ld", "%ld %ld", -5l, 2147483647l);

  CHECK(dsn_strlen("Oracle") == 6 && dsn_strlen("") == 0, "strlen");
  const char* hay = "Yes, but";
  CHECK(dsn_strchr(hay, ',') == hay + 3 && dsn_strchr(hay, 'z') == nullptr && dsn_strchr(hay, 0) == hay + 8,
        "strchr finds, misses, and finds the end");
  CHECK(dsn_strcmp("abc", "abd") < 0 && dsn_strcmp("b", "a") > 0 && dsn_strcmp("x", "x") == 0, "strcmp");
  CHECK(dsn_strncmp("oracle", "orange", 3) == 0 && dsn_strncmp("oracle", "orange", 4) != 0, "strncmp");
  CHECK(dsn_toupper('a') == 'A' && dsn_toupper('Z') == 'Z' && dsn_tolower('Q') == 'q' && dsn_tolower('1') == '1',
        "toupper, tolower");

  for (const char* s : {"42", "  -17 rest", "+8", "abc", "", "2147483647", "-2147483648", "99999999999"}) {
    char *we, *he;
    const long w = std::strtol(s, &we, 10);
    const long h = dsn_strtol(s, &he, 10);
    ++checks;
    // Past the long's range the host clamps; so does this.
    if (w != h || we - s != he - s) {
      ++failed;
      std::printf("FAIL strtol(\"%s\"): %ld at %td, want %ld at %td\n", s, h, he - s, w, we - s);
    }
  }

  for (const char* s : {"42", "  17 rest", "4294967295", "4294967296", "-1", "abc", "2916098932"}) {
    char *we, *he;
    // The host's unsigned long may be 64 bits: compare what fits in 32.
    const unsigned long long w = std::strtoull(s, &we, 10);
    const unsigned long h = dsn_strtoul(s, &he, 10);
    const bool fits = w <= 0xFFFFFFFFull || s[0] == '-';
    ++checks;
    if ((fits && static_cast<uint32_t>(w) != static_cast<uint32_t>(h)) || we - s != he - s) {
      ++failed;
      std::printf("FAIL strtoul(\"%s\"): %lu at %td\n", s, h, he - s);
    }
  }

  std::printf("libc: %d checks, %d failed\n", checks, failed);
  return failed ? 1 : 0;
}
