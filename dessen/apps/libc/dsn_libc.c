// The few C library functions CrossDeck's oracle code calls, for a Dessen app,
// which links no libc. Dessen's own sdk/rt.c already gives memcpy, memset and
// memmove.
//
// snprintf here handles what that code writes and nothing more: %s (with a
// precision, %.15s), %c, %d and %u (with a sign flag, zero padding and a
// width, and an l, which changes nothing where a long is an int), %x, and %%. Anything else is copied through as it
// stands, so a new format shows up in the screen rather than reading past the arguments. tests/test_libc.cpp holds it
// to the host's snprintf.
#include <stdarg.h>
#include <stddef.h>

#ifndef DSN_LIBC_PREFIX
#define DSN_LIBC_PREFIX(name) name
#endif

size_t DSN_LIBC_PREFIX(strlen)(const char* s) {
  size_t n = 0;
  while (s[n]) ++n;
  return n;
}

char* DSN_LIBC_PREFIX(strchr)(const char* s, int c) {
  for (;; ++s) {
    if (*s == (char)c) return (char*)s;
    if (!*s) return 0;
  }
}

int DSN_LIBC_PREFIX(strcmp)(const char* a, const char* b) {
  while (*a && *a == *b) ++a, ++b;
  return (unsigned char)*a - (unsigned char)*b;
}

int DSN_LIBC_PREFIX(strncmp)(const char* a, const char* b, size_t n) {
  for (; n; --n, ++a, ++b) {
    if (*a != *b) return (unsigned char)*a - (unsigned char)*b;
    if (!*a) return 0;
  }
  return 0;
}

int DSN_LIBC_PREFIX(memcmp)(const void* a, const void* b, size_t n) {
  const unsigned char *p = (const unsigned char*)a, *q = (const unsigned char*)b;
  for (; n; --n, ++p, ++q)
    if (*p != *q) return *p - *q;
  return 0;
}

