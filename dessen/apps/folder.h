#pragma once
// A folder of .txt files: /<name> on the card, the folder CrossDeck reads, or
// the app's own where there is no such folder. An empty one gets an example
// file, so there is something to open and the format shows.
#include <cctype>
#include <cstdio>
#include <cstring>

#include "dessen.h"

namespace folder {

constexpr int NAME_BYTES = 64;
constexpr int MAX_FILES = 32;

inline char dir[160];  // the folder in use, no trailing slash
inline int dir_len;
inline bool on_card;  // /<name>, not the app's own
inline char app_dir[160];
inline int app_len;
inline char files[MAX_FILES][NAME_BYTES];
inline int nfiles;

inline int path_of(const char* name, char* out, int size) {
  return std::snprintf(out, size, "%.*s/%s", dir_len, dir, name);
}

inline bool ends_txt(const char* s, int n) {
  if (n < 5) return false;
  const char* e = s + n - 4;
  return e[0] == '.' && (e[1] | 0x20) == 't' && (e[2] | 0x20) == 'x' && (e[3] | 0x20) == 't';
}

inline int casecmp(const char* a, const char* b) {
  for (;; ++a, ++b) {
    const int ca = std::tolower(static_cast<unsigned char>(*a)), cb = std::tolower(static_cast<unsigned char>(*b));
    if (ca != cb || !ca) return ca - cb;
  }
}

// The .txt files of `dir`, A to Z. False when the folder cannot be read.
inline bool list() {
  static char names[4096];
  const int got = dsn_fs_list(dir, dir_len, names, sizeof names - 1);
  if (got < 0) return false;
  names[got] = 0;
  nfiles = 0;
  for (char* line = names; *line && nfiles < MAX_FILES;) {
    char* nl = std::strchr(line, '\n');
    const int n = nl ? static_cast<int>(nl - line) : static_cast<int>(std::strlen(line));
    if (n > 0 && line[0] != '.' && line[n - 1] != '/' && n < NAME_BYTES && ends_txt(line, n)) {
      std::memcpy(files[nfiles], line, n);
      files[nfiles][n] = 0;
      ++nfiles;
    }
    if (!nl) break;
    line = nl + 1;
  }
  for (int i = 1; i < nfiles; ++i)
    for (int j = i; j > 0 && casecmp(files[j - 1], files[j]) > 0; --j) {
      char t[NAME_BYTES];
      std::memcpy(t, files[j], sizeof t);
      std::memcpy(files[j], files[j - 1], sizeof t);
      std::memcpy(files[j - 1], t, sizeof t);
    }
  return true;
}

// The app's own folder. False when there is none to save in.
inline bool find_app_dir() {
  app_len = dsn_fs_app_dir(app_dir, sizeof app_dir - 1);
  if (app_len <= 0) app_len = 0;
  app_dir[app_len] = 0;
  return app_len > 0;
}

// Picks the folder (`card` such as "/prompts") and lists it, after writing the
// example when it is empty.
inline void scan(const char* card, const char* example_name, const char* example) {
  dir_len = std::snprintf(dir, sizeof dir, "%s", card);
  on_card = list();
  if (!on_card) {
    dir_len = std::snprintf(dir, sizeof dir, "%s", app_dir);
    list();
  }
  if (nfiles) return;
  char path[256];
  const int n = path_of(example_name, path, sizeof path);
  dsn_fs_write(path, n, example, static_cast<int>(std::strlen(example)));
  list();
}

// "Getting started.txt" reads "Getting started".
inline void shown(const char* file, char* out, int size) {
  int n = static_cast<int>(std::strlen(file));
  if (ends_txt(file, n)) n -= 4;
  std::snprintf(out, size, "%.*s", n, file);
}

}  // namespace folder
