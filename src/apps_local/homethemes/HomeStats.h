#pragma once

// What CrossDeck's Home themes show about your reading, taken from Reading
// Stats' own records (apps_local/readingstats): the open book's time, sessions
// and progress, and the streak and this week's time across every book.
//
// Read on demand and kept until the records change (the session file's size
// is the key), so a Home re-render for a selection change reads nothing.

#include <cstdint>
#include <string>

namespace homestats {

struct Book {
  bool any = false;          // at least one recorded session
  uint32_t seconds = 0;      // reading time in this book
  int sessions = 0;
  int progressPercent = -1;  // from the newest session; -1 when unknown
  int32_t firstDay = 0;      // local day of the earliest session found
};

struct Overall {
  bool clock = false;     // false until the clock is trusted: no "today"
  int streak = 0;         // days in a row with a minute's reading
  uint32_t weekSeconds = 0;
  uint32_t todaySeconds = 0;
  int finishedThisYear = 0;
};

// For the book at `path` (the reader's path for it).
const Book& book(const std::string& path);
const Overall& overall();

// "3h 20m", "45m", "<1m"
void formatDuration(uint32_t seconds, char* out, size_t size);
// "12 MAR"
void formatDay(int32_t day, char* out, size_t size);

}  // namespace homestats