int DSN_LIBC_PREFIX(toupper)(int c) { return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c; }
int DSN_LIBC_PREFIX(tolower)(int c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }
int DSN_LIBC_PREFIX(isspace)(int c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
int DSN_LIBC_PREFIX(isdigit)(int c) { return c >= '0' && c <= '9'; }

// Base 10 (or 0, read as 10): what the oracle's save reader asks for.
long DSN_LIBC_PREFIX(strtol)(const char* s, char** end, int base) {
  const char* p = s;
  (void)base;
  while (DSN_LIBC_PREFIX(isspace)((unsigned char)*p)) ++p;
  int neg = 0;
  if (*p == '+' || *p == '-') neg = *p++ == '-';
  if (!DSN_LIBC_PREFIX(isdigit)((unsigned char)*p)) {
    if (end) *end = (char*)s;
    return 0;
  }
  unsigned long v = 0;
  while (DSN_LIBC_PREFIX(isdigit)((unsigned char)*p)) {
    const unsigned long next = v * 10 + (unsigned long)(*p - '0');
    v = next < v ? (unsigned long)-1 : next;  // stays clamped once it overflows
    ++p;
  }
  if (end) *end = (char*)p;
  const unsigned long max = (unsigned long)-1 >> 1;
  if (neg) return v > max ? -(long)max - 1 : -(long)v;
  return v > max ? (long)max : (long)v;
}

// Base 10, as strtol; a leading minus wraps, as the C library's does.
unsigned long DSN_LIBC_PREFIX(strtoul)(const char* s, char** end, int base) {
  const char* p = s;
  (void)base;
  while (DSN_LIBC_PREFIX(isspace)((unsigned char)*p)) ++p;
  int neg = 0;
  if (*p == '+' || *p == '-') neg = *p++ == '-';
  if (!DSN_LIBC_PREFIX(isdigit)((unsigned char)*p)) {
    if (end) *end = (char*)s;
    return 0;
  }
  unsigned long v = 0;
  int over = 0;
  while (DSN_LIBC_PREFIX(isdigit)((unsigned char)*p)) {
    const unsigned long d = (unsigned long)(*p - '0');
    if (v > ((unsigned long)-1 - d) / 10) over = 1;
    v = v * 10 + d;
    ++p;
  }
  if (end) *end = (char*)p;
  if (over) return (unsigned long)-1;
  return neg ? (unsigned long)0 - v : v;
}

// Puts one byte; counts it even past the end, as snprintf counts.
typedef struct {
  char* out;
  size_t size, n;
} sink;

static void put(sink* k, char c) {
  if (k->n + 1 < k->size) k->out[k->n] = c;
  ++k->n;
}

int DSN_LIBC_PREFIX(vsnprintf)(char* out, size_t size, const char* f, va_list ap) {
  sink k = {out, size, 0};
  while (*f) {
    if (*f != '%') {
      put(&k, *f++);
      continue;
    }
    const char* start = f++;
    int left = 0, plus = 0, zero = 0, space = 0, width = 0, prec = -1;
    for (;; ++f) {
      if (*f == '-')
        left = 1;
      else if (*f == '+')
        plus = 1;
      else if (*f == '0')
        zero = 1;
      else if (*f == ' ')
        space = 1;
      else
        break;
    }
    if (*f == '*') {
      width = va_arg(ap, int);
      if (width < 0) left = 1, width = -width;
      ++f;
    }
    while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
    if (*f == '.') {
      prec = 0;
      ++f;
      if (*f == '*') {
        prec = va_arg(ap, int);
        ++f;
      }
      while (*f >= '0' && *f <= '9') prec = prec * 10 + (*f++ - '0');
    }
    // `l`: a long. Read as what it is on this target, so the host test sees
    // the same; a long long is not handled.
    int is_long = 0;
    if (*f == 'l' && f[1] != 'l') is_long = 1, ++f;
    char buf[24];
    const char* s = buf;
    int len = 0;
    char sign = 0;
    switch (*f) {
      case 's': {
        s = va_arg(ap, const char*);
        if (!s) s = "(null)";
        while (s[len] && (prec < 0 || len < prec)) ++len;
        zero = 0;
        break;
      }
      case 'c':
        buf[0] = (char)va_arg(ap, int);
        len = 1;
        zero = 0;
        break;
      case 'd':
      case 'i':
      case 'u':
      case 'x': {
        unsigned long v;
        if (*f == 'd' || *f == 'i') {
          const long sv = is_long ? va_arg(ap, long) : va_arg(ap, int);
          v = sv < 0 ? (unsigned long)(-(sv + 1)) + 1 : (unsigned long)sv;
          sign = sv < 0 ? '-' : plus ? '+' : space ? ' ' : 0;
        } else {
          v = is_long ? va_arg(ap, unsigned long) : va_arg(ap, unsigned);
        }
        const unsigned base = *f == 'x' ? 16 : 10;
        char rev[24];
        int r = 0;
        do rev[r++] = "0123456789abcdef"[v % base];
        while (v /= base);
        while (r < prec) rev[r++] = '0';
        while (r) buf[len++] = rev[--r];
        if (prec >= 0) zero = 0;
        break;
      }
      case '%':
        buf[0] = '%';
        len = 1;
        width = 0;
        break;
      default:
        // Not one this handles: the directive as written, then go on.
        for (const char* c = start; c <= f && *c; ++c) put(&k, *c);
        if (*f) ++f;
        continue;
    }
    ++f;
    const int body = len + (sign ? 1 : 0);
    const int pad = width > body ? width - body : 0;
    if (!left && !zero)
      for (int i = 0; i < pad; ++i) put(&k, ' ');
    if (sign) put(&k, sign);
    if (!left && zero)
      for (int i = 0; i < pad; ++i) put(&k, '0');
    for (int i = 0; i < len; ++i) put(&k, s[i]);
    if (left)
      for (int i = 0; i < pad; ++i) put(&k, ' ');
  }
  if (size) out[k.n < size ? k.n : size - 1] = 0;
  return (int)k.n;
}

int DSN_LIBC_PREFIX(snprintf)(char* out, size_t size, const char* f, ...) {
  va_list ap;
  va_start(ap, f);
  const int n = DSN_LIBC_PREFIX(vsnprintf)(out, size, f, ap);
  va_end(ap);
  return n;
}
