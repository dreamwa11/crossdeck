#include "HomeStats.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <cstdint>
#include <cstdio>

#include "../readingstats/ReadingStatsCore.h"
#include "../readingstats/ReadingStatsLog.h"

namespace homestats {

namespace {

constexpr char kTag[] = "HOMESTATS";
// The newest this many sessions are enough to add a book up: a year of
// reading several times a day. Older ones are not read.
constexpr int kMaxScan = 2000;

class ReadOnlyFile : public readingstats::ByteFile {
 public:
  explicit ReadOnlyFile(HalFile& file) : file_(file) {}
  size_t size() override { return file_.size(); }
  bool truncate(size_t) override { return false; }
  bool readAt(const size_t offset, uint8_t* buffer, const size_t count) override {
    if (!file_.seek(offset)) return false;
    return file_.read(buffer, count) == static_cast<int>(count);
  }
  bool append(const uint8_t*, size_t) override { return false; }

 private:
  HalFile& file_;
};

size_t sessionsSize() {
  if (!Storage.exists(readingstats::kSessionsPath)) return 0;
  HalFile file;
  if (!Storage.openFileForRead(kTag, readingstats::kSessionsPath, file)) return 0;
  return file.size();
}

std::string cachedPath;
size_t cachedBookSize = SIZE_MAX;
Book cachedBook;
size_t cachedOverallSize = SIZE_MAX;
Overall cachedOverall;

}  // namespace

const Book& book(const std::string& path) {
  const size_t size = sessionsSize();
  if (path == cachedPath && size == cachedBookSize) return cachedBook;
  cachedPath = path;
  cachedBookSize = size;
  cachedBook = Book{};
  if (size == 0) return cachedBook;

  HalFile file;
  if (!Storage.openFileForRead(kTag, readingstats::kSessionsPath, file)) return cachedBook;
  ReadOnlyFile bytes(file);
  struct Scan {
    uint32_t id;
    Book* out;
    int seen;
  } scan{readingstats::bookId(path.c_str()), &cachedBook, 0};
  readingstats::scanSessions(
      bytes,
      [](const readingstats::Session& s, void* context) {
        auto* scan = static_cast<Scan*>(context);
        if (s.book == scan->id) {
          Book& b = *scan->out;
          // Newest first: the first one met holds the latest progress.
          if (!b.any) b.progressPercent = s.endBp / 100;
          b.any = true;
          b.seconds += s.seconds;
          ++b.sessions;
          b.firstDay = s.day;
        }
        return ++scan->seen < kMaxScan;
      },
      &scan);
  return cachedBook;
}

const Overall& overall() {
  const size_t size = sessionsSize();
  if (size == cachedOverallSize) return cachedOverall;
  cachedOverallSize = size;
  cachedOverall = Overall{};
  int32_t today = 0;
  if (!readingstats::localToday(today)) return cachedOverall;
  // 4KB of per-day seconds: on the heap, and only for this.
  auto tally = makeUniqueNoThrow<readingstats::Tally>(today);
  if (!tally) {
    LOG_ERR(kTag, "OOM: tally");
    return cachedOverall;
  }
  readingstats::loadTally(*tally);
  cachedOverall.clock = true;
  cachedOverall.streak = tally->streak();
  cachedOverall.weekSeconds = tally->weekSeconds();
  cachedOverall.todaySeconds = tally->secondsOn(today);
  cachedOverall.finishedThisYear = static_cast<int>(tally->books().size());
  return cachedOverall;
}

void formatDuration(const uint32_t seconds, char* out, const size_t size) {
  const uint32_t minutes = seconds / 60;
  if (minutes == 0) {
    std::snprintf(out, size, "<1m");
  } else if (minutes < 60) {
    std::snprintf(out, size, "%lum", static_cast<unsigned long>(minutes));
  } else {
    std::snprintf(out, size, "%luh %lum", static_cast<unsigned long>(minutes / 60),
                  static_cast<unsigned long>(minutes % 60));
  }
}

void formatDay(const int32_t day, char* out, const size_t size) { readingstats::formatDay(day, out, size); }

}  // namespace homestats
