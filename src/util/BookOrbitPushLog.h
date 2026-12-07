#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

// Where each recently read book was when its position last went to BookOrbit from the charging
// run (x4-orbit), so an unchanged position is not uploaded again at every charge. Pure, no
// hardware (host tests: test/bookorbit_link); src/util/BookOrbitSync.cpp keeps it in
// /.crosspoint/bookorbit_pushed.txt.
namespace BookOrbitPushLog {

constexpr size_t kHashLength = 32;  // a KOReader document id: 32 hex characters
constexpr size_t kMaxEntries = 8;
constexpr size_t kMaxEncoded = kMaxEntries * 64;

struct Entry {
  char hash[kHashLength + 1] = {};
  int32_t spine = 0;
  int32_t page = 0;
};

// Newest first.
struct Log {
  Entry entries[kMaxEntries];
  size_t count = 0;
};

// True when this book was last uploaded at this very page.
bool contains(const Log& log, std::string_view hash, int spine, int page);
// Records an upload: moves the book to the front, dropping the oldest book when full. A hash
// that is not 32 characters is ignored.
void remember(Log& log, std::string_view hash, int spine, int page);

// One line per book: "<hash> <spine> <page>\n".
void encode(const Log& log, std::string& out);
// Bad lines are skipped; never more than kMaxEntries.
void decode(std::string_view data, Log& out);

}  // namespace BookOrbitPushLog
