#include "BookOrbitQueue.h"

#include <cstdio>
#include <cstring>
#include <ctime>

namespace BookOrbitQueue {

uint32_t estimate(const ClockNow& clock, const Stamp& stamp, const uint32_t duration) {
  const uint32_t latest = clock.now > duration ? clock.now - duration : 0;
  if (stamp.time < kMinEpoch) return latest;
  uint32_t real = stamp.time;
  if (!stamp.trusted && stamp.anchor == clock.anchor && clock.anchor >= kMinEpoch &&
      clock.deviceBefore > clock.anchor && clock.now > clock.deviceBefore && stamp.time >= clock.anchor &&
      stamp.time <= clock.deviceBefore) {
    const uint64_t seen = stamp.time - clock.anchor;
    const uint64_t span = clock.deviceBefore - clock.anchor;
    const uint64_t realSpan = clock.now - clock.anchor;
    real = clock.anchor + static_cast<uint32_t>(seen * realSpan / span);
  }
  return real < latest ? real : latest;
}

bool validHash(const char* hash) {
  for (size_t i = 0; i < kHashChars; ++i) {
    const char c = hash[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return hash[kHashChars] == '\0';
}

void setHash(char (&out)[kHashChars + 1], const std::string& hash) {
  memset(out, 0, sizeof(out));
  if (hash.size() == kHashChars) memcpy(out, hash.data(), kHashChars);
}

void localDate(const uint32_t epoch, char (&out)[11]) {
  const time_t t = static_cast<time_t>(epoch);
  struct tm tm{};
  localtime_r(&t, &tm);
  char buf[32];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
  memcpy(out, buf, sizeof(out) - 1);
  out[sizeof(out) - 1] = '\0';
}

std::string deviceId(const uint8_t (&mac)[6]) {
  char buf[16];
  snprintf(buf, sizeof(buf), "x4-%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  return buf;
}

namespace {
// The device fields hold only what this firmware puts there (no quotes or backslashes), but a
// stray one must not break the JSON: it is dropped.
void appendPlain(std::string& out, const std::string& text, const size_t maxChars) {
  size_t n = 0;
  for (const char c : text) {
    if (n == maxChars) break;
    if (c == '"' || c == '\\' || static_cast<unsigned char>(c) < 0x20) continue;
    out += c;
    ++n;
  }
}

void openDevice(std::string& out, const Device& device) {
  out = "{\"deviceId\":\"";
  appendPlain(out, device.id, 100);
  out += "\",\"deviceModel\":\"";
  appendPlain(out, device.model, 100);
  out += "\",\"pluginVersion\":\"";
  appendPlain(out, device.version, 20);
  out += "\",\"books\":[";
}

void appendUint(std::string& out, const uint32_t value) {
  char buf[12];
  snprintf(buf, sizeof(buf), "%lu", static_cast<unsigned long>(value));
  out += buf;
}

void appendEvent(std::string& out, const uint32_t page, const uint32_t startTime, const uint32_t seconds) {
  out += "{\"page\":";
  appendUint(out, page);
  out += ",\"startTime\":";
  appendUint(out, startTime);
  out += ",\"durationSeconds\":";
  appendUint(out, seconds);
  out += ",\"totalPages\":100}";
}

uint32_t percent(const uint8_t value) { return value > 100 ? 100 : value; }
}  // namespace

void openBookStates(std::string& out, const Device& device) { openDevice(out, device); }

void addBookState(std::string& out, const bool first, const Finished& entry, const char (&date)[11]) {
  if (!first) out += ',';
  out += "{\"hash\":\"";
  out.append(entry.hash, kHashChars);
  out += "\",\"status\":\"complete\",\"statusModified\":\"";
  out += date;
  out += '"';
  // No rating field at all when none was picked: BookOrbit then keeps the rating it has.
  if (entry.rating >= 1 && entry.rating <= 5) {
    out += ",\"rating\":";
    out += static_cast<char>('0' + entry.rating);
  }
  out += '}';
}

void openPageStats(std::string& out, const Device& device) { openDevice(out, device); }

void addPageStats(std::string& out, const bool first, const Session& session, const uint32_t startTime) {
  uint32_t seconds = session.seconds > kMaxEventSeconds ? kMaxEventSeconds : session.seconds;
  if (seconds < 2) seconds = 2;
  if (!first) out += ',';
  out += "{\"hash\":\"";
  out.append(session.hash, kHashChars);
  out += "\",\"events\":[";
  // The end event takes the last second, not the one after it: the next session can start on that
  // second, and an event with the same page and start time would be dropped as a duplicate.
  appendEvent(out, percent(session.startPercent), startTime, seconds - 1);
  out += ',';
  appendEvent(out, percent(session.endPercent), startTime + seconds - 1, 1);
  out += "]}";
}

void close(std::string& out) { out += "]}"; }

Outcome outcomeOf(const int status) {
  if (status >= 200 && status < 300) return Outcome::Done;
  if (status == 400 || status == 413 || status == 422) return Outcome::Done;
  return Outcome::Retry;
}

}  // namespace BookOrbitQueue
