#include "BookOrbitPushLog.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace BookOrbitPushLog {

namespace {
bool isHash(const std::string_view s) {
  if (s.size() != kHashLength) return false;
  for (const char c : s) {
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
  }
  return true;
}

// A non-negative decimal of at most 9 digits; false for anything else.
bool parseCount(const std::string_view s, int32_t& out) {
  if (s.empty() || s.size() > 9) return false;
  int32_t v = 0;
  for (const char c : s) {
    if (c < '0' || c > '9') return false;
    v = v * 10 + (c - '0');
  }
  out = v;
  return true;
}
}  // namespace

bool contains(const Log& log, const std::string_view hash, const int spine, const int page) {
  for (size_t i = 0; i < log.count; ++i) {
    const Entry& e = log.entries[i];
    if (hash == e.hash) return e.spine == spine && e.page == page;
  }
  return false;
}

void remember(Log& log, const std::string_view hash, const int spine, const int page) {
  if (!isHash(hash) || spine < 0 || page < 0) return;
  size_t at = log.count < kMaxEntries ? log.count : kMaxEntries - 1;  // the slot that is given up
  for (size_t i = 0; i < log.count; ++i) {
    if (hash == log.entries[i].hash) {
      at = i;
      break;
    }
  }
  if (at == log.count) ++log.count;
  for (size_t i = at; i > 0; --i) log.entries[i] = log.entries[i - 1];
  Entry& e = log.entries[0];
  memcpy(e.hash, hash.data(), kHashLength);
  e.hash[kHashLength] = '\0';
  e.spine = spine;
  e.page = page;
}

void encode(const Log& log, std::string& out) {
  out.clear();
  char line[64];
  for (size_t i = 0; i < log.count && i < kMaxEntries; ++i) {
    const Entry& e = log.entries[i];
    snprintf(line, sizeof(line), "%s %ld %ld\n", e.hash, static_cast<long>(e.spine), static_cast<long>(e.page));
    out += line;
  }
}

void decode(std::string_view data, Log& out) {
  out = Log{};
  if (data.size() > kMaxEncoded) data = data.substr(0, kMaxEncoded);
  while (!data.empty() && out.count < kMaxEntries) {
    const size_t end = data.find('\n');
    const std::string_view line = data.substr(0, end);
    data = end == std::string_view::npos ? std::string_view{} : data.substr(end + 1);
    const size_t a = line.find(' ');
    if (a == std::string_view::npos) continue;
    const size_t b = line.find(' ', a + 1);
    if (b == std::string_view::npos) continue;
    int32_t spine = 0;
    int32_t page = 0;
    if (!isHash(line.substr(0, a)) || !parseCount(line.substr(a + 1, b - a - 1), spine) ||
        !parseCount(line.substr(b + 1), page)) {
      continue;
    }
    bool duplicate = false;
    for (size_t i = 0; i < out.count; ++i) duplicate = duplicate || line.substr(0, a) == out.entries[i].hash;
    if (duplicate) continue;
    Entry& e = out.entries[out.count++];
    memcpy(e.hash, line.data(), kHashLength);
    e.hash[kHashLength] = '\0';
    e.spine = spine;
    e.page = page;
  }
}

}  // namespace BookOrbitPushLog
